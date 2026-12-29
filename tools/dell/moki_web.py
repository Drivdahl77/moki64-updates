# MOKI64's window to the Dell's browser (0.99.0). MOKI sends this over SSH and runs it there; nothing has to be installed for it except
# Xvfb (a screen nobody sees), x11vnc (which shares that screen) and a browser. Standard input and output are the link to MOKI.
# To MOKI everything goes in pieces: what it is (1 byte), how long (3 bytes), then that: 0 the shared screen (RFB), 1 a new sharing begins (after
# every change of size: x11vnc is started again, some versions of it cannot follow), 2 a line for a person, 3 the last line: it did not work.
# From MOKI come the messages of RFB and two of our own: 0xF0, 1, 0, 4, width, height: the window has this size now; 0xF0, 2, 0, 0: from here on the
# messages are for the new sharing.
# The browser keeps running when MOKI goes away and is found again the next time. Its files are in ~/moki-browser.
import ctypes as C, os, select, shutil, signal, socket, struct, subprocess, sys, threading, time
HOME = os.path.expanduser('~'); DIR = os.path.join(HOME, 'moki-browser'); DISPLAY = ':' + os.environ.get('MOKI_DISPLAY', '77')
def piece(kind, data=b''): return bytes([kind]) + struct.pack('>I', len(data))[1:] + data
def tell(text): os.write(1, piece(2, text.encode('ascii', 'replace')))
def stop(text): os.write(1, piece(3, text.encode('ascii', 'replace'))); sys.exit(1)
def start(args, log, env):
    with open(os.path.join(DIR, log), 'ab') as f:
        if f.tell() > 1000000: f.truncate(0)
        return subprocess.Popen(args, stdin=subprocess.DEVNULL, stdout=f, stderr=f, env=env, start_new_session=True, cwd=HOME)
def find(names):
    for n in names:
        p = shutil.which(n)
        if p: return p
    return None

class Attr(C.Structure): _fields_ = [('x', C.c_int), ('y', C.c_int), ('w', C.c_int), ('h', C.c_int), ('bw', C.c_int), ('depth', C.c_int), ('visual', C.c_void_p), ('root', C.c_ulong), ('cls', C.c_int),
    ('bg', C.c_int), ('wg', C.c_int), ('bs', C.c_int), ('planes', C.c_ulong), ('pixel', C.c_ulong), ('su', C.c_int), ('cmap', C.c_ulong), ('mi', C.c_int), ('map', C.c_int), ('aem', C.c_long), ('yem', C.c_long),
    ('dnp', C.c_long), ('override', C.c_int), ('screen', C.c_void_p)]
class Any(C.Structure): _fields_ = [('type', C.c_int), ('serial', C.c_ulong), ('send', C.c_int), ('dpy', C.c_void_p), ('parent', C.c_ulong), ('window', C.c_ulong)]
class Conf(C.Structure): _fields_ = Any._fields_ + [('x', C.c_int), ('y', C.c_int), ('w', C.c_int), ('h', C.c_int), ('bw', C.c_int), ('above', C.c_ulong), ('detail', C.c_int), ('mask', C.c_ulong)]
class Msg(C.Structure): _fields_ = [('type', C.c_int), ('serial', C.c_ulong), ('send', C.c_int), ('dpy', C.c_void_p), ('window', C.c_ulong), ('kind', C.c_ulong), ('format', C.c_int), ('l', C.c_long * 5)]
class Event(C.Union): _fields_ = [('type', C.c_int), ('any', Any), ('conf', Conf), ('msg', Msg), ('pad', C.c_long * 24)]
class Changes(C.Structure): _fields_ = [('x', C.c_int), ('y', C.c_int), ('w', C.c_int), ('h', C.c_int), ('bw', C.c_int), ('sibling', C.c_ulong), ('mode', C.c_int)]
class Res(C.Structure): _fields_ = [('ts', C.c_ulong), ('cts', C.c_ulong), ('ncrtc', C.c_int), ('crtcs', C.POINTER(C.c_ulong)), ('noutput', C.c_int), ('outputs', C.POINTER(C.c_ulong)), ('nmode', C.c_int), ('modes', C.c_void_p)]
class Mode(C.Structure): _fields_ = [('id', C.c_ulong), ('w', C.c_uint), ('h', C.c_uint), ('clock', C.c_ulong), ('hs', C.c_uint), ('he', C.c_uint), ('ht', C.c_uint), ('skew', C.c_uint), ('vs', C.c_uint), ('ve', C.c_uint), ('vt', C.c_uint),
    ('name', C.c_char_p), ('nlen', C.c_uint), ('flags', C.c_ulong)]

