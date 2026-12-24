#!/usr/bin/env python3
"""Runs build/net-host against the real Linux network stack (0.20.0).

A TAP interface plays the network cable. Linux, on the other end at 10.0.2.2, is the
router: this script answers DHCP (giving 10.0.2.15, like QEMU), answers DNS for moki.test,
serves web pages on port 8080 and pings MOKI 64 back. Needs root and /dev/net/tun;
otherwise it says SKIPPED and exits 0.
"""
import fcntl, os, shlex, socket, struct, subprocess, sys, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

TAP = 'mokitap0'
HOST, GUEST, MASK = '10.0.2.2', '10.0.2.15', '255.255.255.0'
PRINTER, DESKTOP = '10.0.2.30', '10.0.2.40'
DEVICES = [PRINTER, DESKTOP]
PTR = {HOST: 'router.lan', PRINTER: 'LaserJet-Office.lan', DESKTOP: 'desktop-pc.local'}
TUNSETIFF, TUNSETPERSIST = 0x400454ca, 0x400454cb
IFF_TAP, IFF_NO_PI = 0x0002, 0x1000
SIOCGIFFLAGS, SIOCSIFFLAGS, SIOCSIFADDR, SIOCSIFNETMASK = 0x8913, 0x8914, 0x8916, 0x891c

def make_tap():
    fd = os.open('/dev/net/tun', os.O_RDWR)
    fcntl.ioctl(fd, TUNSETIFF, struct.pack('16sH', TAP.encode(), IFF_TAP | IFF_NO_PI))
    fcntl.ioctl(fd, TUNSETPERSIST, 1)
    os.close(fd)
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    def addr(req, a):
        fcntl.ioctl(s, req, struct.pack('16sH2s4s8s', TAP.encode(), socket.AF_INET, b'\0\0', socket.inet_aton(a), b'\0' * 8))
    addr(SIOCSIFADDR, HOST)
    addr(SIOCSIFNETMASK, MASK)
    # more devices on the same cable, for the network scanner (0.22.0)
    for n, ip in enumerate(DEVICES, 1):
        fcntl.ioctl(s, SIOCSIFADDR, struct.pack('16sH2s4s8s', f'{TAP}:{n}'.encode(), socket.AF_INET, b'\0\0', socket.inet_aton(ip), b'\0' * 8))
        fcntl.ioctl(s, SIOCSIFNETMASK, struct.pack('16sH2s4s8s', f'{TAP}:{n}'.encode(), socket.AF_INET, b'\0\0', socket.inet_aton(MASK), b'\0' * 8))
    flags = struct.unpack('16sH', fcntl.ioctl(s, SIOCGIFFLAGS, struct.pack('16sH', TAP.encode(), 0))[:18])[1]
    fcntl.ioctl(s, SIOCSIFFLAGS, struct.pack('16sH', TAP.encode(), flags | 1))
    s.close()

def remove_tap():
    try:
        fd = os.open('/dev/net/tun', os.O_RDWR)
        fcntl.ioctl(fd, TUNSETIFF, struct.pack('16sH', TAP.encode(), IFF_TAP | IFF_NO_PI))
        fcntl.ioctl(fd, TUNSETPERSIST, 0)
        os.close(fd)
    except OSError:
        pass

stop = threading.Event()
log = []

# ---- DHCP ----------------------------------------------------------------------------------
def dhcp_server():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_BINDTODEVICE, TAP.encode())
    s.bind(('0.0.0.0', 67))
    s.settimeout(0.2)
    while not stop.is_set():
        try:
            data, _ = s.recvfrom(2048)
        except socket.timeout:
            continue
        if len(data) < 240 or data[0] != 1 or data[236:240] != b'\x63\x82\x53\x63':
            continue
        opts, i, kind = data[240:], 0, None
        while i < len(opts) and opts[i] != 255:
            if opts[i] == 0:
                i += 1; continue
            code, n = opts[i], opts[i + 1]
            if code == 53: kind = opts[i + 2]
            i += 2 + n
        if kind == 7:          # release
            log.append('DHCP release'); continue
        reply_kind = {1: 2, 3: 5}.get(kind)   # discover -> offer, request -> ack
        if not reply_kind:
            continue
        log.append('DHCP ' + {1: 'discover', 3: 'request'}[kind])
        r = bytearray(240)
        r[0], r[1], r[2] = 2, 1, 6
        r[4:8] = data[4:8]                                      # xid
        r[10:12] = data[10:12]                                  # flags
        r[16:20] = socket.inet_aton(GUEST)
        r[20:24] = socket.inet_aton(HOST)
        r[28:44] = data[28:44]                                  # client hardware address
        r[236:240] = b'\x63\x82\x53\x63'
        def opt(code, value): return bytes([code, len(value)]) + value
        r += opt(53, bytes([reply_kind])) + opt(54, socket.inet_aton(HOST)) + opt(51, struct.pack('!I', 3600))
        r += opt(1, socket.inet_aton(MASK)) + opt(3, socket.inet_aton(HOST)) + opt(6, socket.inet_aton(HOST)) + b'\xff'
        s.sendto(bytes(r), ('255.255.255.255', 68))

