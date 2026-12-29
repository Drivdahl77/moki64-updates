#!/usr/bin/env python3
"""A small SMB2 server for the host tests (0.48.0). Dialect 2.1, NTLMv2 (checked with hashlib/hmac, independent of the C++
code), optional required signing, a folder on disk as the share. Not a general server: just enough to exercise the client."""
import hashlib,hmac,os,socket,struct,sys,threading,time
def md4(data):
    def rol(x,n):return ((x<<n)|(x>>(32-n)))&0xffffffff
    msg=data+b'\x80';msg+=b'\0'*((56-len(msg))%64);msg+=struct.pack('<Q',len(data)*8)
    a,b,c,d=0x67452301,0xefcdab89,0x98badcfe,0x10325476
    for i in range(0,len(msg),64):
        X=struct.unpack('<16I',msg[i:i+64]);aa,bb,cc,dd=a,b,c,d
        for k in range(16):
            t=rol((a+((b&c)|((~b)&d))+X[k])&0xffffffff,[3,7,11,19][k%4]);a,b,c,d=d,t,b,c
        for k in range(16):
            idx=[0,4,8,12,1,5,9,13,2,6,10,14,3,7,11,15][k];t=rol((a+((b&c)|(b&d)|(c&d))+X[idx]+0x5a827999)&0xffffffff,[3,5,9,13][k%4]);a,b,c,d=d,t,b,c
        for k in range(16):
            idx=[0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15][k];t=rol((a+(b^c^d)+X[idx]+0x6ed9eba1)&0xffffffff,[3,9,11,15][k%4]);a,b,c,d=d,t,b,c
        a=(a+aa)&0xffffffff;b=(b+bb)&0xffffffff;c=(c+cc)&0xffffffff;d=(d+dd)&0xffffffff
    return struct.pack('<4I',a,b,c,d)
