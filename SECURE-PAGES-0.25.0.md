# Secure pages (https://) (MOKI 64 0.25.0)

The Browser and `FETCH` open `https://` addresses. Type one in, follow a link to one, or let a
page move to one: it just works, as long as MOKI 64 was started with `bash run.sh`.

## How it works

MOKI 64 has no encryption of its own. `run.sh` starts a small helper on your computer
(`scripts/https_helper.py`) and tells MOKI 64 its port. For a secure page MOKI 64 asks the
helper, the way a browser asks a proxy (`GET https://example.com/ HTTP/1.0`). The helper makes
the secure connection with Python's `ssl` module, checks the site's certificate against the
certificates your computer already trusts, and passes the page back.

- **Certificates are checked.** If a site's certificate is not valid (expired, for another
  name, or signed by nobody your computer trusts), the page is not opened; the Browser shows
  "Not a trusted secure site" and why.
- The helper listens on 127.0.0.1 only, so other computers on your network cannot use it. It
  only fetches `https://` addresses, only reads pages (GET), and passes back at most 4 MB.
- The stretch between the helper and MOKI 64 is inside your own computer (QEMU's network to
  127.0.0.1); only the part from your computer to the site goes over the internet, and that
  part is encrypted.
- The helper stops when MOKI 64 does.

## What to expect

Many big sites build their pages with JavaScript, which the Browser does not run, so some
secure sites show little. Wikipedia, documentation sites, blogs and news text pages work well.
FrogFind (`http://frogfind.com/`) still helps with the rest.

## When it does not work

| The Browser says | What to do |
|---|---|
| "the helper is not running" | Start MOKI 64 with `bash run.sh` (not with `MOKIE64_NET=none`) |
| Not a trusted secure site | The site's certificate is not valid. Nothing to fix on your side |
| Server not found | Check the address; your computer could not look the name up |
| Cannot connect | Is your computer online? |

`run.sh` prints "Secure pages (https://) will not work this time" if the helper could not start.

## Tests and rolling back

- `sh test-net.sh` (as root, with openssl) makes a test certificate authority, a trusted and an
  untrusted secure site, and runs the real helper on the test network: the Browser and FETCH open
  the trusted page, follow a redirect on it, and refuse the untrusted one.
- `bash rollback-to-0.24.0.sh` restores 0.24.0 and rebuilds.
