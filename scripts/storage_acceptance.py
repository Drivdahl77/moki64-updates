"""Guest ATA driver, keyboard shell, cold boot and independent host byte checks."""
from test import VM,ROOT
from datadisk import digest
import shutil,subprocess,struct
image=ROOT/'build/storage-acceptance.img'
shutil.copyfile(ROOT/'release/disk-template.img',image)
stage=ROOT/'build/current'
tool=ROOT/'build/storage-tool'
subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-Iinclude','tools/storage_tool.cpp','-o',str(tool)],check=True)
long='A long filename with spaces beyond the old eight character limit.txt'
path='/DOCS/Storage/Nested/'+long

def confirm(v,command,marker='OK.',yes=True):
 start=len(v.data());v.type(command+'\n');v.wait('TYPE YES TO CONTINUE: ',start)
 v.type(('YES' if yes else 'NO')+'\n');v.wait(marker if yes else 'CANCELLED.',start);v.wait('> ',start)

def export(path,expected):
 output=ROOT/'build/export.bin'
 subprocess.run([str(tool),'export',str(image),path,str(output)],check=True)
 assert output.read_bytes()==expected,path

v=VM(stage,'storage-first-boot',image)
try:
 v.wait('MOKIE64: READY');v.wait('JOEFS 64 MOUNTED.')
 v.cmd('dir','<DIR>  SYSTEM')
 v.cmd('mkdir /DOCS/Storage','OK.')
 v.cmd('md /DOCS/Storage/Nested','OK.')
 v.cmd('cd /DOCS/Storage/Nested','C:\\DOCS\\Storage\\Nested')
 v.cmd('pwd','C:\\DOCS\\Storage\\Nested')
 v.cmd(f'write "{long}" "Hello Joe"','OK.')
 v.cmd(f'truncate "{long}" 9001','OK.')
 v.cmd(f'append "{long}" "tail"','OK.')
 v.cmd(f'copy "{long}" /BASIC/copied.bin','OK.')
 v.cmd('move /BASIC/copied.bin /GAMES/moved.bin','OK.')
 v.cmd('ren /GAMES/moved.bin renamed.bin','OK.')
 confirm(v,f'copy "{long}" /GAMES/renamed.bin',yes=False)
 confirm(v,f'copy "{long}" /GAMES/renamed.bin')
 v.cmd('write /TEMP/target "replace me"','OK.')
 confirm(v,'move /GAMES/renamed.bin /TEMP/target')
 v.cmd('rename /TEMP/target saved.bin','OK.')
 v.cmd('mkdir /TEMP/empty','OK.')
 v.cmd('rmdir /TEMP/empty','OK.')
 v.cmd('rd /DOCS/Storage','DIRECTORY NOT EMPTY.')
 v.cmd('touch /TEMP/remove-me','OK.')
 confirm(v,'delete /TEMP/remove-me /P',yes=False)
 v.cmd('delete /TEMP/remove-me','OK.')
 v.cmd('type /TEMP/remove-me','PATH NOT FOUND.')
 v.cmd('touch /TEMP/mixedCase.txt','OK.')
 v.cmd('touch /TEMP/MIXEDCASE.TXT','NAME ALREADY EXISTS.')
 v.cmd('touch /NOPE/file','PATH NOT FOUND.')
 v.cmd('touch bad*name','INVALID FILENAME.')
 v.cmd('write /TEMP/hello.txt "Hello again Joe"','OK.')
 v.cmd('type /TEMP/hello.txt','Hello again Joe')
 confirm(v,'write /TEMP/hello.txt "Changed"',yes=False)
 v.cmd('type /TEMP/hello.txt','Hello again Joe')
 v.cmd('cd ..','C:\\DOCS\\Storage')
 v.cmd('cd C:\\','C:\\')
 v.cmd('write /TEMP/rename-source "Rename bytes"','OK.')
 v.cmd('write /TEMP/rename-target "Keep bytes"','OK.')
 confirm(v,'ren /TEMP/rename-source rename-target',yes=False)
 v.cmd('type /TEMP/rename-target','Keep bytes')
 confirm(v,'ren /TEMP/rename-source rename-target')
 v.cmd('type /TEMP/rename-target','Rename bytes')
 v.cmd('touch /TEMP/commit-marker','OK.')
 v.cmd('free','TOTAL: 134217728 BYTES')
 v.cmd('checkdisk','CHECKDISK: BOTH SNAPSHOTS VALID.')
 v.cmd('help copy','EXISTING FILES REQUIRE YES CONFIRMATION.')
 v.cmd('format','FORMAT YES')
 confirm(v,'format YES','FORMAT REFUSED: DISK IS NOT BLANK.')
 v.cmd('type /TEMP/hello.txt','Hello again Joe')
 v.shot('storage-shell')
 start=len(v.data());v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.',start);v.p.wait(timeout=15)
 assert v.p.returncode==0

