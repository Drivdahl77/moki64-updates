#!/usr/bin/env python3
"""Real QEMU restart/write/latency checks; run after installing normal dependencies."""
from test import VM, ROOT
import shutil,time,json,statistics
folder=ROOT/'build/write-reliability';folder.mkdir(parents=True,exist_ok=True)
disk=folder/'test.img';shutil.copyfile(ROOT/'release/disk-template.img',disk)
stage=ROOT/'release'
def off(v):
 start=len(v.data());v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.',start);v.p.wait(timeout=15)
def bench(v):
 samples=[]
 for i in range(32):
  v.type('VER' if i%2 else 'ver ');start=len(v.data());t=time.monotonic();v.qmp('human-monitor-command',{'command-line':'sendkey ret 10'})
  deadline=t+30
  while '> ' not in v.data()[start:]:
   if time.monotonic()>deadline:raise RuntimeError('command timed out')
   time.sleep(.001)
  samples.append((time.monotonic()-t)*1000)
 return {'samples_ms':samples,'median_ms':statistics.median(samples),'maximum_ms':max(samples),'outliers_over_1000ms':[x for x in samples if x>1000]}
v=VM(stage,'write-reliability',disk)
try:
 v.wait('MOKIE64: READY');v.cmd('PERF','TIMING ON')
 v.cmd('WRITE FILE SHOW.TXT "This is a file. That was a space."','OK.')
 v.cmd('DIR','SHOW.TXT');v.cmd('TYPE SHOW.TXT','This is a file. That was a space.')
 v.cmd('WRITE FILE QUOTE.TXT "a  b. ""quote"""','OK.');v.cmd('TYPE QUOTE.TXT','a  b. "quote"')
 start=len(v.data());v.type('WRITE SHOW.TXT "changed"\n');v.wait('TYPE YES TO CONTINUE:',start);v.type('no\n');v.wait('CANCELLED.',start);v.wait('> ',start)
 v.cmd('TYPE SHOW.TXT','This is a file. That was a space.')
 v.cmd('CD DOCS','C:\\DOCS');v.cmd('WRITE FILE JOE.TXT "subdir"','OK.');v.cmd('CD ..','C:\\')
 result=bench(v);(ROOT/'docs/evidence/write-latency.json').write_text(json.dumps(result,indent=2)+'\n');off(v)
finally:v.close()
v=VM(stage,'write-reliability-restart',disk)
try:
 v.wait('MOKIE64: READY');v.key('up');v.key('ret');v.wait('DISK FLUSHED. POWERING OFF.');v.p.wait(timeout=15)
finally:v.close()
v=VM(stage,'write-reliability-files',disk)
try:
 v.wait('MOKIE64: READY');v.cmd('TYPE SHOW.TXT','This is a file. That was a space.');v.cmd('TYPE DOCS/JOE.TXT','subdir');v.cmd('CHECKDISK','INVALID OR UNCHECKED COPIES: 0');off(v)
finally:v.close()
print('PASS real QEMU write/restart/history checks; latency:',result,flush=True)
