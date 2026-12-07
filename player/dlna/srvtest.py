#!/usr/bin/env python3
# Host test of dlnaiso (oppo-dv-mkv's server, MIT, see LICENSE-oppo-dv-mkv) as the player patch runs it: built for the
# host, started with the patch's options (serve -p PORT -r REGDIR), URLs published with "add" as dlna.sh does, its
# NFSv3 answers read by a small ONC RPC client (MOUNT, LOOKUP, GETATTR, READ, READDIR) instead of the kernel's mount.
# Against a fake HTTP / WebDAV server (GET with Range, HEAD, PROPFIND Depth 0 / 1 / infinity, Basic authentication):
#  - an ISO URL: the NFS file is the HTTP file, byte for byte (reads across the 1 MiB cache blocks, the last block);
#  - a Blu-ray folder link (.../BDMV/index.bdmv, as Emby.Oppo pushes it), a DVD folder link (.../VIDEO_TS/VIDEO_TS.IFO)
#    and a reduced disc (only index, MovieObject, one playlist, its clip, its stream: Emby.Oppo's "movie only"): the
#    NFS file is a UDF image; a UDF reader written here (anchor, volume descriptors, file set, file entries, file
#    identifiers; tags' checksums and CRCs) finds every file of the folder by name with its content, and only the disc
#    folders (BDMV, CERTIFICATE, VIDEO_TS...), not the others;
#  - a URL with a login (http://user:pass@...) sends it; a folder with no BDMV / VIDEO_TS is not published (NOENT).
# python3 -I srvtest.py <dlnaiso built for the host>; prints "srvtest: N checks, passed" (exit 0) or the failures.
import base64, http.server, os, random, socket, socketserver, struct, subprocess, sys, tempfile, threading, time, urllib.parse

BIN = sys.argv[1]
TMP = tempfile.mkdtemp(prefix="omdlna-srvtest-")
checks = fails = 0
def check(c, what):
    global checks, fails
    checks += 1
    if not c: fails += 1; print("FAIL", what)

# ---- the content ---------------------------------------------------------------------------------------------------
rnd = random.Random(205)
def blob(n): return bytes(rnd.getrandbits(8) for _ in range(n)) if n < 4096 else rnd.randbytes(n)
FILES = {}   # path under the share -> bytes
def add(p, n): FILES[p] = blob(n)
add("Movies/Film.iso", 3 * 1048576 + 12345)
for base in ("Movies/Mon Film é", "Movies/Reduced"):
    add(base + "/BDMV/index.bdmv", 278); add(base + "/BDMV/MovieObject.bdmv", 1200)
    add(base + "/BDMV/PLAYLIST/00800.mpls", 5000); add(base + "/BDMV/CLIPINF/00800.clpi", 3000)
    add(base + "/BDMV/STREAM/00800.m2ts", 2 * 1048576 + 777)
    add(base + "/BDMV/BACKUP/index.bdmv", 278)
add("Movies/Mon Film é/BDMV/STREAM/00801.m2ts", 1048576)          # exactly one block
add("Movies/Mon Film é/BDMV/STREAM/00802.m2ts", 0)                # empty
add("Movies/Mon Film é/CERTIFICATE/id.bdmv", 100)
add("Movies/Mon Film é/Extras/notes.txt", 50)                      # not a disc folder: left out
add("Movies/Dvd/VIDEO_TS/VIDEO_TS.IFO", 12288); add("Movies/Dvd/VIDEO_TS/VTS_01_1.VOB", 1500000)
add("Movies/Dvd/AUDIO_TS/.keep", 0); add("Movies/Dvd/VIDEO_TS/._VTS_01_1.VOB", 4096)
add("Movies/NoDisc/clip.mkv", 2000)
DIRS = set()
for p in FILES:
    parts = p.split("/")
    for i in range(1, len(parts)): DIRS.add("/".join(parts[:i]))

