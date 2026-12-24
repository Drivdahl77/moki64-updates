#!/usr/bin/env python3
"""Navigator acceptance with disposable JoeFS disks and QMP input."""
import os
import shutil
import subprocess
import time
from gui_acceptance import ROOT, VM, button, click, console, enter_gui, move, mouse, screenshot, sha

stage = ROOT / 'build/current'
fixture = ROOT / 'build/navigator-fixture.img'
shutil.copyfile(ROOT / 'release/disk-template.img', fixture)
fixture_tool = ROOT / 'build/navigator-fixture'
subprocess.run(['g++', '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
                '-Iinclude', 'tests/gui_fixture.cpp', '-o', str(fixture_tool)], check=True)
subprocess.run([str(fixture_tool), str(fixture)], check=True)
os.environ['MOKIE_TEST_EXCHANGE'] = str(ROOT / 'release/exchange-template.img')
before = sha(fixture)
vm = VM(stage, 'wo06-navigator', fixture)


def action(marker, trigger):
    start = len(vm.data())
    trigger()
    vm.wait(marker, start)


def at(x, y, marker):
    action(marker, lambda: click(vm, x, y))


def address(target, marker):
    vm.key('ctrl-l')
    action(marker, lambda: vm.type(target + '\n'))


def report(ids, description):
    print(f'PASS {ids} {description}', flush=True)


