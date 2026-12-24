#!/usr/bin/env python3
"""Food inventory server. Standard library only (Python 3.8 or newer).

    python3 server.py                  run the server (port 8080)
    python3 server.py --set-password   choose or change the password
    python3 server.py --port 9000      use another port

Everything is kept in data/pantry.db (one SQLite file). Copy that file to back it up.
"""
import argparse, base64, datetime, getpass, hashlib, hmac, json, mimetypes, os, re, secrets
import sqlite3, sys, tempfile, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

HERE = os.path.dirname(os.path.abspath(__file__))
STATIC = os.path.join(HERE, "static")
DATA = os.environ.get("PANTRY_DATA", os.path.join(HERE, "data"))
DB_PATH = os.path.join(DATA, "pantry.db")
SESSION_DAYS = 180
MAX_BODY = 200_000

DEFAULT_CATEGORIES = ["Canned goods", "Dry goods", "Baking and spices", "Breakfast and cereal", "Snacks",
                      "Drinks", "Dairy and eggs", "Meat and fish", "Frozen", "Fresh produce",
                      "Sauces and condiments", "Oils and vinegars", "Household and paper", "Pet food", "Other"]
DEFAULT_LOCATIONS = ["Pantry", "Fridge", "Freezer", "Garage shelf", "Cellar"]

SCHEMA = """
CREATE TABLE IF NOT EXISTS settings(key TEXT PRIMARY KEY, value TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS sessions(token TEXT PRIMARY KEY, expires REAL NOT NULL);
CREATE TABLE IF NOT EXISTS categories(id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, sort INTEGER NOT NULL DEFAULT 0);
CREATE TABLE IF NOT EXISTS locations(id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, sort INTEGER NOT NULL DEFAULT 0);
CREATE TABLE IF NOT EXISTS items(
  id INTEGER PRIMARY KEY, name TEXT NOT NULL, category_id INTEGER REFERENCES categories(id) ON DELETE SET NULL,
  brand TEXT NOT NULL DEFAULT '', unit TEXT NOT NULL DEFAULT '', min_qty REAL NOT NULL DEFAULT 0,
  notes TEXT NOT NULL DEFAULT '', created REAL NOT NULL);
CREATE TABLE IF NOT EXISTS stock(
  id INTEGER PRIMARY KEY, item_id INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,
  qty REAL NOT NULL, location_id INTEGER REFERENCES locations(id) ON DELETE SET NULL,
  bought TEXT NOT NULL DEFAULT '', expires TEXT NOT NULL DEFAULT '', price REAL, note TEXT NOT NULL DEFAULT '');
CREATE TABLE IF NOT EXISTS shopping(
  id INTEGER PRIMARY KEY, item_id INTEGER REFERENCES items(id) ON DELETE SET NULL,
  name TEXT NOT NULL, qty REAL NOT NULL DEFAULT 1, done INTEGER NOT NULL DEFAULT 0);
CREATE TABLE IF NOT EXISTS history(
  id INTEGER PRIMARY KEY, ts REAL NOT NULL, action TEXT NOT NULL, item_name TEXT NOT NULL, qty REAL, note TEXT NOT NULL DEFAULT '');
CREATE INDEX IF NOT EXISTS stock_item ON stock(item_id);
"""

_fail_lock = threading.Lock()
_fails = {}   # ip -> (count, first_time, locked_until)


def connect():
    c = sqlite3.connect(DB_PATH, timeout=10)
    c.row_factory = sqlite3.Row
    c.execute("PRAGMA foreign_keys=ON")
    return c


def init_db():
    os.makedirs(DATA, exist_ok=True)
    c = connect()
    c.execute("PRAGMA journal_mode=WAL")
    c.executescript(SCHEMA)
    if c.execute("SELECT COUNT(*) FROM categories").fetchone()[0] == 0:
        for i, n in enumerate(DEFAULT_CATEGORIES):
            c.execute("INSERT INTO categories(name,sort) VALUES(?,?)", (n, i))
    if c.execute("SELECT COUNT(*) FROM locations").fetchone()[0] == 0:
        for i, n in enumerate(DEFAULT_LOCATIONS):
            c.execute("INSERT INTO locations(name,sort) VALUES(?,?)", (n, i))
    c.commit()
    c.close()


