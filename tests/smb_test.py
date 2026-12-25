#!/usr/bin/env python3
"""Runs tests/smb_server.py against the C++ SMB2 client (build/smb-host) twice: signing optional and signing required."""
import os,subprocess,sys,tempfile,time,socket,threading
sys.path.insert(0,os.path.dirname(__file__))
import smb_server
exe=sys.argv[1]
def run(require_sign,chunks=True):
    root=tempfile.mkdtemp()
    open(os.path.join(root,'hello.txt'),'w').write('Hello from the Dell, this is a text file.\n'*1000)
    os.makedirs(os.path.join(root,'Docs'));open(os.path.join(root,'Docs','a.txt'),'w').write('a')
    s=smb_server.Server(root,'joe','S3cret pass!',require_sign=require_sign,chunks=chunks);s.serve()
    r=subprocess.run([exe,str(s.port),'joe','S3cret pass!']+([] if chunks else ['nochunks']),capture_output=True,text=True,timeout=60)
    out=r.stdout
    errs=[e for e in s.errors if e!="logon rejected for 'joe'"]   # the wrong password is tried on purpose
    ok=r.returncode==0 and 'finished' in out and not errs and len(s.errors)==1
    exp_names=sorted(os.listdir(root))
    # the server side agrees
    new=[n for n in os.listdir(root) if n.startswith('new ')]
    ok=ok and len(new)==1 and os.path.getsize(os.path.join(root,new[0]))==200000 and not os.path.exists(os.path.join(root,'sub')) and not os.path.exists(os.path.join(root,'hello.txt'))
    ok=ok and 'LIST [Docs] 0' in out and 'LIST hello.txt 42000' in out and 'READ 42000 Hello from t' in out and 'SUB 1 inner' in out
    if not ok:print(out,r.stderr,s.errors,sorted(os.listdir(root)))
    return ok
a=run(False) and run(False,False);b=run(True)
print("SMB client tests passed: NTLMv2 logon, wrong password, listing, 42000-byte read, 200000-byte write, folders, delete; signing optional and required" if a and b else "SMB client tests FAILED (optional=%s required=%s)"%(a,b))
sys.exit(0 if a and b else 1)
