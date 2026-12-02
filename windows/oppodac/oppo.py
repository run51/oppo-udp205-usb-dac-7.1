"""The OPPO on the network: found on port 23 (IP control), driven by it, its vidinfo (what the DAC is given), and its
player patch over SSH (when the OPPO has SSH: a mod such as jb_overlay or SuperSub) or on a USB stick, with this PC as its update server."""
import concurrent.futures
import hashlib
import io
import ipaddress
import json
import os
import re
import shlex
import socket
import tarfile
import threading
import time
import urllib.request
import zipfile

from .common import Release, Settings, data_dir, log, read_json, write_json

SOURCES = ("BD-PLAYER", "HDMI-IN", "ARC-HDMI-OUT", "OPTICAL-IN", "COAXIAL-IN", "USB-AUDIO-IN", "HDMI-IN-BYPASS")
USB_DAC_INPUT = 5
VIDINFO_PORT = 8436


# ------------------------------------------------------------------------------------------------ finding the OPPO

def lan_networks():
    """The /24 networks of this PC's own IPv4 addresses (not loopback, link-local or virtual 172.x)."""
    nets = []
    try:
        names = socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET)
        addrs = [n[4][0] for n in names]
    except OSError:
        addrs = []
    try:   # the address used to reach the outside, even when the host name resolves to nothing useful
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("192.0.2.1", 9))
        addrs.insert(0, s.getsockname()[0])
        s.close()
    except OSError:
        pass
    for a in addrs:
        ip = ipaddress.ip_address(a)
        if ip.is_loopback or ip.is_link_local or not ip.is_private:
            continue
        net = ipaddress.ip_network(a + "/24", strict=False)
        if net not in nets:
            nets.append(net)
    return nets[:3]


def probe23(ip, timeout=0.6):
    """What answers on port 23: the OPPO's IP control (#QPW), a Telnet server (it holds the port), or nothing."""
    try:
        s = socket.create_connection((str(ip), 23), timeout=timeout)
    except OSError:
        return None
    with s:
        try:
            s.settimeout(1.5)
            s.sendall(b"#QPW\r")
            data, end = b"", time.time() + 1.5
            while time.time() < end:
                try:
                    chunk = s.recv(512)
                except socket.timeout:
                    break
                if not chunk:
                    break
                data += chunk
                if data[:1] == b"\xff":
                    return {"ip": str(ip), "kind": "telnet"}
                if b"@QPW" in data or b"@OK" in data:
                    text = data.decode("latin-1").upper()
                    return {"ip": str(ip), "kind": "oppo", "power": "on" if " ON" in text else "off"}
        except OSError:
            pass
    return {"ip": str(ip), "kind": "other"}


def find_oppos():
    """Every OPPO answering on port 23 in this PC's networks (about 2 s for a /24)."""
    found = []
    hosts = [h for n in lan_networks() for h in n.hosts()]
    with concurrent.futures.ThreadPoolExecutor(max_workers=96) as ex:
        for r in ex.map(probe23, hosts):
            if r and r["kind"] in ("oppo", "telnet"):
                found.append(r)
    log("OPPO search: %d addresses, found %s" % (len(hosts), [f["ip"] + ":" + f["kind"] for f in found]))
    return found


def port_open(ip, port, timeout=0.8):
    try:
        with socket.create_connection((ip, port), timeout=timeout):
            return True
    except OSError:
        return False


# ------------------------------------------------------------------------------------------------ IP control

