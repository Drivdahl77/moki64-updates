# The Dell's browser window (0.99.0) on this computer: tools/dell/moki_web.py, a hidden screen, x11vnc and a real browser, against include/rfb.hpp.
# python3 tests/rfb_test.py RECORD < commands     needs Xvfb, x11vnc and a browser; commands: see tests/rfb.cpp
import subprocess,socket,sys,os
a,b=socket.socketpair()
p=subprocess.Popen(['python3','tools/dell/moki_web.py','1000','640'],stdin=b,stdout=b);b.close()
fd=a.fileno()
if fd!=3:os.dup2(fd,3)
os.set_inheritable(3,True)
r=subprocess.run(['build/rfb','live',sys.argv[1]],input=sys.stdin.read(),text=True,pass_fds=(3,));sys.exit(r.returncode)
