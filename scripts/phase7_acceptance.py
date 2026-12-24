"""Phase 7 keyboard, timing, bundled FAT32, normal-shutdown history tests."""
from test import VM,ROOT
from datadisk import digest
import json,os,shutil,subprocess,time,statistics
folder=ROOT/'build/phase7';folder.mkdir(parents=True,exist_ok=True)
stage=ROOT/'build/current'
os.environ['MOKIE_TEST_EXCHANGE']=str(ROOT/'release/exchange-template.img')
exchange_before=digest(ROOT/'release/exchange-template.img')
def image(name):
 p=folder/(name+'.img');shutil.copyfile(ROOT/'release/disk-template.img',p);return p
def off(v):
 start=len(v.data());v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.',start);v.p.wait(timeout=15);assert v.p.returncode==0
# Time only Enter-to-next-prompt, not the QMP typing delay. Alternate commands
# so duplicate filtering doesn't remove history writes from either sample.
def bench(where,label):
 v=VM(where,label,image(label));samples=[]
 try:
  v.wait('MOKIE64: READY')
  for i in range(16):
   v.type('ver' if i%2==0 else 'VER ')
   start=len(v.data());t=time.monotonic();v.qmp('human-monitor-command',{'command-line':'sendkey ret 10'})
   end=t+20
   while '> ' not in v.data()[start:]:
    assert time.monotonic()<end;time.sleep(.001)
   samples.append((time.monotonic()-t)*1000);time.sleep(.08)
  off(v)
 finally:v.close()
 return {'mean_ms':statistics.mean(samples),'median_ms':statistics.median(samples),'samples_ms':samples}
if (ROOT/'build/phase6-baseline/joe64.iso').exists():
 results={'phase6':bench(ROOT/'build/phase6-baseline','phase7-baseline'),'phase7':bench(stage,'phase7-timing')}
 results['mean_improvement_percent']=100*(1-results['phase7']['mean_ms']/results['phase6']['mean_ms'])
 (ROOT/'docs/evidence/phase7-latency.json').write_text(json.dumps(results,indent=2)+'\n');print(results,flush=True)
p=image('acceptance');v=VM(stage,'phase7-acceptance',p)
try:
 v.wait('MOKIE64: READY');v.wait('FAT32 B: MOUNTED.')
 v.cmd('ver','No Windows. No Gates. No Problems.');v.cmd('about','VERSION 0.7.0')
 def edit(text,keys):
  start=len(v.data());v.type(text)
  for k in keys:v.key(k)
  v.key('ret');v.wait('VERSION 0.7.0',start);v.wait('> ',start)
 edit('vex',['left','delete','r'])
 edit('er',['home','v','end'])
 edit('vvxer',['home','delete','right','delete'])
 edit('vxx',['home','right','insert','e','r','insert'])
 edit('junk',['esc','v','e','r'])
 v.cmd('help history','AFTER 5 IDLE SECONDS')
 edit('vex',['up','down','left','delete','r']) # Down restores the unfinished draft, not HELP.
 edit(' '*82+'ver',['home','right','end','left','right'])
 v.cmd('cls','CONSOLE: cleared');v.cmd('help history','AFTER 5 IDLE SECONDS')
 v.cmd('dir B:\\','TEST.TXT');v.cmd('type B:\\TEST.TXT','MOKIE64 Phase 7 FAT32 test.')
 v.cmd('type "B:\\Long filename test.txt"','This long filename was read from')
 v.cmd('copy B:\\TEST.TXT A:\\DOCS\\TEST.TXT','VERIFIED FAT32 IMPORT.')
 v.cmd('copy "B:\\Long filename test.txt" "A:\\DOCS\\Long filename test.txt"','VERIFIED FAT32 IMPORT.')
 v.cmd('copy A:\\DOCS\\TEST.TXT B:\\NO.TXT','A: IS NOT AVAILABLE.')
 v.cmd('write joe.txt "Joe Phase 7 file"','OK.');v.cmd('dir','joe.txt');v.cmd('type joe.txt','Joe Phase 7 file')
 v.cmd('nonsense','UNKNOWN COMMAND.');v.cmd('cd /missing','PATH NOT FOUND')
 v.cmd('free','ALLOCATION TOTALS RECONCILE.');v.cmd('checkdisk','INVALID OR UNCHECKED COPIES: 0')
 v.cmd('about','VERSION 0.7.0');v.shot('phase7-shell');off(v)
finally:v.close()
tool=ROOT/'build/storage-tool'
subprocess.run(['g++','-std=c++20','-O2','-Iinclude','tools/storage_tool.cpp','-o',str(tool)],check=True)
def verify():
 for name in ['TEST.TXT','Long filename test.txt']:
  output=folder/'export';subprocess.run([str(tool),'export',str(p),'/DOCS/'+name,str(output)],check=True)
  assert output.read_bytes()==(ROOT/'tests/fixtures'/name).read_bytes()
verify()
v=VM(stage,'phase7-reboot',p)
try:
 v.wait('MOKIE64: READY');start=len(v.data());v.key('up');v.key('up');v.key('ret');v.wait('VERSION 0.7.0',start)
 v.cmd('type /DOCS/TEST.TXT','MOKIE64 Phase 7 FAT32 test.');v.cmd('checkdisk','INVALID OR UNCHECKED COPIES: 0');off(v)
finally:v.close()
verify();assert digest(ROOT/'release/exchange-template.img')==exchange_before
print('PASS Phase 7 keyboard edit/draft/wrap/CLS, ABOUT/slogan, populated FAT32 both names, verified imports and reboot bytes, read-only rejection, WRITE joe.txt, unknown command/path, accounting, CHECKDISK, shutdown/reboot history; fixture unchanged',flush=True)
