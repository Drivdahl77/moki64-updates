#!/usr/bin/env python3
"""Compare the original ISO and both scheduler builds on disposable images."""
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
import time

from gui_acceptance import ROOT, VM, click, console, enter_gui, sha

DEMO = 'TASK DEMO created=3 completed=3 canceled=0 failed=0 ready=0 waiting=0 max_steps=1 max_pending=3'
READY = 'GUI: desktop ready 0.12.8'


def cpu_ticks(pid):
    fields = Path(f'/proc/{pid}/stat').read_text().rsplit(')', 1)[1].split()
    return int(fields[11]) + int(fields[12])


def sample(stage, mode, repeat):
    with tempfile.TemporaryDirectory(prefix='moki-07b-') as directory:
        disk, exchange = (Path(directory) / name for name in ('disk.img', 'exchange.img'))
        shutil.copyfile(ROOT / 'release/disk-template.img', disk)
        shutil.copyfile(ROOT / 'release/exchange-template.img', exchange)
        before = sha(disk), sha(exchange)
        os.environ['MOKIE_TEST_EXCHANGE'] = str(exchange)
        started = time.monotonic()
        vm = VM(stage, f'wo07b-{mode}-{repeat}', disk)
        try:
            vm.wait(READY)
            boot = time.monotonic() - started
            if mode == 'on':
                vm.wait(DEMO)
            start_cpu = cpu_ticks(vm.p.pid)
            start_idle = time.monotonic()
            time.sleep(1)
            idle_cpu = (cpu_ticks(vm.p.pid) - start_cpu) / os.sysconf('SC_CLK_TCK')
            utilization = 100 * idle_cpu / (time.monotonic() - start_idle)
            start = len(vm.data())
            pointer = time.monotonic()
            click(vm, 106, 746)
            vm.wait('GUI: Files refreshed C:', start)
            pointer = time.monotonic() - pointer
            console(vm)
            vm.cmd('help', 'MOKI 64 COMMAND REFERENCE')
            vm.cmd('mem', 'SELF-TESTS PASSED.')
            free = re.findall(r'FREE: (\d+) PAGES', vm.data())[-1]
            start = len(vm.data())
            for key in ('p', 'w', 'd'):
                vm.key(key)
            keyboard = time.monotonic()
            vm.key('ret')
            vm.wait('C:\\', start)
            keyboard = time.monotonic() - keyboard
            enter_gui(vm)
            console(vm)
            assert vm.data().count('TASK DEMO') == (1 if mode == 'on' else 0)
            assert 'PANIC' not in vm.data()
        finally:
            vm.close()
        assert (sha(disk), sha(exchange)) == before
        print(f'{mode} {repeat}: boot={boot:.3f}s idle={utilization:.0f}% of one host core '
              f'pointer-to-listing={pointer:.3f}s Enter-to-response={keyboard:.3f}s '
              f'free_pages={free} C:={before[0]} B:={before[1]}', flush=True)


if __name__ == '__main__':
    if len(sys.argv) != 4:
        raise SystemExit('Usage: task_acceptance.py BASELINE_BUILD OFF_BUILD ON_BUILD')
    builds = dict(zip(('baseline', 'off', 'on'), map(lambda p: Path(p).resolve(), sys.argv[1:])))
    for repeat in (1, 2, 3):
        for mode, stage in builds.items():
            sample(stage, mode, repeat)