# ---- the fake HTTP / WebDAV server -----------------------------------------------------------------------------------
AUTH = "Basic " + base64.b64encode(b"emby:s3cret").decode()
seen = {"auth": 0, "propfind": 0, "range": 0}
class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass
    def path_of(self):
        p = urllib.parse.unquote(urllib.parse.urlsplit(self.path).path)
        if p.startswith("/auth/"):
            if self.headers.get("Authorization") != AUTH: return None, 401
            seen["auth"] += 1; p = p[5:]
        return p.strip("/"), 200
    def send(self, code, body=b"", hdrs=()):
        self.send_response(code)
        for k, v in hdrs: self.send_header(k, v)
        self.send_header("Content-Length", str(len(body))); self.end_headers()
        if self.command != "HEAD": self.wfile.write(body)
    def do_HEAD(self): self.do_GET()
    def do_GET(self):
        p, c = self.path_of()
        if c != 200: return self.send(c, b"", [("WWW-Authenticate", 'Basic realm="x"')])
        if p not in FILES: return self.send(404)
        d = FILES[p]; r = self.headers.get("Range")
        if r and r.startswith("bytes="):
            a, b = r[6:].split("-"); a = int(a); b = int(b) if b else len(d) - 1; b = min(b, len(d) - 1)
            if a >= len(d): return self.send(416, b"", [("Content-Range", "bytes */%d" % len(d))])
            seen["range"] += 1
            return self.send(206, d[a:b + 1], [("Content-Range", "bytes %d-%d/%d" % (a, b, len(d))), ("Accept-Ranges", "bytes")])
        self.send(200, d, [("Accept-Ranges", "bytes")])
    def do_PROPFIND(self):
        n = int(self.headers.get("Content-Length") or 0); self.rfile.read(n)
        p, c = self.path_of()
        if c != 200: return self.send(c, b"", [("WWW-Authenticate", 'Basic realm="x"')])
        seen["propfind"] += 1
        depth = self.headers.get("Depth", "infinity")
        pre = "/auth/" if self.path.startswith("/auth/") else "/"
        if p in FILES: items = [p]
        elif p in DIRS or p == "":
            items = [p]
            for q in sorted(DIRS | set(FILES)):
                if p and not q.startswith(p + "/"): continue
                rest = q[len(p) + 1:] if p else q
                if depth == "1" and "/" in rest: continue
                if depth == "0": continue
                items.append(q)
        else: return self.send(404)
        out = ['<?xml version="1.0" encoding="utf-8"?><D:multistatus xmlns:D="DAV:">']
        for q in items:
            isdir = q not in FILES
            href = pre + urllib.parse.quote(q) + ("/" if isdir and q else "")
            prop = "<D:resourcetype><D:collection/></D:resourcetype>" if isdir else \
                   "<D:resourcetype/><D:getcontentlength>%d</D:getcontentlength>" % len(FILES[q])
            out.append("<D:response><D:href>%s</D:href><D:propstat><D:prop>%s</D:prop><D:status>HTTP/1.1 200 OK</D:status>"
                       "</D:propstat></D:response>" % (href, prop))
        out.append("</D:multistatus>")
        self.send(207, "".join(out).encode(), [("Content-Type", "application/xml; charset=utf-8"), ("DAV", "1")])
class S(socketserver.ThreadingMixIn, http.server.HTTPServer): daemon_threads = True
httpd = S(("127.0.0.1", 0), H); HP = httpd.server_address[1]
threading.Thread(target=httpd.serve_forever, daemon=True).start()

# ---- dlnaiso, with the patch's options -----------------------------------------------------------------------------
def freeport():
    s = socket.socket(); s.bind(("127.0.0.1", 0)); p = s.getsockname()[1]; s.close(); return p
NP = freeport(); REG = os.path.join(TMP, "iso")
srv = subprocess.Popen([BIN, "serve", "-p", str(NP), "-r", REG], stdin=subprocess.DEVNULL,
                       stdout=open(os.path.join(TMP, "dlnaiso.log"), "w"), stderr=subprocess.STDOUT)
