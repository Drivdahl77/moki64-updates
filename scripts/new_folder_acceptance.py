#!/usr/bin/env python3
"""Work Order 06A GUI and ATA fault checks on disposable JoeFS images."""
import shutil
import time

from gui_acceptance import ROOT, VM, button, click, console, move, screenshot, sha

stage = ROOT / 'build/current'
template = ROOT / 'release/disk-template.img'
field = (194, 249, 766, 273)
path_line = (194, 208, 766, 228)
ok_button = (696, 347, 768, 377)
cancel_button = (610, 347, 686, 377)


def action(vm, marker, trigger):
    start = len(vm.data())
    trigger()
    return vm.wait(marker, start)[start:]


def open_navigator(vm):
    vm.wait('GUI: desktop ready 0.12.8')
    action(vm, 'GUI: Files refreshed C:', lambda: click(vm, 106, 746))


def open_folder_dialog(vm):
    action(vm, 'GUI: dialog New Folder', lambda: click(vm, 480, 105))


def address(vm, target, canonical):
    vm.key('ctrl-l')
    action(vm, 'GUI: Files refreshed ' + canonical, lambda: vm.type(target + '\n'))


def expect_error(vm, message):
    action(vm, 'GUI: New Folder error ' + message, lambda: vm.key('ret'))


def report(check, detail):
    print(f'PASS {check} {detail}', flush=True)


