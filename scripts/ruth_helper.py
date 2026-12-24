#!/usr/bin/env python3
"""Ruth's ears and voice (MOKI 64 0.27.0).

MOKI 64 has no sound card driver, so Ruth listens and speaks through this helper on the
computer. run.sh starts it on 127.0.0.1 (this computer only) on a free port and tells MOKI 64
the port through fw_cfg (opt/moki/ruth); MOKI 64 connects to it at 10.0.2.2, as it does for the
secure-page helper. Everything Ruth decides happens inside MOKI 64; this helper only turns your
voice into text and her answers into speech.

  - It listens to the microphone. When a sentence starts with "Ruth" ("Ruth, take a letter"),
    the rest goes to MOKI 64. Saying just "Ruth" makes her listen for the next sentence.
  - While Ruth takes dictation, every sentence goes to MOKI 64 (no "Ruth" needed).
  - Her answers are spoken aloud.

One line per message:  MOKI 64 -> helper  HELLO, SAY <text>, STOP, MODE DICTATION|COMMAND, VOICE ON|OFF,
                                            SET PAUSE <ms>, SET RATE <1.0 = normal>, SET WAKE ON|OFF,
                                            EXPECT <seconds> (listen for a reply without "Ruth")
                       helper -> MOKI 64  ... IGNORED <text> (heard, but not for Ruth)
                       helper -> MOKI 64  HEARD <text>, WAKE, IDLE, STATUS <text>

Everything here is optional, and it uses what is installed:
  speech to text: faster-whisper (best: punctuation and capitals for dictation) or vosk
  the microphone: sounddevice (pip install sounddevice), or arecord (Linux) / sox (macOS)
  speech:         Ruth speaks with a woman's voice: Piper's "Amy" (natural; get it once with
                  `python3 scripts/ruth_helper.py get-voice`), else macOS say (Samantha),
                  espeak-ng / espeak (en-us+f3), or spd-say (female1)
With none of them, Ruth still works by typing (Ctrl+Space in MOKI 64), and you can send her a
sentence from another terminal:

  python3 scripts/ruth_helper.py tell "take a letter to John"

Settings (environment variables):
  MOKIE64_RUTH=off                  do not start the helper
  MOKIE64_RUTH_STT=whisper|vosk     pick the recogniser (default: the first one found)
  MOKIE64_RUTH_WHISPER_MODEL=base.en   faster-whisper model name (downloaded once); tiny.en is
                                    fastest, small.en most accurate
  MOKIE64_RUTH_PAUSE=500            the pause (ms) that ends a sentence; dictation waits 400 ms longer
  MOKIE64_RUTH_RATE=1.1             how fast she speaks (1.0 normal, 1.3 brisk)
  MOKIE64_RUTH_VOSK_MODEL=/path     a vosk model folder
  MOKIE64_RUTH_WAKE="ruth,hey ruth" the words that wake her
  MOKIE64_RUTH_TTS=piper|say|espeak-ng|espeak|spd-say|off
  MOKIE64_RUTH_PIPER_MODEL=/path/voice.onnx   another Piper voice
  MOKIE64_RUTH_VOICE=Samantha       the voice for macOS say / espeak (default: a female voice)
"""
import json
import os
import queue
import re
import shutil
import socket
import socketserver
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# Started with sudo? Then also use the Python packages installed for the person who ran sudo
# (pip install --user puts faster-whisper, sounddevice and piper-tts there).
if os.geteuid() == 0 and os.environ.get('SUDO_USER'):
    import pwd
    try:
        _home = Path(pwd.getpwnam(os.environ['SUDO_USER']).pw_dir)
        for _site in sorted((_home / '.local/lib').glob('python%d.%d/site-packages' % sys.version_info[:2])):
            if str(_site) not in sys.path:
                sys.path.append(str(_site))
    except KeyError:
        pass
PORT_FILE = ROOT / 'build' / 'ruth-helper.port'
RATE = 16000
FRAME = 480          # 30 ms at 16 kHz
# How long a pause ends a sentence, and how fast she speaks. MOKI 64's Control Panel sends its own
# values (SET PAUSE / SET RATE); these are the starting points.
TUNE = {'pause': int(os.environ.get('MOKIE64_RUTH_PAUSE', '500') or 500),
        'rate': float(os.environ.get('MOKIE64_RUTH_RATE', '1.1') or 1.1)}


