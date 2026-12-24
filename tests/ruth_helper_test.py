#!/usr/bin/env python3
"""Host test for scripts/ruth_helper.py (0.27.0): the protocol, `tell`, the wake word and
dictation, with a pretend MOKI 64, microphone and recogniser. No sound hardware needed."""
import os
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
os.environ['MOKIE64_RUTH_TTS'] = 'off'
os.environ['MOKIE64_RUTH_STT'] = 'none'
import ruth_helper as rh

checks = 0


def check(ok, what):
    global checks
    checks += 1
    if not ok:
        sys.exit('FAILED: ' + what)


# the wake word
check(rh.strip_wake('Ruth, take a letter.') == (True, 'take a letter.'), 'Ruth, ...')
check(rh.strip_wake('Hey Ruth what time is it?') == (True, 'what time is it?'), 'Hey Ruth ...')
check(rh.strip_wake('Ruth.') == (True, ''), 'just Ruth')
check(rh.strip_wake('The truth is out there') == (False, 'The truth is out there'), 'not truth')
check(rh.strip_wake('Ruthless people') == (False, 'Ruthless people'), 'not Ruthless')
check(rh.strip_wake('Roof, help.') == (True, 'help.'), 'Roof sounds like Ruth')
check(rh.strip_wake('Hey root, what time is it') == (True, 'what time is it'), 'Hey root')
check(rh.strip_wake('The roof is leaking') == (False, 'The roof is leaking'), 'roof later in a sentence')

srv = rh.start()
port = srv.server_address[1]
check(rh.PORT_FILE.read_text() == str(port), 'port file')

# a pretend MOKI 64
moki = socket.create_connection(('127.0.0.1', port))
moki.sendall(b'HELLO MOKI64 0.27.0\n')
reader = moki.makefile('r')
line = reader.readline().strip()
check(line.startswith('STATUS '), 'status after hello: ' + line)
time.sleep(0.2)
check(rh.LINK.connected, 'attached')

# `ruth_helper.py tell ...` arrives as HEARD
out = subprocess.run([sys.executable, str(ROOT / 'scripts/ruth_helper.py'), 'tell', 'take a letter to John'], capture_output=True, text=True, timeout=20)
check(out.stdout.strip() == 'OK', 'tell answered: ' + out.stdout + out.stderr)
check(reader.readline().strip() == 'HEARD take a letter to John', 'tell forwarded')

# ChatGPT: a pretend OpenAI server on this computer
import http.server
import json as _json
seen = {}


