#!/usr/bin/env python3
"""Check Console window controls in QEMU on disposable media."""
import os
import shutil
from tempfile import TemporaryDirectory

from gui_acceptance import button, click, mouse, move, region, screenshot, sha
from test import ROOT, VM


def run():
    with TemporaryDirectory(dir=ROOT / 'build') as temporary:
        disk = ROOT / temporary / 'c.img'
        exchange = ROOT / temporary / 'b.img'
        shutil.copyfile(ROOT / 'release/disk-template.img', disk)
        shutil.copyfile(ROOT / 'release/exchange-template.img', exchange)
        before = sha(disk), sha(exchange)
        os.environ['MOKIE_TEST_EXCHANGE'] = str(exchange)
        vm = VM((ROOT / 'build/current').resolve(), 'wo07c-c1', disk)

        def check_click(x, y, marker):
            start = len(vm.data())
            click(vm, x, y)
            vm.wait(marker, start)

        try:
            vm.wait('GUI: desktop ready')
            click(vm, 110, 745)
            vm.wait('GUI: Files refreshed C:')
            click(vm, 30, 745)
            check_click(75, 625, 'GUI: Console opened')
            original = screenshot(vm, 'wo07c-c1-open')
            click(vm, 196, 745)
            vm.wait('GUI: Console focused')
            # 0.13.2: the Console window now runs commands (it was empty in C1).
            start = len(vm.data())
            vm.type('ver\n')
            vm.wait('VERSION 0.11.0', start)
            assert 'GUI: console handoff' not in vm.data()

            move(vm, 420, 215)
            button(vm, True)
            mouse(vm, -80, 40)
            button(vm, False)
            moved = screenshot(vm, 'wo07c-c1-moved')
            assert region(original, (221, 241, 285, 265)) != region(
                moved, (221, 241, 285, 265)
            )

            move(vm, 868, 588)
            button(vm, True)
            mouse(vm, 60, 45)
            button(vm, False)
            resized = screenshot(vm, 'wo07c-c1-resized')
            assert region(moved, (875, 560, 900, 575)) != region(
                resized, (875, 560, 900, 575)
            )

            move(vm, 842, 254)
            button(vm, True)
            pressed = screenshot(vm, 'wo07c-c1-pressed')
            assert region(resized, (832, 246, 860, 267)) != region(
                pressed, (832, 246, 860, 267)
            )
            move(vm, 800, 280)
            button(vm, False)
            assert 'GUI: Console minimized' not in vm.data()
            check_click(842, 254, 'GUI: Console minimized')
            click(vm, 390, 745)
            check_click(874, 254, 'GUI: Console maximized')
            check_click(968, 14, 'GUI: Console unmaximized')
            check_click(908, 254, 'GUI: Console closed')

            vm.key('r')
            vm.wait('GUI: Files refreshed C:', vm.data().index('GUI: Console closed'))
            assert (sha(disk), sha(exchange)) == before
            assert 'GUI: console handoff' not in vm.data()

            vm.key('ctrl-esc')
            vm.key('up')
            vm.key('ret')
            vm.wait('GUI: console restored')
            vm.cmd('help', 'MOKI 64 COMMAND REFERENCE')
            vm.cmd('checkdisk', 'CHECKDISK')
            assert sha(exchange) == before[1]
            print('PASS C1 window controls, coexistence, pressed feedback and recovery')
            print(f'Idle/GUI media unchanged C: {before[0]} B: {before[1]}')
        finally:
            vm.close()


if __name__ == '__main__':
    run()