# ---- DNS -----------------------------------------------------------------------------------
NAMES = {'moki.test': HOST, 'www.moki.test': HOST}
def dns_server():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind((HOST, 53))
    s.settimeout(0.2)
    while not stop.is_set():
        try:
            q, peer = s.recvfrom(512)
        except socket.timeout:
            continue
        i, labels = 12, []
        while q[i]:
            labels.append(q[i + 1:i + 1 + q[i]].decode()); i += 1 + q[i]
        name, question = '.'.join(labels).lower(), q[12:i + 5]
        qtype = struct.unpack('!H', q[i + 1:i + 3])[0]
        if qtype == 12 and name.endswith('.in-addr.arpa'):
            ip = '.'.join(reversed(name[:-len('.in-addr.arpa')].split('.')))
            target = PTR.get(ip)
            log.append('DNS PTR ' + ip)
            head = q[:2] + struct.pack('!HHHHH', 0x8180 | (0 if target else 3), 1, 1 if target else 0, 0, 0)
            body = question
            if target:
                rdata = b''.join(bytes([len(p)]) + p.encode() for p in target.split('.')) + b'\0'
                body += b'\xc0\x0c' + struct.pack('!HHIH', 12, 1, 60, len(rdata)) + rdata
            s.sendto(head + body, peer)
            continue
        log.append('DNS ' + name)
        def answer(q=q, peer=peer, name=name, question=question):
            ip = NAMES.get(name)
            head = q[:2] + struct.pack('!HHHHH', 0x8180 | (0 if ip else 3), 1, 1 if ip else 0, 0, 0)
            body = question
            if ip:
                body += b'\xc0\x0c' + struct.pack('!HHIH', 1, 1, 60, 4) + socket.inet_aton(ip)
            s.sendto(head + body, peer)
        if name == 'slow.moki.test':
            threading.Timer(1.0, answer).start()
        else:
            answer()

# ---- HTTP ----------------------------------------------------------------------------------
def big():
    out, x = bytearray(3 << 20), 12345
    for i in range(len(out)):
        x = (x * 1103515245 + 12345) & 0xffffffff
        out[i] = (x >> 16) & 0xff
    return bytes(out)