# A window manager of the smallest kind: the browser's windows fill the screen, boxes that belong to a window stand in the middle, and the one on top has the keys.
class Manager:
    def __init__(s):
        x = s.x = C.CDLL('libX11.so.6'); L = C.c_ulong; P = C.c_void_p; I = C.c_int
        for name, res, args in (('XOpenDisplay', P, [C.c_char_p]), ('XDefaultRootWindow', L, [P]), ('XSelectInput', I, [P, L, C.c_long]), ('XPending', I, [P]), ('XNextEvent', I, [P, P]), ('XSync', I, [P, I]), ('XFlush', I, [P]),
            ('XConnectionNumber', I, [P]), ('XMapWindow', I, [P, L]), ('XRaiseWindow', I, [P, L]), ('XSetInputFocus', I, [P, L, I, L]), ('XMoveResizeWindow', I, [P, L, I, I, C.c_uint, C.c_uint]), ('XConfigureWindow', I, [P, L, C.c_uint, P]),
            ('XGetWindowAttributes', I, [P, L, P]), ('XInternAtom', L, [P, C.c_char_p, I]), ('XChangeProperty', I, [P, L, L, L, I, I, P, I]), ('XGetTransientForHint', I, [P, L, P]), ('XQueryTree', I, [P, L, P, P, P, P]), ('XFree', I, [P]),
            ('XGetWindowProperty', I, [P, L, L, C.c_long, C.c_long, I, L, P, P, P, P, P]), ('XSendEvent', I, [P, L, I, C.c_long, P]), ('XCreateSimpleWindow', L, [P, L, I, I, C.c_uint, C.c_uint, C.c_uint, L, L])):
            f = getattr(x, name); f.restype = res; f.argtypes = args
        s.quiet = C.CFUNCTYPE(I, P, P)(lambda a, b: 0); x.XSetErrorHandler(s.quiet)
        s.d = x.XOpenDisplay(DISPLAY.encode())
        if not s.d: raise OSError('no display')
        s.root = x.XDefaultRootWindow(s.d); s.w = s.h = 0; s.managed = []
        x.XSelectInput(s.d, s.root, 0x100000 | 0x80000)                       # SubstructureRedirect, SubstructureNotify
        s.check = x.XCreateSimpleWindow(s.d, s.root, -9, -9, 1, 1, 0, 0, 0)
        s.put(s.root, '_NET_SUPPORTING_WM_CHECK', 'WINDOW', [s.check]); s.put(s.check, '_NET_SUPPORTING_WM_CHECK', 'WINDOW', [s.check])
        s.put(s.root, '_NET_SUPPORTED', 'ATOM', [s.atom(a) for a in ('_NET_SUPPORTING_WM_CHECK', '_NET_ACTIVE_WINDOW', '_NET_WM_STATE', '_NET_WM_STATE_MAXIMIZED_VERT', '_NET_WM_STATE_MAXIMIZED_HORZ', '_NET_WM_STATE_FULLSCREEN', '_NET_WM_WINDOW_TYPE', '_NET_WORKAREA')])
    def atom(s, n): return s.x.XInternAtom(s.d, n.encode(), 0)
    def put(s, w, name, kind, values):
        a = (C.c_ulong * len(values))(*values); s.x.XChangeProperty(s.d, w, s.atom(name), s.atom(kind), 32, 0, a, len(values))
    def attr(s, w):
        a = Attr(); return a if s.x.XGetWindowAttributes(s.d, w, C.byref(a)) else None
    def longs(s, w, name):
        t = C.c_ulong(); f = C.c_int(); n = C.c_ulong(); left = C.c_ulong(); p = C.c_void_p()
        if s.x.XGetWindowProperty(s.d, w, s.atom(name), 0, 64, 0, 0, C.byref(t), C.byref(f), C.byref(n), C.byref(left), C.byref(p)): return []
        r = [C.cast(p, C.POINTER(C.c_ulong))[i] for i in range(n.value)] if p.value and f.value == 32 else []
        if p.value: s.x.XFree(p)
        return r
    def box(s, w):                                                             # a dialog?
        t = C.c_ulong()
        if s.x.XGetTransientForHint(s.d, w, C.byref(t)) and t.value: return True
        return s.atom('_NET_WM_WINDOW_TYPE_DIALOG') in s.longs(w, '_NET_WM_WINDOW_TYPE')
    def place(s, w):
        if s.box(w):
            a = s.attr(w)
            if a: ww, hh = min(a.w, s.w), min(a.h, s.h); s.x.XMoveResizeWindow(s.d, w, (s.w - ww) // 2, (s.h - hh) // 2, ww, hh)
        else:
            s.put(w, '_NET_WM_STATE', 'ATOM', [s.atom('_NET_WM_STATE_MAXIMIZED_VERT'), s.atom('_NET_WM_STATE_MAXIMIZED_HORZ')]); s.x.XMoveResizeWindow(s.d, w, 0, 0, s.w, s.h)
    def focus(s, w):
        s.x.XRaiseWindow(s.d, w); s.x.XSetInputFocus(s.d, w, 1, 0); s.put(s.root, '_NET_ACTIVE_WINDOW', 'WINDOW', [w])
    def take(s, w):
        if w in s.managed: s.managed.remove(w)
        s.managed.append(w); s.put(w, 'WM_STATE', 'WM_STATE', [1, 0]); s.place(w); s.x.XMapWindow(s.d, w); s.x.XSync(s.d, 0); s.focus(w)
    def adopt(s):                                                              # the windows that are there already
        r = C.c_ulong(); p = C.c_ulong(); k = C.POINTER(C.c_ulong)(); n = C.c_uint()
        if s.x.XQueryTree(s.d, s.root, C.byref(r), C.byref(p), C.byref(k), C.byref(n)):
            for w in [k[i] for i in range(n.value)]:
                a = s.attr(w)
                if a and a.map == 2 and not a.override and a.cls == 1 and w != s.check: s.take(w)
            if n.value: s.x.XFree(k)
    def size(s, w, h):
        s.w, s.h = w, h
        try: s.screen(w, h)
        except Exception as e: print('screen size:', e, file=sys.stderr)
        s.put(s.root, '_NET_WORKAREA', 'CARDINAL', [0, 0, w, h]); s.put(s.root, '_NET_NUMBER_OF_DESKTOPS', 'CARDINAL', [1]); s.put(s.root, '_NET_CURRENT_DESKTOP', 'CARDINAL', [0])
        for m in s.managed: s.place(m)
        s.x.XFlush(s.d)
    def screen(s, w, h):                                                       # the hidden screen itself gets this size
        a = s.attr(s.root)
        if a and (a.w, a.h) == (w, h): return
        r = C.CDLL('libXrandr.so.2'); P = C.c_void_p; L = C.c_ulong
        r.XRRGetScreenResources.restype = C.POINTER(Res); r.XRRGetScreenResources.argtypes = [P, L]; r.XRRCreateMode.restype = L; r.XRRCreateMode.argtypes = [P, L, C.POINTER(Mode)]; r.XRRAddOutputMode.argtypes = [P, L, L]
        r.XRRSetCrtcConfig.argtypes = [P, C.POINTER(Res), L, L, C.c_int, C.c_int, L, C.c_ushort, P, C.c_int]; r.XRRSetScreenSize.argtypes = [P, L, C.c_int, C.c_int, C.c_int, C.c_int]
        res = r.XRRGetScreenResources(s.d, s.root); crtc, out = res.contents.crtcs[0], res.contents.outputs[0]; name = b'moki%dx%d' % (w, h)
        have = {}
        ms = C.cast(res.contents.modes, C.POINTER(Mode))
        for i in range(res.contents.nmode): have[(ms[i].w, ms[i].h)] = ms[i].id
        mode = have.get((w, h))
        if not mode:
            m = Mode(0, w, h, w * h * 60, w, w, w, 0, h, h, h, name, len(name), 0); mode = r.XRRCreateMode(s.d, s.root, C.byref(m))
        r.XRRAddOutputMode(s.d, out, mode); o = (L * 1)(out)
        r.XRRSetCrtcConfig(s.d, res, crtc, 0, 0, 0, 0, 1, None, 0)
        r.XRRSetScreenSize(s.d, s.root, w, h, w * 254 // 960, h * 254 // 960); r.XRRSetCrtcConfig(s.d, res, crtc, 0, 0, 0, mode, 1, o, 1); s.x.XSync(s.d, 0)
    def work(s):
        e = Event()
        while s.x.XPending(s.d):
            s.x.XNextEvent(s.d, C.byref(e)); t = e.type
            if t == 20:                                                        # a window wants to be seen
                a = s.attr(e.any.window)
                if a and a.override: s.x.XMapWindow(s.d, e.any.window)
                elif a: s.take(e.any.window)
            elif t == 23:                                                      # a window wants another place or size
                c = e.conf
                if c.window in s.managed: s.place_again(c)
                else: k = Changes(c.x, c.y, c.w, c.h, c.bw, c.above, c.detail); s.x.XConfigureWindow(s.d, c.window, c.mask, C.byref(k))
            elif t in (17, 18):                                                # gone or hidden
                if e.any.window in s.managed:
                    s.managed.remove(e.any.window)
                    if s.managed: s.focus(s.managed[-1])
            elif t == 33 and e.msg.kind == s.atom('_NET_ACTIVE_WINDOW') and e.msg.window in s.managed:
                s.managed.remove(e.msg.window); s.managed.append(e.msg.window); s.focus(e.msg.window)
        s.x.XFlush(s.d)
    def place_again(s, c):
        if s.box(c.window):
            a = s.attr(c.window); w = min(c.w if c.mask & 4 else a.w, s.w); h = min(c.h if c.mask & 8 else a.h, s.h); s.x.XMoveResizeWindow(s.d, c.window, (s.w - w) // 2, (s.h - h) // 2, w, h)
        else:
            s.place(c.window); a = s.attr(c.window)                             # it stays as large as the screen: tell it so
            e = Event(); C.memset(C.byref(e), 0, C.sizeof(e))
            n = (C.c_int * 48).from_buffer(e); n[0] = 22; q = (C.c_ulong * 24).from_buffer(e); q[4] = c.window; q[5] = c.window; n[12] = 0; n[13] = 0; n[14] = s.w; n[15] = s.h
            s.x.XSendEvent(s.d, c.window, 0, 0x20000, C.byref(e))

def cookie(path):                                                              # who may look at the hidden screen: only this person
    key = os.urandom(16); f = lambda b: struct.pack('>H', len(b)) + b
    with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), 'wb') as o:
        o.write(struct.pack('>H', 0xffff) + f(b'') + f(DISPLAY[1:].encode()) + f(b'MIT-MAGIC-COOKIE-1') + f(key))
def alive(name):
    try:
        with open(os.path.join(DIR, name)) as f: pid = int(f.read())
        with open('/proc/%d/stat' % pid) as f: return pid if f.read().rsplit(')', 1)[1].split()[0] != 'Z' else 0
    except Exception: return 0
def remember(name, pid):
    with open(os.path.join(DIR, name), 'w') as f: f.write(str(pid))

def main():
    os.makedirs(DIR, mode=0o700, exist_ok=True); sys.stderr = open(os.path.join(DIR, 'moki.log'), 'a', buffering=1)
    screen = find(['Xvfb']); share = find(['x11vnc']); web = find(['google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser', 'brave-browser', 'firefox', 'firefox-esr'])
    missing = [n for n, p in (('xvfb', screen), ('x11vnc', share)) if not p]
    if missing: stop('The Dell needs ' + ' and '.join(missing) + ' first. Type this on the Dell: sudo apt install ' + ' '.join(missing))
    if not web: stop('There is no Firefox, Chrome or Chromium on the Dell.')
    auth = os.path.join(DIR, 'screen.key'); env = dict(os.environ, DISPLAY=DISPLAY, XAUTHORITY=auth, NO_AT_BRIDGE='1', GDK_BACKEND='x11', MOZ_ENABLE_WAYLAND='0')
    env.pop('WAYLAND_DISPLAY', None); os.environ['XAUTHORITY'] = auth
    before = alive('link.pid')                                                 # a MOKI that went away without a word
    if before and before != os.getpid():
        try: os.kill(before, signal.SIGTERM); time.sleep(0.3)
        except OSError: pass
    signal.signal(signal.SIGTERM, lambda *a: sys.exit(0)); remember('link.pid', os.getpid())
    if not alive('screen.pid'):
        tell('Starting a screen on the Dell...'); cookie(auth); p = start([screen, DISPLAY, '-screen', '0', '1920x1080x24', '-nolisten', 'tcp', '-auth', auth], 'screen.log', env)
        remember('screen.pid', p.pid); remember('web.pid', 0)
        for i in range(100):
            if os.path.exists('/tmp/.X11-unix/X' + DISPLAY[1:]) or p.poll() is not None: break
            time.sleep(0.1)
        time.sleep(0.2)
        if p.poll() is not None: stop('The Dell could not make a screen. See moki-browser/screen.log there.')
    for i in range(30):
        try: m = Manager(); break
        except OSError: time.sleep(0.1)
    else: stop('The Dell could not open its new screen.')
    w, h = 1000, 640
    if len(sys.argv) > 2: w, h = int(sys.argv[1]), int(sys.argv[2])
    m.size(w, h); m.adopt()
    if not m.managed:
        tell('Starting the browser on the Dell...')
        prof = os.path.join(DIR, 'firefox' if 'firefox' in web else 'chrome'); os.makedirs(prof, mode=0o700, exist_ok=True)
        args = [web, '--profile', prof, '--no-remote'] if 'firefox' in web else [web, '--user-data-dir=' + prof, '--no-first-run', '--no-default-browser-check', '--password-store=basic', '--ozone-platform=x11', '--disable-gpu']
        args += os.environ.get('MOKI_WEB_ARGS', '').split()
        p = start(args, 'web.log', env); remember('web.pid', p.pid)
        for i in range(300):
            m.work()
            if m.managed or p.poll() is not None: break
            time.sleep(0.1)
        if not m.managed: stop('The browser on the Dell did not start. See moki-browser/web.log there.')
    def sharing():
        a, b = socket.socketpair()
        v = subprocess.Popen([share, '-inetd', '-display', DISPLAY, '-auth', auth, '-nopw', '-noxrecord', '-nobell', '-noprimary', '-nosetprimary', '-wait', '10', '-defer', '10', '-o', os.path.join(DIR, 'share.log')], stdin=b, stdout=b, stderr=subprocess.DEVNULL, env=env)
        b.close(); a.setblocking(False); return a, v
    relay(sharing, m)

def farewell(a, v):                                                            # x11vnc leaves by itself when its line closes; sometimes it hangs, so nobody waits for it
    try: a.close()
    except Exception: pass
    def wait():
        for stop, after in ((None, 2.0), (v.terminate, 1.0), (v.kill, 5.0)):
            if stop: stop()
            try: v.wait(after); return
            except subprocess.TimeoutExpired: pass
    t = threading.Thread(target=wait); t.start()

def relay(sharing, m):
    xfd = m.x.XConnectionNumber(m.d); inq = b''; os.set_blocking(1, False); a = None; tomoki = b''; again = 0.0; asleep = 0; born = 0.0
    try:
        while True:
            if not a or (again and time.time() >= again):
                if a: farewell(a, v)
                a, v = sharing(); born = time.time(); again = 0.0; old = True; hello = 14; toserver = b''; tomoki += piece(1)     # old: what comes from MOKI is still for the last one
            r, w, _ = select.select([0, xfd] + ([a] if len(tomoki) < 1 << 18 else []), ([a] if toserver else []) + ([1] if tomoki else []), [], max(0.0, again - time.time()) if again else 1.0)
            m.work()
            if 0 in r:
                d = os.read(0, 65536)
                if not d: return
                inq += d
                while inq:
                    if hello and not old: k = min(hello, len(inq)); toserver += inq[:k]; inq = inq[k:]; hello -= k; continue
                    t = inq[0]; n = {0: 20, 3: 10, 4: 8, 5: 6}.get(t)
                    if t == 2: n = 4 + 4 * struct.unpack('>H', inq[2:4])[0] if len(inq) >= 4 else 4
                    elif t == 6: n = 8 + struct.unpack('>I', inq[4:8])[0] if len(inq) >= 8 else 8
                    elif t == 0xF0: n = 4 + struct.unpack('>H', inq[2:4])[0] if len(inq) >= 4 else 4
                    elif old: n = {0x52: 12, 1: 1}.get(t, n)                 # the greeting of a sharing that was ended before it began
                    if n is None or n > 1 << 21: print('what is', t, file=sys.stderr); return
                    if len(inq) < n: break
                    if t == 0xF0:
                        if inq[1] == 2: old = False
                        elif inq[1] == 1 and n == 8:
                            x, y = struct.unpack('>HH', inq[4:8])
                            if 200 <= x <= 1920 and 150 <= y <= 1080 and (x, y) != (m.w, m.h): m.size(x, y); again = time.time() + 0.15
                    elif not old: toserver += inq[:n]
                    inq = inq[n:]
            if a in r:
                try: d = a.recv(65536)
                except BlockingIOError: d = None
                except OSError: d = b''
                if d == b'':                                                     # x11vnc went away: once more, but not forever
                    asleep = 1 if time.time() - born > 30 else asleep + 1          # a good while of work in between: that counts afresh
                    print(time.strftime('%d %H:%M:%S'), 'x11vnc ended by itself', asleep, file=sys.stderr)
                    if asleep > 5: return
                    farewell(a, v); a = None; time.sleep(0.2); continue
                if d: tomoki += piece(0, d)
            if toserver:
                try: toserver = toserver[a.send(toserver):]
                except BlockingIOError: pass
                except OSError: toserver = b''
            if tomoki:
                try: tomoki = tomoki[os.write(1, tomoki[:65536]):]
                except BlockingIOError: pass
            if not m.managed and not alive('web.pid'):                              # closed on purpose: say so, or MOKI would connect again
                os.set_blocking(1, True); rest = tomoki + piece(3, b'The browser on the Dell was closed.')
                while rest: rest = rest[os.write(1, rest):]
                return
    finally:
        if a: farewell(a, v)
if __name__ == '__main__':
    try: main()
    except BrokenPipeError: pass
