"""Exercise the unmodified one-command launcher with isolated personal-data fixtures."""
from pathlib import Path
import tempfile,shutil,os,subprocess,time,json,shlex,sys,select
from datadisk import ROOT,digest
qemu=shutil.which('qemu-system-x86_64')
if not qemu:raise SystemExit('QEMU required')
with tempfile.TemporaryDirectory(prefix='mokie-launch-') as temporary:
 tmp=Path(temporary);bin_dir=tmp/'bin';bin_dir.mkdir();data=tmp/'data';data.mkdir()
 seed=ROOT/'build/phase4-compatibility/phase4-original.img'
 shutil.copyfile(seed,data/'disk.img');before=digest(data/'disk.img')
 wrapper=bin_dir/'qemu-system-x86_64'
 wrapper.write_text('#!/bin/sh\nexec '+shlex.quote(qemu)+' -display none -qmp stdio "$@"\n');wrapper.chmod(0o755)
 env={**os.environ,'PATH':str(bin_dir)+':'+os.environ['PATH'],'MOKIE64_DATA_DIR':str(data)}
 for iteration in range(2):
  with (ROOT/f'docs/evidence/phase5-launcher-{iteration}.log').open('w') as log:
   p=subprocess.Popen(['bash','run.sh'],cwd=ROOT,env=env,stdout=subprocess.PIPE,stdin=subprocess.PIPE,stderr=log,bufsize=0)
   try:
    def read_json():
     end=time.monotonic()+30
     while time.monotonic()<end:
      if not select.select([p.stdout],[],[],max(0,end-time.monotonic()))[0]:break
      line=p.stdout.readline()
      if not line:raise RuntimeError('Launcher/QMP closed')
      log.write(line.decode(errors='replace'));log.flush()
      try:return json.loads(line)
      except json.JSONDecodeError:continue
     raise RuntimeError('Launcher QMP timeout')
    assert 'QMP' in read_json()
    def qmp(command,args=None):
     request={'execute':command}
     if args:request['arguments']=args
     p.stdin.write((json.dumps(request)+'\n').encode());p.stdin.flush()
     while True:
      result=read_json()
      if 'error' in result:raise RuntimeError(str(result))
      if 'return' in result:return result['return']
    qmp('qmp_capabilities')
    serial=ROOT/'build/serial.log'
    def wait(marker):
     end=time.monotonic()+45
     while time.monotonic()<end:
      if serial.exists() and marker in serial.read_text(errors='replace'):return
      assert p.poll() is None
      time.sleep(.05)
     raise RuntimeError('Missing '+marker)
    wait('MOKIE64: READY')
    def type_line(line):
     for key in line:
      qmp('human-monitor-command',{'command-line':'sendkey '+('ret' if key=='\n' else key)+' 10'});time.sleep(.04)
    type_line('ver\n');wait('MOKIE 64 - VERSION 0.5.0 - PHASE 5')
    type_line('checkdisk\n');wait('READ-ONLY CHECK; NO REPAIR OR WRITES PERFORMED.')
    type_line('shutdown\n');p.wait(timeout=15);assert p.returncode==0
    shutil.copyfile(serial,ROOT/f'docs/evidence/phase5-launcher-{iteration}.serial.log')
   finally:
    if p.poll() is None:p.terminate();p.wait(timeout=10)
    p.stdin.close();p.stdout.close()
  assert digest(data/'disk.img')==before
 assert len(list((data/'backups').glob('*-launch.img')))==2
 for backup in (data/'backups').glob('*-launch.img'):assert digest(backup)==before
print('PASS bash run.sh twice: final version, original Phase 4 data unchanged, verified automatic backups and clean shutdown')