BIG = big()
PAGES = {
    '/page.html': '<!DOCTYPE html><html><head><title>A Test Page</title><style>body{color:red}</style>'
                  '<script>alert("no scripts here")</script></head><body>'
                  '<h1>Welcome to the test page</h1><p>Caf&eacute; and \u201cquoted\u201d text, '
                  '<b>bold</b> and <i>italic</i>.</p><p><img src="cat.jpg" alt="A photo of a cat"></p>'
                  '<ul><li><a href="dir/second.html">second</a> page</li><li><a href="/hello.txt">hello</a></li></ul>'
                  '</body></html>',
    '/dir/second.html': '<title>Second</title><h2>The second page</h2><p><a href="../page.html">Up</a> to the first.</p>',
}
SMB_SERVER = []
class Pages(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        log.append('HTTP ' + self.path)
        if self.path == '/smb-off':   # the SMB tests are over: the router must not look like a file server in the network scan
            for sv in SMB_SERVER:
                try: sv.sock.shutdown(socket.SHUT_RDWR)
                except OSError: pass
                sv.sock.close()
            SMB_SERVER.clear()
        if self.path == '/hello.txt':
            body = b'Hello from Linux to MOKI 64!\n'
            self.send_response(200); self.send_header('Content-Type', 'text/plain')
            self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
        elif self.path == '/big.bin':
            self.send_response(200); self.send_header('Content-Type', 'application/octet-stream'); self.send_header('Content-Length', str(len(BIG))); self.end_headers()
            try: self.wfile.write(BIG)
            except (BrokenPipeError, ConnectionResetError): pass
        elif self.path == '/old':
            self.send_response(301); self.send_header('Location', '/hello.txt'); self.send_header('Content-Length', '0'); self.end_headers()
        elif self.path in PAGES:
            body = PAGES[self.path].encode('utf-8')
            self.send_response(200); self.send_header('Content-Type', 'text/html; charset=utf-8')
            self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
        elif self.path == '/secure':
            self.send_response(302); self.send_header('Location', 'https://moki.test/'); self.send_header('Content-Length', '0'); self.end_headers()
        elif self.path == '/slow.html':
            # a page that arrives a little at a time, for the Browser's Stop button
            self.send_response(200); self.send_header('Content-Type', 'text/html'); self.end_headers()
            try:
                for i in range(40):
                    self.wfile.write(('<p>Slow paragraph %d</p>\n' % i).encode()); self.wfile.flush(); time.sleep(0.15)
            except (BrokenPipeError, ConnectionResetError):
                pass
            self.close_connection = True
        elif self.path == '/keepalive':
            # a server that does not close after the reply (Content-Length says when it is done)
            body = b'Kept open, but complete.\n'
            self.wfile.write(b'HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: %d\r\n\r\n' % len(body) + body)
            self.wfile.flush(); time.sleep(8); self.close_connection = True
        elif self.path == '/chunked':
            self.wfile.write(b'HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n'
                             b'12\r\nThis reply came in\r\n8\r\n three c\r\n6\r\nhunks.\r\n0\r\n\r\n')
            self.close_connection = True
        else:
            self.send_error(404)

class DevicePage(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        ip = self.server.server_address[0]
        title = {PRINTER: 'HP LaserJet Pro M404dn &amp; Scanner', HOST: 'Home Router - Login'}.get(ip, 'Device')
        if ip == PRINTER and self.path == '/':
            self.send_response(302); self.send_header('Location', '/hp/device/info'); self.send_header('Content-Length', '0'); self.end_headers(); return
        body = ('<html><head><title>%s</title></head><body>Status</body></html>' % title).encode()
        self.send_response(200); self.send_header('Server', 'HP HTTP Server; HP LaserJet Pro M404dn' if ip == PRINTER else 'httpd')
        self.send_header('Content-Type', 'text/html'); self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
class FakeCups(BaseHTTPRequestHandler):
    """The print service (CUPS) on the computer, as Wordsmith's printing sees it (0.23.0):
    CUPS-Get-Default answers TestPrinter; Print-Job to it answers the document's length and
    byte sum, so the test can check every byte arrived."""
    protocol_version = 'HTTP/1.1'
    def log_message(self, *a): pass
    def do_POST(self):
        data = self.rfile.read(int(self.headers['Content-Length']))
        good = self.headers.get('Content-Type') == 'application/ipp' and self.headers.get('Host') == 'localhost:631'
        op, rid, i, attrs = struct.unpack('>H', data[2:4])[0], data[4:8], 8, {}
        while i < len(data):
            tag = data[i]; i += 1
            if tag == 3: break
            if tag < 0x10: continue
            nl = struct.unpack('>H', data[i:i+2])[0]; name = data[i+2:i+2+nl].decode(); i += 2 + nl
            vl = struct.unpack('>H', data[i:i+2])[0]; attrs[name] = data[i+2:i+2+vl]; i += 2 + vl
        doc = data[i:]
        def attr(tag, name, val): return bytes([tag]) + struct.pack('>H', len(name)) + name.encode() + struct.pack('>H', len(val)) + val
        status, extra = 0, b''
        if not good: status = 0x0400
        elif op == 0x4001: extra = bytes([4]) + attr(0x42, 'printer-name', b'TestPrinter')
        elif op == 0x0002:
            if self.path != '/printers/TestPrinter' or attrs.get('printer-uri') != b'ipp://localhost/printers/TestPrinter': status = 0x0406
            elif attrs.get('document-format') != b'application/pdf': status = 0x040a
            else:
                log.append('IPP Print-Job')
                extra = bytes([2]) + attr(0x41, 'job-state-message', f'{len(doc)} {sum(doc) & 0xffffffff}'.encode())
        body = b'\x01\x01' + struct.pack('>H', status) + rid + b'\x01' + attr(0x47, 'attributes-charset', b'utf-8') + attr(0x48, 'attributes-natural-language', b'en') + extra + b'\x03'
        self.send_response(200); self.send_header('Content-Type', 'application/ipp'); self.send_header('Content-Length', str(len(body)))
        self.send_header('Connection', 'close'); self.end_headers(); self.wfile.write(body)

def secure_sites():
    """0.25.0: two secure sites on this computer (127.0.0.1), and the secure-page helper on the
    test network's 10.0.2.2. The helper trusts a test certificate authority made here, so
    https://localhost:GOOD/ is trusted and https://localhost:BAD/ (signed by itself) is not.
    Returns (helper port, good port, bad port, things to shut down), or None without openssl."""
    import shutil, ssl, tempfile
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__))))
    import https_helper
    if not shutil.which('openssl'):
        return None
    d = tempfile.mkdtemp(prefix='moki-tls-')
    def run(*a): subprocess.run(['openssl', *a], cwd=d, check=True, capture_output=True)
    run('req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '2', '-subj', '/CN=MOKI Test CA', '-keyout', 'ca.key', '-out', 'ca.pem',
        '-addext', 'basicConstraints=critical,CA:TRUE', '-addext', 'keyUsage=critical,keyCertSign')
    run('req', '-newkey', 'rsa:2048', '-nodes', '-subj', '/CN=localhost', '-keyout', 'good.key', '-out', 'good.csr')
    open(os.path.join(d, 'ext'), 'w').write('subjectAltName=DNS:localhost\n')
    run('x509', '-req', '-in', 'good.csr', '-CA', 'ca.pem', '-CAkey', 'ca.key', '-CAcreateserial', '-days', '2', '-extfile', 'ext', '-out', 'good.pem')
    run('req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '2', '-subj', '/CN=localhost', '-addext', 'subjectAltName=DNS:localhost', '-keyout', 'bad.key', '-out', 'bad.pem')
    class Secure(BaseHTTPRequestHandler):
        def log_message(self, *a): pass
        def do_GET(self):
            if self.path == '/moved':
                self.send_response(302); self.send_header('Location', '/secure.html'); self.send_header('Content-Length', '0'); self.end_headers(); return
            body = b'<title>Secure</title><h1>A secure test page</h1><p>Path: ' + self.path.encode() + b'</p>'
            self.send_response(200); self.send_header('Content-Type', 'text/html'); self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
    sites = []
    for name in ('good', 'bad'):
        srv = ThreadingHTTPServer(('127.0.0.1', 0), Secure)
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); ctx.load_cert_chain(os.path.join(d, name + '.pem'), os.path.join(d, name + '.key'))
        srv.socket = ctx.wrap_socket(srv.socket, server_side=True)
        threading.Thread(target=srv.serve_forever, daemon=True).start(); sites.append(srv)
    trust = ssl.create_default_context(cafile=os.path.join(d, 'ca.pem'))
    helper = https_helper.start(HOST, 0, context=trust, log_lines=log)
    return helper.server_address[1], sites[0].server_address[1], sites[1].server_address[1], [helper] + sites