disk = ROOT / 'build/06a-test.img'
shutil.copyfile(template, disk)
vm = VM(stage, 'wo06a-new-folder', disk)
try:
    open_navigator(vm)
    before = sha(disk)
    open_folder_dialog(vm)
    root = screenshot(vm, 'wo06a-root')
    time.sleep(.5)
    root_blink = screenshot(vm, 'wo06a-root-blink')
    assert root.crop(field).tobytes() != root_blink.crop(field).tobytes()
    assert root.crop(path_line).tobytes() == root_blink.crop(path_line).tobytes()
    report('01', 'root and blinking focused field')
    expect_error(vm, 'Enter a folder name.')
    vm.type('bad/name')
    name_before_error = screenshot(vm, 'wo06a-before-invalid')
    expect_error(vm, 'Invalid folder name.')
    invalid = screenshot(vm, 'wo06a-invalid')
    def glyphs(image):
        return [pixel == (255, 255, 255) for pixel in image.crop(field).getdata()]
    assert any(glyphs(invalid))
    assert glyphs(name_before_error) == glyphs(invalid)
    click(vm, 650, 359)
    time.sleep(.2)
    assert sha(disk) == before

    open_folder_dialog(vm)
    vm.type('DISCARD')
    move(vm, 720, 359)
    raised = screenshot(vm, 'wo06a-ok-raised')
    button(vm, True)
    down = screenshot(vm, 'wo06a-ok-down')
    assert down.crop(ok_button).tobytes() != raised.crop(ok_button).tobytes()
    move(vm, 600, 318)
    button(vm, False)
    drag_off = screenshot(vm, 'wo06a-ok-drag-off')
    assert drag_off.getpixel((700, 350)) == raised.getpixel((700, 350))
    move(vm, 640, 359)
    raised = screenshot(vm, 'wo06a-cancel-raised')
    button(vm, True)
    down = screenshot(vm, 'wo06a-cancel-down')
    assert down.crop(cancel_button).tobytes() != raised.crop(cancel_button).tobytes()
    button(vm, False)
    time.sleep(.2)
    assert sha(disk) == before
    open_folder_dialog(vm)
    vm.type('ESCAPE')
    vm.key('esc')
    assert sha(disk) == before
    report('08, 12, 13', 'Cancel, Escape and release outside leave disk unchanged, repeated reopen')

    open_folder_dialog(vm)
    vm.type('DOCS')
    expect_error(vm, 'NAME ALREADY EXISTS.')
    assert sha(disk) == before
    vm.key('esc')
    report('10', 'empty, invalid and duplicate names rejected')
    address(vm, 'C:/DOCS', 'C:\\DOCS')
    open_folder_dialog(vm)
    action(vm, 'GUI: Files refreshed C:\\DOCS', lambda: vm.type('TEST\n'))
    address(vm, 'C:/DOCS/TEST', 'C:\\DOCS\\TEST')
    open_folder_dialog(vm)
    nested = screenshot(vm, 'wo06a-nested')
    assert nested.crop(path_line).tobytes() != root.crop(path_line).tobytes()
    vm.type('ARCHIVE')
    screenshot(vm, 'wo06a-immediate-input')
    # Insert and remove a character with click positioning, then edit the suffix.
    click(vm, 230, 260)
    vm.type('X')
    vm.key('left')
    vm.key('delete')
    vm.key('end')
    vm.key('left')
    vm.key('right')
    vm.key('backspace')
    vm.type('E')
    marker = 'GUI: Files refreshed C:\\DOCS\\TEST'
    start = len(vm.data())
    click(vm, 720, 359)
    vm.wait(marker, start)
    time.sleep(.25)
    assert vm.data()[start:].count(marker) == 1
    listing = screenshot(vm, 'wo06a-archive-listed')
    assert listing.getpixel((238, 194)) != listing.getpixel((238, 208))
    click(vm, 274, 193)
    action(vm, 'GUI: Files refreshed C:\\DOCS\\TEST\\ARCHIVE', lambda: click(vm, 274, 193))
    report('02–06', 'nested parent, immediate typing, editing, mouse OK and double-click of ARCHIVE')
    open_folder_dialog(vm)
    screenshot(vm, 'wo06a-archive-parent')
    action(vm, 'GUI: Files refreshed C:\\DOCS\\TEST\\ARCHIVE', lambda: vm.type('SECOND\n'))
    # Exercise clipped paths without changing the parent used for creation.
    long_name = 'A' * 63 + 'TAIL'
    open_folder_dialog(vm)
    action(vm, 'GUI: Files refreshed C:\\DOCS\\TEST\\ARCHIVE', lambda: vm.type(long_name + '\n'))
    long_parent = 'C:\\DOCS\\TEST\\ARCHIVE\\' + long_name
    address(vm, 'C:/DOCS/TEST/ARCHIVE/' + long_name, long_parent)
    open_folder_dialog(vm)
    head = screenshot(vm, 'wo06a-long-path-head')
    vm.key('pgdn')
    tail = screenshot(vm, 'wo06a-long-path-tail')
    assert head.crop(path_line).tobytes() != tail.crop(path_line).tobytes()
    action(vm, 'GUI: Files refreshed ' + long_parent, lambda: vm.type('LEAF\n'))
    report('02 additional', 'long-path scroll and creation against the full parent')
    console(vm)
    vm.cmd('cd C:/DOCS/TEST/ARCHIVE/SECOND', 'C:\\DOCS\\TEST\\ARCHIVE\\SECOND>')
    report('07, 09', 'SECOND exists under ARCHIVE after Enter')
finally:
    vm.close()

fault_disk = ROOT / 'build/06a-fault.img'
shutil.copyfile(template, fault_disk)
before = sha(fault_disk)
(ROOT / 'build/write-error.conf').write_text(
    '[inject-error]\nevent = "write_aio"\nerrno = "5"\nimmediately = "on"\nonce = "on"\n')
vm = VM(stage, 'wo06a-write-fault', fault_disk, fail_writes=True)
try:
    open_navigator(vm)
    open_folder_dialog(vm)
    vm.type('IOFAIL')
    start = len(vm.data())
    expect_error(vm, 'DISK I/O FAILED.')
    assert 'GUI: Files refreshed' not in vm.data()[start:]
    screenshot(vm, 'wo06a-write-error')
finally:
    vm.close()
assert sha(fault_disk) == before
report('11', 'injected ATA write error keeps dialog open and disk byte-identical')