def hash_password(pw, salt=None):
    salt = salt or secrets.token_bytes(16)
    h = hashlib.pbkdf2_hmac("sha256", pw.encode("utf-8"), salt, 200_000)
    return base64.b64encode(salt).decode() + ":" + base64.b64encode(h).decode()


def check_password(pw, stored):
    try:
        s, h = stored.split(":")
        salt = base64.b64decode(s)
        want = base64.b64decode(h)
    except Exception:
        return False
    got = hashlib.pbkdf2_hmac("sha256", pw.encode("utf-8"), salt, 200_000)
    return hmac.compare_digest(got, want)


def get_setting(c, key):
    r = c.execute("SELECT value FROM settings WHERE key=?", (key,)).fetchone()
    return r[0] if r else None


def set_setting(c, key, value):
    c.execute("INSERT INTO settings(key,value) VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value", (key, value))


def set_password_cli():
    pw = getpass.getpass("New password (at least 6 characters): ")
    if len(pw) < 6:
        print("Too short."); return 1
    if getpass.getpass("Type it again: ") != pw:
        print("They did not match."); return 1
    init_db()
    c = connect()
    set_setting(c, "password", hash_password(pw))
    c.execute("DELETE FROM sessions")   # everyone has to sign in again
    c.commit(); c.close()
    print("Password saved. Everyone will have to sign in again.")
    return 0


class Bad(Exception):
    def __init__(self, msg, code=400):
        Exception.__init__(self, msg); self.msg = msg; self.code = code


def text(d, key, maxlen=120, required=False):
    v = d.get(key, "")
    if v is None: v = ""
    if not isinstance(v, str): raise Bad("%s must be text." % key)
    v = " ".join(v.split()) if key != "notes" else v.strip()
    if len(v) > maxlen: raise Bad("%s is too long." % key)
    if required and not v: raise Bad("Please fill in %s." % key)
    return v


def number(d, key, default=None, lo=0, hi=1_000_000):
    v = d.get(key, default)
    if v is None or v == "":
        if default is None and key != "price": raise Bad("Please give %s." % key)
        return default
    try: v = float(v)
    except Exception: raise Bad("%s must be a number." % key)
    if v != v or v < lo or v > hi: raise Bad("%s is out of range." % key)
    return v


def date_or_blank(d, key):
    v = d.get(key, "") or ""
    if v == "": return ""
    if not isinstance(v, str) or not re.match(r"^\d{4}-\d{2}-\d{2}$", v): raise Bad("%s must be a date." % key)
    try: datetime.date.fromisoformat(v)
    except ValueError: raise Bad("%s is not a real date." % key)
    return v


def log(c, action, name, qty=None, note=""):
    c.execute("INSERT INTO history(ts,action,item_name,qty,note) VALUES(?,?,?,?,?)", (time.time(), action, name, qty, note))
    c.execute("DELETE FROM history WHERE id NOT IN (SELECT id FROM history ORDER BY id DESC LIMIT 2000)")


def fnum(x):
    return int(x) if x == int(x) else round(x, 2)


def state(c):
    cats = [dict(r) for r in c.execute("SELECT id,name FROM categories ORDER BY sort,name")]
    locs = [dict(r) for r in c.execute("SELECT id,name FROM locations ORDER BY sort,name")]
    items = [dict(r) for r in c.execute("""
        SELECT i.id,i.name,i.category_id,i.brand,i.unit,i.min_qty,i.notes,
               COALESCE((SELECT SUM(qty) FROM stock WHERE item_id=i.id),0) AS qty,
               (SELECT MIN(expires) FROM stock WHERE item_id=i.id AND expires<>'') AS next_expiry
        FROM items i ORDER BY i.name COLLATE NOCASE""")]
    stock = [dict(r) for r in c.execute("SELECT id,item_id,qty,location_id,bought,expires,price,note FROM stock ORDER BY CASE WHEN expires='' THEN 1 ELSE 0 END, expires, id")]
    shop = [dict(r) for r in c.execute("SELECT id,item_id,name,qty,done FROM shopping ORDER BY done,id")]
    return {"categories": cats, "locations": locs, "items": items, "stock": stock, "shopping": shop,
            "today": datetime.date.today().isoformat()}


