#!/usr/bin/env python3
"""Pictures over a bad connection (0.103.0): tests/net_loss.cpp on a TAP interface, Linux on the other side. Needs root and /dev/net/tun.
python3 scripts/net_loss.py PROGRAM [PROGRAM...]      test-net.sh builds build/net-loss; give full paths"""
import os, time, socket, subprocess, sys, threading
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import net_tap_test as tap
tap.TAP, tap.HOST, tap.DEVICES = 'mokiloss0', '10.9.0.1', ['10.9.0.3']      # .3 is the router
WORK = float(os.environ.get('WORK', 0))                               # seconds the Dell needs for a picture
def serve():
    s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.bind((tap.HOST, 7171)); s.listen(5)
    def one(c):
        c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); d = os.urandom(110000)
        try:
            q = b''
            while True:
                x = c.recv(4096)
                if not x: break
                q += x.replace(b'\0', b'').replace(b'\1', b'')                 # the small pieces of BURST
                while len(q) >= 4: q = q[4:]; time.sleep(WORK); c.sendall(d)
        except OSError: pass
    while True: threading.Thread(target=one, args=(s.accept()[0],), daemon=True).start()
tap.make_tap()
try:
    threading.Thread(target=serve, daemon=True).start()
    for name, a in (('good air', '0 0 0'), ('1 in 100 lost', '10 0 0'), ('5 in 100 lost', '50 0 0'), ('dead for 30 ms, every 2 s', '2 30 2000'), ('dead for 150 ms, every 2 s', '2 150 2000')):
        print(name)
        for p in sys.argv[1:]: print('  %-22s' % os.path.basename(p), subprocess.run([p, tap.TAP, '20'] + a.split(), capture_output=True, text=True).stdout.strip(), flush=True)
finally: tap.remove_tap()