STATUS_OK=0;MORE=0xC0000016;LOGON_FAIL=0xC000006D;NOT_FOUND=0xC0000034;NO_MORE=0x80000006;EOF=0xC0000011;DENIED=0xC0000022;EXISTS=0xC0000035;BADSHARE=0xC00000CC
def ft(t):return int(t*10000000)+116444736000000000
class Server:
    def __init__(self,root,user,password,share="files",require_sign=False,port=0,host="127.0.0.1",chunks=True,delay=0,cut_after=0,full_after=0,no_dates=False):
        self.root,self.user,self.password,self.share,self.require_sign=root,user,password,share,require_sign
        self.sock=socket.socket();self.sock.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);self.sock.bind((host,port));self.sock.listen(4)
        self.no_dates=no_dates
        self.chunks,self.delay,self.cut_after,self.full_after=chunks,delay,cut_after,full_after;self.moved=self.copied=0   # 0.89.0: what a server may refuse, and bad luck
        self.port=self.sock.getsockname()[1];self.log=[];self.errors=[]
    def serve(self):
        threading.Thread(target=self._accept,daemon=True).start()
    def _accept(self):
        while True:
            try:c,_=self.sock.accept()
            except OSError:return
            threading.Thread(target=self._client,args=(c,),daemon=True).start()
    def _recvall(self,c,n):
        b=b''
        while len(b)<n:
            x=c.recv(n-len(b))
            if not x:return None
            b+=x
        return b
    def _client(self,c):
        st={'chal':os.urandom(8),'sess':0,'key':None,'tree':0,'files':{},'next':1,'auth':False,'dirstate':{}}
        try:
            while True:
                h=self._recvall(c,4)
                if not h:return
                n=(h[1]<<16)|(h[2]<<8)|h[3];m=self._recvall(c,n)
                if m is None:return
                if self.delay and struct.unpack_from('<H',m,12)[0] in (8,9,11):time.sleep(self.delay)
                r=self.handle(m,st)
                if self.cut_after and self.moved+self.copied>=self.cut_after:self.cut_after=0;return
                c.sendall(b'\0'+bytes([(len(r)>>16)&255,(len(r)>>8)&255,len(r)&255])+r)
        except Exception as e:
            self.errors.append(repr(e))
        finally:c.close()
    def hdr(self,req,status,cmd,tree=None,sess=None):
        flags=0x1
        return b'\xfeSMB'+struct.pack('<HHIHHIIQIIQ16s',64,1,status,cmd,16,flags,0,struct.unpack_from('<Q',req,24)[0],0,
              struct.unpack_from('<I',req,36)[0] if tree is None else tree,struct.unpack_from('<Q',req,40)[0] if sess is None else sess,b'\0'*16)
    def handle(self,m,st):
        cmd=struct.unpack_from('<H',m,12)[0];flags=struct.unpack_from('<I',m,16)[0];body=m[64:]
        self.log.append(cmd)
        if self.require_sign and st['auth'] and cmd not in (0,):
            if not flags&8:self.errors.append("unsigned request %d"%cmd);return self.hdr(m,0xC0000022,cmd)+struct.pack('<HH',9,0)
            mm=bytearray(m);sig=bytes(mm[48:64]);mm[48:64]=b'\0'*16
            exp=hmac.new(st['key'],bytes(mm),hashlib.sha256).digest()[:16]
            if exp!=sig:self.errors.append("bad signature on %d"%cmd);return self.hdr(m,0xC0000022,cmd)+struct.pack('<HH',9,0)
        if cmd==0:
            ndial=struct.unpack_from('<H',body,2)[0];dials=struct.unpack_from('<%dH'%ndial,body,36)
            if 0x0210 not in dials and 0x0202 not in dials:self.errors.append("no dialect");return self.hdr(m,0xC0000BBB,cmd)
            d=0x0210 if 0x0210 in dials else 0x0202
            sec=3 if self.require_sign else 1
            return self.hdr(m,0,0)+struct.pack('<HHHH16sIIIIQQHHI',65,sec,d,0,b'G'*16,0,65536,65536,65536,ft(time.time()),ft(time.time()),0,0,0)
        if cmd==1:
            tok=body[24:24+struct.unpack_from('<H',body,14)[0]]
            i=tok.find(b'NTLMSSP\0')
            if i<0:self.errors.append("no ntlm");return self.hdr(m,LOGON_FAIL,cmd)+struct.pack('<HHHH',9,0,0,0)
            ntlm=tok[i:];typ=struct.unpack_from('<I',ntlm,8)[0]
            if typ==1:
                info=b''.join(struct.pack('<HH',a,len(v))+v for a,v in ((2,'WG'.encode('utf-16le')),(1,'DELL'.encode('utf-16le')),(7,struct.pack('<Q',ft(time.time())))))+struct.pack('<HH',0,0)
                tn='DELL'.encode('utf-16le');off=56
                ch=b'NTLMSSP\0'+struct.pack('<IHHIIQ',2,len(tn),len(tn),off,0xe2898215,0)[:20]
                ch=b'NTLMSSP\0'+struct.pack('<I',2)+struct.pack('<HHI',len(tn),len(tn),56)+struct.pack('<I',0xe2898215)+st['chal']+b'\0'*8+struct.pack('<HHI',len(info),len(info),56+len(tn))+b'\0'*8+tn+info
                st['sess']=0x1122334455667788;st['info']=info
                # wrap in a SPNEGO negTokenResp
                def der(tag,b):
                    n=len(b);l=bytes([n]) if n<128 else (bytes([0x81,n]) if n<256 else bytes([0x82,n>>8,n&255]));return bytes([tag])+l+b
                spn=der(0xa1,der(0x30,der(0xa0,b'\x0a\x01\x01')+der(0xa2,der(0x04,ch))))
                return self.hdr(m,MORE,cmd,sess=st['sess'])+struct.pack('<HHHH',9,0,72,len(spn))+spn
            if typ==3:
                def fld(o):
                    l,_,off=struct.unpack_from('<HHI',ntlm,o);return ntlm[off:off+l]
                nt=fld(20);dom=fld(28).decode('utf-16le');usr=fld(36).decode('utf-16le')
                nth=md4(self.password.encode('utf-16le'))
                v2=hmac.new(nth,(usr.upper()+dom).encode('utf-16le'),hashlib.md5).digest()
                proof=hmac.new(v2,st['chal']+nt[16:],hashlib.md5).digest()
                if usr.lower()!=self.user.lower() or proof!=nt[:16]:
                    self.errors.append("logon rejected for %r"%usr);return self.hdr(m,LOGON_FAIL,cmd,sess=st['sess'])+struct.pack('<HHHH',9,0,0,0)
                # blob must carry the target info we sent, unchanged
                if st['info'] not in nt[16:]:self.errors.append("target info not echoed")
                st['key']=hmac.new(v2,proof,hashlib.md5).digest();st['auth']=True
                return self.hdr(m,0,cmd,sess=st['sess'])+struct.pack('<HHHH',9,0,0,0)
        if cmd==3:
            po,pl=struct.unpack_from('<HH',body,4);path=m[po:po+pl].decode('utf-16le')
            if path.split('\\')[-1].lower()!=self.share.lower():return self.hdr(m,BADSHARE,cmd)+struct.pack('<HH',9,0)
            st['tree']=7
            return self.hdr(m,0,cmd,tree=7)+struct.pack('<HBBIII',16,1,0,0,0,0x1f01ff)
        if cmd==5:
            access,attrs,share,disp,opts,no,nl=struct.unpack_from('<IIIIIHH',body,24)
            name=m[no:no+nl].decode('utf-16le').replace('\\','/');full=os.path.normpath(os.path.join(self.root,name))
            if not full.startswith(os.path.normpath(self.root)):return self.hdr(m,DENIED,cmd)+struct.pack('<HH',9,0)
            isdir=bool(opts&1) or (not opts&0x40 and os.path.isdir(full));delete=bool(opts&0x1000)
            if disp==1 and not os.path.exists(full):return self.hdr(m,NOT_FOUND,cmd)+struct.pack('<HH',9,0)
            if disp==2 and os.path.exists(full):return self.hdr(m,EXISTS,cmd)+struct.pack('<HH',9,0)
            if isdir:
                if disp in (2,3,5) and not os.path.exists(full):os.makedirs(full)
                if not os.path.isdir(full):return self.hdr(m,NOT_FOUND,cmd)+struct.pack('<HH',9,0)
            else:
                if disp in (2,3,5,4) :
                    if disp==5 or disp==4 or not os.path.exists(full):open(full,'wb').close()
                elif not os.path.isfile(full):return self.hdr(m,NOT_FOUND,cmd)+struct.pack('<HH',9,0)
            fid=st['next'];st['next']+=1;st['files'][fid]=(full,isdir,delete,access)
            sz=0 if isdir else os.path.getsize(full);t=ft(os.path.getmtime(full))
            fidb=struct.pack('<QQ',fid,fid)
            return self.hdr(m,0,cmd)+struct.pack('<HBBIQQQQQQII16sII',89,0,0,1,t,t,t,t,sz,sz,0x10 if isdir else 0x20,0,fidb,0,0)
        def getfile():
            fid=struct.unpack_from('<Q',body,16 if cmd in (8,9,17) else (8 if cmd==14 else 8))[0]
            return fid,st['files'].get(fid)
        if cmd==14:
            fid,f=getfile()
            if not f:return self.hdr(m,0xC0000008,cmd)+struct.pack('<HH',9,0)
            restart=body[3]&1
            if restart or fid not in st['dirstate']:
                st['dirstate'][fid]=sorted(os.listdir(f[0]))+['.','..'][::-1]
            names=st['dirstate'][fid]
            if not names:return self.hdr(m,NO_MORE,cmd)+struct.pack('<HH',9,0)
            out=b'';ents=[]
            while names:
                nme=names[0];p=os.path.join(f[0],nme)
                nb=nme.encode('utf-16le');isd=os.path.isdir(p);sz=0 if isd else os.path.getsize(p);t=ft(os.path.getmtime(p))
                e=struct.pack('<IIQQQQQQII',0,0,t,t,t,t,sz,sz,0x10 if isd else 0x20,len(nb))+nb
                if len(out)+len(e)+8>2000 and out:break
                names.pop(0);ents.append(e)
            res=b''
            for i,e in enumerate(ents):
                e=e+b'\0'*((8-len(e)%8)%8) if i<len(ents)-1 else e
                if i<len(ents)-1:e=struct.pack('<I',len(e))+e[4:]
                res+=e
            return self.hdr(m,0,cmd)+struct.pack('<HHI',9,72,len(res))+res
        if cmd==8:
            ln,off=struct.unpack_from('<IQ',body,4);fid,f=getfile()
            if not f:return self.hdr(m,0xC0000008,cmd)+struct.pack('<HH',9,0)
            with open(f[0],'rb') as fh:
                fh.seek(off);data=fh.read(ln);self.moved+=len(data)
            if not data:return self.hdr(m,EOF,cmd)+struct.pack('<HH',9,0)
            return self.hdr(m,0,cmd)+struct.pack('<HBBIII',17,80,0,len(data),0,0)+data
        if cmd==9:
            do,ln,off=struct.unpack_from('<HIQ',body,2);fid,f=getfile()
            data=m[do:do+ln];self.moved+=ln
            if self.full_after and off+ln>self.full_after:return self.hdr(m,0xC000007F,cmd)+struct.pack('<HH',9,0)
            with open(f[0],'r+b') as fh:
                fh.seek(off);fh.write(data)
            return self.hdr(m,0,cmd)+struct.pack('<HHIIHH',17,0,len(data),0,0,0)
        if cmd==6:
            fid,f=getfile()
            if f and f[2]:
                try:
                    (os.rmdir if f[1] else os.remove)(f[0])
                except OSError:pass
            st['files'].pop(fid,None)
            return self.hdr(m,0,cmd)+struct.pack('<HHI',60,0,0)+b'\0'*52
        bad=lambda st_:self.hdr(m,st_,cmd)+struct.pack('<HH',9,0)
        if cmd==17:                                                      # a new name (FileRenameInformation), as strict as Samba
            fid,f=getfile();size,typ,cls,ln,off=struct.unpack_from('<HBBIH',body,0)
            if not f:return bad(0xC0000008)
            if cls==4:                                                   # dates (FileBasicInformation)
                if size!=33 or typ!=1 or off!=96 or ln!=40:self.errors.append("strange dates");return bad(0xC000000D)
                if not f[3]&0x100:self.errors.append("dates without the right");return bad(DENIED)
                cr,ac,wr,ch,at,_=struct.unpack_from('<QQQQII',m,off)
                if cr or ac or ch or at:self.errors.append("more than the date of the change")
                if wr and not self.no_dates:os.utime(f[0],ns=(wr*100-11644473600*10**9,)*2)
                return self.hdr(m,0,cmd)+struct.pack('<H',2)
            if size!=33 or typ!=1 or cls!=10 or off!=96 or ln<24:self.errors.append("strange rename");return bad(0xC000000D)
            if not f[3]&0x10000:return bad(DENIED)
            replace=m[off];nl=struct.unpack_from('<I',m,off+16)[0];name=m[off+20:off+20+nl].decode('utf-16le')
            if name.startswith('\\') or not name or 20+nl>max(ln,24):self.errors.append("strange name %r"%name);return bad(0xC0000033)
            to=os.path.normpath(os.path.join(self.root,name.replace('\\','/')))
            if not os.path.isdir(os.path.dirname(to)):return bad(0xC000003A)
            low=[x for x in os.listdir(os.path.dirname(to)) if x.lower()==os.path.basename(to).lower()]
            if low and os.path.join(os.path.dirname(to),low[0])!=f[0] and not replace:return bad(EXISTS)
            os.rename(f[0],to);st['files'][fid]=(to,)+f[1:]
            return self.hdr(m,0,cmd)+struct.pack('<H',2)
        if cmd==11:                                                      # the server copies
            size,_,code=struct.unpack_from('<HHI',body,0);fid,f=getfile();io,ic,_,_,_,mo,fl=struct.unpack_from('<IIIIIII',body,24)
            if not f:return bad(0xC0000008)
            if size!=57 or fl!=1:self.errors.append("strange ioctl")
            if not self.chunks:return bad(0xC0000010)
            def ok(out):return self.hdr(m,0,cmd)+struct.pack('<HHIQQIIIIII',49,0,code,fid,fid,112,0,112,len(out),0,0)+out
            if code==0x140078:
                if mo<32:return bad(0xC000000D)
                return ok(struct.pack('<QQQ',fid,77,0)+b'\0'*8)
            if code==0x1440F2:
                key,n77,_=struct.unpack_from('<QQQ',m,io);cnt=struct.unpack_from('<I',m,io+24)[0];src=st['files'].get(key)
                if n77!=77 or not src:return bad(NOT_FOUND)
                if not f[3]&1 or not f[3]&2 or not src[3]&1:return bad(DENIED)
                if ic!=32+24*cnt or cnt>16:self.errors.append("strange chunks");return bad(0xC000000D)
                total=0
                for i in range(cnt):
                    so,to,l=struct.unpack_from('<QQI',m,io+32+24*i)
                    if l>1<<20 or not l:return bad(0xC000000D)
                    with open(src[0],'rb') as a:a.seek(so);data=a.read(l)
                    if len(data)!=l:return bad(0xC000000D)
                    if self.full_after and to+l>self.full_after:return bad(0xC000007F)
                    with open(f[0],'r+b') as b:b.seek(to);b.write(data)
                    total+=l
                self.copied+=total
                return ok(struct.pack('<III',cnt,0,total))
            return bad(0xC0000010)
        if cmd in (2,4):
            return self.hdr(m,0,cmd)+struct.pack('<HH',4,0)
        self.errors.append("unknown command %d"%cmd);return self.hdr(m,0xC00000BB,cmd)+struct.pack('<HH',9,0)
if __name__=='__main__':
    root,user,pw,port=sys.argv[1],sys.argv[2],sys.argv[3],int(sys.argv[4]);req=len(sys.argv)>5 and sys.argv[5]=='sign'
    s=Server(root,user,pw,require_sign=req,port=port);s.serve();print("ready",s.port,flush=True)
    while True:time.sleep(1)
