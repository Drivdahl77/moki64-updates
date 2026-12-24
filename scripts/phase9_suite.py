#!/usr/bin/env python3
"""Current acceptance entry point; legacy phase scripts remain historical."""
from pathlib import Path
import subprocess,sys,os
from build import build,ROOT
os.chdir(ROOT)
log=ROOT/'docs/PHASE9-HOST-TESTS.txt';log.write_text('Phase 9 host tests\n')
for name in ('pattern','validation','pages','storage','recovery','reliability','history','write_reliability','shell_write'):
 executable=ROOT/'build'/f'{name}-host-test';executable.parent.mkdir(exist_ok=True)
 subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-Iinclude',f'tests/{name}.cpp','-o',str(executable)],check=True)
 result=subprocess.run([str(executable)],check=True,capture_output=True,text=True)
 with log.open('a') as f:f.write(name+': PASS\n'+result.stdout+'\n')
 print('PASS host',name,flush=True)
build()
for script in ('fat32_acceptance.py','phase9_acceptance.py','phase9_console_acceptance.py'):
 subprocess.run([sys.executable,'scripts/'+script],check=True)
print('PASS Phase 9 host, FAT32, guest, console, persistence and shutdown checks')