class IpControl:
    """One command at a time on port 23 (the OPPO answers "@CMD OK …")."""
    lock = threading.Lock()

    @classmethod
    def send(cls, ip, command, timeout=4.0):
        with cls.lock:
            try:
                s = socket.create_connection((ip, 23), timeout=3)
            except OSError as ex:
                raise RuntimeError("no_ip_control") from ex
            with s:
                s.sendall(command.encode("ascii") + b"\r")
                data, end = b"", time.time() + timeout
                while time.time() < end:
                    s.settimeout(max(0.1, end - time.time()))
                    try:
                        chunk = s.recv(512)
                    except socket.timeout:
                        break
                    if not chunk:
                        break
                    data += chunk
                    if b"\r" in data or b"\n" in data:
                        break
                if data[:1] == b"\xff":
                    raise RuntimeError("telnet")
                # the UDP-205 answers "@OK 0 BD-PLAYER" (other firmwares "@QIS OK 0 BD-PLAYER"): "OK 0 BD-PLAYER"
                text = data.decode("latin-1").strip().splitlines()[0].strip() if data.strip() else ""
                m = re.match(r"@(?:[A-Z]{3} )?(.*)$", text)
                return (m.group(1) if m else text).strip()

    @classmethod
    def status(cls, ip):
        """power, input, volume, as the OPPO says them (in standby only the power answers)."""
        out = {"power": None, "input": None, "input_id": None, "volume": None, "muted": None}
        try:
            r = cls.send(ip, "#QPW")
        except RuntimeError as ex:
            out["error"] = str(ex)
            return out
        out["power"] = "on" if "ON" in r.upper() else "off"
        if out["power"] != "on":
            return out
        try:
            m = re.match(r"OK (\d+)\b\s*(.*)$", cls.send(ip, "#QIS"))
            if m:
                out["input_id"] = int(m.group(1))
                out["input"] = m.group(2).strip() or SOURCES[int(m.group(1))]
            m = re.search(r"OK\s+(\d+|MUTE)", cls.send(ip, "#QVL"))
            if m:
                out["muted"] = m.group(1) == "MUTE"
                out["volume"] = None if out["muted"] else int(m.group(1))
            m = re.match(r"OK\s+(\S+)", cls.send(ip, "#QVR"))         # the player's firmware, as "20XRU-65-0131"
            if m:
                out["firmware"] = m.group(1)
        except (RuntimeError, IndexError, ValueError):
            pass
        return out

    ACTIONS = {"power_on": "#PON", "power_off": "#POF", "usb_dac": "#SIS %d" % USB_DAC_INPUT, "player": "#SIS 0",
               "hdmi_in": "#SIS 1", "mute": "#MUT", "pure_audio": "#PUR", "volume_up": "#VUP", "volume_down": "#VDN"}

    @classmethod
    def action(cls, ip, name, value=None):
        if name == "volume":
            return cls.send(ip, "#SVL %d" % max(0, min(100, int(value))))
        if name not in cls.ACTIONS:
            raise RuntimeError("unknown_action")
        slow = name.startswith("power") or name in ("usb_dac", "player", "hdmi_in")   # an input switch answers late
        return cls.send(ip, cls.ACTIONS[name], timeout=8 if slow else 4)


# ------------------------------------------------------------------------------------------------ vidinfo

def vidinfo_audio(ip):
    """GET :8436/audio of the player patch's vidinfo (or oppo-dv-mkv's): what the USB receiver and the DAC are given."""
    with urllib.request.urlopen("http://%s:%d/audio" % (ip, VIDINFO_PORT), timeout=3) as r:
        return json.load(r)


def signal_view(a):
    """vidinfo's /audio -> what the page shows."""
    usb = (a or {}).get("usb") or {}
    dac = usb.get("dac") or {}
    return {"rate": usb.get("rate"), "format": usb.get("format"), "dsd": usb.get("dsd"), "mqa": usb.get("mqa"),
            "dac_mode": dac.get("mode"), "dac_source": dac.get("source"), "muted": dac.get("muted"),
            "volume": dac.get("volume"), "age": usb.get("age"), "vidinfo": (a or {}).get("version")}


# ------------------------------------------------------------------------------------------------ the player patch

