"""Phase 5 cold boots, real Phase 4 compatibility, accounting and read-only diagnostics."""
from test import VM, ROOT
from datadisk import digest
def confirm(v,command,yes=False):
 start=len(v.data());v.type(command+'\n');v.wait('TYPE YES TO CONTINUE: ',start)
 v.type(('YES' if yes else 'NO')+'\n');v.wait('OK.' if yes else 'CANCELLED.',start);v.wait('> ',start)
import shutil, subprocess, struct
folder=ROOT/'build/phase4-compatibility';folder.mkdir(exist_ok=True)
fixture=ROOT/'tests/fixtures/phase4'
prefix=(fixture/'storage_tool.cpp').read_text().split('int main(')[0]
seed=folder/'seed.cpp'
seed.write_text(prefix+r'''
int main(int argc,char** argv){
 if(argc!=2)return 1;Disk d{fopen(argv[1],"r+b")};if(!d.file||!fs.mount(d.device()))return 2;
 if(!fs.create("/DOCS/Phase 4",true)||!fs.create("/DOCS/Phase 4/Protected binary.bin")||!fs.create("/TEMP/live.bin"))return 3;
 static uint8_t payload[17013];for(unsigned i=0;i<sizeof payload;++i)payload[i]=uint8_t(i*71%256);
 jfs::File h;if(!fs.open("/DOCS/Phase 4/Protected binary.bin",h,true)||!fs.write_file(h,payload,sizeof payload))return 4;
 if(!fs.open("/TEMP/live.bin",h,true)||!fs.write_file(h,payload,4099))return 5;
 if(!fs.protected_delete("/DOCS/Phase 4/Protected binary.bin",1794787200)||!fs.retention_days(30)||!fs.create("/TEMP/other.bin"))return 6;
 fclose(d.file);return 0;
}
''')
subprocess.run(['g++','-std=c++20','-O2','-I'+str(fixture),str(seed),'-o',str(folder/'seed')],check=True)
image=folder/'disk.img';shutil.copyfile(ROOT/'release/disk-template.img',image)
subprocess.run([str(folder/'seed'),str(image)],check=True)
original=folder/'phase4-original.img';shutil.copyfile(image,original)
stage=ROOT/'build/current';tool=ROOT/'build/storage-tool';out=folder/'export.bin'
def off(v):
 start=len(v.data());v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.',start);v.p.wait(timeout=15);assert v.p.returncode==0
# Two complete boots and cancelled overwrites must not alter a single disk byte.
for n in range(2):
 before=digest(image);v=VM(stage,f'phase5-phase4-readonly-{n}',image,rtc='2026-11-17T12:00:00')
 try:
  v.wait('MOKIE64: READY');v.cmd('ver','MOKIE 64 - VERSION 0.5.0 - PHASE 5')
  v.cmd('free','ALLOCATION TOTALS RECONCILE.')
  assert 'UNDELETE-PROTECTED: 20480 BYTES' in v.data()
  assert 'LIVE DATA: 8192 BYTES' in v.data()
  if n==0:v.shot('phase5-free')
  v.cmd('checkdisk','READ-ONLY CHECK; NO REPAIR OR WRITES PERFORMED.')
  assert 'SUPERBLOCK 1: VALID' in v.data() and 'INVALID OR UNCHECKED COPIES: 0' in v.data()
  v.cmd('copy /TEMP/live.bin /TEMP/LIVE.BIN','SOURCE AND DESTINATION ARE THE SAME FILE.')
  off(v)
 finally:v.close()
 assert digest(image)==before
print('PASS original Phase 4 data/recovery image: two Phase 5 boots, FREE and CHECKDISK leave every byte unchanged',flush=True)
v=VM(stage,'phase5-phase4-restore',image,rtc='2026-11-17T12:00:00')
try:
 v.wait('MOKIE64: READY');v.cmd('retention','RETENTION DAYS: 30');v.cmd('undelete','CATALOG: 1 OF 8 RECORDS')
 assert '2026-11-26 00:00:00 UTC' in v.data()
 v.cmd('undelete 1','OK.');v.cmd('free','UNDELETE-PROTECTED: 0 BYTES');v.cmd('checkdisk','INVALID OR UNCHECKED COPIES: 0')
 off(v)
