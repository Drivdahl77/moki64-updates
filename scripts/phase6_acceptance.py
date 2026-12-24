from test import VM,ROOT
from datadisk import digest
import os,shutil,subprocess
folder=ROOT/'build/fat32';image=folder/'joefs.img';shutil.copyfile(ROOT/'release/disk-template.img',image)
exchange=folder/'fragmented.img';before=digest(exchange);os.environ['MOKIE_TEST_EXCHANGE']=str(exchange)
tool=ROOT/'build/storage-tool';subprocess.run(['g++','-std=c++20','-O2','-Iinclude','tools/storage_tool.cpp','-o',str(tool)],check=True)
def off(v):
 start=len(v.data());v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.',start);v.p.wait(timeout=15);assert v.p.returncode==0
def export(path,expected):
 output=folder/'export';subprocess.run([str(tool),'export',str(image),path,str(output)],check=True);assert output.read_bytes()==expected
v=VM(ROOT/'build/current','phase6-exchange',image,rtc='2026-11-16T12:00:00')
try:
 v.wait('MOKIE64: READY');v.wait('FAT32 B: MOUNTED.')
 v.cmd('drive','A:/C: JOEFS');v.cmd('b:','B:\\> ');v.cmd('dir','BINARY.BIN');v.cmd('cd docs','B:\\docs');v.cmd('dir','Long file name.txt');v.cmd('type "Long file name.txt"','MOKIE exchange test')
 v.cmd('cd ..','B:\\> ');v.cmd('pwd','B:\\> ');v.cmd('cd docs','B:\\docs')
 v.cmd('copy "Long file name.txt" A:\\DOCS\\Imported.txt','VERIFIED FAT32 IMPORT.')
 v.cmd('copy B:\\BINARY.BIN C:\\DOCS\\binary.bin','VERIFIED FAT32 IMPORT.')
 start=len(v.data());v.type('copy B:\\BINARY.BIN C:\\DOCS\\binary.bin\n');v.wait('TYPE YES TO CONTINUE: ',start);v.type('NO\n');v.wait('CANCELLED.',start);v.wait('> ',start)
 v.cmd('copy B:\\EMPTY.TXT C:\\DOCS\\empty.txt','VERIFIED FAT32 IMPORT.')
 v.cmd('copy C:\\DOCS\\binary.bin B:\\export.bin','OK. COPIED TO B:.')
 v.cmd('del B:\\BINARY.BIN /P','B: HAS NO UNDELETE.');v.cmd('no','CANCELLED.')
 v.cmd('a:','> ');v.cmd('type A:\\DOCS\\Imported.txt','MOKIE exchange test')
 v.cmd('mkdir /DOCS/Test','OK.');v.cmd('copy /DOCS/binary.bin /DOCS/Test/copied.bin','OK.');v.cmd('move /DOCS/Test/copied.bin /TEMP/moved.bin','OK.');v.cmd('ren /TEMP/moved.bin renamed.bin','OK.')
 v.cmd('del /TEMP/renamed.bin','OK.');v.cmd('undelete','CATALOG: 1 OF 8 RECORDS');v.cmd('free','ALLOCATION TOTALS RECONCILE.');v.cmd('checkdisk','INVALID OR UNCHECKED COPIES: 0')
 # Last command is retained across abrupt VM close as well as normal shutdown.
 v.cmd('ver','VERSION 0.7.0');v.key('up');v.key('ret');v.wait('VERSION 0.7.0')
 off(v)
finally:v.close()
export('/DOCS/binary.bin',bytes(i*71%256 for i in range(17013)));export('/DOCS/Imported.txt',b'MOKIE exchange test\n');export('/DOCS/empty.txt',b'')
v=VM(ROOT/'build/current','phase6-reboot',image,rtc='2026-11-17T12:00:00')
try:
 v.wait('MOKIE64: READY');v.key('up');v.key('up');v.key('ret');v.wait('VERSION 0.7.0')
 v.cmd('undelete','CATALOG: 1 OF 8 RECORDS');v.cmd('undelete 1','OK.');v.cmd('free','ALLOCATION TOTALS RECONCILE.');v.cmd('checkdisk','INVALID OR UNCHECKED COPIES: 0');off(v)
finally:v.close()
export('/TEMP/renamed.bin',bytes(i*71%256 for i in range(17013)))
assert digest(exchange)==before
print('PASS guest B: nested DIR/CD/TYPE, 3 verified imports, read-only rejection, A: alias, COPY/MOVE/REN/DEL, UNDELETE across reboot, persistent Up recall, FREE/CHECKDISK; exchange image unchanged')
