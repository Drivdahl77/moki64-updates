"""Upgrade an actual Phase 3 format/implementation fixture, never personal data."""
from test import VM,ROOT
from pathlib import Path
import zipfile,subprocess,shutil
folder=ROOT/'build/legacy-upgrade';folder.mkdir(exist_ok=True)
with zipfile.ZipFile(ROOT/'backups/MOKIE64-Phase3.zip') as z:
 (folder/'joefs64.hpp').write_bytes(z.read('JoeOS64/include/joefs64.hpp'))
 (folder/'phase3-tool.cpp').write_bytes(z.read('JoeOS64/tools/storage_tool.cpp'))
 image=folder/'disk.img';image.write_bytes(z.read('JoeOS64/release/disk-template.img'))
# Reuse only the original image-device adapter, preserving the real old Fs implementation.
old=(folder/'phase3-tool.cpp').read_text();prefix=old[:old.index('int main(')]
(folder/'seed.cpp').write_text(prefix+r'''
int main(int argc,char** argv){
 if(argc!=2)return 1;Disk d{fopen(argv[1],"r+b")};if(!d.file||!fs.mount(d.device())||!fs.create("/DOCS/Phase 3 binary.bin"))return 2;
 static uint8_t payload[17013];for(unsigned i=0;i<sizeof payload;++i)payload[i]=uint8_t(i*17%256);
 jfs::File h;if(!fs.open("/DOCS/Phase 3 binary.bin",h,true)||!fs.write_file(h,payload,sizeof payload))return 3;
 fclose(d.file);return 0;
}
''')
for source,target in [('seed.cpp','seed'),('phase3-tool.cpp','old-tool')]:subprocess.run(['g++','-std=c++20','-O2','-I'+str(folder),str(folder/source),'-o',str(folder/target)],check=True)
subprocess.run([str(folder/'seed'),str(image)],check=True)
backup=folder/'before-upgrade.img';shutil.copyfile(image,backup)
v=VM(ROOT/'build/current','recovery-phase3-upgrade',image,rtc='2026-11-16T12:00:00')
def off(v):
 start=len(v.data());v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.',start);v.p.wait(timeout=15);assert v.p.returncode==0
try:
 v.wait('MOKIE64: READY');v.cmd('dir /DOCS','17013 BYTES  Phase 3 binary.bin')
 v.cmd('delete "/DOCS/Phase 3 binary.bin"','OK.');v.cmd('undelete','CATALOG: 1 OF 8 RECORDS');off(v)
finally:v.close()
# Old kernels/tools must refuse the upgraded disk, without mutating a byte.
from datadisk import digest
before=digest(image);r=subprocess.run([str(folder/'old-tool'),'check',str(image)],capture_output=True);assert r.returncode!=0 and digest(image)==before
v=VM(ROOT/'build/current','recovery-phase3-upgrade-reboot',image,rtc='2026-11-17T12:00:00')
try:
 v.wait('MOKIE64: READY');v.cmd('undelete 1','OK.');off(v)
finally:v.close()
out=folder/'restored.bin';subprocess.run([str(ROOT/'build/storage-tool'),'export',str(image),'/DOCS/Phase 3 binary.bin',str(out)],check=True)
assert out.read_bytes()==bytes(i*17%256 for i in range(17013))
print('PASS actual Phase 3 disk upgrades in guest; protected delete/power-off/reboot/restore retains all 17013 binary bytes; old implementation refuses upgraded disk')
(ROOT/'docs/evidence/upgrade-summary.txt').write_text('PASS actual Phase 3 disk upgrade, power-off/reboot/restore, binary comparison\nPASS old Phase 3 implementation refuses upgraded disk without writes\n')