# ---------------------------------------------------------------------------------------- actions
def a_item(c, d):
    name = text(d, "name", 80, True)
    cat = d.get("category_id") or None
    if cat is not None and not c.execute("SELECT 1 FROM categories WHERE id=?", (cat,)).fetchone(): raise Bad("No such category.")
    vals = (name, cat, text(d, "brand", 60), text(d, "unit", 20), number(d, "min_qty", 0), text(d, "notes", 500))
    if d.get("id"):
        if not c.execute("SELECT 1 FROM items WHERE id=?", (d["id"],)).fetchone(): raise Bad("That item is gone.", 404)
        c.execute("UPDATE items SET name=?,category_id=?,brand=?,unit=?,min_qty=?,notes=? WHERE id=?", vals + (d["id"],))
        log(c, "edited", name)
        return {"id": d["id"]}
    cur = c.execute("INSERT INTO items(name,category_id,brand,unit,min_qty,notes,created) VALUES(?,?,?,?,?,?,?)", vals + (time.time(),))
    log(c, "new item", name)
    return {"id": cur.lastrowid}


def a_item_delete(c, d):
    r = c.execute("SELECT name FROM items WHERE id=?", (d.get("id"),)).fetchone()
    if not r: raise Bad("That item is gone.", 404)
    c.execute("DELETE FROM items WHERE id=?", (d["id"],))
    log(c, "deleted item", r[0])
    return {}


def check_loc(c, loc):
    if loc is not None and not c.execute("SELECT 1 FROM locations WHERE id=?", (loc,)).fetchone(): raise Bad("No such place.")


def a_stock(c, d):
    item = c.execute("SELECT id,name FROM items WHERE id=?", (d.get("item_id"),)).fetchone()
    if not item: raise Bad("That item is gone.", 404)
    loc = d.get("location_id") or None
    check_loc(c, loc)
    qty = number(d, "qty", None, 0, 100000)
    vals = (item["id"], qty, loc, date_or_blank(d, "bought"), date_or_blank(d, "expires"), number(d, "price", None, 0, 100000), text(d, "note", 120))
    if d.get("id"):
        if not c.execute("SELECT 1 FROM stock WHERE id=?", (d["id"],)).fetchone(): raise Bad("That entry is gone.", 404)
        c.execute("UPDATE stock SET item_id=?,qty=?,location_id=?,bought=?,expires=?,price=?,note=? WHERE id=?", vals + (d["id"],))
        log(c, "changed", item["name"], qty)
        return {"id": d["id"]}
    cur = c.execute("INSERT INTO stock(item_id,qty,location_id,bought,expires,price,note) VALUES(?,?,?,?,?,?,?)", vals)
    log(c, "added", item["name"], qty)
    return {"id": cur.lastrowid}


def a_stock_delete(c, d):
    r = c.execute("SELECT s.qty,i.name FROM stock s JOIN items i ON i.id=s.item_id WHERE s.id=?", (d.get("id"),)).fetchone()
    if not r: raise Bad("That entry is gone.", 404)
    c.execute("DELETE FROM stock WHERE id=?", (d["id"],))
    log(c, "removed", r["name"], r["qty"])
    return {}


def a_use(c, d):
    """Take an amount out of an item: the lot that expires first is used first."""
    item = c.execute("SELECT id,name FROM items WHERE id=?", (d.get("item_id"),)).fetchone()
    if not item: raise Bad("That item is gone.", 404)
    amount = number(d, "amount", 1, 0.0001, 100000)
    lots = c.execute("SELECT id,qty FROM stock WHERE item_id=? ORDER BY CASE WHEN expires='' THEN 1 ELSE 0 END, expires, id", (item["id"],)).fetchall()
    have = sum(l["qty"] for l in lots)
    if have <= 0: raise Bad("There is none of that left.")
    used = min(amount, have)
    left = used
    for l in lots:
        if left <= 1e-9: break
        take = min(left, l["qty"])
        if l["qty"] - take <= 1e-9: c.execute("DELETE FROM stock WHERE id=?", (l["id"],))
        else: c.execute("UPDATE stock SET qty=? WHERE id=?", (round(l["qty"] - take, 4), l["id"]))
        left -= take
    log(c, "used", item["name"], used)
    return {"used": used}