def publish(name, url): return subprocess.call([BIN, "add", "-r", REG, name, url])
for _ in range(50):
    try: socket.create_connection(("127.0.0.1", NP), 0.2).close(); break
    except OSError: time.sleep(0.1)

# ---- a small ONC RPC client (record marking over TCP, AUTH_UNIX) ----------------------------------------------------
class RPC:
    def __init__(self): self.s = socket.create_connection(("127.0.0.1", NP)); self.xid = 1
    def call(self, prog, vers, proc, args=b""):
        self.xid += 1
        cred = struct.pack(">IIIII", 0, 0, 0, 0, 0)   # stamp, machine name "", uid, gid, no gids
        msg = struct.pack(">IIIIII", self.xid, 0, 2, prog, vers, proc) + struct.pack(">II", 1, len(cred)) + cred + struct.pack(">II", 0, 0) + args
        self.s.sendall(struct.pack(">I", 0x80000000 | len(msg)) + msg)
        data = b""; last = False
        while not last:
            mk, = struct.unpack(">I", self.rd(4)); last = mk >> 31; data += self.rd(mk & 0x7fffffff)
        xid, mt, rs, vf, vl = struct.unpack_from(">IIIII", data); assert xid == self.xid and mt == 1 and rs == 0
        o = 20 + vl; acc, = struct.unpack_from(">I", data, o); assert acc == 0, "accept_stat %d" % acc
        return data[o + 4:]
    def rd(self, n):
        b = b""
        while len(b) < n:
            c = self.s.recv(n - len(b)); assert c; b += c
        return b
def xstr(b): return struct.pack(">I", len(b)) + b + b"\0" * (-len(b) % 4)
def xopq(d, o): n, = struct.unpack_from(">I", d, o); return d[o + 4:o + 4 + n], o + 4 + n + (-n % 4)
r = RPC()
d = r.call(100005, 3, 1, xstr(b"/")); st, = struct.unpack_from(">I", d); ROOT, _ = xopq(d, 4)
check(st == 0 and len(ROOT) == 12, "MOUNT: the root handle")
def lookup(name):
    d = r.call(100003, 3, 3, xstr(ROOT) + xstr(name.encode()))
    st, = struct.unpack_from(">I", d)
    if st: return st, None, 0
    fh, o = xopq(d, 4); f, = struct.unpack_from(">I", d, o)
    size, = struct.unpack_from(">Q", d, o + 4 + 20) if f else (0,)
    return 0, fh, size
def read(fh, off, n):
    d = r.call(100003, 3, 6, xstr(fh) + struct.pack(">QI", off, n))
    st, = struct.unpack_from(">I", d); assert st == 0, "READ status %d" % st
    o = 4; f, = struct.unpack_from(">I", d, o); o += 4 + (84 if f else 0)
    cnt, eof = struct.unpack_from(">II", d, o); data, _ = xopq(d, o + 8)
    assert len(data) == cnt
    return data, eof
def readall(fh, size):
    out = bytearray(); off = 0
    while off < size:
        b, eof = read(fh, off, min(1048576, size - off))
        if not b: break
        out += b; off += len(b)
    return bytes(out)
def readdir():
    d = r.call(100003, 3, 16, xstr(ROOT) + struct.pack(">Q", 0) + b"\0" * 8 + struct.pack(">I", 8192))
    st, = struct.unpack_from(">I", d); o = 4; f, = struct.unpack_from(">I", d, o); o += 4 + (84 if f else 0) + 8
    names = []
    while struct.unpack_from(">I", d, o)[0]:
        o += 4 + 8; nm, o = xopq(d, o); o += 8; names.append(nm.decode())
    return names

