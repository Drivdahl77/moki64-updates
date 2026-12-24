#!/usr/bin/env python3
import platform,shutil,subprocess,sys
from vm import firmware
if platform.machine() not in ('x86_64','AMD64'):
 print('MOKIE 64 currently needs an x86-64 Linux host.');sys.exit(1)
packages=[]
try:import PIL
except ImportError:packages.append('python3-pil')
for tool,pkg in [('mkfs.fat','dosfstools'),('mcopy','mtools'),('g++','g++'),('gcc','gcc'),('ld','binutils'),('xorriso','xorriso'),('qemu-system-x86_64','qemu-system-x86')]:
 if not shutil.which(tool):packages.append(pkg)
qemu=shutil.which('qemu-system-x86_64')
if not qemu or 'sdl' not in subprocess.run([qemu,'-display','help'],capture_output=True,text=True).stdout.split():
 packages.append('qemu-system-gui')
try:firmware()
except RuntimeError:packages.append('ovmf')
if not packages:print('Everything needed is available. Run ./run.sh');sys.exit(0)
if not shutil.which('apt-get'):print('Install these packages using your system tools: '+', '.join(packages));sys.exit(1)
print('Missing packages: '+', '.join(packages))
print('This will install these system packages and their dependencies using sudo apt-get.')
if input('Install them now? [y/N] ').strip().lower() not in ('y','yes'):
 print('Nothing installed.');sys.exit(1)
subprocess.run(['sudo','apt-get','update'],check=True)
subprocess.run(['sudo','apt-get','install',*packages],check=True)
print('Setup finished. Run ./run.sh')
