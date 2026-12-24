import os,sys,time,json,shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'scripts'))
from gui_acceptance import VM,console,enter_gui,screenshot
from build import build
stage=(root/'build/current').resolve();disk=root/'build/gui-final-test/disk.img'
# The timed harness powers down the VM; wait for its final recorded outcome.
end=time.monotonic()+150
while time.monotonic()<end:
 p=root/'docs/gui-acceptance.json'
 if p.exists():
  records=json.loads(p.read_text())
  if any(x.get('check')=='Ten-minute desktop idle followed by mouse drag and shell response' for x in records) and 'DISK FLUSHED. POWERING OFF.' in (root/'docs/evidence/gui-final.serial.log').read_text():break
 time.sleep(2)
else:raise RuntimeError('Timed idle result not available')
time.sleep(2)
print('Resuming final-image reboot/recovery checks after timed idle',flush=True)
for i in range(3):
 v=VM(stage,'gui-final-reboot-'+str(i),disk)
 try:
  v.wait('GUI: desktop ready');console(v);v.cmd('type C:\\DOCS\\gui-test.txt','GUI persistence');v.cmd('dir C:\\TEMP','DIRECTORY OF');screenshot(v,'gui-final-reboot-'+str(i))
 finally:v.close()
records=[r for r in records if r['check']!='Interrupted acceptance']
records.append({'check':'Three final-image desktop boots and shell file persistence','status':'PASS'})
console_stage=build(publish=False,console=True)
v=VM(console_stage,'gui-console-recovery',disk)
try:
 v.wait('MOKIE64: READY');time.sleep(.5);assert 'GUI: desktop ready' not in v.data();v.cmd('pwd','C:\\');screenshot(v,'gui-console-recovery');enter_gui(v);console(v)
finally:v.close()
records.append({'check':'Console-only boot and keyboard desktop recovery','status':'PASS'})
(root/'docs/gui-acceptance.json').write_text(json.dumps(records,indent=2)+'\n')
# Keep the tested console boot artifact for inspection and reproducibility.
out=root/'release/console';out.mkdir(exist_ok=True)
for name in ['kernel.elf','joe64.iso','manifest.json']:shutil.copyfile(console_stage/name,out/name)
print('PASS final-image three boots, persistence and console recovery',flush=True)
