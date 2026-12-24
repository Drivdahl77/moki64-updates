#!/usr/bin/env python3
"""Networking in a real QEMU guest (0.20.0): the e1000 card, DHCP, ping, HTTP.

Run after ./build.sh:  python3 scripts/net_acceptance.py
QEMU's user network makes the host reachable from MOKI 64 as 10.0.2.2, so this script
serves a page on the host and fetches it from the guest. NSLOOKUP and FETCH of a real web
site are tried too, but only reported, since they need this computer to be online.
"""
import threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from test import VM, ROOT

BODY = b'Hello from the host to MOKI 64!\n'
class Page(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        if self.path == '/hello.txt':
            self.send_response(200); self.send_header('Content-Length', str(len(BODY))); self.end_headers(); self.wfile.write(BODY)
        elif self.path == '/big.bin':
            data = bytes((i * 7) & 255 for i in range(1 << 20))
            self.send_response(200); self.send_header('Content-Length', str(len(data))); self.end_headers(); self.wfile.write(data)
        else:
            self.send_error(404)

server = ThreadingHTTPServer(('127.0.0.1', 0), Page)
port = server.server_address[1]
threading.Thread(target=server.serve_forever, daemon=True).start()
image = ROOT / 'build/net-acceptance.img'
image.write_bytes((ROOT / 'release/disk-template.img').read_bytes())
v = VM(ROOT / 'build/current', 'net-acceptance', image)
def section(command, marker):
    start = len(v.data()); v.cmd(command, marker); return v.data()[start:]
def finished(command, seconds=40):
    """Types a command and returns its output once the next prompt appears."""
    start = len(v.data()); v.type(command + '\n'); end = time.time() + seconds
    while time.time() < end:
        out = v.data()[start:]
        first = out.find('\n')
        if first >= 0 and '> ' in out[first:]:
            return out
        time.sleep(0.1)
    return v.data()[start:]
try:
    v.wait('NET: e1000 ready')
    v.wait('MOKIE64: READY')
    out = section('pci', 'DEVICES.')
    assert 'IN USE' in out and 'Ethernet network (Intel)' in out, out
    out = section('ping 10.0.2.2', 'PING STATISTICS')
    assert 'RECEIVED = 4' in out or 'RECEIVED = 3' in out, out
    out = section('ipconfig', 'FRAMES IN / OUT')
    assert 'IP ADDRESS . . . : 10.0.2.15 (DHCP)' in out and 'GATEWAY  . . . . : 10.0.2.2' in out, out
    out = section(f'fetch http://10.0.2.2:{port}/hello.txt', 'Hello from the host')
    assert 'HTTP 200 OK, 32 BYTES' in out, out
    out = section(f'fetch http://10.0.2.2:{port}/big.bin C:\\BIG.BIN', 'SAVED TO')
    assert 'HTTP 200 OK, 1048576 BYTES' in out, out
    section('dir C:\\BIG.BIN', '1,048,576')
    out = section(f'fetch http://10.0.2.2:{port}/nothing', 'NOT FOUND')
    v.shot('net-acceptance-console')
    print('PASS network in QEMU: e1000 found, DHCP 10.0.2.15, ping 10.0.2.2, HTTP page and 1 MiB file')
    # Online extras: reported, not required.
    out = finished('nslookup example.com')
    print('  NSLOOKUP example.com:', 'found' if 'ADDRESS:' in out else 'not found (offline?)')
    out = finished('fetch http://example.com/')
    print('  FETCH http://example.com/:', 'HTTP 200' if 'HTTP 200' in out else 'no (offline?)')
finally:
    v.close(); server.shutdown()