class Patch:
    """The player patch of the latest release (its zip's "2-Player-patch (USB stick)/AutoScript"), as the bundle the
    patch's own update.sh downloads from this PC, and as a USB stick."""
    EXEC = ("install.sh", "mchfix.sh", "dac71.sh", "update.sh", "bdpprog", "vidinfo")
    lock = threading.Lock()

    @classmethod
    def folder(cls):
        d = os.path.join(data_dir(), "patch")
        os.makedirs(d, exist_ok=True)
        return d

    @classmethod
    def files(cls):
        root = os.path.join(Release.part("2-Player-patch"), "AutoScript")
        out = {}
        for base, _, names in os.walk(root):
            for n in names:
                p = os.path.join(base, n)
                with open(p, "rb") as f:
                    out[os.path.relpath(p, root).replace(os.sep, "/")] = f.read()
        return out

    @classmethod
    def meta(cls):
        """{"version", "md5"} of the bundle served now, built from the release when it changed."""
        with cls.lock:
            files = cls.files()
            m = re.search(rb"^VERSION=([0-9][0-9.]*)\s*$", files.get("install.sh", b""), re.M)
            if not m:
                raise RuntimeError("not_a_player_patch")
            version = m.group(1).decode()
            bundle = os.path.join(cls.folder(), "bundle.tar.gz")
            meta = read_json(os.path.join(cls.folder(), "meta.json"), {}) or {}
            if meta.get("version") == version and os.path.isfile(bundle):
                return meta
            buf = io.BytesIO()
            with tarfile.open(fileobj=buf, mode="w:gz") as tar:
                for name in sorted(files):
                    ti = tarfile.TarInfo("AutoScript/" + name)
                    ti.size, ti.mtime = len(files[name]), int(time.time())
                    ti.mode = 0o755 if os.path.basename(name) in cls.EXEC else 0o644
                    tar.addfile(ti, io.BytesIO(files[name]))
            with open(bundle, "wb") as f:
                f.write(buf.getvalue())
            meta = {"version": version, "md5": hashlib.md5(buf.getvalue()).hexdigest()}
            write_json(os.path.join(cls.folder(), "meta.json"), meta)
            return meta

    @classmethod
    def bundle(cls):
        cls.meta()
        with open(os.path.join(cls.folder(), "bundle.tar.gz"), "rb") as f:
            return f.read()

    MENU_CONF = b"app=dac\n"       # the player patch's Setup menu: installed by OPPO DAC 7.1 (its name and rows)

    @classmethod
    def server_conf(cls, url):
        return ("# OPPO DAC 7.1 for Windows: the player patch asks it for its updates at every start\nSERVER=%s\n" % url).encode()

    @classmethod
    def write_stick(cls, drive, server_url=None, uninstall=False):
        """AutoScript/… at the root of a USB stick (drive: "E:\\"), with server.conf (updates) or UNINSTALL."""
        files = cls.files()
        if server_url and not uninstall:
            files["oppo-dac71/server.conf"] = cls.server_conf(server_url)
        if not uninstall:
            files["oppo-dac71/menu.conf"] = cls.MENU_CONF
        if uninstall:
            files["UNINSTALL"] = b""
        root = os.path.join(drive, "AutoScript")
        for name, data in files.items():
            p = os.path.join(root, *name.split("/"))
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, "wb") as f:
                f.write(data)
        if not uninstall:
            try:
                os.remove(os.path.join(root, "UNINSTALL"))
            except OSError:
                pass
        for old in ("oppo-dac71-result.txt", "oppo-dac71.log"):
            try:
                os.remove(os.path.join(drive, old))
            except OSError:
                pass
        return sorted(files)

    @classmethod
    def stick_result(cls, drive):
        try:
            with open(os.path.join(drive, "oppo-dac71-result.txt"), encoding="utf-8", errors="replace") as f:
                return f.read().strip()
        except OSError:
            return None

    # what the patch on the OPPO says of itself (update.sh, at the OPPO's start, when this PC is its server)
    @classmethod
    def record(cls, query, client_ip, event):
        import urllib.parse
        q = urllib.parse.parse_qs(query)
        val = lambda k: re.sub(r"[^\w .:()+\-/,]", "", (q.get(k) or [""])[0])[:200]
        rep = {"ip": client_ip, "version": val("have") or None, "mchfix": val("mchfix") or None, "event": event,
               "to": val("to") or None, "result": val("result") or None, "at": int(time.time())}
        if event == "updated" and rep["to"]:
            rep["version"] = rep["to"]
        write_json(os.path.join(cls.folder(), "report.json"), rep)
        return rep

    @classmethod
    def report(cls):
        return read_json(os.path.join(cls.folder(), "report.json"), None)