def pause_frames():
    return max(8, min(3000, TUNE['pause']) // 30)


def speed():
    return min(2.0, max(0.5, TUNE['rate']))


def say_log(text):
    print('Ruth helper: ' + text, flush=True)


# ---- the connection to MOKI 64 --------------------------------------------------------------
class Link:
    def __init__(self):
        self.lock = threading.Lock()
        self.conn = None
        self.dictating = False
        self.voice_on = True          # MOKI 64's Voice button
        self.wake_required = True     # Control Panel: wait for "Ruth" before acting
        self.listen_until = 0.0       # a reply is welcome without "Ruth" until then
        self.expect = 0.0             # ...for this long once she stops speaking

    def attach(self, conn):
        with self.lock:
            self.conn = conn

    def detach(self, conn):
        with self.lock:
            if self.conn is conn:
                self.conn = None
                self.dictating = False

    def send(self, line):
        line = line.replace('\n', ' ').replace('\r', ' ')
        with self.lock:
            if not self.conn:
                return False
            try:
                self.conn.sendall((line + '\n').encode('utf-8', 'replace'))
                return True
            except OSError:
                self.conn = None
                return False

    @property
    def connected(self):
        return self.conn is not None


LINK = Link()


# ---- speech ---------------------------------------------------------------------------------
VOICES = ROOT / 'voices'                                       # before 0.27.0's last update
USER_VOICES = Path.home() / '.local' / 'share' / 'piper-voices'   # kept across MOKI 64 versions
AMY = 'en_US-amy-medium'
AMY_URL = 'https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/amy/medium/'


def piper_model():
    """The Piper voice to use: MOKIE64_RUTH_PIPER_MODEL, else Amy (or any voice) in the voices
    folder in your home (~/.local/share/piper-voices), which every MOKI 64 folder shares. A voice
    left in an older MOKI 64 folder's voices/ is moved there first, so a new version keeps it."""
    named = os.environ.get('MOKIE64_RUTH_PIPER_MODEL', '')
    if named:
        return named if Path(named).is_file() else ''
    adopt_old_voices()
    for folder in (USER_VOICES, VOICES, Path.home() / 'piper-voices'):
        if (folder / (AMY + '.onnx')).is_file():
            return str(folder / (AMY + '.onnx'))
        found = sorted(folder.glob('*.onnx')) if folder.is_dir() else []
        if found:
            return str(found[0])
    return ''


def adopt_old_voices():
    """Copies Amy from this or an older MOKI 64 folder (next to this one) into USER_VOICES."""
    if (USER_VOICES / (AMY + '.onnx')).is_file():
        return
    places = [VOICES] + sorted(ROOT.parent.glob('*/voices'))
    for folder in places:
        model, card = folder / (AMY + '.onnx'), folder / (AMY + '.onnx.json')
        if model.is_file() and card.is_file() and model.stat().st_size > 1000000:
            try:
                USER_VOICES.mkdir(parents=True, exist_ok=True)
                for f in (card, model):
                    part = USER_VOICES / (f.name + '.part')
                    shutil.copyfile(f, part)
                    part.replace(USER_VOICES / f.name)
                say_log(f"moved Amy's voice from {folder} to {USER_VOICES}, where every MOKI 64 version finds it")
            except OSError as e:
                say_log(f"could not copy Amy's voice from {folder}: {e}")
            return


def player():
    return shutil.which('aplay') or shutil.which('paplay') or shutil.which('afplay') or shutil.which('play')


class Voice:
    """Speaks one sentence at a time with a woman's voice; STOP cuts it short.
    The microphone is ignored while she speaks."""

    def __init__(self):
        self.q = queue.Queue()
        self.proc = None
        self.piper = None             # a loaded Piper voice (the Python module), if any
        self.stopped = False
        self.busy = 0                 # sentences queued or being spoken
        self.lock = threading.Lock()
        self.speaking = threading.Event()
        self.quiet_until = 0.0
        self.why_not_piper = ''
        self.engine = self.pick()
        threading.Thread(target=self.run, daemon=True).start()

    def pick(self):
        want = os.environ.get('MOKIE64_RUTH_TTS', '').strip().lower()
        if want == 'off':
            return None
        options = [want] if want else ['piper', 'say', 'espeak-ng', 'espeak', 'spd-say']
        for name in options:
            if name == 'piper':
                model = piper_model()
                if not model:
                    self.why_not_piper = 'Amy is not downloaded: python3 scripts/ruth_helper.py get-voice'
                    continue
                if not player():
                    self.why_not_piper = 'no audio player (sudo apt install alsa-utils)'
                    continue
                try:
                    from piper import PiperVoice           # pip install piper-tts
                    self.piper = PiperVoice.load(model)
                    self.model = model
                    return 'piper'
                except Exception as e:
                    self.why_not_piper = f'piper-tts did not load ({e.__class__.__name__}: {e}); python3 -m pip install --user piper-tts'
                if shutil.which('piper'):
                    self.model = model
                    return 'piper'
                continue
            if shutil.which(name):
                return name
        return None

    def describe(self):
        if self.engine == 'piper':
            return 'piper (' + Path(self.model).stem + ')'
        if self.engine == 'say':
            return 'say (' + (os.environ.get('MOKIE64_RUTH_VOICE') or 'Samantha') + ')'
        if self.engine in ('espeak-ng', 'espeak'):
            return self.engine + ' (' + (os.environ.get('MOKIE64_RUTH_VOICE') or 'en-us+f3') + ')'
        return self.engine or 'none'

    def done(self):
        """One sentence finished. When she is quiet, a reply she asked for is welcome for a while."""
        with self.lock:
            self.busy = max(0, self.busy - 1)
            quiet = self.busy == 0
        if quiet and LINK.expect:
            LINK.listen_until = time.time() + LINK.expect
            LINK.expect = 0.0

    def talking(self):
        return self.busy > 0

    def stop(self):
        self.stopped = True
        while not self.q.empty():
            try:
                self.q.get_nowait()
                self.done()
            except queue.Empty:
                break
        p = self.proc
        if p and p.poll() is None:
            p.terminate()

    def speak(self, text):
        if self.engine and text.strip() and LINK.voice_on:
            with self.lock:
                self.busy += 1
            self.q.put(text)

    def run(self):
        while True:
            text = self.q.get()
            if not LINK.voice_on:
                self.done()
                continue
            self.stopped = False
            self.speaking.set()
            try:
                self.render(text)
            except Exception as e:
                say_log(f'could not speak: {e}')
            finally:
                self.speaking.clear()
                self.quiet_until = time.time() + 0.25     # the room echoes for a moment
                self.done()

    def render(self, text):
        voice = os.environ.get('MOKIE64_RUTH_VOICE', '')
        if self.engine == 'piper':
            # One sentence at a time: she starts talking as soon as the first is ready, and STOP
            # (or the Voice button) cuts in between sentences too.
            for sentence in sentences(text):
                if not LINK.voice_on or self.stopped:
                    break
                self.play_piper(sentence)
            return
        if self.engine == 'say':
            cmd = ['say', '-v', voice or 'Samantha', '-r', str(int(185 * speed())), text]
        elif self.engine in ('espeak-ng', 'espeak'):
            cmd = [self.engine, '-v', voice or 'en-us+f3', '-s', str(int(160 * speed())), '-p', '55', text]
        else:
            cmd = ['spd-say', '-w', '-t', 'female1', '-r', str(int((speed() - 1) * 100)), text]
        self.proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.proc.wait()

    def play_piper(self, text):
        import wave
        with tempfile.NamedTemporaryFile(suffix='.wav', delete=False) as f:
            wav = f.name
        try:
            if self.piper:
                with wave.open(wav, 'wb') as w:
                    if hasattr(self.piper, 'synthesize_wav'):         # piper-tts 1.3 and later
                        try:
                            from piper import SynthesisConfig
                            self.piper.synthesize_wav(text, w, syn_config=SynthesisConfig(length_scale=1 / speed()))
                        except (ImportError, TypeError):
                            self.piper.synthesize_wav(text, w)
                    else:                                             # piper-tts 1.2
                        try:
                            self.piper.synthesize(text, w, length_scale=1 / speed())
                        except TypeError:
                            self.piper.synthesize(text, w)
            else:
                self.proc = subprocess.Popen(['piper', '--model', self.model, '--length_scale', f'{1 / speed():.2f}', '--output_file', wav],
                                             stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                self.proc.communicate(text.encode('utf-8'))
            if self.stopped:
                return
            self.proc = subprocess.Popen([player(), wav], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            self.proc.wait()
        finally:
            os.unlink(wav)

    def chime(self):
        """A short two-note tone: "I'm listening" (quicker than saying "Yes?")."""
        if not LINK.voice_on:
            return
        play = player()
        if not play:
            self.speak('Yes?')
            return
        import math
        import struct
        import wave
        path = Path(tempfile.gettempdir()) / 'moki-ruth-chime.wav'
        if not path.is_file():
            frames = b''
            for freq, n in ((880, 1600), (1320, 2000)):
                for i in range(n):
                    fade = min(1.0, i / 200, (n - i) / 400)
                    frames += struct.pack('<h', int(9000 * fade * math.sin(2 * math.pi * freq * i / RATE)))
            with wave.open(str(path), 'wb') as w:
                w.setnchannels(1)
                w.setsampwidth(2)
                w.setframerate(RATE)
                w.writeframes(frames)
        self.quiet_until = time.time() + 0.35
        subprocess.Popen([play, str(path)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def sentences(text):
    """Splits an answer into sentences (keeping "C:\\DOCS" and "3.5" whole)."""
    parts = re.split(r'(?<=[.!?])\s+(?=[A-Z0-9"])', text.strip())
    return [p for p in parts if p.strip()]


def get_voice():
    """Downloads Piper's "Amy" (a woman's voice, about 60 MB) into ~/.local/share/piper-voices,
    where every MOKI 64 version finds her."""
    import urllib.request
    adopt_old_voices()
    USER_VOICES.mkdir(parents=True, exist_ok=True)
    for name in (AMY + '.onnx.json', AMY + '.onnx'):
        target = USER_VOICES / name
        if target.is_file() and target.stat().st_size > 0:
            print(name, 'is already here')
            continue
        print('downloading', name, '...', flush=True)
        part = target.with_suffix(target.suffix + '.part')
        with urllib.request.urlopen(AMY_URL + name) as r, open(part, 'wb') as f:
            shutil.copyfileobj(r, f, 1 << 20)
        part.replace(target)
    print('Done. Amy is in', USER_VOICES, '- every MOKI 64 version will use her from the next start.')
    try:
        import piper  # noqa: F401
    except ImportError:
        if not shutil.which('piper'):
            print('One more step: python3 -m pip install --user piper-tts   (add --break-system-packages if pip asks)')


# ---- speech to text -------------------------------------------------------------------------
class Recogniser:
    def __init__(self):
        self.kind = None
        self.model = None
        want = os.environ.get('MOKIE64_RUTH_STT', '').strip().lower()
        for kind in ([want] if want else ['whisper', 'vosk']):
            try:
                if kind == 'whisper':
                    from faster_whisper import WhisperModel
                    name = os.environ.get('MOKIE64_RUTH_WHISPER_MODEL', 'base.en')
                    say_log(f'loading the faster-whisper model "{name}" (the first time downloads it)...')
                    self.model = WhisperModel(name, device='cpu', compute_type='int8', cpu_threads=os.cpu_count() or 4)
                    self.warm_up()
                    self.kind = 'whisper'
                    return
                if kind == 'vosk':
                    import vosk
                    path = os.environ.get('MOKIE64_RUTH_VOSK_MODEL', '')
                    if not path:
                        found = sorted(Path.home().glob('vosk-model*')) + sorted((ROOT / 'build').glob('vosk-model*'))
                        path = str(found[0]) if found else ''
                    if not path:
                        continue
                    vosk.SetLogLevel(-1)
                    self.model = vosk.Model(path)
                    self.kind = 'vosk'
                    return
            except Exception as e:          # an optional package that is missing or broken
                say_log(f'{kind} is not available ({e.__class__.__name__}: {e})')
        self.kind = None

    def warm_up(self):
        """The first transcription is slow (the model settles in); do it now, not on her first command."""
        t = time.time()
        self.text(bytes(RATE))          # half a second of silence
        say_log(f'speech model ready ({time.time() - t:.1f} s warm-up)')

    def text(self, pcm16):
        if self.kind == 'whisper':
            import numpy as np
            audio = np.frombuffer(pcm16, dtype=np.int16).astype(np.float32) / 32768.0
            segments, _ = self.model.transcribe(audio, language='en', beam_size=1, best_of=1, temperature=0.0,
                                                vad_filter=False, without_timestamps=True,
                                                condition_on_previous_text=False,
                                                initial_prompt='Ruth, take a letter. New paragraph. That\'s all.')
            return ' '.join(s.text.strip() for s in segments).strip()
        if self.kind == 'vosk':
            import json
            import vosk
            rec = vosk.KaldiRecognizer(self.model, RATE)
            rec.AcceptWaveform(pcm16)
            return json.loads(rec.FinalResult()).get('text', '').strip()
        return ''


# ---- the microphone ---------------------------------------------------------------------------
def frames():
    """Yields 30 ms frames of 16 kHz mono 16-bit audio."""
    try:
        import sounddevice as sd
        q = queue.Queue()
        stream = sd.RawInputStream(samplerate=RATE, blocksize=FRAME, channels=1, dtype='int16',
                                   callback=lambda data, n, t, s: q.put(bytes(data)))
        with stream:
            say_log('listening through sounddevice')
            while True:
                yield q.get()
    except ImportError:
        pass
    if shutil.which('arecord'):
        cmd = ['arecord', '-q', '-f', 'S16_LE', '-r', str(RATE), '-c', '1', '-t', 'raw']
    elif shutil.which('rec'):
        cmd = ['rec', '-q', '-t', 'raw', '-r', str(RATE), '-e', 'signed', '-b', '16', '-c', '1', '-']
    else:
        raise RuntimeError('no microphone input: pip install sounddevice (or install arecord / sox)')
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    say_log('listening through ' + cmd[0])
    while True:
        chunk = proc.stdout.read(FRAME * 2)
        if not chunk:
            raise RuntimeError(cmd[0] + ' stopped')
        yield chunk


def level(frame):
    n = len(frame) // 2
    if not n:
        return 0.0
    total = 0
    for i in range(0, len(frame), 2):
        v = int.from_bytes(frame[i:i + 2], 'little', signed=True)
        total += v * v
    return (total / n) ** 0.5


def utterances(voice):
    """Cuts the microphone into sentences: speech that ends with a short silence."""
    floor = 300.0
    speech = []
    quiet = 0
    talking = False
    began = time.time()
    for frame in frames():
        if not LINK.voice_on or voice.speaking.is_set() or time.time() < voice.quiet_until:
            speech, quiet, talking = [], 0, False
            continue
        rms = level(frame)
        if not talking:
            floor = 0.97 * floor + 0.03 * min(rms, 3000)
        loud = rms > max(floor * 3.0, 450)
        if loud:
            if not talking:
                talking = True
                began = time.time()
                speech = []
            quiet = 0
            speech.append(frame)
        elif talking:
            speech.append(frame)
            quiet += 1
            pause = pause_frames() + (13 if LINK.dictating else 0)   # 0.5 s, 0.9 s while dictating
            if quiet >= pause:
                talking = False
                if len(speech) - quiet >= 8:              # at least a quarter second of sound
                    yield b''.join(speech), began
                speech = []
        if talking and len(speech) > 30 * 33:             # 30 s: cut it here
            talking = False
            yield b''.join(speech), began
            speech = []


# What wakes her. Speech recognisers sometimes write "Ruth" as "Roof", "Root" or "Rooth": those
# count too, but only as the first word.
WAKE = [w.strip().lower() for w in os.environ.get('MOKIE64_RUTH_WAKE', 'hey ruth,okay ruth,ok ruth,hi ruth,hello ruth,ruth').split(',') if w.strip()]
SOUNDS_LIKE = ['ruth', 'ruthie', 'rooth', 'ruthe', 'roof', 'root', 'rue', "ruth's"]


def strip_wake(text):
    """'Ruth, take a letter.' -> (True, 'take a letter.'); no wake word -> (False, text)."""
    plain = re.sub(r"[^a-z' ]", ' ', text.lower())
    words = plain.split()
    if not words:
        return False, text
    candidates = list(WAKE)
    for lead in ('', 'hey ', 'okay ', 'ok ', 'hi ', 'hello '):
        for alike in SOUNDS_LIKE:
            candidates.append(lead + alike)
    best = 0
    for w in candidates:
        n = len(w.split())
        if words[:n] == w.split() and n > best:
            best = n
    if not best:
        return False, text
    rest = ' '.join(text.split()[best:]).lstrip(' ,.!?')
    return True, rest


def listen(voice, recogniser):
    awake_until = 0.0
    for audio, began in utterances(voice):
        started = time.time()
        text = recogniser.text(audio)
        if not text:
            continue
        say_log(f'heard "{text}" in {time.time() - started:.2f} s ({len(audio) / (2 * RATE):.1f} s of speech)')
        if not LINK.connected:
            say_log('  (MOKI 64 is not connected yet)')
            continue
        woke, rest = strip_wake(text)
        welcome = began < awake_until or began < LINK.listen_until     # a reply she asked for
        if LINK.dictating or not LINK.wake_required:                    # everything is for Ruth
            if woke and not rest and not LINK.dictating:
                awake_until = time.time() + 8
                LINK.send('WAKE')
                voice.chime()
            else:
                LINK.send('HEARD ' + (rest if woke else text))
            continue
        if woke and not rest:                    # just "Ruth": listen for the next sentence
            awake_until = time.time() + 8
            LINK.send('WAKE')
            voice.chime()
        elif woke:
            awake_until = 0.0
            voice.chime()                        # 0.28.16: the "ding" when she hears "Ruth, ..." too
            LINK.send('HEARD ' + rest)
        elif welcome and (began < awake_until or len(text.split()) <= 4):   # a reply to her question is short; a TV is not
            awake_until = 0.0
            LINK.listen_until = 0.0
            LINK.send('HEARD ' + text)
        else:                                    # not for Ruth: say so, quietly
            say_log('  (not for Ruth: it did not start with "Ruth")')
            LINK.send('IGNORED ' + text)
        if awake_until and time.time() >= awake_until:
            awake_until = 0.0
            LINK.send('IDLE')


# ---- ChatGPT (0.28.9) ---------------------------------------------------------------------------
# Ruth asks ChatGPT only when you say "ask ChatGPT ..." or answer "yes" when she offers. Only the
# question text is sent: never a document. The key stays here, on this computer, never in MOKI 64.
#   MOKIE64_OPENAI_KEY / OPENAI_API_KEY   the key, or put it alone on a line in
#                                         ~/.moki64-openai-key  (or build/openai.key)
#   MOKIE64_RUTH_AI_MODEL=gpt-4o-mini      which model to ask
#   MOKIE64_RUTH_AI_WORDS=15               every question starts "In 15 words or fewer:" (saves money)
#   MOKIE64_RUTH_AI_URL=...                another compatible address (testing)
AI_URL = 'https://api.openai.com/v1/chat/completions'
AI_SYSTEM = ('You are answering for Ruth, a voice assistant in a small operating system. Answer in plain '
             'sentences, as speech, with no lists, markdown or symbols. Be brief. If you are not sure, say so.')


def ai_words():
    """How many words an answer may have; every question is prefaced with it."""
    try:
        n = int(os.environ.get('MOKIE64_RUTH_AI_WORDS', '15'))
    except ValueError:
        n = 15
    return max(5, min(200, n))


def ai_prompt(question):
    return 'In %d words or fewer: %s' % (ai_words(), question[:1000])


class AiError(Exception):
    pass


def ai_key():
    for name in ('MOKIE64_OPENAI_KEY', 'OPENAI_API_KEY'):
        k = os.environ.get(name, '').strip()
        if k:
            return k
    for f in (ROOT / 'build' / 'openai.key', Path.home() / '.moki64-openai-key'):
        try:
            for line in f.read_text().splitlines():
                if line.strip() and not line.lstrip().startswith('#'):
                    return line.strip()
        except OSError:
            pass
    return ''


def ai_status():
    """('READY', '') or ('OFF', why)."""
    if os.environ.get('MOKIE64_RUTH_AI', 'on') == 'off':
        return 'OFF', 'ChatGPT is turned off (MOKIE64_RUTH_AI=off).'
    if not ai_key():
        return 'OFF', 'No ChatGPT key yet. See CHATGPT-0.28.9.md to add one.'
    return 'READY', ''


def tidy_answer(text, limit=700):   # a second ceiling
    text = ' '.join(text.replace('*', '').replace('#', '').replace('`', '').split())
    if len(text) <= limit:
        return text
    cut = text[:limit]
    end = max(cut.rfind('. '), cut.rfind('! '), cut.rfind('? '))
    return cut[:end + 1] if end > 200 else cut.rsplit(' ', 1)[0] + '...'


def ask_chatgpt(question):
    """Sends one question; returns the answer text. Raises AiError with something Ruth can say."""
    key = ai_key()
    if not key:
        raise AiError(ai_status()[1])
    url = os.environ.get('MOKIE64_RUTH_AI_URL', AI_URL)
    body = json.dumps({
        'model': os.environ.get('MOKIE64_RUTH_AI_MODEL', 'gpt-4o-mini'),
        'messages': [{'role': 'system', 'content': AI_SYSTEM}, {'role': 'user', 'content': ai_prompt(question)}],
        'max_completion_tokens': ai_words() * 8 + 40,   # a ceiling in case it ignores the request
    }).encode('utf-8')
    req = urllib.request.Request(url, data=body, headers={
        'Content-Type': 'application/json', 'Authorization': 'Bearer ' + key})
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            data = json.loads(r.read().decode('utf-8', 'replace'))
    except urllib.error.HTTPError as e:
        if e.code in (401, 403):
            raise AiError('ChatGPT did not accept the key.')
        if e.code == 429:
            raise AiError('ChatGPT says there are too many requests, or the account is out of credit.')
        raise AiError('ChatGPT answered with an error (%d).' % e.code)
    except (urllib.error.URLError, OSError, ValueError):
        raise AiError("I couldn't reach ChatGPT. Is this computer online?")
    try:
        text = data['choices'][0]['message']['content'] or ''
    except (KeyError, IndexError, TypeError):
        text = ''
    text = tidy_answer(text)
    if not text:
        raise AiError('ChatGPT sent back nothing I could read.')
    return text


def ai_worker(question):
    try:
        LINK.send('ANSWER ' + ask_chatgpt(question))
    except AiError as e:
        LINK.send('AIFAIL ' + str(e))
    except Exception:
        LINK.send('AIFAIL Something went wrong asking ChatGPT.')


# ---- the server ------------------------------------------------------------------------------
class Handler(socketserver.StreamRequestHandler):
    voice = None

    def handle(self):
        first = self.rfile.readline().decode('utf-8', 'replace').strip()
        if first.startswith('TELL '):                    # from "ruth_helper.py tell ..."
            ok = LINK.send('HEARD ' + first[5:])
            self.wfile.write(b'OK\n' if ok else b'MOKI 64 is not connected\n')
            return
        if not first.startswith('HELLO'):
            return
        LINK.attach(self.connection)
        say_log('MOKI 64 connected')
        LINK.send('STATUS ' + status_text())
        if self.voice.engine != 'piper' and self.voice.why_not_piper and os.environ.get('MOKIE64_RUTH_TTS', '') in ('', 'piper'):
            LINK.send('NOTE I am using a plainer voice than Amy\'s. Why: ' + self.voice.why_not_piper)
        if os.geteuid() == 0 and os.environ.get('SUDO_USER'):
            LINK.send('NOTE MOKI 64 was started with sudo. If you hear nothing, start it as yourself: bash run.sh')
        try:
            for raw in self.rfile:
                line = raw.decode('utf-8', 'replace').rstrip('\r\n')
                verb, _, arg = line.partition(' ')
                if verb == 'SAY':
                    self.voice.speak(arg)
                elif verb == 'AI?':
                    state, why = ai_status()
                    LINK.send('AI ' + state + (' ' + why if why else ''))
                elif verb == 'ASK':
                    say_log('asking ChatGPT')
                    threading.Thread(target=ai_worker, args=(arg,), daemon=True).start()
                elif verb == 'STOP':
                    self.voice.stop()
                elif verb == 'MODE':
                    LINK.dictating = arg.strip() == 'DICTATION'
                elif verb == 'SET':
                    key, _, value = arg.partition(' ')
                    if key == 'WAKE':
                        LINK.wake_required = value.strip() != 'OFF'
                    try:
                        if key == 'PAUSE':
                            TUNE['pause'] = int(value)
                        elif key == 'RATE':
                            TUNE['rate'] = float(value)
                    except ValueError:
                        pass
                elif verb == 'EXPECT':
                    try:
                        seconds = max(0.0, min(60.0, float(arg)))
                    except ValueError:
                        seconds = 8.0
                    if self.voice.talking():
                        LINK.expect = seconds          # counted from when she stops speaking
                    else:
                        LINK.listen_until = time.time() + seconds
                elif verb == 'VOICE':
                    LINK.voice_on = arg.strip() != 'OFF'
                    if not LINK.voice_on:
                        self.voice.stop()
                    say_log('voice ' + ('on' if LINK.voice_on else 'off'))
        finally:
            LINK.detach(self.connection)
            LINK.voice_on = True
            LINK.wake_required = True
            say_log('MOKI 64 disconnected')


class Server(socketserver.ThreadingTCPServer):
    daemon_threads = True
    allow_reuse_address = True


STATUS = {'text': 'Type to Ruth: no speech recogniser is installed (see RUTH-0.27.0.md).'}


def status_text():
    return STATUS['text']


def start(address='127.0.0.1', port=0):
    """Starts the helper in the background (run.sh calls this). Returns the server."""
    voice = Voice()
    Handler.voice = voice
    srv = Server((address, port), Handler)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    try:
        PORT_FILE.parent.mkdir(parents=True, exist_ok=True)
        PORT_FILE.write_text(str(srv.server_address[1]))
    except OSError:
        pass

    def ears():
        recogniser = Recogniser()
        if not recogniser.kind:
            say_log('no speech recogniser found: Ruth works by typing. For voice: pip install faster-whisper sounddevice')
            return
        try:
            gen = frames()
            next(gen)                                    # is there a microphone at all?
            gen.close()
        except Exception as e:
            STATUS['text'] = 'Type to Ruth: the microphone is not available here.'
            say_log(f'microphone: {e}')
            return
        STATUS['text'] = 'Say "Ruth" and then what you need.'
        LINK.send('STATUS ' + STATUS['text'])
        try:
            listen(voice, recogniser)
        except Exception as e:
            STATUS['text'] = 'Type to Ruth: listening stopped.'
            LINK.send('STATUS ' + STATUS['text'])
            say_log(f'listening stopped: {e}')

    threading.Thread(target=ears, daemon=True).start()
    say_log(f'on 127.0.0.1:{srv.server_address[1]}; voice: {voice.describe()}')
    if voice.engine != 'piper' and voice.why_not_piper and os.environ.get('MOKIE64_RUTH_TTS', '') in ('', 'piper'):
        say_log('  not using Amy: ' + voice.why_not_piper)
    return srv


def tell(sentence):
    """Sends a sentence to Ruth as if it had been spoken (for testing, or without a microphone)."""
    try:
        port = int(PORT_FILE.read_text())
    except (OSError, ValueError):
        sys.exit('The Ruth helper is not running. Start MOKI 64 with run.sh first.')
    with socket.create_connection(('127.0.0.1', port), timeout=5) as s:
        s.sendall(('TELL ' + sentence + '\n').encode('utf-8'))
        print(s.makefile().readline().strip())


if __name__ == '__main__':
    if len(sys.argv) >= 3 and sys.argv[1] == 'tell':
        tell(' '.join(sys.argv[2:]))
    elif len(sys.argv) == 2 and sys.argv[1] == 'get-voice':
        get_voice()
    elif len(sys.argv) == 2 and sys.argv[1] == 'check':
        v = Voice()
        r = Recogniser()
        print('her voice:', v.describe())
        if v.engine != 'piper' and v.why_not_piper:
            print('  not using Amy:', v.why_not_piper)
        print('speech to text:', r.kind or 'none')
        try:
            g = frames()
            next(g)
            print('microphone: OK')
            if r.kind:
                print('Say something for 3 seconds...', flush=True)
                audio = b''.join(next(g) for _ in range(100))
                g.close()
                t = time.time()
                said = r.text(audio)
                took = time.time() - t
                print(f'heard: "{said}"  ({took:.2f} s to understand 3 s of speech)')
                if took > 1.5:
                    print('That is slow: try MOKIE64_RUTH_WHISPER_MODEL=tiny.en bash run.sh')
            else:
                g.close()
        except Exception as e:
            print('microphone:', e)
        if v.engine:
            v.speak('Hello, I am Ruth. This is my voice.')
            time.sleep(0.2)
            while v.speaking.is_set() or not v.q.empty():
                time.sleep(0.1)
    else:
        print(__doc__)
        print('Usage: ruth_helper.py check  |  ruth_helper.py get-voice  |  ruth_helper.py tell "SENTENCE"')
