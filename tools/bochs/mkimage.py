"""Makes a BIOS-bootable disk (MBR, one FAT16 partition, Limine) holding a MOKI kernel. No extra tools needed.
   python3 mkimage.py kernel.elf limine_dir out.img [cmdline] [WxH]"""
import struct,sys,subprocess
from pathlib import Path
kernel,lim,out=Path(sys.argv[1]),Path(sys.argv[2]),Path(sys.argv[3])
cmd=sys.argv[4] if len(sys.argv)>4 else '';res=sys.argv[5] if len(sys.argv)>5 else '1024x768'
conf='timeout: 0\n/MOKI\n    protocol: limine\n    path: boot():/kernel.elf\n'+(f'    cmdline: {cmd}\n' if cmd else '')+f'    resolution: {res}x32\n'
files=[('limine.conf',conf.encode()),('kernel.elf',kernel.read_bytes()),('limine-bios.sys',(lim/'limine-bios.sys').read_bytes())]
CYL,HEADS,SPT=130,16,63;total=CYL*HEADS*SPT;start=2048;n=total-start;spc=4;res_s=1;root=512;fat=256
data=start+res_s+2*fat+root*32//512
img=bytearray(total*512)
b=bytearray(512);b[0:3]=b'\xeb\x3c\x90';b[3:11]=b'MOKI    '
struct.pack_into('<HBHBHHBHHHII',b,11,512,spc,res_s,2,root,0,0xf8,fat,SPT,HEADS,start,n);b[36]=0x80;b[38]=0x29;b[39:43]=b'MOKI';b[43:54]=b'MOKI       ';b[54:62]=b'FAT16   ';b[510:512]=b'\x55\xaa'
img[start*512:start*512+512]=b
F=[0xfff8,0xffff];dirb=bytearray();clus=2
def short(nm,i):
 a,e=nm.upper().rsplit('.',1);a=a.replace('-','')
 return ((a[:6]+'~'+str(i)) if len(a)>8 or len(e)>3 else a).ljust(8)[:8].encode()+e[:3].ljust(3).encode()
for i,(nm,d) in enumerate(files,1):
 cnt=max(1,(len(d)+spc*512-1)//(spc*512));first=clus
 for k in range(cnt):F.append(first+k+1 if k+1<cnt else 0xffff)
 at=(data+(first-2)*spc)*512;img[at:at+len(d)]=d;clus+=cnt
 s=short(nm,i);ck=0
 for c in s:ck=(((ck&1)<<7)+(ck>>1)+c)&255
 u=nm.encode('utf-16le')+b'\0\0';m=(len(nm)+12)//13;u=u.ljust(m*26,b'\xff')[:m*26]
 for k in range(m,0,-1):
  p=u[(k-1)*26:k*26];dirb+=bytes([k|(0x40 if k==m else 0)])+p[:10]+b'\x0f\0'+bytes([ck])+p[10:22]+b'\0\0'+p[22:26]
 dirb+=s+struct.pack('<BBBHHHHHHHI',0x20,0,0,0,0,0,0,0,0x5a21,first,len(d))
fb=struct.pack(f'<{len(F)}H',*F)
for c in range(2):o=(start+res_s+c*fat)*512;img[o:o+len(fb)]=fb
o=(start+res_s+2*fat)*512;img[o:o+len(dirb)]=dirb
struct.pack_into('<BBBBBBBBII',img,446,0x80,1,1,0,0x0e,0xfe,0xff,0xff,start,n);img[510:512]=b'\x55\xaa'
out.write_bytes(img)
tool=lim/'limine-tool'
if not tool.exists():subprocess.run(['gcc','-O2','-o',str(tool),str(lim/'limine.c')],check=True)
subprocess.run([str(tool),'bios-install',str(out)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
# A boot floppy that starts the second hard disk (MOKI expects its own data disk to be the first one).
code=bytes.fromhex('fa31c08ed88ec08ed0bc007cfbbe007cbf0006b90001f3a5ea1e060000'.replace('ea1e060000','ea1d060000'))
assert len(code)==0x1d,len(code)
code+=bytes.fromhex('b80102bb007cb90100ba8100cd13b281ea007c0000')
f=bytearray(1474560);f[:len(code)]=code;f[510:512]=b'\x55\xaa';out.with_suffix('.flp').write_bytes(f)