def a_shop(c, d):
    item_id = d.get("item_id") or None
    name = text(d, "name", 80, False)
    if item_id:
        r = c.execute("SELECT name FROM items WHERE id=?", (item_id,)).fetchone()
        if not r: raise Bad("That item is gone.", 404)
        name = name or r[0]
    if not name: raise Bad("Please type what to buy.")
    qty = number(d, "qty", 1, 0.0001, 100000)
    if item_id and c.execute("SELECT 1 FROM shopping WHERE item_id=? AND done=0", (item_id,)).fetchone(): return {"already": True}
    cur = c.execute("INSERT INTO shopping(item_id,name,qty) VALUES(?,?,?)", (item_id, name, qty))
    return {"id": cur.lastrowid}


def a_shop_toggle(c, d):
    r = c.execute("SELECT done FROM shopping WHERE id=?", (d.get("id"),)).fetchone()
    if not r: raise Bad("That line is gone.", 404)
    c.execute("UPDATE shopping SET done=? WHERE id=?", (0 if r[0] else 1, d["id"]))
    return {}


def a_shop_delete(c, d):
    c.execute("DELETE FROM shopping WHERE id=?", (d.get("id"),))
    return {}


def a_shop_low(c, d):
    added = 0
    for r in c.execute("""SELECT i.id,i.name,i.min_qty,COALESCE((SELECT SUM(qty) FROM stock WHERE item_id=i.id),0) AS q
                          FROM items i WHERE i.min_qty>0""").fetchall():
        if r["q"] < r["min_qty"] and not c.execute("SELECT 1 FROM shopping WHERE item_id=? AND done=0", (r["id"],)).fetchone():
            need = r["min_qty"] - r["q"]
            c.execute("INSERT INTO shopping(item_id,name,qty) VALUES(?,?,?)", (r["id"], r["name"], need if need == int(need) else round(need, 2)))
            added += 1
    return {"added": added}


def a_shop_bought(c, d):
    """Ticked lines go into the pantry (items you know) and leave the list."""
    moved = 0
    first = c.execute("SELECT id FROM locations ORDER BY sort,name LIMIT 1").fetchone()
    today = datetime.date.today().isoformat()
    for r in c.execute("SELECT id,item_id,name,qty FROM shopping WHERE done=1").fetchall():
        if r["item_id"]:
            c.execute("INSERT INTO stock(item_id,qty,location_id,bought) VALUES(?,?,?,?)", (r["item_id"], r["qty"], first[0] if first else None, today))
            log(c, "bought", r["name"], r["qty"])
            moved += 1
        c.execute("DELETE FROM shopping WHERE id=?", (r["id"],))
    return {"moved": moved}


def named_table(table):
    def save(c, d):
        name = text(d, "name", 40, True)
        try:
            if d.get("id"):
                if not c.execute("SELECT 1 FROM %s WHERE id=?" % table, (d["id"],)).fetchone(): raise Bad("That one is gone.", 404)
                c.execute("UPDATE %s SET name=? WHERE id=?" % table, (name, d["id"]))
                return {"id": d["id"]}
            n = c.execute("SELECT COALESCE(MAX(sort),0)+1 FROM %s" % table).fetchone()[0]
            cur = c.execute("INSERT INTO %s(name,sort) VALUES(?,?)" % table, (name, n))
            return {"id": cur.lastrowid}
        except sqlite3.IntegrityError:
            raise Bad("There is already one with that name.")
    def delete(c, d):
        c.execute("DELETE FROM %s WHERE id=?" % table, (d.get("id"),))
        return {}
    return save, delete


a_cat, a_cat_delete = named_table("categories")
a_loc, a_loc_delete = named_table("locations")


def a_password(c, d):
    old, new = d.get("old", ""), d.get("new", "")
    if not isinstance(old, str) or not isinstance(new, str): raise Bad("Bad request.")
    if not check_password(old, get_setting(c, "password") or ""): raise Bad("The old password is not right.", 403)
    if len(new) < 6: raise Bad("The new password needs at least 6 characters.")
    set_setting(c, "password", hash_password(new))
    return {}


