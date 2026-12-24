#!/usr/bin/env python3
"""TUEY 64 Phase 2 (rich text) guest acceptance. Boots MOKI64 in QEMU on a
DISPOSABLE copy of the C: disk, types a document, formats it with the keyboard
and the toolbar, saves it, boots MOKI64 AGAIN on the same disk image, reopens
the document and checks that the formatting came back, then runs CHECKDISK.

STATUS: written for Phase 2 but NOT yet run. It could not be run where it was
written because QEMU and xorriso were unavailable. Run it on a machine that can
already run `bash run.sh`:

    bash build.sh
    python3 scripts/tuey_rich_acceptance.py

It uses 1024x768 click coordinates for the default TUEY window (x=90, y=40,
w=760): the taskbar button at (780,750), the toolbar row at y=111, the font
list under the font box, and the desktop icon at the top right (0.15.0).
Screenshots go where gui_acceptance.screenshot puts them; look at
tuey-p2-formatted and tuey-p2-reopened: they should show the same formatting.
"""
import shutil
from tempfile import TemporaryDirectory

from gui_acceptance import click, screenshot, sha
from test import ROOT, VM

SAVED = 'C:\\DOCS\\TUEY\\richletter.TUI'
LAUNCHER = (780, 750)
FONT_BOX = (173, 111)         # toolbar: font box 98-248
FONT_ROW = (150, 131 + 24 * 9 + 12)   # font list row 9: Fira Sans
BOLD_BUTTON = (433, 111)      # toolbar: B 416-450
DESKTOP_ICON = (964, 60)      # the TUEY icon, top right of a 1024-wide desktop


def run():
    with TemporaryDirectory(dir=ROOT / 'build') as temporary:
        disk = ROOT / temporary / 'c.img'
        shutil.copyfile(ROOT / 'release/disk-template.img', disk)
        stage = (ROOT / 'build/current').resolve()

        # ---- boot 1: type, format, save ------------------------------------
        vm = VM(stage, 'tuey-p2-a', disk)
        try:
            vm.wait('GUI: desktop ready')
            start = len(vm.data())
            click(vm, *LAUNCHER)
            vm.wait('TUEY: opened', start)
            vm.type('Big title\nbody text in fira sans\n')
            # Title: select line 1, bold, three sizes bigger.
            vm.key('ctrl-home')
            vm.key('shift-end')
            vm.key('ctrl-b')
            for _ in range(3):
                vm.key('ctrl-bracket_right')
            # Body: select line 2 and choose Fira Sans from the font list, then italic.
            vm.key('down')
            vm.key('home')
            vm.key('shift-end')
            click(vm, *FONT_BOX)
            click(vm, *FONT_ROW)
            vm.key('ctrl-i')
            # Typing with no selection: bold from the toolbar, then type.
            vm.key('ctrl-end')
            click(vm, *BOLD_BUTTON)
            vm.type('bold ending')
            screenshot(vm, 'tuey-p2-formatted')
            assert 'GUI: console handoff' not in vm.data()

            start = len(vm.data())
            vm.key('ctrl-s')
            vm.type('richletter\n')
            vm.wait(f'TUEY: saved formatted {SAVED}', start)
            screenshot(vm, 'tuey-p2-saved')
        finally:
            vm.close()

        # ---- boot 2: a fresh MOKI64 on the same disk ----------------------
        vm = VM(stage, 'tuey-p2-b', disk)
        try:
            vm.wait('GUI: desktop ready')
            start = len(vm.data())
            click(vm, *DESKTOP_ICON)                          # double click the desktop icon
            click(vm, *DESKTOP_ICON)
            vm.wait('TUEY: desktop icon', start)
            vm.wait('TUEY: opened', start)
            vm.key('ctrl-o')
            # The dialog is centred in the window: box at (150,130), list from y=192,
            # rows 22 high. Row 0 is "..", row 1 is richletter.TUI. Double-click it.
            row = (210, 192 + 22 * 1 + 10)
            start = len(vm.data())
            click(vm, *row)
            click(vm, *row)
            vm.wait(f'TUEY: loaded formatted {SAVED}', start)
            screenshot(vm, 'tuey-p2-reopened')

            start = len(vm.data())
            vm.key('ctrl-alt-t')
            vm.wait('GUI: console restored', start)
            vm.cmd('checkdisk', 'CHECKDISK')
            print('PASS TUEY: format with Fira Sans, save, restart, desktop icon, double-click open, CHECKDISK')
            print('Compare screenshots tuey-p2-formatted and tuey-p2-reopened by eye.')
        finally:
            vm.close()


if __name__ == '__main__':
    run()
