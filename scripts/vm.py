from pathlib import Path
import os,shutil
ROOT=Path(__file__).resolve().parents[1]
def firmware():
 hint=os.environ.get('OVMF_CODE')
 paths=[hint] if hint else ['/usr/share/OVMF/OVMF_CODE_4M.fd','/usr/share/OVMF/OVMF_CODE.fd','/usr/share/edk2/ovmf/OVMF_CODE.fd','/usr/share/qemu/OVMF.fd']
 for p in paths:
  if p and Path(p).is_file():return p
 raise RuntimeError('UEFI firmware missing. Install package ovmf with ./setup.sh, or set OVMF_CODE.')
def home_network():
 """This computer's own address on its home network, as 'a.b.c.d/prefix' (from the
 interface that has the default route), or None. MOKI 64's NETSCAN and My Network scan
 that network; QEMU hands it over with -fw_cfg (0.22.0)."""
 import socket,struct,fcntl
 try:
  iface=None
  for line in open('/proc/net/route').read().splitlines()[1:]:
   f=line.split()
   if len(f)>7 and f[1]=='00000000' and f[7]=='00000000':iface=f[0];break
  if not iface:return None
  s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
  req=struct.pack('256s',iface.encode()[:15])
  addr=socket.inet_ntoa(fcntl.ioctl(s.fileno(),0x8915,req)[20:24])      # SIOCGIFADDR
  mask=socket.inet_ntoa(fcntl.ioctl(s.fileno(),0x891b,req)[20:24])      # SIOCGIFNETMASK
  s.close()
  prefix=bin(struct.unpack('!I',socket.inet_aton(mask))[0]).count('1')
  return f'{addr}/{prefix}' if 8<=prefix<=30 else None
 except OSError:
  return None
def network():
 # 0.20.0: an Intel e1000 card on QEMU's built-in "user" network (10.0.2.x, with DHCP and DNS
 # from QEMU, and the internet through the host). MOKIE64_NET=none turns it off.
 mode=os.environ.get('MOKIE64_NET','user')
 if mode=='none':return ['-net','none']
 if mode!='user':raise RuntimeError('MOKIE64_NET must be user or none.')
 args=['-nic','user,model=e1000']
 lan=home_network()
 if lan:args+=['-fw_cfg',f'name=opt/moki/lan,string={lan}']
 return args
def command(iso,disk=None,fail_writes=False):
 q=shutil.which('qemu-system-x86_64')
 if not q:raise RuntimeError('QEMU missing. Install package qemu-system-x86 with ./setup.sh.')
 cache=os.environ.get('MOKIE64_CACHE','writethrough')
 if cache not in ('writethrough','writeback'):raise RuntimeError('MOKIE64_CACHE must be writethrough or writeback.')
 # 0.27.0: KVM (the processor's own virtualisation) when this computer allows it: much faster than
 # QEMU's software CPU (tcg). MOKIE64_ACCEL=tcg turns it off.
 accel=os.environ.get('MOKIE64_ACCEL') or ('kvm' if os.access('/dev/kvm',os.R_OK|os.W_OK) else 'tcg')
 if accel=='tcg' and not os.environ.get('MOKIE64_ACCEL'):
  # 0.29.4: say so - without KVM, QEMU imitates the processor in software and everything is
  # many times slower (sound stutters, Mastering crawls), however fast the computer is.
  if not os.path.exists('/dev/kvm'):
   why='this computer has no /dev/kvm: turn on virtualization (Intel VT-x or AMD-V, sometimes called SVM) in the BIOS/UEFI setup'
  else:
   why=f'you are not allowed to use /dev/kvm. Fix it once with:  sudo usermod -aG kvm {os.environ.get("USER","$USER")}  then log out and back in (or restart)'
  print('*'*78+'\nSLOW MODE: MOKI 64 is running WITHOUT KVM, so it will be many times slower.\nWhy: '+why+'.\n'+'*'*78,flush=True)
 if accel not in ('tcg','kvm'):raise RuntimeError('MOKIE64_ACCEL must be tcg or kvm.')
 if accel=='kvm' and not os.access('/dev/kvm',os.R_OK|os.W_OK):raise RuntimeError('KVM unavailable. Use ./diagnose.sh for TCG.')
 args=[q,'-machine','q35','-accel',accel,'-cpu','qemu64','-m',os.environ.get('JOE64_RAM','2048'),'-smp','2','-drive',f'if=pflash,format=raw,readonly=on,file={firmware()}','-cdrom',str(iso),'-boot','d',*network(),'-no-reboot']

 if disk is not None:
  path=str(Path(disk).resolve()).replace(',',',,')
  if fail_writes:path='blkdebug:'+str(ROOT/'build/write-error.conf')+':'+path
  args += ['-device' ,'isa-ide,id=mokie-ide','-drive',f'if=none,id=mokie-data,format=raw,cache={cache},file={path}','-device','ide-hd,drive=mokie-data,bus=mokie-ide.0,unit=0']
 return args