def listeners():
    """Open ports on the pretend devices: a printer (web, IPP, raw printing), a Windows-like
    desktop (SSH, file sharing) and the router (web, DNS over TCP)."""
    socks = []
    for ip, port in ((PRINTER, 9100), (PRINTER, 631), (DESKTOP, 22), (DESKTOP, 445), (HOST, 53)):
        t = socket.socket(); t.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); t.bind((ip, port)); t.listen(16); socks.append(t)
        def accept(t=t):
            while not stop.is_set():
                try:
                    t.settimeout(0.2); c, _ = t.accept(); c.close()
                except (socket.timeout, OSError):
                    pass
        threading.Thread(target=accept, daemon=True).start()
    servers = []
    for ip in (PRINTER, HOST):
        srv = ThreadingHTTPServer((ip, 80), DevicePage); servers.append(srv)
        threading.Thread(target=srv.serve_forever, daemon=True).start()
    return socks, servers

def pinger(results):
    """Waits for the SERVING phase, then pings MOKI 64 from Linux with a raw ICMP socket."""
    s = socket.socket(socket.AF_INET, socket.SOCK_RAW, socket.IPPROTO_ICMP)
    s.settimeout(1.0)
    def checksum(b):
        if len(b) % 2: b += b'\0'
        t = sum(struct.unpack('!%dH' % (len(b) // 2), b)); t = (t >> 16) + (t & 0xffff); t += t >> 16
        return ~t & 0xffff
    for seq in range(1, 6):
        payload = b'moki-ping-%d' % seq
        head = struct.pack('!BBHHH', 8, 0, 0, 0x1234, seq)
        packet = struct.pack('!BBHHH', 8, 0, checksum(head + payload), 0x1234, seq) + payload
        s.sendto(packet, (GUEST, 0))
        deadline = time.time() + 1.0
        while time.time() < deadline:
            try:
                data, peer = s.recvfrom(1500)
            except socket.timeout:
                break
            ihl = (data[0] & 15) * 4
            t, _, _, ident, sq = struct.unpack('!BBHHH', data[ihl:ihl + 8])
            if peer[0] == GUEST and t == 0 and ident == 0x1234 and sq == seq and data[ihl + 8:] == payload:
                results.append(seq); break
        time.sleep(0.2)

def main():
    binaries = sys.argv[1:] or ['build/net-host']
    if os.geteuid() != 0 or not os.path.exists('/dev/net/tun'):
        print('Network stack tests over TAP SKIPPED (needs root and /dev/net/tun).'); return 0
    remove_tap()
    try:
        make_tap()
    except OSError as e:
        print(f'Network stack tests over TAP SKIPPED (cannot make a TAP interface: {e}).'); return 0
    threads = [threading.Thread(target=dhcp_server, daemon=True), threading.Thread(target=dns_server, daemon=True)]
    class QuietServer(ThreadingHTTPServer):
        def handle_error(self, request, client_address): pass   # a download stopped on purpose
    web = QuietServer((HOST, 8080), Pages)
    threads.append(threading.Thread(target=web.serve_forever, daemon=True))
    cups = QuietServer((HOST, 631), FakeCups)
    threads.append(threading.Thread(target=cups.serve_forever, daemon=True))
    smb_dir = None
    try:   # 0.48.0: a file server (SMB2) on 10.0.2.2 port 445, like the Dell's Samba
        import tempfile
        sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tests'))
        import smb_server
        smb_dir = tempfile.mkdtemp(prefix='moki-smb-')
        open(os.path.join(smb_dir, 'hello.txt'), 'w').write('Hello from the Dell share!\n')
        os.mkdir(os.path.join(smb_dir, 'sub'))
        open(os.path.join(smb_dir, 'sub', 'inner.txt'), 'w').write('inside sub\n')
        smb = smb_server.Server(smb_dir, 'joe', 'secret', port=445, host=HOST); smb.serve(); SMB_SERVER.append(smb)
        os.environ['MOKI_TEST_SMB_DIR'] = smb_dir
    except Exception as e:
        print(f'  (SMB test server not started: {e})')
    for t in threads: t.start()
    device_sockets, device_servers = listeners()
    secure = secure_sites()
    if secure:
        os.environ['MOKI_TEST_HTTPS_HELPER'], os.environ['MOKI_TEST_HTTPS_GOOD'], os.environ['MOKI_TEST_HTTPS_BAD'] = (str(p) for p in secure[:3])
        device_servers += secure[3]
    else:
        print('  (openssl missing: the secure-page tests are skipped)')
    pings, ping_thread = [], None
    try:
        code = 0
        for binary in binaries:
            p = subprocess.Popen(shlex.split(binary) + [TAP], stdout=subprocess.PIPE, text=True)
            for line in p.stdout:
                print(line, end='', flush=True)
                if 'SERVING' in line:
                    ping_thread = threading.Thread(target=pinger, args=(pings,)); ping_thread.start()
            code = p.wait()
            if ping_thread: ping_thread.join(); ping_thread = None
            if cups:   # only net-host prints; later binaries scan 10.0.2.2 and must see a router
                cups.shutdown(); cups.server_close(); cups = None
            if code: break
    finally:
        stop.set(); web.shutdown()
        if cups: cups.shutdown()
        for srv in device_servers: srv.shutdown()
        for t in device_sockets: t.close()
        remove_tap()
    if code != 0:
        print('NETWORK TEST FAILED (exit %d)' % code); return 1
    if len(pings) != 5:
        print('LINUX PINGED MOKI 64: %d of 5 replies - FAILED' % len(pings)); return 1
    print('  Linux pinged MOKI 64: 5 of 5 replies')
    for need in ('DHCP discover', 'DHCP request', 'DHCP release', 'DNS moki.test', 'HTTP /big.bin', 'IPP Print-Job') + (('HTTPS https://localhost:',) if secure else ()):
        if not any(line == need or line.startswith(need) for line in log):
            print('MISSING FROM THE SERVER LOG: ' + need); return 1
    return 0

if __name__ == '__main__':
    sys.exit(main())