URL = "http://127.0.0.1:%d/" % HP
# ---- an ISO ----------------------------------------------------------------------------------------------------------
check(publish("dmr1.iso", URL + "Movies/Film.iso") == 0, "add dmr1.iso")
st, fh, size = lookup("dmr1.iso"); iso = FILES["Movies/Film.iso"]
check(st == 0 and size == len(iso), "ISO: LOOKUP, its size (%d)" % size)
check(readall(fh, size) == iso, "ISO: the whole file through NFS, byte for byte")
b, eof = read(fh, 1048576 - 100, 300); check(b == iso[1048576 - 100:1048576 + 200], "ISO: a read across two cache blocks")
b, eof = read(fh, len(iso) - 10, 4096); check(b == iso[-10:] and eof, "ISO: the tail, EOF")
check(seen["range"] > 0, "ISO: fetched with HTTP Range requests")
check("dmr1.iso" in readdir(), "READDIR lists the published name")
st, _, _ = lookup("nothere.iso"); check(st == 2, "LOOKUP of an unpublished name: NOENT")

# ---- UDF reader ------------------------------------------------------------------------------------------------------
SEC = 2048
def crc_itu(b):
    c = 0
    for x in b:
        c ^= x << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021) & 0xffff if c & 0x8000 else (c << 1) & 0xffff
    return c
