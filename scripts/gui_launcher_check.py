import os,subprocess,shutil,json,hashlib
from pathlib import Path
r=Path(__file__).resolve().parents[1];d=r/'build/launcher-check';d.mkdir(exist_ok=True);original=d/'original';trial=d/'trial';original.mkdir(exist_ok=True)
shutil.copyfile(r/'release/disk-template.img',original/'disk.img')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(original/'disk.img');b=d/'bin';b.mkdir(exist_ok=True)
f=b/'qemu-system-x86_64';f.write_text('#!/bin/sh\nprintf "%s\\n" "$@" > "'+str(d/'arguments')+'"\n');f.chmod(0o755)
e=os.environ.copy();e['PATH']=str(b)+':'+e['PATH'];e['MOKIE64_DATA_DIR']=str(original);e['MOKIE64_GUI_DATA_DIR']=str(trial)
p=subprocess.run(['bash','run.sh'],cwd=r,env=e,text=True,capture_output=True);assert p.returncode==0,p.stdout+p.stderr
assert before==sha(original/'disk.img')==sha(trial/'disk.img');assert str(trial/'disk.img') in (d/'arguments').read_text()
(trial/'retained.txt').write_text('retained');p=subprocess.run(['bash','run.sh'],cwd=r,env=e,text=True,capture_output=True);assert p.returncode==0,p.stdout+p.stderr;assert (trial/'retained.txt').read_text()=='retained';assert sha(trial/'disk.img')==before
# Existing source lock prevents copying a live disk.
import fcntl
other=d/'second-trial';e['MOKIE64_GUI_DATA_DIR']=str(other)
with (original/'session.lock').open('a') as lock:
 fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB);p=subprocess.run(['bash','run.sh'],cwd=r,env=e,text=True,capture_output=True);assert p.returncode!=0;assert not (other/'disk.img').exists()
# Same-folder override is rejected before launch.
e['MOKIE64_GUI_DATA_DIR']=str(original);p=subprocess.run(['bash','run.sh'],cwd=r,env=e,text=True,capture_output=True);assert p.returncode!=0;assert sha(original/'disk.img')==before
(r/'docs/gui-launcher-tests.json').write_text(json.dumps({'status':'PASS','checks':['verified isolated first-run copy','established source SHA unchanged','existing trial retained','source session lock prevents live copy','source==trial refused'],'note':'QEMU replaced by argument-recording shim; actual boot tested separately'},indent=2));print('PASS GUI trial launcher data safety')
