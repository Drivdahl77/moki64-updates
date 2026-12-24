# Runs include/ssh2.hpp (build/ssh2-test) against OpenSSH's own server: SSHD=path of sshd. The login needs a user on this computer with a
# password: TESTUSER and TESTPASS (test-ssh2.sh says how). Without SSHD only the signatures and check numbers are tested.
import subprocess,sys,os,random,tempfile,time,socket,hashlib,base64,threading
exe=os.path.abspath(sys.argv[1]);rng=random.Random(7);checks=0;bad=0
def ok(c,w):
    global checks,bad
    checks+=1
    if not c:bad+=1;print('FAILED:',w,flush=True)
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives.poly1305 import Poly1305
from cryptography.hazmat.primitives.serialization import Encoding,PublicFormat
L=2**252+27742317777372353535851937790883648493
lines=[];want=''
def h(b):return b.hex() or '-'
for i in range(300):
    k=Ed25519PrivateKey.from_private_bytes(rng.randbytes(32));p=k.public_key().public_bytes(Encoding.Raw,PublicFormat.Raw);m=rng.randbytes(rng.randrange(0,200));s=k.sign(m)
    lines.append((p,m,s));want+='1'
    f=bytearray(s);f[rng.randrange(64)]^=1<<rng.randrange(8);lines.append((p,m,bytes(f)));want+='0'
    f=bytearray(p);f[rng.randrange(32)]^=1<<rng.randrange(8);lines.append((bytes(f),m,s));want+='0'
    lines.append((p,m+b'x',s));want+='0'
    t=int.from_bytes(s[32:],'little')+L                                        # the same signature written another way: must be refused
    if t<2**256:lines.append((p,m,s[:32]+t.to_bytes(32,'little')));want+='0'
r=subprocess.run([exe,'sig'],input='\n'.join(f'{h(a)} {h(b)} {h(c)}' for a,b,c in lines),capture_output=True,text=True)
ok(r.stdout.strip()==want,('signatures',r.stderr[:300]))
checks+=len(want)
v=[(rng.randbytes(32),rng.randbytes(rng.randrange(0,300))) for _ in range(500)]
v+=[(bytes([2])+bytes(31),b'\xff'*16),(bytes([2])+bytes(15)+b'\xff'*16,bytes([2])+bytes(15)),(bytes([1])+bytes(31),b'\xff'*16+b'\xf0'+b'\xff'*15+b'\x11'+bytes(15)),(bytes([1])+bytes(31),b'\xff'*16+b'\xfb'+b'\xfe'*15+b'\x01'*16),(bytes([2])+bytes(31),b'\xfd'+b'\xff'*15),(b'\xff'*32,b'\xff'*256)]
r=subprocess.run([exe,'poly'],input='\n'.join(f'{h(a)} {h(b)}' for a,b in v),capture_output=True,text=True)
def tag(k,m):p=Poly1305(k);p.update(m);return p.finalize().hex()
ok(r.stdout.split()==[tag(a,b) for a,b in v],'poly1305');checks+=len(v)
def done():
    print('SSH tests','FAILED' if bad else 'passed',checks,'checks');sys.exit(bool(bad))
sshd=os.environ.get('SSHD')
if not sshd:print('(no SSHD: the login was not tested)');done()
user,word=os.environ['TESTUSER'],os.environ['TESTPASS'];d=tempfile.mkdtemp();keygen=os.path.join(os.path.dirname(sshd),'ssh-keygen')
for t in('ed25519','rsa'):subprocess.run([keygen,'-q','-t',t,'-N','','-f',d+'/'+t],check=True)
blob=base64.b64decode(open(d+'/ed25519.pub').read().split()[1]);good=hashlib.sha256(blob).hexdigest()
def free():
    with socket.create_server(('127.0.0.1',0)) as l:return l.getsockname()[1]
class Server:
    def __init__(s,*more,key='ed25519'):
        s.port=free();s.log=open(d+'/log','ab')
        a=[sshd,'-D','-e','-f','/dev/null',*[x for m in more for x in('-o',m)],'-p',str(s.port),'-h',d+'/'+key,'-o','ListenAddress=127.0.0.1','-o','PidFile=none','-o','PasswordAuthentication=yes','-o','MaxStartups=500','-o','PerSourcePenalties=no','-o','SshdSessionPath='+os.path.join(os.path.dirname(sshd),'sshd-session')]
        s.p=subprocess.Popen(a,stdout=s.log,stderr=s.log)
        for _ in range(100):
            try:socket.create_connection(('127.0.0.1',s.port),1).close();break
            except OSError:time.sleep(.05)
    def run(s,command,word=word,chunk=65536,flip=-1,hash='',typed=None,user=user):
        r=subprocess.run([exe,'run',str(s.port),user,word,command,str(chunk),str(flip),hash],input=typed or b'',capture_output=True,timeout=90)
        if b'runtime error' in r.stderr or b'Sanitizer' in r.stderr:print(r.stderr.decode()[:2000]);ok(False,'sanitizer')
        e=r.stderr.decode().split();return r.stdout,(e+['?']*11)[:10]
    def stop(s):s.p.terminate();s.p.wait()