except RuntimeError:
 raise
finally:
 v.close()

payload=b'Hello Joe'+bytes(9001-9)+b'tail'
export(path,payload);export('/TEMP/saved.bin',payload);export('/TEMP/hello.txt',b'Hello again Joe')
print('PASS guest file commands, overwrite/delete confirmations, large files and independent byte-for-byte exports',flush=True)
for number in range(2):
 v=VM(stage,f'storage-cold-boot-{number+1}',image)
 try:
  v.wait('MOKIE64: READY');v.cmd('dir /TEMP','9005 BYTES  saved.bin')
  v.cmd('type /TEMP/hello.txt','Hello again Joe')
  v.cmd('checkdisk','CHECKDISK: BOTH SNAPSHOTS VALID.')
  assert 'PANIC' not in v.data()
 finally:v.close()
 export(path,payload);export('/TEMP/saved.bin',payload)
print('PASS two cold restarts preserve paths and all 9005 file bytes',flush=True)
# An injected disk write error exercises real ATA handling without modifying a byte.
before=digest(image)
(ROOT/'build/write-error.conf').write_text('[inject-error]\nevent = "write_aio"\nerrno = "5"\nimmediately = "on"\nonce = "on"\n')
v=VM(stage,'storage-write-error',image,fail_writes=True)
try:
 v.wait('MOKIE64: READY');v.cmd('touch /TEMP/should-fail','DISK I/O FAILED. WRITES STOPPED; RESTART TO RECOVER.')
 assert 'PANIC' not in v.data()
finally:v.close()
assert digest(image)==before
print('PASS guest ATA write failure freezes writes and preserves the whole image',flush=True)
# Unknown formats and both invalid metadata banks are mounted without writes.
for label,corrupt in [('unknown',False),('corrupt',True)]:
 test_image=ROOT/f'build/storage-{label}.img';shutil.copyfile(image,test_image)
 with test_image.open('r+b') as f:
  for block in ([2,18] if corrupt else [0,1]):f.seek(block*4096);f.write(bytes(4096))
 before=digest(test_image);v=VM(stage,f'storage-{label}',test_image)
 try:
  v.wait('MOKIE64: READY');v.wait('BOTH METADATA COPIES INVALID.' if corrupt else 'UNKNOWN OR DAMAGED DISK.')
  v.cmd('ver','MOKIE 64 - VERSION 0.5.0 - PHASE 5')
 finally:v.close()
 assert digest(test_image)==before
print('PASS unknown and corrupt images are refused without writes',flush=True)
# Damage the latest metadata CRC. Boot must choose the previous valid generation.
fallback=ROOT/'build/storage-fallback.img';shutil.copyfile(image,fallback)
with fallback.open('r+b') as f:
 generations=[]
 for b in [2,18]:f.seek(b*4096+8);generations.append(struct.unpack('<Q',f.read(8))[0])
 block=[2,18][generations.index(max(generations))];f.seek(block*4096+16);f.write(bytes(4))
v=VM(stage,'storage-fallback',fallback)
try:
 v.wait('MOKIE64: READY');v.wait('JOEFS 64 RECOVERED ONE VALID SNAPSHOT.')
 v.cmd('type /TEMP/hello.txt','Hello again Joe')
 v.cmd('checkdisk','CHECKDISK: ONE SNAPSHOT VALID; OTHER DAMAGED.')
finally:v.close()
print('PASS guest fallback to checksummed previous snapshot',flush=True)
(ROOT/'docs/evidence/storage-summary.txt').write_text('PASS guest file commands and confirmations\nPASS 9005-byte file exports match after three boots\nPASS clean SHUTDOWN flush/poweroff\nPASS ATA injected write failure freezes writes\nPASS unknown/corrupt disks unchanged\nPASS fallback recovery after latest metadata CRC corruption\n')