class FakeAI(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        n = int(self.headers.get('Content-Length', '0'))
        seen['body'] = _json.loads(self.rfile.read(n))
        seen['auth'] = self.headers.get('Authorization')
        if seen['auth'] == 'Bearer bad':
            self.send_response(401)
            self.end_headers()
            return
        q = seen['body']['messages'][-1]['content']
        text = 'Paris is the capital of France.\n\n* It sits on the **Seine**.' if 'France' in q else ''
        out = _json.dumps({'choices': [{'message': {'content': text}}]}).encode()
        self.send_response(200)
        self.send_header('Content-Length', str(len(out)))
        self.end_headers()
        self.wfile.write(out)

    def log_message(self, *a):
        pass


fake = http.server.HTTPServer(('127.0.0.1', 0), FakeAI)
threading.Thread(target=fake.serve_forever, daemon=True).start()
os.environ['MOKIE64_RUTH_AI_URL'] = 'http://127.0.0.1:%d/v1/chat/completions' % fake.server_address[1]
for k in ('MOKIE64_OPENAI_KEY', 'OPENAI_API_KEY'):
    os.environ.pop(k, None)
rh.ROOT_KEYFILES = None
real_home = rh.Path.home
rh.Path.home = staticmethod(lambda: ROOT / 'build' / 'no-such-home')
orig_root = rh.ROOT
rh.ROOT = ROOT / 'build' / 'no-such-root'
moki.sendall(b'AI?\n')
line = reader.readline().strip()
check(line.startswith('AI OFF ') and 'key' in line, 'no key: ' + line)
os.environ['MOKIE64_OPENAI_KEY'] = 'sk-test'
moki.sendall(b'AI?\n')
check(reader.readline().strip() == 'AI READY', 'key found')
moki.sendall(b'ASK what is the capital of France?\n')
line = reader.readline().strip()
check(line == 'ANSWER Paris is the capital of France. It sits on the Seine.', 'answer tidied to one plain line: ' + line)
check(seen['auth'] == 'Bearer sk-test' and seen['body']['messages'][-1]['content'] == 'In 15 words or fewer: what is the capital of France?', 'key sent; question prefaced with the word limit')
check(seen['body']['max_completion_tokens'] == 160, 'token ceiling follows the word limit')
os.environ['MOKIE64_RUTH_AI_WORDS'] = '10'
moki.sendall(b'ASK what is the capital of France?\n')
reader.readline()
check(seen['body']['messages'][-1]['content'] == 'In 10 words or fewer: what is the capital of France?', 'limit can be changed')
os.environ.pop('MOKIE64_RUTH_AI_WORDS')
check('max_completion_tokens' in seen['body'] and 'temperature' not in seen['body'], 'request shape')
moki.sendall(b'ASK something with an empty answer\n')
line = reader.readline().strip()
check(line.startswith('AIFAIL ') and 'nothing' in line, 'empty answer: ' + line)
os.environ['MOKIE64_OPENAI_KEY'] = 'bad'
moki.sendall(b'ASK what is the capital of France?\n')
line = reader.readline().strip()
check(line == 'AIFAIL ChatGPT did not accept the key.', 'bad key: ' + line)
os.environ['MOKIE64_RUTH_AI_URL'] = 'http://127.0.0.1:9/x'
os.environ['MOKIE64_OPENAI_KEY'] = 'sk-test'
moki.sendall(b'ASK anything\n')
line = reader.readline().strip()
check(line.startswith('AIFAIL') and 'reach' in line, 'offline: ' + line)
check(len(rh.tidy_answer('word ' * 400)) <= 703, 'long answers are cut')
os.environ['MOKIE64_RUTH_AI'] = 'off'
check(rh.ai_status()[0] == 'OFF', 'switch off')
os.environ.pop('MOKIE64_RUTH_AI')
os.environ.pop('MOKIE64_OPENAI_KEY')
rh.ROOT = orig_root
rh.Path.home = real_home

# SAY, STOP and MODE are understood (speech is off here)
moki.sendall(b'SAY Hello there\nMODE DICTATION\n')
time.sleep(0.3)
check(rh.LINK.dictating, 'dictation mode on')
moki.sendall(b'MODE COMMAND\nSTOP\n')
time.sleep(0.3)
check(not rh.LINK.dictating, 'dictation mode off')

# the Voice button
moki.sendall(b'VOICE OFF\n')
time.sleep(0.3)
check(not rh.LINK.voice_on, 'voice off')
moki.sendall(b'VOICE ON\n')
time.sleep(0.3)
check(rh.LINK.voice_on, 'voice on')

# the Control Panel's pause and speaking speed
moki.sendall(b'SET PAUSE 900\nSET RATE 1.3\nSET RATE fast\n')
time.sleep(0.3)
check(rh.TUNE['pause'] == 900 and rh.pause_frames() == 30, 'pause set')
check(abs(rh.speed() - 1.3) < 1e-9, 'rate set (and a bad value ignored)')
moki.sendall(b'SET PAUSE 500\nSET RATE 1.1\n')
time.sleep(0.3)
check(rh.sentences('Saved as C:\\DOCS\\A.TUI. It is 3.5 miles! Done?') == ['Saved as C:\\DOCS\\A.TUI.', 'It is 3.5 miles!', 'Done?'], 'sentences')


# the listening loop with pretend sentences
class FakeRecogniser:
    def __init__(self, texts):
        self.texts = list(texts)

    def text(self, audio):
        return self.texts.pop(0)


def run_listen(texts, dictating=False):
    rh.LINK.dictating = dictating
    rec = FakeRecogniser(texts)
    real = rh.utterances
    rh.utterances = lambda voice: iter([(b'x', time.time())] * len(texts))
    try:
        rh.listen(rh.Handler.voice, rec)
    finally:
        rh.utterances = real
    time.sleep(0.2)


moki.settimeout(2)
run_listen(['Ruth, what time is it?', 'Nice weather today.', 'Ruth.', 'Show my notes.'])
got = [reader.readline().strip() for _ in range(4)]
check(got == ['HEARD what time is it?', 'IGNORED Nice weather today.', 'WAKE', 'HEARD Show my notes.'], 'wake handling: %r' % got)
# a reply she asked for needs no "Ruth"
moki.sendall(b'EXPECT 5\n')
time.sleep(0.3)
run_listen(['Yes, please.'])
check(reader.readline().strip() == 'HEARD Yes, please.', 'reply within the window')
run_listen(['Yes, please.'])
check(reader.readline().strip() == 'IGNORED Yes, please.', 'window used up')
# 0.28.14: a television in the window after her question is not a reply (replies are short)
moki.sendall(b'EXPECT 5\n')
time.sleep(0.3)
run_listen(['and then the detective walked into the room and said nothing at all', 'No.'])
got = [reader.readline().strip() for _ in range(2)]
check(got == ['IGNORED and then the detective walked into the room and said nothing at all', 'HEARD No.'], 'long chatter ignored in the reply window: %r' % got)
# Control Panel: act without "Ruth"
moki.sendall(b'SET WAKE OFF\n')
time.sleep(0.3)
run_listen(['Help.', 'Ruth, what time is it?'])
got = [reader.readline().strip() for _ in range(2)]
check(got == ['HEARD Help.', 'HEARD what time is it?'], 'no wake word needed: %r' % got)
moki.sendall(b'SET WAKE ON\n')
time.sleep(0.3)
check(rh.LINK.wake_required, 'wake word back on')
run_listen(['Dear John, I hope you are well.', 'New paragraph.', "Ruth, that's all."], dictating=True)
got = [reader.readline().strip() for _ in range(3)]
check(got == ['HEARD Dear John, I hope you are well.', 'HEARD New paragraph.', "HEARD that's all."], 'dictation: %r' % got)

reader.close()
moki.close()
time.sleep(0.3)
check(not rh.LINK.connected, 'detached')
out = subprocess.run([sys.executable, str(ROOT / 'scripts/ruth_helper.py'), 'tell', 'hello'], capture_output=True, text=True, timeout=20)
check('not connected' in out.stdout, 'tell without MOKI 64: ' + out.stdout)
srv.shutdown()

# Amy left in an older MOKI 64 folder is moved to the shared voices folder and used
tmp = Path(tempfile.mkdtemp()) if 'tempfile' in globals() else None
import tempfile
tmp = Path(tempfile.mkdtemp())
old = tmp / 'MOKI64-0.27.0-old' / 'voices'
old.mkdir(parents=True)
(old / (rh.AMY + '.onnx')).write_bytes(b'x' * 2000000)
(old / (rh.AMY + '.onnx.json')).write_text('{}')
saved = (rh.ROOT, rh.VOICES, rh.USER_VOICES)
rh.ROOT = tmp / 'MOKI64-0.27.0-new'
rh.VOICES = rh.ROOT / 'voices'
rh.USER_VOICES = tmp / 'home' / '.local' / 'share' / 'piper-voices'
found = rh.piper_model()
check(found == str(rh.USER_VOICES / (rh.AMY + '.onnx')), 'Amy adopted: ' + found)
check((rh.USER_VOICES / (rh.AMY + '.onnx.json')).is_file(), 'voice card copied')
rh.ROOT, rh.VOICES, rh.USER_VOICES = saved

# A woman's voice: each speech program is called with a female voice (stand-in programs record
# what they were asked; no sound is made).
import tempfile
fake = Path(tempfile.mkdtemp())
log = fake / 'calls.txt'
for prog in ('espeak-ng', 'say', 'spd-say'):
    (fake / prog).write_text('#!/bin/sh\necho "$0 $@" >> ' + str(log) + '\n')
    (fake / prog).chmod(0o755)
old_path = os.environ['PATH']
os.environ['PATH'] = str(fake)
rh.LINK.voice_on = True
for prog, want in (('espeak-ng', 'espeak-ng -v en-us+f3 -s 176'), ('say', 'say -v Samantha -r 203'), ('spd-say', 'spd-say -w -t female1 -r 10')):
    os.environ['MOKIE64_RUTH_TTS'] = prog
    v = rh.Voice()
    check(v.engine == prog, prog + ' picked')
    v.speak('Hello')
    for _ in range(50):
        time.sleep(0.05)
        if log.exists() and prog in log.read_text():
            break
    check(log.exists() and want in log.read_text(), prog + ' female voice: ' + (log.read_text() if log.exists() else 'not called'))
    rh.LINK.voice_on = False
    n = log.read_text().count('\n')
    v.speak('Should not be heard')
    time.sleep(0.4)
    check(log.read_text().count('\n') == n, prog + ' silent while the voice is off')
    rh.LINK.voice_on = True
os.environ['MOKIE64_RUTH_TTS'] = ''
v = rh.Voice()   # with only stand-ins on PATH and no Piper voice: the first female voice found
check(v.engine in ('say', 'espeak-ng', 'spd-say'), 'automatic choice: ' + str(v.engine))
os.environ['PATH'] = old_path
print(f'PASS ruth helper: {checks} checks')