try:
    vm.wait('GUI: desktop ready 0.12.8')
    report('AT-01', 'candidate boot')
    time.sleep(.5)
    screenshot(vm, 'wo06-desktop')
    click(vm, 30, 746)
    screenshot(vm, 'wo06-menu')
    vm.key('esc')
    at(106, 746, 'GUI: Files refreshed C:')
    screenshot(vm, 'wo06-navigator-normal')
    # Expand drive and select its first folder. Expand that folder independently.
    click(vm, 65, 192)
    at(112, 216, 'GUI: Files refreshed C:\\a-folder')
    click(vm, 75, 216)
    screenshot(vm, 'wo06-tree')
    # Double-click the nested folder.
    click(vm, 253, 193)
    at(253, 193, 'GUI: Files refreshed C:\\a-folder\\empty')
    screenshot(vm, 'wo06-empty')
    at(230, 105, 'GUI: Files refreshed C:\\a-folder')
    action('GUI: Files refreshed C:', lambda: vm.key('backspace'))
    address('c:/a-folder/empty', 'GUI: Files refreshed C:\\a-folder\\empty')
    report('AT-04 AT-05 AT-10', 'layout, sidebar, double click, Up, Backspace and address')
    at(83, 105, 'GUI: Files refreshed C:')
    at(161, 105, 'GUI: Files refreshed C:\\a-folder\\empty')
    at(83, 105, 'GUI: Files refreshed C:')
    address('C:/DOCS', 'GUI: Files refreshed C:\\DOCS')
    start = len(vm.data())
    click(vm, 161, 105)
    assert 'GUI: Files refreshed' not in vm.data()[start:]
    report('AT-07', 'history and branch clearing')
    address('B:/', 'GUI: Files refreshed B:')
    screenshot(vm, 'wo06-exchange')
    address('C:/not-here', 'GUI: Navigator error PATH NOT FOUND.')
    action('GUI: Files refreshed B:', lambda: vm.key('f5'))
    report('AT-06 AT-12', 'mounted B, invalid path retains listing, F5 refresh')
    address('C:/../../', 'GUI: Files refreshed C:')
    vm.key('down')
    action('GUI: Files refreshed C:\\BASIC', lambda: vm.key('ret'))
    vm.key('backspace')
    move(vm, 320, 308)
    move(vm, 800, 500)
    before_scroll = screenshot(vm, 'wo06-scroll-before')
    move(vm, 320, 308)
    vm.qmp('human-monitor-command', {'command-line': 'mouse_move 0 0 1'})
    time.sleep(.15)
    move(vm, 800, 500)
    after_scroll = screenshot(vm, 'wo06-scroll-after')
    assert before_scroll.crop((240, 184, 740, 484)).tobytes() != after_scroll.crop((240, 184, 740, 484)).tobytes()
    click(vm, 762, 184)
    move(vm, 800, 500)
    at_top = screenshot(vm, 'wo06-scrollbar-top')
    assert at_top.crop((240, 184, 740, 484)).tobytes() == before_scroll.crop((240, 184, 740, 484)).tobytes()
    assert sha(fixture) == before
    report('AT-08 AT-09', 'sorted fixture navigation, wheel and scrollbar agree, images untouched')
    # Preserve the existing file-open details path and the context menu.
    for _ in range(8):
        vm.key('down')
    action('GUI: dialog File details', lambda: vm.key('ret'))
    screenshot(vm, 'wo06-long-name-details')
    # The selected file is the first file after the eight sorted directories.
    vm.key('esc')
    def context(action_key_count, title):
        move(vm, 300, 193 + 8 * 24)
        for state in (True, False):
            vm.qmp('input-send-event', {'events': [
                {'type': 'btn', 'data': {'button': 'right', 'down': state}}]})
            time.sleep(.10)
        for _ in range(action_key_count):
            vm.key('down')
        action('GUI: dialog ' + title, lambda: vm.key('ret'))

    context(4, 'Properties')
    vm.key('esc')
    context(2, 'Copy')
    action('GUI: Files refreshed C:', lambda: vm.type('ZZZCOPY.TXT\n'))
    context(1, 'Rename')
    action('GUI: Files refreshed C:', lambda: vm.type('000-RENAMED.TXT\n'))
    context(3, 'Confirm Delete')
    vm.key('esc')
    context(3, 'Confirm Delete')
    action('GUI: Files refreshed C:', lambda: vm.key('y'))
    click(vm, 480, 105)
    vm.wait('GUI: dialog New Folder')
    action('GUI: Files refreshed C:', lambda: vm.type('NAVTEST\n'))
    # Resize at the right and bottom edges and check maximize/minimize.
    move(vm, 771, 521)
    screenshot(vm, 'wo06-resize-pointer')
    button(vm, True)
    mouse(vm, -195, -225)
    button(vm, False)
    screenshot(vm, 'wo06-navigator-resized')
    click(vm, 532, 65)
    screenshot(vm, 'wo06-maximized')
    click(vm, 977, 10)
    click(vm, 499, 65)
    click(vm, 270, 746)
    restored = screenshot(vm, 'wo06-restored')
    move(vm, 320, 66)
    button(vm, True)
    mouse(vm, 45, 55)
    button(vm, False)
    dragged = screenshot(vm, 'wo06-dragged')
    assert restored.getpixel((60, 60)) != dragged.getpixel((60, 60))
    click(vm, 158, 746)
    vm.wait('GUI: dialog Browser')
    vm.key('alt-tab')
    action('GUI: Files refreshed C:', lambda: vm.key('f5'))
    def disk_reads():
        return sum(d['stats']['rd_operations'] for d in vm.qmp('query-blockstats'))
    idle_reads = disk_reads()
    time.sleep(3)
    assert disk_reads() == idle_reads
    report('AT-13 AT-15 (QEMU)', 'drag, resize, maximize, minimize, focus and idle disk reads')
    console(vm)
    vm.cmd('help', 'MOKI 64 COMMAND REFERENCE')
    help_image = screenshot(vm, 'wo06-help')
    from PIL import Image
    baseline_help = Image.open(ROOT / 'docs/evidence/wo06-baseline-help.png')
    # Ignore boot diagnostics above HELP. The baseline booted without B:.
    assert help_image.crop((0, 100, 1024, 768)).tobytes() == baseline_help.crop((0, 100, 1024, 768)).tobytes()
    vm.cmd('help dir', 'DIR')
    before_wheel = screenshot(vm, 'wo06-console-wheel-before')
    vm.qmp('human-monitor-command', {'command-line': 'mouse_move 0 0 -1'})
    time.sleep(.15)
    after_wheel = screenshot(vm, 'wo06-console-wheel-after')
    assert before_wheel.tobytes() != after_wheel.tobytes()
    vm.key('esc')
    report('AT-03', 'HELP pixel match and console wheel')
    vm.cmd('cd C:/NAVTEST', 'C:\\NAVTEST>')
    vm.cmd('write check.txt "Navigator persistence"', 'OK')
finally:
    vm.close()

os.environ.pop('MOKIE_TEST_EXCHANGE')
vm = VM(stage, 'wo06-no-exchange', fixture)
try:
    vm.wait('GUI: desktop ready')
    at(106, 746, 'GUI: Files refreshed C:')
    address('B:/', 'GUI: Navigator error')
    screenshot(vm, 'wo06-missing-b')
    action('GUI: Files refreshed C:', lambda: vm.key('f5'))
    console(vm)
    vm.cmd('type C:/NAVTEST/check.txt', 'Navigator persistence')
    report('AT-06 AT-11 AT-14', 'missing B is recoverable and folder/data survive restart')
finally:
    vm.close()
