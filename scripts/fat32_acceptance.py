"""Real Linux-created FAT32 fixtures and bounded malformed-input tests."""
from pathlib import Path
import subprocess,struct,shutil,hashlib
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build/fat32';out.mkdir(parents=True,exist_ok=True)
def run(*a):subprocess.run(list(map(str,a)),check=True)
image=out/'exchange.img'
with image.open('wb') as f:f.truncate(128*1024*1024)
run('mkfs.fat','-F','32',image)
text=out/'text';text.write_text('MOKIE exchange test\n');empty=out/'empty';empty.write_bytes(b'');binary=out/'binary';binary.write_bytes(bytes(i*71%256 for i in range(17013)))
run('mmd','-i',image,'::DOCS');run('mcopy','-i',image,text,'::DOCS/Long file name.txt');run('mcopy','-i',image,empty,'::EMPTY.TXT');run('mcopy','-i',image,binary,'::BINARY.BIN')
run('g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),ROOT/'tests/fat32.cpp','-o',out/'reader')
run(out/'reader',image,'good')
original=image.read_bytes();b=original[:512];reserved=struct.unpack_from('<H',b,14)[0];fat=struct.unpack_from('<I',b,36)[0];spc=b[13];data=reserved+b[16]*fat;root=struct.unpack_from('<I',b,44)[0]
rootpos=(data+(root-2)*spc)*512
binary_entry=next(i for i in range(rootpos,rootpos+512,32) if original[i:i+11]==b'BINARY  BIN');cluster=struct.unpack_from('<H',original,binary_entry+26)[0]|struct.unpack_from('<H',original,binary_entry+20)[0]<<16
# Relocate the binary file to alternating free clusters to prove fragmented reads.
fragmented=bytearray(original);chain=[];c=cluster
while c<0xffffff8:
 chain.append(c);c=struct.unpack_from('<I',original,reserved*512+c*4)[0]&0xfffffff
new=[1000+i*3 for i in range(len(chain))]
for i,(old,c) in enumerate(zip(chain,new)):
 fragmented[(data+(c-2)*spc)*512:(data+(c-1)*spc)*512]=original[(data+(old-2)*spc)*512:(data+(old-1)*spc)*512]
 for copy in range(b[16]):
  struct.pack_into('<I',fragmented,(reserved+copy*fat)*512+old*4,0)
  struct.pack_into('<I',fragmented,(reserved+copy*fat)*512+c*4,new[i+1] if i+1<len(new) else 0xfffffff)
struct.pack_into('<H',fragmented,binary_entry+26,new[0]&65535);struct.pack_into('<H',fragmented,binary_entry+20,new[0]>>16)
frag=out/'fragmented.img';frag.write_bytes(fragmented);run('fsck.fat','-n',frag);run(out/'reader',frag,'good')
# MBR wrapped FAT32 partition; same reader, no host mounts.
mbr=bytearray(512);mbr[510:]=b'\x55\xaa';mbr[450]=12;struct.pack_into('<II',mbr,454,2048,len(original)//512)
part=out/'partition.img'
with part.open('wb') as f:f.write(mbr);f.truncate(2048*512);f.seek(2048*512);f.write(original)
run(out/'reader',part,'good')
cases=[]
def case(name,change,mode='reject'):
 content=bytearray(original);change(content);p=out/(name+'.img');p.write_bytes(content);before=hashlib.sha256(content).digest();run(out/'reader',p,mode);assert hashlib.sha256(p.read_bytes()).digest()==before;cases.append(name)
case('bad-bpb',lambda x:struct.pack_into('<H',x,11,4096))
case('bad-fsinfo',lambda x:struct.pack_into('<I',x,512,0))
case('truncated',lambda x:x.__delitem__(slice(4096,None)))
case('unsupported',lambda x:x.__setitem__(510,0))
def chainchange(x,value):
 for i in range(b[16]):struct.pack_into('<I',x,(reserved+i*fat)*512+cluster*4,value)
case('loop',lambda x:chainchange(x,cluster),'badchain')
case('bad-cluster',lambda x:chainchange(x,0xffffff7),'badchain')
case('short-chain',lambda x:chainchange(x,0xfffffff),'badchain')
case('out-of-range',lambda x:chainchange(x,0xfffffef),'badchain')
# LFN checksum corruption falls back to the safe short alias.
lfn=next(i for i in range((data+spc)*512,(data+2*spc)*512,32) if original[i+11]==15)
bad=bytearray(original);bad[lfn+13]^=1;p=out/'invalid-lfn.img';p.write_bytes(bad)
run(out/'reader',p,'invalidlfn')
def bad_directory(x):
 for i in range(rootpos,rootpos+spc*512,32):x[i:i+32]=bytes([0xe5])+bytes(31)
 for i in range(b[16]):struct.pack_into('<I',x,(reserved+i*fat)*512+root*4,root)
case('directory-loop',bad_directory,'baddir')
assert image.read_bytes()==original
print('PASS Linux mkfs.fat/mtools fixture, fragmented chain, MBR partition, malformed cases:',', '.join(cases))