ACTIONS = {
    "/api/item": a_item, "/api/item/delete": a_item_delete, "/api/stock": a_stock, "/api/stock/delete": a_stock_delete,
    "/api/use": a_use, "/api/shopping": a_shop, "/api/shopping/toggle": a_shop_toggle, "/api/shopping/delete": a_shop_delete,
    "/api/shopping/low": a_shop_low, "/api/shopping/bought": a_shop_bought,
    "/api/category": a_cat, "/api/category/delete": a_cat_delete, "/api/location": a_loc, "/api/location/delete": a_loc_delete,
    "/api/password": a_password,
}


# ---- quote of the day for MOKI 64 (0.56.2) -----------------------------------------------------------
# MOKI 64 cannot open https:// sites, so the Dell fetches the quote and MOKI asks for http://<dell>:8080/quote.txt.
# Plain text, no sign-in needed (it is a public quote). Quotes by ZenQuotes (https://zenquotes.io).
_quote = {"day": None, "text": None}
_FALLBACK = ["The best way out is always through. - Robert Frost",
             "It always seems impossible until it's done. - Nelson Mandela",
             "Well done is better than well said. - Benjamin Franklin"]

def _ascii(s):
    for a, b in (("\u2018", "'"), ("\u2019", "'"), ("\u201c", '"'), ("\u201d", '"'), ("\u2013", "-"), ("\u2014", "-"), ("\u2026", "...")):
        s = s.replace(a, b)
    return s.encode("ascii", "replace").decode()

def quote_text():
    import urllib.request
    day = datetime.date.today().isoformat()
    if _quote["day"] == day and _quote["text"]: return _quote["text"]
    try:
        req = urllib.request.Request("https://zenquotes.io/api/today", headers={"User-Agent": "pantry-moki/1.0"})
        with urllib.request.urlopen(req, timeout=6) as r: data = json.loads(r.read().decode("utf-8"))
        text = _ascii(data[0]["q"].strip()) + "\n\n- " + _ascii(data[0]["a"].strip()) + "\n\n(Quotes by ZenQuotes)"
        _quote["day"], _quote["text"] = day, text
        return text
    except Exception:
        if _quote["text"]: return _quote["text"]
        return _FALLBACK[datetime.date.today().toordinal() % len(_FALLBACK)] + "\n\n(Could not reach the quote service today.)"

# ---- MOKI 64 updates (0.66.86) ----------------------------------------------------------------------
# MOKI 64 cannot open https:// sites on the laptop either, so it asks the Dell for an update file:
#   http://<dell>:8080/update/<name>      ->  the file <name> from the public GitHub page below.
# Only plain file names are allowed (letters, digits, dot, dash, underscore), nothing else is fetched,
# and a file may be at most 4 MB (MOKI 64's download buffer). No sign-in is needed: the files are public.
import re as _re
UPDATE_BASE = os.environ.get("MOKI_UPDATE_BASE", "https://raw.githubusercontent.com/Drivdahl77/moki64-updates/main/")
_UPDATE_NAME = _re.compile(r"^[A-Za-z0-9._-]{1,64}$")
UPDATE_LIMIT = 4_000_000 - 4096

def update_file(name):
    """Returns (status, bytes). 400 bad name, 404 not there, 502 GitHub could not be reached, 413 too big."""
    import urllib.request, urllib.error
    if not _UPDATE_NAME.match(name) or name.startswith("."): return 400, b"Bad file name."
    try:
        req = urllib.request.Request(UPDATE_BASE + name, headers={"User-Agent": "pantry-moki/1.0", "Cache-Control": "no-cache"})
        with urllib.request.urlopen(req, timeout=20) as r: data = r.read(UPDATE_LIMIT + 1)
    except urllib.error.HTTPError as e:
        return (404, b"Not found.") if e.code == 404 else (502, b"GitHub said error %d." % e.code)
    except Exception:
        return 502, b"The Dell could not reach GitHub."
    if len(data) > UPDATE_LIMIT: return 413, b"File too big."
    return 200, data


