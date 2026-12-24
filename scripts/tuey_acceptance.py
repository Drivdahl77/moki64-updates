#!/usr/bin/env python3
"""TUEY 64 Phase 1 guest acceptance. Boots MOKI64 in QEMU on a DISPOSABLE copy of
the C: disk, types a document, saves it, closes TUEY, boots MOKI64 AGAIN on the
same disk image, reopens the document and compares it, then reads the file back
from the Console.

STATUS: written for Phase 1 but NOT yet run. It could not be run where it was
written because QEMU and xorriso were unavailable. Run it on a machine that can
already run `bash run.sh`:

    bash build.sh
    python3 scripts/tuey_acceptance.py

It uses 1024x768 click coordinates: the Wordsmith (formerly TUEY 64) taskbar button at (780,750) and
the title-bar controls of the default window at x=90,y=40,w=760.
"""
import shutil
from tempfile import TemporaryDirectory

from gui_acceptance import click, screenshot, sha
from test import ROOT, VM

TEXT = 'hello tuey 64\nsecond paragraph here\n'
SAVED = 'C:\\DOCS\\TUEY\\qemuletter.TUI'
LAUNCHER = (780, 750)
MINIMIZE = (766, 56)
CLOSE = (830, 56)


def run():
    with TemporaryDirectory(dir=ROOT / 'build') as temporary:
        disk = ROOT / temporary / 'c.img'
        shutil.copyfile(ROOT / 'release/disk-template.img', disk)
        template = sha(ROOT / 'release/disk-template.img')
        stage = (ROOT / 'build/current').resolve()

        # ---- boot 1: type, save, minimize/restore, close ------------------
        vm = VM(stage, 'tuey-p1-a', disk)
        try:
            vm.wait('GUI: desktop ready')
            start = len(vm.data())
            click(vm, *LAUNCHER)
            vm.wait('TUEY: opened', start)
            screenshot(vm, 'tuey-p1-opened')

            vm.type(TEXT)
            screenshot(vm, 'tuey-p1-typed')
            assert 'GUI: console handoff' not in vm.data()   # keys stayed in the GUI

            start = len(vm.data())
            vm.key('ctrl-s')
            vm.type('qemuletter\n')
            vm.wait(f'TUEY: saved {SAVED} {len(TEXT)} bytes', start)
            screenshot(vm, 'tuey-p1-saved')

            start = len(vm.data())
            click(vm, *MINIMIZE)
            vm.wait('GUI: TUEY minimized', start)
            click(vm, *LAUNCHER)                              # restores the hidden window
            vm.type('x\b')                                    # keyboard focus is back in TUEY
            screenshot(vm, 'tuey-p1-restored')

            start = len(vm.data())
            vm.key('ctrl-s')
            click(vm, *CLOSE)
            vm.wait('TUEY: closed', start)                    # unmodified, so no prompt
        finally:
            vm.close()
        assert sha(disk) != template                          # the save really reached the disk image

        # ---- boot 2: a fresh MOKI64 on the same disk ----------------------
        vm = VM(stage, 'tuey-p1-b', disk)
        try:
            vm.wait('GUI: desktop ready')
            start = len(vm.data())
            click(vm, *LAUNCHER)
            vm.wait('TUEY: opened', start)
            vm.key('ctrl-o')
            vm.key('down')                                    # ".."
            vm.key('down')                                    # qemuletter.TUI
            screenshot(vm, 'tuey-p1-open-dialog')
            start = len(vm.data())
            vm.key('ret')
            vm.wait(f'TUEY: loaded {SAVED} {len(TEXT)} bytes', start)
            screenshot(vm, 'tuey-p1-reopened')

            # Console reads the same bytes from the same file system.
            start = len(vm.data())
            vm.key('ctrl-alt-t')
            vm.wait('GUI: console restored', start)
            vm.cmd('type c:\\docs\\tuey\\qemuletter.tui', 'second paragraph here')
            vm.cmd('checkdisk', 'CHECKDISK')
            print('PASS TUEY Phase 1: launch, type, save, close, restart, reopen, Console TYPE, CHECKDISK')
        finally:
            vm.close()


if __name__ == '__main__':
    run()
