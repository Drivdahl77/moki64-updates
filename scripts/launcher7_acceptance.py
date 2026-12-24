"""Actual release launchers, isolated data folder, real headless QEMU."""
from test import VM,ROOT
from datadisk import digest
from pathlib import Path
import tempfile,shutil,subprocess,os,shlex,json
class Launcher(VM):
 def read(self):
  while True:
   try:return super().read()
   except json.JSONDecodeError:continue # launcher prints status before QMP
with tempfile.TemporaryDirectory(prefix='mokie7-launch-') as temp:
 tmp=Path(temp);bin=tmp/'bin';bin.mkdir();data=tmp/'data'
 # Regression: an older valid but empty exchange disk must not hide test media.
 data.mkdir();old_exchange=data/'exchange.img'
 with old_exchange.open('wb') as f:f.truncate(128*1024*1024)
 subprocess.run(['mkfs.fat','-F','32',str(old_exchange)],check=True)
 old_digest=digest(old_exchange)
 qemu=shutil.which('qemu-system-x86_64');assert qemu
 wrapper=bin/'qemu-system-x86_64';wrapper.write_text('#!/bin/sh\nexec '+shlex.quote(qemu)+' -display none -qmp stdio "$@"\n');wrapper.chmod(0o755)
 env={**os.environ,'PATH':str(bin)+':'+os.environ['PATH'],'MOKIE64_DATA_DIR':str(data)}
 for i,script in enumerate(['run.sh','run-fat32.sh']):
  v=Launcher.__new__(Launcher);v.label='phase7-launcher-'+str(i);v.log=ROOT/'build/serial.log';v.log.unlink(missing_ok=True)
  v.err=(ROOT/'docs/evidence'/(v.label+'.qemu.log')).open('w')
  v.p=subprocess.Popen(['bash',script],cwd=ROOT,env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=v.err,bufsize=0)
  try:
   v.read();v.qmp('qmp_capabilities');v.wait('MOKIE64: READY');v.cmd('ver','VERSION 0.7.0')
   v.cmd('type B:\\TEST.TXT','MOKIE64 Phase 7 FAT32 test.')
   if i==0:v.cmd('write /DOCS/keep.txt "Keep Joe data"','OK.')
   else:v.cmd('type /DOCS/keep.txt','Keep Joe data')
   v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.');v.p.wait(timeout=15);assert v.p.returncode==0
   shutil.copyfile(v.log,ROOT/'docs/evidence'/(v.label+'.serial.log'))
  finally:v.close()
  if i==0:
   exchange=digest(data/'exchange.img');assert exchange==old_digest
  else:assert digest(data/'exchange.img')==exchange
 assert len(list((data/'backups').glob('*-launch.img')))==2
 print('PASS actual bash run.sh and bash run-fat32.sh: delivered release, populated B:, existing JoeFS file survives, exchange preserved, two verified automatic backups, clean shutdown')