class Handler(BaseHTTPRequestHandler):
    server_version = "Pantry"
    sys_version = ""

    def log_message(self, fmt, *args):
        if os.environ.get("PANTRY_QUIET"): return
        sys.stderr.write("%s %s\n" % (self.address_string(), fmt % args))

    # ---- helpers
    def send(self, code, body, ctype="application/json", extra=()):
        if isinstance(body, (dict, list)): body = json.dumps(body, separators=(",", ":")).encode()
        elif isinstance(body, str): body = body.encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("X-Frame-Options", "DENY")
        for k, v in extra: self.send_header(k, v)
        self.end_headers()
        if self.command != "HEAD": self.wfile.write(body)

    def token(self):
        for part in (self.headers.get("Cookie") or "").split(";"):
            k, _, v = part.strip().partition("=")
            if k == "pantry": return v
        return ""

    def signed_in(self, c):
        t = self.token()
        if not t: return False
        r = c.execute("SELECT expires FROM sessions WHERE token=?", (t,)).fetchone()
        return bool(r and r[0] > time.time())

    def body_json(self):
        if "application/json" not in (self.headers.get("Content-Type") or ""): raise Bad("Bad request.", 415)
        try: n = int(self.headers.get("Content-Length") or 0)
        except ValueError: raise Bad("Bad request.")
        if n < 0 or n > MAX_BODY: raise Bad("Too big.", 413)
        try: d = json.loads(self.rfile.read(n) or b"{}")
        except ValueError: raise Bad("Bad request.")
        if not isinstance(d, dict): raise Bad("Bad request.")
        return d

    # ---- routes
    def do_HEAD(self): self.do_GET()

    def do_GET(self):
        path = urlparse(self.path).path
        if path == "/quote.txt": return self.send(200, quote_text(), "text/plain; charset=utf-8")
        if path.startswith("/update/"):
            code, data = update_file(path[len("/update/"):])
            return self.send(code, data, "application/octet-stream" if code == 200 else "text/plain; charset=utf-8")
        try:
            if path.startswith("/api/"):
                c = connect()
                try:
                    if path == "/api/ping": return self.send(200, {"ok": True})
                    if path == "/api/session": return self.send(200, {"signed_in": self.signed_in(c), "has_password": bool(get_setting(c, "password"))})
                    if not self.signed_in(c): return self.send(401, {"error": "Please sign in."})
                    if path == "/api/state": return self.send(200, state(c))
                    if path == "/api/history":
                        rows = [dict(r) for r in c.execute("SELECT ts,action,item_name,qty,note FROM history ORDER BY id DESC LIMIT 200")]
                        return self.send(200, rows)
                    if path == "/api/backup":
                        fd, tmp = tempfile.mkstemp(suffix=".db"); os.close(fd)
                        try:
                            dst = sqlite3.connect(tmp); c.backup(dst); dst.close()
                            with open(tmp, "rb") as f: data = f.read()
                        finally: os.unlink(tmp)
                        name = "pantry-%s.db" % datetime.date.today().isoformat()
                        return self.send(200, data, "application/octet-stream", [("Content-Disposition", 'attachment; filename="%s"' % name)])
                    if path == "/api/export.csv":
                        out = ["item,category,brand,quantity,unit,place,bought,expires,price,note"]
                        q = """SELECT i.name,c.name AS cat,i.brand,s.qty,i.unit,l.name AS loc,s.bought,s.expires,s.price,s.note
                               FROM stock s JOIN items i ON i.id=s.item_id LEFT JOIN categories c ON c.id=i.category_id
                               LEFT JOIN locations l ON l.id=s.location_id ORDER BY i.name COLLATE NOCASE"""
                        def cell(v):
                            if isinstance(v, float): v = str(fnum(v))
                            v = "" if v is None else str(v)
                            if v and v[0] in "=+-@\t\r": v = "'" + v   # a spreadsheet must not run a cell as a formula
                            return '"' + v.replace('"', '""') + '"'
                        for r in c.execute(q): out.append(",".join(cell(x) for x in tuple(r)))
                        return self.send(200, "\n".join(out) + "\n", "text/csv; charset=utf-8",
                                         [("Content-Disposition", 'attachment; filename="pantry.csv"')])
                    return self.send(404, {"error": "Not found."})
                finally: c.close()
            self.static(path)
        except Bad as e: self.send(e.code, {"error": e.msg})
        except Exception as e:
            sys.stderr.write("ERROR %r\n" % (e,))
            self.send(500, {"error": "Something went wrong on the server."})

    def static(self, path):
        if path in ("", "/"): path = "/index.html"
        full = os.path.normpath(os.path.join(STATIC, path.lstrip("/")))
        if not full.startswith(STATIC + os.sep) or not os.path.isfile(full): return self.send(404, "Not found", "text/plain")
        ctype = mimetypes.guess_type(full)[0] or "application/octet-stream"
        if full.endswith(".webmanifest"): ctype = "application/manifest+json"
        with open(full, "rb") as f: data = f.read()
        self.send(200, data, ctype + ("; charset=utf-8" if ctype.startswith("text/") or ctype.endswith("javascript") else ""))

    def do_POST(self):
        path = urlparse(self.path).path
        c = None
        try:
            c = connect()
            d = self.body_json()
            if path == "/api/login":
                ip = self.client_address[0]
                with _fail_lock:
                    n, first, locked = _fails.get(ip, (0, time.time(), 0))
                    if locked > time.time(): raise Bad("Too many tries. Wait a minute.", 429)
                stored = get_setting(c, "password")
                if not stored: raise Bad("No password has been set yet. On the Dell run: python3 server.py --set-password", 403)
                pw = d.get("password", "")
                if isinstance(pw, str) and check_password(pw, stored):
                    with _fail_lock: _fails.pop(ip, None)
                    tok = secrets.token_urlsafe(32)
                    c.execute("DELETE FROM sessions WHERE expires<?", (time.time(),))
                    c.execute("INSERT INTO sessions(token,expires) VALUES(?,?)", (tok, time.time() + SESSION_DAYS * 86400))
                    c.commit()
                    cookie = "pantry=%s; Path=/; Max-Age=%d; HttpOnly; SameSite=Lax" % (tok, SESSION_DAYS * 86400)
                    return self.send(200, {"ok": True}, extra=[("Set-Cookie", cookie)])
                with _fail_lock:
                    if time.time() - first > 600: n, first = 0, time.time()
                    n += 1
                    _fails[ip] = (n, first, time.time() + 60 if n >= 5 else 0)
                time.sleep(0.4)
                raise Bad("That is not the password.", 403)
            if not self.signed_in(c): return self.send(401, {"error": "Please sign in."})
            if path == "/api/logout":
                c.execute("DELETE FROM sessions WHERE token=?", (self.token(),)); c.commit()
                return self.send(200, {"ok": True}, extra=[("Set-Cookie", "pantry=; Path=/; Max-Age=0; HttpOnly; SameSite=Lax")])
            fn = ACTIONS.get(path)
            if not fn: return self.send(404, {"error": "Not found."})
            c.execute("BEGIN IMMEDIATE")
            try:
                out = fn(c, d)
                c.commit()
            except BaseException:
                c.rollback(); raise
            out = out or {}
            out["state"] = state(c)
            return self.send(200, out)
        except Bad as e: self.send(e.code, {"error": e.msg})
        except sqlite3.Error as e:
            sys.stderr.write("DB ERROR %r\n" % (e,))
            self.send(500, {"error": "The database refused that."})
        except Exception as e:
            sys.stderr.write("ERROR %r\n" % (e,))
            self.send(500, {"error": "Something went wrong on the server."})
        finally:
            if c is not None: c.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=int(os.environ.get("PANTRY_PORT", "8080")))
    ap.add_argument("--host", default=os.environ.get("PANTRY_HOST", "0.0.0.0"))
    ap.add_argument("--set-password", action="store_true")
    a = ap.parse_args()
    if a.set_password: return set_password_cli()
    init_db()
    c = connect()
    if not get_setting(c, "password"):
        print("No password yet. Stop this (Ctrl+C) and run:  python3 server.py --set-password")
    c.close()
    srv = ThreadingHTTPServer((a.host, a.port), Handler)
    srv.daemon_threads = True
    print("Pantry is running on port %d. Open http://<this computer's address>:%d on your phone." % (a.port, a.port))
    try: srv.serve_forever()
    except KeyboardInterrupt: print("\nStopped.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
