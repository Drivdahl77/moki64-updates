#!/usr/bin/env python3
# Independent authenticator (Python hashlib + cryptography) vs kernel/wpa_eapol.inc. Usage: python3 tests/wpa_check.py ./wpa_hs
import hashlib,hmac,os,subprocess,sys,struct
from cryptography.hazmat.primitives.keywrap import aes_key_wrap
def prf(k,label,data,n):
    r=b'';i=0
    while len(r)<n: r+=hmac.new(k,label+b'\0'+data+bytes([i]),hashlib.sha1).digest();i+=1
    return r[:n]
def frame(ki,keylen,replay,nonce,keydata,ver=1,mic_key=None):
    body=bytes([2])+struct.pack('>HH',ki,keylen)+struct.pack('>Q',replay)+nonce+bytes(16)+bytes(8)+bytes(8)+bytes(16)+struct.pack('>H',len(keydata))+keydata
    f=bytes([ver,3])+struct.pack('>H',len(body))+body
    if mic_key: f=f[:81]+hmac.new(mic_key,f,hashlib.sha1).digest()[:16]+f[97:]
    return f
def run(exe,seed):
    r=lambda n,s:hashlib.sha256(bytes([seed])+s).digest()[:n]
    pmk=hashlib.pbkdf2_hmac('sha1',b'pass%d'%seed,b'Net%d '%seed,4096,32)
    aa=r(6,b'aa');spa=r(6,b'sp');an=r(32,b'an');sn=r(32,b'sn');rsn=bytes.fromhex('30140100000fac040100000fac040100000fac028000')
    d=min(aa,spa)+max(aa,spa)+min(an,sn)+max(an,sn)
    ptk=prf(pmk,b'Pairwise key expansion',d,48);kck,kek=ptk[:16],ptk[16:32]
    gtk=r(16,b'gtk');keyid=seed&3
    m1=frame(0x008a,16,5+seed,an,b'')
    kde=bytes([0xdd,6+len(gtk),0,0x0f,0xac,1,keyid,0])+gtk
    pt=rsn+kde; pt+=bytes([0xdd])+bytes((8-(len(pt)+1)%8)%8) if (len(pt)%8) else b''
    while len(pt)%8: pt+=b'\0'
    wrapped=aes_key_wrap(kek,pt)
    m3=frame(0x13ca,16,6+seed,an,wrapped,mic_key=kck)
    inp='\n'.join(x.hex() for x in (pmk,aa,spa,sn,rsn,m1,m3))+'\n'
    out=dict(l.split('=',1) for l in subprocess.run([exe],input=inp,capture_output=True,text=True,check=True).stdout.split('\n') if '=' in l)
    m2=bytes.fromhex(out['msg2']);m4=bytes.fromhex(out['msg4'])
    assert len(m2)==99+len(rsn),'msg2 length'
    assert m2[5:7]==bytes.fromhex('010a') and m2[17:49]==sn and m2[99:]==rsn and m2[9:17]==m1[9:17]
    assert m2[81:97]==hmac.new(kck,m2[:81]+bytes(16)+m2[97:],hashlib.sha1).digest()[:16],'msg2 MIC'
    assert len(m4)==99 and m4[5:7]==bytes.fromhex('030a') and m4[9:17]==m3[9:17]
    assert m4[81:97]==hmac.new(kck,m4[:81]+bytes(16)+m4[97:],hashlib.sha1).digest()[:16],'msg4 MIC'
    assert bytes.fromhex(out['gtk'])==gtk and int(out['gtk_idx'])==keyid,'gtk'
    assert bytes.fromhex(out['ptk'])==ptk,'ptk'
    # tampered message 3 must be refused (bad MIC, then replayed counter)
    bad=bytearray(m3);bad[100]^=1
    inp2='\n'.join(x.hex() for x in (pmk,aa,spa,sn,rsn,m1,bytes(bad))) +'\n'
    o2=subprocess.run([exe],input=inp2,capture_output=True,text=True,check=True).stdout
    assert 'msg4=\n' in o2,'tampered msg3 accepted'
    inp3='\n'.join(x.hex() for x in (pmk,aa,spa,sn,rsn,frame(0x008a,16,9,an,b''),frame(0x13ca,16,9,an,wrapped,mic_key=kck)))+'\n'
    o3=subprocess.run([exe],input=inp3,capture_output=True,text=True,check=True).stdout
    assert 'msg4=\n' in o3,'replayed counter accepted'
for s in range(8): run(sys.argv[1],s)
print('WPA handshake tests passed: 8 handshakes, each with MIC, key unwrap, tamper and replay checks')
