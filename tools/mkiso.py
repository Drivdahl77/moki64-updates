#!/usr/bin/env python3
"""Makes a pretend CD for tests (0.84.2): mkiso.py OUT plain|joliet|ridge [movie]. Written apart from include/disc.hpp."""
import struct,sys,random
out,kind=sys.argv[1],sys.argv[2];movie='movie' in sys.argv
random.seed(9);song=bytes(random.randrange(256) for _ in range(150001))
tree={'Read me first.txt':b'Hello Joe, this file is on a disc.\r\n','Holiday Photos 2026':{'Moki in the snow.jpg':song[:70000],'Deep':{'Way down.txt':b'found me'}},'song.wav':song,'EMPTY.DAT':b''}
for i in range(120):tree['Holiday Photos 2026']['picture number %03d.txt'%i]=b'%d'%i      # a folder bigger than one sector
if movie:tree['VIDEO_TS']={'VIDEO_TS.IFO':b'DVDVIDEO-VMG'}
both=lambda v:struct.pack('<I',v)+struct.pack('>I',v)
b16=lambda v:struct.pack('<H',v)+struct.pack('>H',v)
data={};nxt=[40]
def place(b):
 at=nxt[0];nxt[0]+=max(1,(len(b)+2047)//2048);data[at]=b;return at
files={}
def put(t,p):
 for k,v in t.items():
  if isinstance(v,dict):put(v,p+(k,))
  else:files[p+(k,)]=(place(v) if v else 0,len(v))
put(tree,())
count=[0]
def short(k,d):
 count[0]+=1;s=''.join(c for c in k.upper().rsplit('.',1)[0] if c.isalnum())[:5]+'%03d'%count[0]
 return s if d else s+'.'+(k.upper().rsplit('.',1)[1][:3] if '.' in k else '')+';1'
def rec(name,lba,size,d,su=b''):
 r=bytes(1)+both(lba)+both(size)+bytes([126,12,24,14,45,10,0,2 if d else 0,0,0])+b16(1)+bytes([len(name)])+name+(b'' if len(name)%2 else b'\0')+su
 if len(r)%2==0:r+=b'\0'
 return bytes([len(r)+1])+r
def folders(mode):
 dirs=[];sizes={}
 def walk(t,p):
  dirs.append((p,t))
  for k,v in t.items():
   if isinstance(v,dict):walk(v,p+(k,))
 walk(tree,())
 def build(p,t,at):
  o=b'';cur=b''
  def add(r):
   nonlocal o,cur
   if len(cur)+len(r)>2048:o+=cur.ljust(2048,b'\0');cur=b''
   cur+=r
  me=at.get(p,(0,2048));up=at.get(p[:-1],(0,2048))
  add(rec(b'\0',*me,True,(b'SP\x07\x01\xbe\xef\0' if p==() else b'') if mode=='ridge' else b''));add(rec(b'\1',*up,True))
  for k,v in t.items():
   d=isinstance(v,dict);lba,size=at.get(p+(k,),(0,2048)) if d else files[p+(k,)]
   n=k.encode('utf-16be') if mode=='joliet' else short(k,d).encode()
   su=b''
   if mode=='ridge':e=k.encode();su=b'PX\x05\x01\0'+b'NM'+bytes([5+len(e),1,0])+e
   add(rec(n,lba,size,d,su))
  return o+cur.ljust(2048,b'\0')
 at={};c0=count[0]
 for p,t in dirs:at[p]=(0,len(build(p,t,{})))
 for p,t in dirs:at[p]=(nxt[0],at[p][1]);nxt[0]+=at[p][1]//2048
 count[0]=c0
 for p,t in dirs:data[at[p][0]]=build(p,t,at)
 return at[()]
def vd(t,root,esc=b''):
 v=bytearray(2048);v[0]=t;v[1:6]=b'CD001';v[6]=1;v[40:72]=(b'JOES DISC' if t==1 else 'JOES DISC'.encode('utf-16be')).ljust(32,b' ');v[88:88+len(esc)]=esc
 v[80:88]=both(nxt[0]);v[120:124]=b16(1);v[124:128]=b16(1);v[128:132]=b16(2048);v[156:190]=rec(b'\0',*root,True);return bytes(v)
r1=folders('ridge' if kind=='ridge' else 'plain');r2=folders('joliet') if kind=='joliet' else None
vds=[vd(1,r1)]+([vd(2,r2,b'%/E')] if r2 else [])+[bytes([255])+b'CD001\1'+bytes(2041)]
for i,v in enumerate(vds):data[16+i]=v
f=open(out,'wb');f.truncate(nxt[0]*2048)
for a,b in data.items():f.seek(a*2048);f.write(b)
print(kind,nxt[0],'sectors')
