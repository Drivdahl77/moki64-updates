"""Real guest DELETE -> full power-off -> cold boot -> restore and host byte export.
All clocks and disks are disposable QEMU fixtures; never changes host clock.
"""
from test import VM,ROOT
import shutil,subprocess
image=ROOT/'build/recovery-acceptance.img'
shutil.copyfile(ROOT/'release/disk-template.img',image)
stage=ROOT/'build/current';tool=ROOT/'build/storage-tool'
subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-Iinclude','tools/storage_tool.cpp','-o',str(tool)],check=True)
path='/DOCS/Recover long file.bin'
payload=b'Joe protected binary'+bytes(17013-len(b'Joe protected binary'))
def off(v):
 start=len(v.data());v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.',start);v.p.wait(timeout=15);assert v.p.returncode==0
v=VM(stage,'recovery-delete',image,rtc='2026-11-16T12:00:00')
try:
 v.wait('MOKIE64: READY');v.cmd(f'write "{path}" "Joe protected binary"','OK.')
 v.cmd(f'truncate "{path}" 17013','OK.')
 v.cmd(f'delete "{path}"','OK.');v.cmd(f'type "{path}"','PATH NOT FOUND.')
 v.cmd('undelete','CATALOG: 1 OF 8 RECORDS');v.cmd('help undelete','8 RECOVERY RECORDS')
 off(v)
finally:v.close()
protected=ROOT/'build/recovery-protected.img';shutil.copyfile(image,protected)
for label,date in [('day1','2026-11-17T12:00:00'),('day9','2026-11-25T12:00:00'),('near10','2026-11-26T11:59:00')]:
 v=VM(stage,'recovery-'+label,image,rtc=date)
 try:
  v.wait('MOKIE64: READY');v.cmd('undelete','CATALOG: 1 OF 8 RECORDS');off(v)
 finally:v.close()
# Restore after three complete cold restarts, then compare every byte outside the guest.
v=VM(stage,'recovery-restore',image,rtc='2026-11-26T11:59:30')
try:
 v.wait('MOKIE64: READY');v.cmd('undelete 1','OK.');v.cmd('undelete','CATALOG: 0 OF 8 RECORDS')
 v.cmd('checkdisk','CHECKDISK: BOTH SNAPSHOTS VALID.');off(v)
finally:v.close()
out=ROOT/'build/recovery-export.bin'
subprocess.run([str(tool),'export',str(image),path,str(out)],check=True);assert out.read_bytes()==payload
print('PASS guest protected DELETE, four full shutdowns/cold boots, day 1/day 9/near day 10 listing, RESTORE and 17013 exact bytes',flush=True)
# Expiry and backwards/invalid clocks use independent clones.
for label,date,marker in [('expired','2026-11-27T12:00:00','CATALOG: 0 OF 8 RECORDS'),('backwards','2026-11-15T12:00:00','CLOCK INVALID OR BACKWARDS.'),('invalid','2010-01-01T00:00:00','CLOCK INVALID OR BACKWARDS.')]:
 clone=ROOT/f'build/recovery-{label}.img';shutil.copyfile(protected,clone)
 v=VM(stage,'recovery-'+label,clone,rtc=date)
 try:
  v.wait('MOKIE64: READY');v.cmd('undelete',marker)
  if label!='expired':v.cmd('undelete 1','OK.')
  off(v)
 finally:v.close()
 if label!='expired':subprocess.run([str(tool),'export',str(clone),path,str(out)],check=True);assert out.read_bytes()==payload
print('PASS guest expiry after ten days; invalid/backwards clocks retain exact recoverable bytes',flush=True)
# Interactive ambiguity and collision choices never overwrite an occupied file.
clone=ROOT/'build/recovery-collision.img';shutil.copyfile(protected,clone)
v=VM(stage,'recovery-collision',clone,rtc='2026-11-17T12:00:00')
try:
 v.wait('MOKIE64: READY');v.cmd('write "/TEMP/Recover long file.bin" "Second file"','OK.')
 v.cmd('delete "/TEMP/Recover long file.bin"','OK.')
 start=len(v.data());v.type('undelete "Recover long file.bin"\n');v.wait('RECOVERY ID (1-8), OR ENTER TO CANCEL: ',start);v.type('2\n');v.wait('OK.',start);v.wait('> ',start)
 v.cmd(f'write "{path}" "Keep occupied"','OK.')
 start=len(v.data());v.type('undelete 1\n');v.wait('NEW FULL PATH (WITHOUT QUOTES), OR ENTER TO CANCEL: ',start);v.type('/TEMP/alternative.bin\n');v.wait('OK.',start);v.wait('> ',start)
 v.cmd(f'type "{path}"','Keep occupied');off(v)
finally:v.close()
subprocess.run([str(tool),'export',str(clone),'/TEMP/alternative.bin',str(out)],check=True);assert out.read_bytes()==payload
print('PASS guest ambiguous-name selection and safe alternate restore destination; occupied file unchanged',flush=True)
# Permanent deletion is separately confirmed and never creates a recovery record.
v=VM(stage,'recovery-purge',image,rtc='2026-11-26T11:59:45')
try:
 v.wait('MOKIE64: READY');v.cmd('write /TEMP/neighbor "Unaffected"','OK.')
 for yes in [False,True]:
  start=len(v.data());v.type(f'delete "{path}" /P\n');v.wait('TYPE YES TO CONTINUE: ',start);v.type('YES\n' if yes else 'NO\n');v.wait('OK.' if yes else 'CANCELLED.',start);v.wait('> ',start)
 v.cmd('undelete','CATALOG: 0 OF 8 RECORDS');v.cmd(f'type "{path}"','PATH NOT FOUND.');off(v)
finally:v.close()
subprocess.run([str(tool),'export',str(image),'/TEMP/neighbor',str(out)],check=True);assert out.read_bytes()==b'Unaffected'
print('PASS guest DELETE /P confirmation/cancellation and exclusion from UNDELETE',flush=True)
(ROOT/'docs/evidence/recovery-summary.txt').write_text('PASS full guest shutdown/reboot recovery gate; byte-identical 17013-byte restore\nPASS day 1, day 9, near day 10, post-expiry simulated guest RTC\nPASS invalid/backwards guest clocks preserve recoverability\nPASS ambiguous-name selection and safe alternative restore destination\nPASS confirmed and cancelled permanent delete; unrelated file intact\n')
