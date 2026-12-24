#!/usr/bin/env python3
"""MOKI 64 update helper (0.66.87). A small program of its own for the Dell. It does nothing else.

MOKI 64 cannot open https:// sites on the laptop, so it asks this helper over the home network:
    http://<dell>:8081/update/<name>   ->  the file <name> from the public GitHub page below.
Only plain file names are allowed (letters, digits, dot, dash, underscore); nothing else is fetched;
a file may be at most 4 MB (MOKI 64's download buffer). The files are public, so no sign-in.

Run:   python3 moki-update-helper.py            (port 8081)
Test:  http://192.168.1.217:8081/update/latest.txt   in a browser.
"""
import os, re, sys
import urllib.request, urllib.error
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

BASE = os.environ.get("MOKI_UPDATE_BASE", "https://raw.githubusercontent.com/Drivdahl77/moki64-updates/main/")
PORT = int(os.environ.get("MOKI_UPDATE_PORT", "8081"))
NAME = re.compile(r"^[A-Za-z0-9._-]{1,64}$")
LIMIT = 4_000_000 - 4096

def fetch(name):
    """(status, bytes): 400 bad name, 404 not there, 502 GitHub unreachable, 413 too big."""
    if not NAME.match(name) or name.startswith("."): return 400, b"Bad file name."
    try:
        req = urllib.request.Request(BASE + name, headers={"User-Agent": "moki-update-helper/1.0", "Cache-Control": "no-cache"})
        with urllib.request.urlopen(req, timeout=20) as r: data = r.read(LIMIT + 1)
    except urllib.error.HTTPError as e:
        return (404, b"Not found.") if e.code == 404 else (502, b"GitHub said error %d." % e.code)
    except Exception:
        return 502, b"The Dell could not reach GitHub."
    if len(data) > LIMIT: return 413, b"File too big."
    return 200, data

class Handler(BaseHTTPRequestHandler):
    server_version = "MokiUpdateHelper"
    def log_message(self, *a): pass
    def do_GET(self):
        path = self.path.split("?", 1)[0]
        if not path.startswith("/update/"): code, body = 404, b"Not found."
        else: code, body = fetch(path[len("/update/"):])
        self.send_response(code)
        self.send_header("Content-Type", "application/octet-stream" if code == 200 else "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

if __name__ == "__main__":
    print("MOKI 64 update helper on port %d. Stop it with Ctrl+C." % PORT)
    ThreadingHTTPServer(("0.0.0.0", PORT), Handler).serve_forever()