finally:v.close()
for path,length in [('/DOCS/Phase 4/Protected binary.bin',17013),('/TEMP/live.bin',4099)]:
 subprocess.run([str(tool),'export',str(image),path,str(out)],check=True);assert out.read_bytes()==bytes(i*71%256 for i in range(length))
# Cancel COPY, MOVE, REN overwrites and compare the entire disk after shutdown.
before=digest(image);v=VM(stage,'phase5-cancel-overwrite',image,rtc='2026-11-17T12:00:00')
try:
 v.wait('MOKIE64: READY')
 for cmd in ['copy "/DOCS/Phase 4/Protected binary.bin" /TEMP/live.bin','move "/DOCS/Phase 4/Protected binary.bin" /TEMP/live.bin']:
  confirm(v,cmd,yes=False)
 for cmd in ['ren /TEMP/live.bin other.bin','rename /TEMP/live.bin other.bin']:
  confirm(v,cmd,yes=False)
 # Both REN forms stay within the source directory, and invalid cross-directory rename is rejected.
 v.cmd('ren /TEMP/live.bin /DOCS/no.bin','RENAME STAYS IN ONE DIRECTORY.')
 off(v)
finally:v.close()
assert digest(image)==before
print('PASS Phase 4 recovery record, original path, retention setting/deadline and every binary byte preserved; cancelled COPY/MOVE/REN/RENAME unchanged',flush=True)
# Guest diagnostics must work even when neither metadata copy can mount.
for label,expected in [('crc','METADATA CRC MISMATCH'),('recovery','RECOVERY PATH AND NAME DISAGREE'),('super','SUPERBLOCK 1: INVALID')]:
 clone=folder/f'corrupt-{label}.img';shutil.copyfile(original,clone)
 with clone.open('r+b') as f:
  if label=='super':f.seek(0);f.write(b'X')
  else:
   # Make both banks copies of the newest protected snapshot.
   f.seek(2*4096);a=f.read(65536);f.seek(18*4096);b=f.read(65536)
   bank=bytearray(max([a,b],key=lambda x:struct.unpack_from('<Q',x,8)[0]))
   if label=='crc':bank[16]^=1
   else:
    import zlib
    offset=4096+256*192+192
    wrong=b'C:\\DOCS\\wrong.bin\0';bank[offset:offset+len(wrong)]=wrong
    struct.pack_into('<I',bank,16,0);struct.pack_into('<I',bank,16,zlib.crc32(bank))
   for block in [2,18]:f.seek(block*4096);f.write(bank)
 before=digest(clone);v=VM(stage,'phase5-diagnostics-'+label,clone,rtc='2026-11-17T12:00:00')
 try:
  v.wait('MOKIE64: READY');v.cmd('checkdisk',expected)
  if label=='recovery':
   assert 'RECOVERY ID 1' in v.data();v.shot('phase5-checkdisk-corrupt')
  v.wait('READ-ONLY CHECK; NO REPAIR OR WRITES PERFORMED.')
  off(v)
 finally:v.close()
 assert digest(clone)==before
print('PASS guest damaged superblock and dual corrupt metadata/recovery diagnostics; whole-image hashes unchanged',flush=True)
(ROOT/'docs/evidence/reliability-summary.txt').write_text('PASS actual Phase 4 implementation fixture and two cold boots with unchanged disk hashes\nPASS separate live/protected storage totals and reconciliation\nPASS preserved Phase 4 paths, retention/deadlines and exact 17013/4099 binary bytes\nPASS cancelled COPY/MOVE/REN/RENAME and refused cross-directory REN leave disk unchanged\nPASS CHECKDISK precise CRC/recovery diagnostics on unmountable disks, superblock warning, no writes\n')
