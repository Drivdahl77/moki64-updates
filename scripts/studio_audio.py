"""Moki Studio (0.29.0): gives MOKI 64 a sound card in QEMU - an Intel AC'97 - wired to this
computer's speakers and microphone (or line in).

QEMU reaches the computer's sound through one of its "audio drivers". This picks the first one
that both this QEMU supports and this computer seems to be running: PulseAudio (which PipeWire
also provides), PipeWire, ALSA, then SDL. Set MOKIE64_AUDIO to choose yourself (pa, pipewire,
alsa, sdl, oss, jack) or to turn sound off (none).

Sound is never allowed to stop MOKI 64 from starting: if this QEMU has no AC'97 or no usable
audio driver, MOKI 64 starts without a sound card (Moki Studio says so), and run.py starts QEMU
again without sound if it refuses to start with it."""
import os
import subprocess
from pathlib import Path

PREFERRED = ['pa', 'pipewire', 'alsa', 'sdl']
NAMES = {'pa': 'PulseAudio', 'pipewire': 'PipeWire', 'alsa': 'ALSA', 'sdl': 'SDL', 'oss': 'OSS', 'jack': 'JACK'}


def _help(qemu, what):
    try:
        return subprocess.run([qemu, what, 'help'], capture_output=True, text=True, timeout=15).stdout
    except (OSError, subprocess.SubprocessError):
        return ''


def _running(driver):
    """Whether this computer looks like it runs that sound system for this user."""
    runtime = os.environ.get('XDG_RUNTIME_DIR', f'/run/user/{os.getuid()}')
    if driver == 'pa':
        return bool(os.environ.get('PULSE_SERVER')) or Path(runtime, 'pulse', 'native').exists()
    if driver == 'pipewire':
        return Path(runtime, 'pipewire-0').exists()
    if driver == 'alsa':
        return Path('/dev/snd').is_dir()
    return True


def args(qemu):
    """The QEMU arguments for the sound card, or [] for none (with a line saying why)."""
    choice = os.environ.get('MOKIE64_AUDIO', 'auto').strip().lower()
    if choice in ('none', 'off', '0', 'no'):
        print('Sound is off (MOKIE64_AUDIO=none): Moki Studio can edit and mix but not play or record.', flush=True)
        return []
    if 'AC97' not in _help(qemu, '-device'):
        print('This QEMU has no AC97 sound card, so Moki Studio will not play or record.', flush=True)
        return []
    drivers = _help(qemu, '-audiodev').split()
    if choice != 'auto':
        if choice not in drivers:
            can = ', '.join(d for d in drivers if d in NAMES) or 'none'
            print(f'This QEMU cannot use the sound system "{choice}" (it can use: {can}). Starting without sound.', flush=True)
            return []
        driver = choice
    else:
        driver = next((d for d in PREFERRED if d in drivers and _running(d)), None)
        if not driver:
            print('No sound system found for QEMU to use, so Moki Studio will not play or record. '
                  'See STUDIO.md (MOKIE64_AUDIO).', flush=True)
            return []
    print(f"Sound: AC'97 card through {NAMES.get(driver, driver)}. Moki Studio is in the start menu.", flush=True)
    return ['-audiodev', f'{driver},id=mokisound', '-device', 'AC97,audiodev=mokisound']


if __name__ == '__main__':
    import shutil
    q = shutil.which('qemu-system-x86_64')
    print(args(q) if q else 'QEMU is not installed.')
