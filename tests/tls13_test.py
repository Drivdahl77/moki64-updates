# Runs include/tls13.hpp (build/tls13-test) against OpenSSL's server in every way that matters, and against damaged connections.
import subprocess,sys,os,ssl,socket,threading,tempfile,time,random,datetime
exe=os.path.abspath(sys.argv[1]);d=tempfile.mkdtemp();os.chdir(d);checks=0;bad=0
def ok(c,w):
    global checks,bad
    checks+=1
    if not c:bad+=1;print('FAILED:',w,flush=True)
def sh(*a):
    r=subprocess.run(a,capture_output=True,text=True)
    if r.returncode:raise SystemExit(' '.join(a)+'\n'+r.stderr)
def ca(n):
    sh('openssl','req','-x509','-newkey','ec','-pkeyopt','ec_paramgen_curve:P-256','-nodes','-keyout',n+'.key','-out',n+'.crt','-days','3000','-subj','/CN='+n,'-addext','basicConstraints=critical,CA:TRUE')
    sh('openssl','x509','-in',n+'.crt','-outform','DER','-out',n+'.der')
def cert(n,kind,name='site.test',by='ca',days='300',md='-sha256'):
    new=['-newkey','rsa:'+kind[3:]] if kind.startswith('rsa') else ['-newkey','ec','-pkeyopt','ec_paramgen_curve:'+kind]
    open(n+'.ext','w').write('subjectAltName=DNS:'+name+'\n')
    sh('openssl','req','-new',*new,'-nodes','-keyout',n+'.key','-out',n+'.csr','-subj','/CN='+name)
    sh('openssl','x509','-req','-in',n+'.csr','-CA',by+'.crt','-CAkey',by+'.key','-CAcreateserial','-out',n+'.crt','-days',days,'-extfile',n+'.ext',md)
    open(n+'.pem','w').write(open(by+'.crt').read())
ca('ca');ca('stranger')
for n,k in (('p256','P-256'),('p384','P-384'),('p521','P-521'),('rsa2','rsa2048'),('rsa4','rsa4096')):cert(n,k)
cert('wrong','P-256','other.test');cert('strange','P-256',by='stranger');cert('old','P-256',days='-1')
PAGE=random.Random(5).randbytes(700000)
def fnv(b):
    h=14695981039346656037
    for x in b:h=((h^x)*1099511628211)&(2**64-1)
    return '%016x'%h
open('page','wb').write(PAGE);open('small','wb').write(b'hello')
def free():
    with socket.create_server(('127.0.0.1',0)) as l:return l.getsockname()[1]
def server(*a):
    global port
    port=free()
    p=subprocess.Popen(['openssl','s_server','-accept',str(port),'-HTTP','-quiet',*a],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(100):
        try:socket.create_connection(('127.0.0.1',port),1).close();break
        except OSError:time.sleep(.05)
    return p
def get(path='/page',name='site.test',chunk=65536,flip=-1,p=None):
    r=subprocess.run([exe,str(p or port),name,'ca.der',path,str(chunk),str(flip)],capture_output=True,text=True,timeout=60)
    if 'runtime error' in r.stderr or 'Sanitizer' in r.stderr:print(r.stderr);ok(False,'sanitizer')
    return r.stdout.split()
want=fnv(PAGE)                                  # (-HTTP sends the file as it is)
def good(r,w,suite=None):ok(len(r)>3 and r[0]=='OK' and r[2]==want and(suite is None or r[3]==suite),(w,r))
def cl(n):return ['-cert',n+'.crt','-key',n+'.key','-cert_chain',n+'.pem']
for n in ('p256','p384','p521','rsa2','rsa4'):
    s=server('-tls1_3',*cl(n));good(get(),n);good(get(chunk=7),n+' in tiny pieces');s.kill()
for suite,code in (('TLS_AES_128_GCM_SHA256','1301'),('TLS_AES_256_GCM_SHA384','1302'),('TLS_CHACHA20_POLY1305_SHA256','1303')):
    for g in ('X25519','P-256'):
        s=server('-tls1_3',*cl('p256'),'-ciphersuites',suite,'-groups',g);good(get(),(suite,g),code);s.kill()
s=server('-tls1_3',*cl('rsa2'),'-verify','1');good(get(),'the site asks for a certificate');s.kill()
s=server('-tls1_3',*cl('p256'),'-record_padding','512');good(get(),'padding');s.kill()
s=server(*cl('p256'));good(get(),'a site with both 1.2 and 1.3')
r=get(name='other.test');ok(r[:2]==['ERROR','56'],('asked for another name',r));s.kill()
s=server('-tls1_2',*cl('p256'));r=get();ok(r[0]=='ERROR' and r[1] in('326','1000'),('1.2 only',r));s.kill()
for n,e in (('wrong','56'),('strange','62'),('old','54')):
    s=server('-tls1_3',*cl(n));r=get();ok(r[:2]==['ERROR',e],(n,r));s.kill()
s=server('-tls1_3',*cl('p256'),'-groups','P-384');r=get();ok(r[0]=='ERROR','no curve in common');s.kill()
# damage: whatever is changed on the way, never a wrong page and never more than the true beginning of it
s=server('-tls1_3',*cl('p256'))
prefix={}
rng=random.Random(9);tries=int(os.environ.get('FLIPS','250'))
for i in range(tries):
    at=rng.randrange(0,1100) if i%4 else rng.randrange(1100,60000)
    r=get(flip=at)
    ok(r[0]=='ERROR' or(127<=at<=132 and r[2]==want),('a changed byte at',at,r))   # 127 to 132: a record that means nothing in TLS 1.3
s.kill()
# key updates, by a server that asks for them (python has no way to, so openssl is driven by its K command)
port=free()
p=subprocess.Popen(['openssl','s_server','-accept',str(port),'-tls1_3','-cert','p256.crt','-key','p256.key'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
time.sleep(.6);res=[];t=threading.Thread(target=lambda:res.append(get()));t.start();time.sleep(1)
text=b''
for k in (b'K\n',b'first line\n',b'k\n',b'second line\n',b'K\n',b'third line\n',b'Q\n'):p.stdin.write(k);p.stdin.flush();time.sleep(.25)
t.join(20);p.kill();text=b'first line\nsecond line\nthird line\n'
ok(res and res[0][0]=='OK' and res[0][2]==fnv(text),('key updates',res))
# nonsense instead of a TLS server
def junk(data):
    l=socket.create_server(('127.0.0.1',0))
    def run():
        c,_=l.accept();c.recv(4096)
        try:c.sendall(data);c.shutdown(1);c.recv(100)
        except OSError:pass
        c.close();l.close()
    threading.Thread(target=run).start();return get(p=l.getsockname()[1])
hello=bytes([2,0,0,90,3,3])+bytes(32)+bytes([32])+bytes(32)+bytes([0x13,1,0,0,6,0,43,0,2,3,4])
for i in range(120):
    data=rng.randbytes(rng.randrange(1,3000))
    if i%3:data=bytes([22,3,3])+len(data).to_bytes(2,'big')+data
    if i%3==2:data=bytearray(bytes([22,3,3,0,len(hello)])+hello);data[rng.randrange(5,len(data))]=rng.randrange(256)
    r=junk(bytes(data));ok(r and r[0]=='ERROR',('nonsense',r))
print('TLS 1.3 tests','FAILED' if bad else 'passed',checks,'checks');sys.exit(bool(bad))
