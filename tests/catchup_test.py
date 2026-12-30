#!/usr/bin/env python3
"""Runs tests/catchup.cpp (build/catchup) against the pretend Dell: ordinary, one that asks for signing, and a line that breaks."""
import os,random,subprocess,sys,tempfile,threading,time
sys.path.insert(0,os.path.dirname(__file__))
import smb_server
exe=sys.argv[1];good=True
for mode,opts in (('plain',{}),('sign',{'require_sign':True}),('cut',{'cut_after':200000})):
    root=tempfile.mkdtemp();s=smb_server.Server(root,'joe','S3cret pass!',**opts);s.serve();over=[False]
    if mode=='cut':                                                      # breaks again and again: after bytes, and at any request
        inner=s.handle;rnd=random.Random(4)
        def handle(m,st):
            if st['tree'] and rnd.random()<0.02:raise ConnectionError('cut')
            return inner(m,st)
        s.handle=handle
    r=subprocess.run([exe,str(s.port),root,mode],capture_output=True,text=True,timeout=900)
    errs=[e for e in s.errors if 'cut' not in e and 'Connection' not in e and 'Broken' not in e]
    print(r.stdout.strip(),'| the Dell says:',errs[:3] or 'nothing odd');good&=r.returncode==0 and not errs
    if r.stderr:print(r.stderr[-1500:])
sys.exit(0 if good else 1)
