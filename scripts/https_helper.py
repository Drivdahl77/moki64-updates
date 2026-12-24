#!/usr/bin/env python3
"""The secure-page helper (MOKI 64 0.25.0).

MOKI 64 has no encryption of its own. When its Browser (or FETCH) wants an https:// page, it
asks this helper instead, the way a browser asks a proxy:

    GET https://example.com/path HTTP/1.0

The helper opens the secure connection with Python's ssl module, which checks the site's
certificate against the computer's own trusted certificates, and hands the page back to MOKI
64 as plain HTTP. If the certificate is not valid, the page is not fetched: MOKI 64 gets a
page that says why.

run.sh starts it on 127.0.0.1 (this computer only) on a free port and tells MOKI 64 the port
with -fw_cfg name=opt/moki/https. Inside QEMU's network, 10.0.2.2 is this computer.

It only fetches https:// addresses, only with GET, and passes back at most 4 MB.
"""
import html
import http.client
import socket
import ssl
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urljoin, urlsplit

LIMIT = 4_000_000 - 4096          # MOKI 64's page buffer is 4 MB, headers included
TIMEOUT = 20
USER_AGENT = 'Mozilla/5.0 (compatible; MOKI64/0.66.11; +simple pages)'


def message_page(title, text):
    return ('<!DOCTYPE html><html><head><title>%s</title></head><body><h1>%s</h1><p>%s</p></body></html>'
            % (html.escape(title), html.escape(title), text)).encode()


class Helper(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.0'
    server_version = 'MOKI64-https-helper'
    context = None                # an ssl.SSLContext; None = the computer's trusted certificates
    log_lines = None              # a list to append to (tests), or None

    def log_message(self, *a):
        pass

    def reply(self, status, ctype, body, location=None):
        self.send_response(status)
        self.send_header('Content-Type', ctype)
        if location:
            self.send_header('Location', location)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Connection', 'close')
        self.end_headers()
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def fail(self, status, title, text):
        self.reply(status, 'text/html; charset=utf-8', message_page(title, text))

    def do_GET(self):
        url = self.path
        if self.log_lines is not None:
            self.log_lines.append('HTTPS ' + url)
        parts = urlsplit(url)
        if parts.scheme != 'https' or not parts.hostname:
            return self.fail(400, 'Not a secure address', 'The helper only fetches https:// pages.')
        host, port = parts.hostname, parts.port or 443
        path = (parts.path or '/') + ('?' + parts.query if parts.query else '')
        context = self.context or ssl.create_default_context()
        conn = http.client.HTTPSConnection(host, port, timeout=TIMEOUT, context=context)
        try:
            conn.request('GET', path, headers={
                'User-Agent': USER_AGENT, 'Accept': 'text/html,text/plain;q=0.9,*/*;q=0.5',
                'Accept-Encoding': 'identity', 'Accept-Language': 'en', 'Connection': 'close'})
            resp = conn.getresponse()
            body = resp.read(LIMIT)
            ctype = resp.getheader('Content-Type', 'application/octet-stream')
            location = resp.getheader('Location')
            if location:
                location = urljoin(url, location)       # MOKI 64 gets a whole address
            self.reply(resp.status, ctype, body, location)
        except ssl.SSLCertVerificationError as e:
            self.fail(502, 'Not a trusted secure site',
                      'The site <b>%s</b> did not show a valid certificate (%s), so the page was not '
                      'opened. Someone could be pretending to be that site.'
                      % (html.escape(host), html.escape(str(e.verify_message or e.reason))))
        except ssl.SSLError as e:
            self.fail(502, 'Secure connection failed',
                      'The secure connection to <b>%s</b> did not work (%s).' % (html.escape(host), html.escape(str(e.reason or e))))
        except socket.gaierror:
            self.fail(502, 'Server not found',
                      'Your computer could not find a server called <b>%s</b>. Check the address for typing mistakes.' % html.escape(host))
        except (socket.timeout, TimeoutError):
            self.fail(504, 'The server stopped answering', '<b>%s</b> did not answer in %d seconds.' % (html.escape(host), TIMEOUT))
        except (ConnectionRefusedError, ConnectionResetError, OSError, http.client.HTTPException) as e:
            self.fail(502, 'Cannot connect', 'Your computer could not get the page from <b>%s</b> (%s).' % (html.escape(host), html.escape(str(e))))
        finally:
            conn.close()

    def do_POST(self):
        self.fail(405, 'Not supported', 'The helper only fetches pages.')


class Server(ThreadingHTTPServer):
    daemon_threads = True

    def handle_error(self, request, client_address):
        pass


def start(address='127.0.0.1', port=0, context=None, log_lines=None):
    """Starts the helper in a background thread. Returns the server (server_address[1] is the port)."""
    handler = type('BoundHelper', (Helper,), {'context': context, 'log_lines': log_lines})
    srv = Server((address, port), handler)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv


if __name__ == '__main__':
    srv = start()
    print('MOKI 64 secure-page helper on 127.0.0.1:%d (Ctrl+C stops it)' % srv.server_address[1])
    try:
        threading.Event().wait()
    except KeyboardInterrupt:
        pass
