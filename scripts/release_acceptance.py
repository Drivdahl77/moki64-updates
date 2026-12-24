"""Verify the actual packaged boot artifacts, without touching user data."""
import hashlib,json,shutil
from test import VM,ROOT
manifest=json.loads((ROOT/'release/manifest.json').read_text())
assert manifest['version']=='0.7.0-phase7' and manifest['mode']==0
for name,digest in manifest['sha256'].items():assert hashlib.sha256((ROOT/'release'/name).read_bytes()).hexdigest()==digest
image=ROOT/'build/release-smoke.img';shutil.copyfile(ROOT/'release/disk-template.img',image)
v=VM(ROOT/'release','phase7-release',image)
try:
 v.wait('MOKIE64: READY');v.cmd('ver','VERSION 0.7.0 - PHASE 7');v.cmd('dir','SYSTEM');v.cmd('free','ALLOCATION TOTALS RECONCILE.');v.cmd('checkdisk','INVALID OR UNCHECKED COPIES: 0');v.shot('phase7-release')
 start=len(v.data());v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.',start);v.p.wait(timeout=15);assert v.p.returncode==0
finally:v.close()
print('PASS actual delivered Phase 7 release checksums, UEFI boot, storage and shutdown')