class UDF:
    def __init__(self, fh, size): self.fh, self.size, self.bad = fh, size, []
    def sec(self, s, n=1): return readall_at(self.fh, s * SEC, n * SEC)
    def tag(self, b, want, where):
        tid, ver, cks, _, serial, crc, crcl, loc = struct.unpack_from("<HHBBHHHI", b)
        if tid != want: self.bad.append("%s: tag %d, not %d" % (where, tid, want)); return False
        if (sum(b[0:4]) + sum(b[5:16])) & 255 != cks: self.bad.append("%s: tag checksum" % where)
        if crc_itu(b[16:16 + crcl]) != crc: self.bad.append("%s: descriptor CRC" % where)
        return True
    def walk(self):
        a = self.sec(256); self.tag(a, 2, "AVDP 256")
        last = self.size // SEC - 1; self.tag(self.sec(last), 2, "AVDP at the last sector")
        ln, loc = struct.unpack_from("<II", a, 16)
        self.pstart = None; fsd = None
        for k in range(ln // SEC):
            b = self.sec(loc + k); tid, = struct.unpack_from("<H", b)
            if tid == 8: break
            if tid == 5: self.tag(b, 5, "partition"); self.pstart, = struct.unpack_from("<I", b, 188)
            if tid == 6: self.tag(b, 6, "logical volume"); fsd, = struct.unpack_from("<I", b, 252)
        f = self.sec(self.pstart + fsd); self.tag(f, 256, "file set")
        rl, rlbn = struct.unpack_from("<II", f, 400)
        self.files = {}; self.dirs = []
        self.dir(rlbn, "")
    def fe(self, lbn, where):
        b = self.sec(self.pstart + lbn); self.tag(b, 261, where)
        ftype = b[27]; size, = struct.unpack_from("<Q", b, 56); lea, lad = struct.unpack_from("<II", b, 168)
        ads = [struct.unpack_from("<II", b, 176 + lea + i) for i in range(0, lad, 8)]
        return ftype, size, ads
    def data(self, ads, size):
        out = bytearray()
        for ln, pos in ads: out += readall_at(self.fh, (self.pstart + pos) * SEC, ln & 0x3fffffff)
        return bytes(out[:size])
    def dir(self, lbn, path):
        ftype, size, ads = self.fe(lbn, "dir " + path)
        d = self.data(ads, size); o = 0
        while o < len(d):
            t = d[o:o + 38]
            if not self.tag(d[o:o + ((38 + d[o + 19] + struct.unpack_from("<H", d, o + 36)[0] + 3) & ~3)], 257, "fid in " + path): return
            chars, lfi = d[o + 18], d[o + 19]; il, ilbn = struct.unpack_from("<II", d, o + 20); liu, = struct.unpack_from("<H", d, o + 36)
            nm = d[o + 38 + liu:o + 38 + liu + lfi]
            o += (38 + liu + lfi + 3) & ~3
            if chars & 8: continue   # parent
            name = nm[1:].decode("latin-1") if nm[0] == 8 else nm[1:].decode("utf-16-be")
            p = path + "/" + name if path else name
            if chars & 2: self.dirs.append(p); self.dir(ilbn, p)
            else:
                ft, sz, fads = self.fe(ilbn, p); self.files[p] = (sz, fads)
cache = {}
def readall_at(fh, off, n):
    out = bytearray()
    while n > 0:
        b, eof = read(fh, off, min(n, 1048576))
        if not b: break
        out += b; off += len(b); n -= len(b)
    return bytes(out)

def disc_case(name, url, base, expect_dirs):
    check(publish(name, url) == 0, "add " + name)
    st, fh, size = lookup(name)
    check(st == 0 and size > 0 and size % 1048576 == 0, "%s: LOOKUP, an image of whole MiB (%d)" % (name, size))
    if st: return
    u = UDF(fh, size); u.walk()
    check(not u.bad, "%s: UDF tags, checksums, CRCs %s" % (name, u.bad[:3]))
    want = {p[len(base) + 1:]: d for p, d in FILES.items() if p.startswith(base + "/") and p.split("/")[len(base.split("/"))] in expect_dirs
            and not p.split("/")[-1].startswith(".")}   # hidden files (._*, .DS_Store) left out by design
    check(sorted(u.files) == sorted(want), "%s: the files by name %s" % (name, sorted(set(u.files) ^ set(want))[:4]))
    for p, d in want.items():
        if p in u.files:
            sz, ads = u.files[p]
            check(sz == len(d) and u.data(ads, sz) == d, "%s: %s's content (%d bytes)" % (name, p, len(d)))
            if len(d): check(((u.pstart + ads[0][1]) * SEC) % 1048576 == 0, "%s: %s starts on its own 1 MiB block" % (name, p))
    return u

pf0 = seen["propfind"]
u = disc_case("dmr2.iso", URL + urllib.parse.quote("Movies/Mon Film é/BDMV/index.bdmv"), "Movies/Mon Film é", ("BDMV", "CERTIFICATE"))
check(seen["propfind"] > pf0, "Blu-ray folder: listed by PROPFIND")
check(not any(p.startswith("Extras") for p in (u.files if u else {})), "Blu-ray folder: Extras left out")
st, _, _ = lookup("dmr1.iso"); check(st == 0, "the older name stays readable for the server (dlna.sh drops its .url)")
disc_case("dmr3.iso", URL + "Movies/Reduced/BDMV/index.bdmv", "Movies/Reduced", ("BDMV",))
disc_case("dmr4.iso", URL + "Movies/Dvd/VIDEO_TS/VIDEO_TS.IFO", "Movies/Dvd", ("VIDEO_TS", "AUDIO_TS"))
# a login in the URL
a0 = seen["auth"]
check(publish("dmr5.iso", "http://emby:s3cret@127.0.0.1:%d/auth/Movies/Film.iso" % HP) == 0, "add dmr5.iso (login)")
st, fh, size = lookup("dmr5.iso")
check(st == 0 and readall(fh, size) == iso and seen["auth"] > a0, "a URL with a login: Basic authentication sent, the file read")
# a folder with no disc in it
publish("dmr6.iso", URL + "Movies/NoDisc/")
st, _, _ = lookup("dmr6.iso"); check(st != 0, "a folder with no BDMV / VIDEO_TS: not published (status %d)" % st)

srv.terminate(); httpd.shutdown()
print("srvtest: %d checks, %s (%s)" % (checks, "passed" if not fails else "%d FAILED" % fails, TMP))
sys.exit(1 if fails else 0)