class OppoSsh:
    """SSH to the OPPO as root (dropbear, from a mod such as jb_overlay): the password set in the settings, else none, empty,
    then jb_overlay's default one. No SFTP there: files go through `cat`."""
    DEFAULT_PASSWORD = "oppo"

    def __init__(self, ip, password=None):
        import paramiko
        self.pk = paramiko
        self.default_password = False
        try:
            sock = socket.create_connection((ip, 22), timeout=10)
        except OSError:
            raise RuntimeError("no_ssh")
        t = paramiko.Transport(sock)
        try:
            t.start_client(timeout=15)
            tries = [password] if password else ["none", "", self.DEFAULT_PASSWORD]
            for attempt in tries:
                try:
                    if attempt == "none":
                        t.auth_none("root")
                    else:
                        t.auth_password("root", attempt)
                except (paramiko.BadAuthenticationType, paramiko.AuthenticationException):
                    continue
                if t.is_authenticated():
                    self.default_password = attempt == self.DEFAULT_PASSWORD
                    break
        except (paramiko.SSHException, OSError, EOFError) as ex:
            t.close()
            log("SSH to %s: %r" % (ip, ex))
            raise RuntimeError("no_ssh")
        if not t.is_authenticated():
            t.close()
            raise RuntimeError("oppo_auth")
        self.t = t

    def run(self, command, on_line=None, timeout=300):
        chan = self.t.open_session()
        chan.settimeout(timeout)
        chan.exec_command(command)
        buf, lines = b"", []
        while True:
            data = chan.recv(4096)
            if not data:
                break
            buf += data
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                text = line.decode("utf-8", "replace").rstrip("\r")
                lines.append(text)
                if on_line:
                    on_line(text)
        if buf:
            lines.append(buf.decode("utf-8", "replace"))
        return chan.recv_exit_status(), lines

    def put(self, path, data):
        chan = self.t.open_session()
        chan.settimeout(120)
        chan.exec_command("cat > %s" % shlex.quote(path))
        chan.sendall(data)
        chan.shutdown_write()
        if chan.recv_exit_status() != 0:
            raise RuntimeError("upload_failed")

    def close(self):
        self.t.close()


def patch_status_ssh(ip, password=None):
    """The patch's version and channels 3-8 state, read over SSH."""
    s = OppoSsh(ip, password)
    try:
        _, lines = s.run("D=/mnt/ubi_boot/oppo-dac71; echo \"v=$(cat $D/version 2>/dev/null)\"; "
                         "echo \"m=$( [ -f $D/mchfix.sh ] && sh $D/mchfix.sh status 2>/dev/null | sed -n 1p)\"; "
                         "echo \"s=$(sed -n 's/^SERVER=//p' $D/server.conf 2>/dev/null)\"; "
                         "echo \"d=$( [ -f /mnt/ubi_boot/bdpprog ] && grep -l 'oppo-dv-mkv boot wrapper' /mnt/ubi_boot/bdpprog >/dev/null 2>&1 && echo yes)\"", timeout=30)
        kv = dict(ln.split("=", 1) for ln in lines if "=" in ln)
        return {"version": kv.get("v") or None, "mchfix": kv.get("m") or None, "server": kv.get("s") or None,
                "dvmkv": kv.get("d") == "yes", "default_password": s.default_password}
    finally:
        s.close()


def patch_over_ssh(ip, password, server_url, uninstall, add):
    """Installs (or removes) the player patch over SSH: the same installer as the USB stick, run from /tmp."""
    meta = Patch.meta()
    s = OppoSsh(ip, password)
    try:
        add("SSH root@%s: connected%s" % (ip, " (jb_overlay's default password)" if s.default_password else ""))
        s.put("/tmp/oppodac-patch.tar.gz", Patch.bundle())
        add("sent: player patch %s" % meta["version"])
        conf = Patch.server_conf(server_url).decode() if server_url else ""
        script = ("set -e; rm -rf /tmp/oppodac-patch; mkdir /tmp/oppodac-patch; cd /tmp/oppodac-patch; "
                  "gunzip -c /tmp/oppodac-patch.tar.gz | tar -xf -; "
                  + ("printf %s > AutoScript/oppo-dac71/server.conf; " % shlex.quote(conf) if conf else "")
                  + ("touch AutoScript/UNINSTALL; " if uninstall else "printf 'app=dac\\n' > AutoScript/oppo-dac71/menu.conf; ")
                  + "DAC71_SRC=/tmp/oppodac-patch/AutoScript DAC71_LOG=/tmp/oppodac-patch/install.log "
                  "DAC71_RESULT=/tmp/oppodac-patch/result.txt DAC71_LOCK=/tmp/oppodac-patch/lock sh AutoScript/install.sh || true; "
                  "cat /tmp/oppodac-patch/install.log; echo \"@@result $(cat /tmp/oppodac-patch/result.txt)\"; "
                  "cd /; rm -rf /tmp/oppodac-patch /tmp/oppodac-patch.tar.gz")
        _, lines = s.run(script, on_line=add, timeout=300)
        result = next((ln[9:] for ln in lines if ln.startswith("@@result ")), "")
        return {"ok": ("REMOVED" if uninstall else "INSTALLED") in result, "result": result, "version": meta["version"],
                "default_password": s.default_password}
    finally:
        s.close()
