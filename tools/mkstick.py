#!/usr/bin/env python3
"""Makes a pretend thumb drive for tests (0.84.0): mkstick.py OUT GIGABYTES KIND [SECTORS-PER-CLUSTER [FILE...]]
KIND: mbr, gpt, plain (no partition table), exfat, ntfs, fat16, empty. The file is sparse. It holds HELLO.TXT, SONG.WAV (3 MB) and PHOTOS\\ONE.JPG."""
import struct,sys,zlib,random
out,gb,kind=sys.argv[1],float(sys.argv[2]),sys.argv[3];spc=int(sys.argv[4]) if len(sys.argv)>4 else 32
total=int(gb*2**30)//512;f=open(out,'wb');f.truncate(total*512)
def put(at,b):f.seek(at*512);f.write(b)
if kind=='empty':sys.exit()
start=0 if kind=='plain' else 2048;n=total-start-(2048 if kind=='gpt' else 0)
if kind=='gpt':
 m=bytearray(512);m[446:462]=bytes([0,0,2,0,0xee,255,255,255])+struct.pack('<II',1,min(total-1,0xffffffff));m[510:]=b'\x55\xaa';put(0,m)
 import uuid
 basic=uuid.UUID('EBD0A0A2-B9E5-4433-87C0-68B6B72699C7').bytes_le;esp=uuid.UUID('C12A7328-F81F-11D2-BA4B-00A0C93EC93B').bytes_le
 ent=esp+bytes(range(16))+struct.pack('<QQQ',64,2047,0)+'EFI'.encode('utf-16le').ljust(72,b'\0')
 ent+=basic+bytes(range(1,17))+struct.pack('<QQQ',start,start+n-1,0)+'FILES'.encode('utf-16le').ljust(72,b'\0');ent=ent.ljust(16384,b'\0');put(2,ent)
 h=struct.pack('<8sIIIIQQQQ16sQIII',b'EFI PART',0x10000,92,0,0,1,total-1,34,total-34,bytes(16),2,128,128,zlib.crc32(ent));h=h[:16]+struct.pack('<I',zlib.crc32(h))+h[20:];put(1,h)
elif kind!='plain':
 m=bytearray(512);t={'mbr':0x0c,'exfat':7,'ntfs':7,'fat16':6}[kind];m[446:462]=bytes([0,32,33,0,t,255,255,255])+struct.pack('<II',start,n);m[510:]=b'\x55\xaa';put(0,m)
if kind in('exfat','ntfs','fat16'):
 v=bytearray(512);v[0:3]=b'\xeb\x76\x90';v[3:11]={'exfat':b'EXFAT   ','ntfs':b'NTFS    ','fat16':b'MSDOS5.0'}[kind];v[510:]=b'\x55\xaa'
 if kind=='fat16':v[17]=2;v[54:62]=b'FAT16   '
 put(start,v);sys.exit()
res=32;fat=((n-res)//spc+2)*4//512+1;clusters=(n-res-2*fat)//spc
b=bytearray(512);b[0:3]=b'\xeb\x58\x90';b[3:11]=b'MSDOS5.0'
struct.pack_into('<HBHBHHBHHHII',b,11,512,spc,res,2,0,0,0xf8,0,63,255,start,n);struct.pack_into('<IHHIHH',b,36,fat,0,0,2,1,6)
b[64]=0x80;b[66]=0x29;b[67:71]=b'JOE1';b[71:82]=b'JOES STICK ';b[82:90]=b'FAT32   ';b[510:]=b'\x55\xaa'
F=[0x0ffffff8,0x0fffffff];data=[]
def chain(d,first=None):
 c=max(1,(len(d)+spc*512-1)//(spc*512));at=len(F);F.extend(range(at+1,at+c));F.append(0x0fffffff);data.append((at,d));return at
def ent(nm,attr,cl,size):
 a,_,e=nm.partition('.') if nm[0]!='.' else (nm,'','');return a.ljust(8).encode()+e.ljust(3).encode()+bytes([attr,0,0])+struct.pack('<HHHHHHHI',0,0,0x5d98,cl>>16,0x6000,0x5d98,cl&65535,size)
F.append(0x0fffffff)                                         # the root folder is cluster 2
random.seed(5);hello=b'Hello Joe, this file was on the thumb drive.\r\n';song=bytes(random.randrange(256) for _ in range(3000000))
h=chain(hello);s=chain(song);pic=chain(song[:70000]);ph=len(F)
folder=ent('.',0x10,ph,0)+ent('..',0x10,0,0)+ent('ONE.JPG',0x20,pic,70000);chain(folder)
root=ent('JOES STICK'.ljust(8)[:8],8,0,0);root=b'JOES STICK '+root[11:]+ent('HELLO.TXT',0x20,h,len(hello))+ent('SONG.WAV',0x20,s,len(song))+ent('PHOTOS',0x10,ph,0)
import os
for x in sys.argv[5:]:                                       # more files (names of 8.3 letters)
 d=open(x,'rb').read();root+=ent(os.path.basename(x).upper(),0x20,chain(d),len(d))
i=bytearray(512);i[0:4]=b'RRaA';i[484:488]=b'rrAa';struct.pack_into('<II',i,488,clusters-(len(F)-2),len(F));i[510:]=b'\x55\xaa'
for at in(0,6):put(start+at,b);put(start+at+1,i)
fb=struct.pack('<%dI'%len(F),*F)
for k in(0,1):put(start+res+k*fat,fb)
base=start+res+2*fat
put(base,root)
for c,d in data:put(base+(c-2)*spc,d)
print(kind,'clusters',clusters)
