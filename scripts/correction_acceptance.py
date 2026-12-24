"""Correction acceptance: real framebuffer stability, directory bytes and 50 history entries."""
from test import VM,ROOT
from datadisk import digest
import os,shutil,subprocess,time,json,statistics
folder=ROOT/'build/correction';folder.mkdir(parents=True,exist_ok=True)
os.environ['MOKIE_TEST_EXCHANGE']=str(ROOT/'release/exchange-template.img')
def image(name):
 p=folder/(name+'.img');shutil.copyfile(ROOT/'release/disk-template.img',p);return p
def off(v):
 start=len(v.data());v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.',start);v.p.wait(timeout=15)
def bench(stage,label):
 v=VM(stage,label,image(label));samples=[]
 try:
  v.wait('MOKIE64: READY')
  for i in range(16):
   v.type('ver' if i%2 else 'VER ');start=len(v.data());t=time.monotonic()
   v.qmp('human-monitor-command',{'command-line':'sendkey ret 10'})
   
   end=t+20
   while '> ' not in v.data()[start:]:
    assert time.monotonic()<end;time.sleep(.001)
   samples.append((time.monotonic()-t)*1000)
  off(v)
 finally:v.close()
 return {'mean_ms':statistics.mean(samples),'median_ms':statistics.median(samples)}
if not os.environ.get('MOKIE_SKIP_BENCH') and (ROOT/'build/phase7-original/joe64.iso').exists():
 results={'original_phase7':bench(ROOT/'build/phase7-original','correction-before'),'corrected':bench(ROOT/'build/current','correction-after')}
 print(results,flush=True)
 (ROOT/'docs/evidence/correction-latency.json').write_text(json.dumps(results,indent=2)+'\n')
p=image('acceptance');v=VM(ROOT/'build/current','correction',p)
original=digest(ROOT/'release/exchange-template.img')
def stable(label):
 v.shot(label+'-first');time.sleep(.4);v.shot(label+'-later')
 a=ROOT/'docs/evidence'/(label+'-first.ppm');b=ROOT/'docs/evidence'/(label+'-later.ppm')
 assert a.read_bytes()==b.read_bytes(),label+' framebuffer changed after key release'
try:
 v.wait('MOKIE64: READY');v.cmd('write seven.txt "1234567"','OK.')
 v.cmd('touch empty.txt','OK.');v.cmd('write "Long visible name.txt" "long"','OK.')
 v.cmd('dir','3 FILES, 6 DIRECTORIES, 11 BYTES');v.cmd('dir /a','3 FILES, 6 DIRECTORIES, 11 BYTES');v.cmd('dir /w','3 FILES, 6 DIRECTORIES, 11 BYTES')
 v.cmd('mkdir TEST','OK.');v.cmd('dir','7 DIRECTORIES');v.cmd('rmdir TEST','OK.')
 v.cmd('ver','VERSION 0.7.0');v.key('up');stable('recall-empty')
 start=len(v.data());v.key('ret');v.wait('VERSION 0.7.0',start);v.wait('> ',start)
 v.type('vex');v.key('up');stable('recall-draft');v.key('down');stable('restore-draft')
 start=len(v.data());v.key('left');v.key('delete');v.key('r');v.key('ret');v.wait('VERSION 0.7.0',start);v.wait('> ',start)
 v.cmd('cls','CONSOLE: cleared')
 for i in range(55):v.cmd('bad'+str(i),'UNKNOWN COMMAND.')
 for i in range(55):v.key('up')
 stable('recall-oldest');start=len(v.data());v.key('ret');v.wait('UNKNOWN COMMAND.',start);v.wait('> ',start)
 # The history snapshot can be exported and checked without relying on serial echo.
 v.cmd('type B:\\TEST.TXT','MOKIE64 Phase 7 FAT32 test.')
 v.cmd('dir B:\\','Long filename test.txt')
 v.cmd('copy B:\\TEST.TXT C:\\DOCS\\TEST.TXT','VERIFIED FAT32 IMPORT.')
 v.cmd('copy "B:\\Long filename test.txt" "C:\\DOCS\\Long filename test.txt"','VERIFIED FAT32 IMPORT.')
 v.cmd('write B:\\NO.TXT "x"','OK.')
 v.cmd('checkdisk','INVALID OR UNCHECKED COPIES: 0');off(v)
finally:v.close()
tool=ROOT/'build/storage-tool'
subprocess.run(['g++','-std=c++20','-O2','-Iinclude','tools/storage_tool.cpp','-o',str(tool)],check=True)
for name in ['TEST.TXT','Long filename test.txt']:
 out=folder/'export';subprocess.run([str(tool),'export',str(p),'/DOCS/'+name,str(out)],check=True)
 assert out.read_bytes()==(ROOT/'tests/fixtures'/name).read_bytes()
out=folder/'history';subprocess.run([str(tool),'export',str(p),'/SYSTEM/HISTORY.TXT',str(out)],check=True)
lines=out.read_text().splitlines();assert len(lines)==50 and 'bad13'==lines[0],lines[:3]
v=VM(ROOT/'build/current','correction-reboot',p)
try:
 v.wait('MOKIE64: READY');v.key('up');stable('recall-reboot')
 v.key('esc');v.cmd('type /seven.txt','1234567');v.cmd('type /DOCS/TEST.TXT','MOKIE64 Phase 7 FAT32 test.');off(v)
finally:v.close()
assert digest(ROOT/'release/exchange-template.img')==original
print('PASS correction: stable framebuffer recall/draft/boundaries/reboot, 50 retained commands, seven-byte and empty/long entries and counts, six directories preserved, FAT32 short/long imports match bytes, reboot, read-only image unchanged',flush=True)