s=Server()
o,e=s.run('echo hello; echo wrong >&2; exit 3',hash=good);ok(b'hello\n' in o and b'wrong\n' in o and e[:6]==['OK','0','status','3','strict','1'],('a command',o,e))
o,e=s.run('head -c 5000000 /dev/zero | tr "\\0" a');ok(o==b'a'*5000000 and e[0]=='OK',('5 MB',len(o),e))
o,e=s.run('head -c 60000 /dev/zero | tr "\\0" b',chunk=3);ok(o==b'b'*60000 and e[0]=='OK',('tiny pieces',len(o),e))
o,e=s.run('-',typed=b'echo $((6*7)); stty size; exit 5\n');ok(b'42' in o and b'25 80' in o and e[3]=='5',('a shell',o,e))
o,e=s.run('-',typed=b'cat > /dev/null << END\n'+b'typed line\n'*3000+b'END\necho finished-$((40+2))\nexit\n');ok(b'finished-42' in o,('much typing',o[-200:],e))
o,e=s.run('echo x',word='wrong');ok(o==b'' and e[:2]==['ERROR','10'],('wrong password',o,e))
o,e=s.run('echo x',word='');ok(o==b'' and e[:2]==['ERROR','10'],('no password',o,e))
o,e=s.run('echo x',user='nobody-here');ok(o==b'' and e[:2]==['ERROR','10'],('unknown user',o,e))
o,e=s.run('echo x',hash='00'*32);ok(o==b'' and e[:2]==['ERROR','15'],('another computer',o,e))
o,e=s.run('echo x');total=int(e[-1]) if e[-1].isdigit() else 0;ok(total>1000,('size',e))
for i in range(int(os.environ.get('FLIPS','150'))):
    at=rng.randrange(0,total);o,e=s.run('echo x',flip=at)
    # what comes before the keys is covered by the signature, but for the end of the version line and the padding
    ok(e[0]=='ERROR' or o==b'x\n',('changed byte',at,o,e))
    if at>1700:ok(e[0]=='ERROR',('changed byte under encryption',at,o,e))
s.stop()
s=Server('RekeyLimit=100K');o,e=s.run('head -c 3000000 /dev/zero | tr "\\0" c');ok(o==b'c'*3000000 and e[0]=='OK',('new keys now and then',len(o),e))
o,e=s.run('-',typed=b'stty -echo; cat\n'+b'z'*60+b'\n'+b'typed line\n'*20000+b'\x04exit\n');ok(o.count(b'typed line')>=19900,('new keys while typing',o.count(b'typed line'),e));s.stop()
s=Server('ClientAliveInterval=1');o,e=s.run('sleep 3; echo awake');ok(o==b'awake\n' and e[0]=='OK',('are you there',o,e));s.stop()
for m,n in (('KexAlgorithms=diffie-hellman-group14-sha256','5'),('Ciphers=aes256-ctr','7'),('PasswordAuthentication=no','10')):
    s=Server(m);o,e=s.run('echo x');ok(e[:2]==['ERROR',n],(m,o,e));s.stop()
s=Server(key='rsa');o,e=s.run('echo x');ok(e[:2]==['ERROR','6'],('rsa host key only',o,e));s.stop()
s=Server('Banner='+d+'/ed25519.pub');o,e=s.run('echo x');ok(o==b'x\n',('a greeting',o,e));s.stop()
def junk(data):
    l=socket.create_server(('127.0.0.1',0))
    def go():
        c,_=l.accept()
        try:c.sendall(data);c.settimeout(3);c.recv(9999);c.shutdown(1);c.recv(9999)
        except OSError:pass
        c.close();l.close()
    threading.Thread(target=go).start();r=subprocess.run([exe,'run',str(l.getsockname()[1]),'u','p','x'],capture_output=True,timeout=60);return r.stderr
def pk(b):p=8-(5+len(b))%8;p+=8 if p<4 else 0;return (1+len(b)+p).to_bytes(4,'big')+bytes([p])+b+bytes(p)
for i in range(150):
    b=rng.randbytes(rng.randrange(1,900))
    if i%3==1:b=b'SSH-2.0-x\r\n'+b
    if i%3==2:
        q=bytearray(b'\x14'+bytes(16)+b''.join(len(x).to_bytes(4,'big')+x for x in(b'curve25519-sha256',b'ssh-ed25519',b'chacha20-poly1305@openssh.com',b'chacha20-poly1305@openssh.com',b'',b'',b'none',b'none',b'',b''))+bytes(5))
        if i%2:q[rng.randrange(len(q))]=rng.randrange(256)
        b=b'SSH-2.0-x\r\n'+pk(bytes(q))+pk(b'\x1f'+rng.randbytes(rng.randrange(1,300)))
    r=junk(b);ok(r.startswith(b'ERROR') and b'Sanitizer' not in r and b'runtime error' not in r,('nonsense',r[:300]))
done()
