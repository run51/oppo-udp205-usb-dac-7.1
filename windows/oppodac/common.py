"""Shared bits: version, data folder, settings, log, JSON helpers, the release's files."""
import io
import json
import os
import re
import sys
import threading
import time
import urllib.request
import zipfile

APP_NAME = "OPPO DAC 7.1"
VERSION = "0.1.6"
REPO = "run51/oppo-udp205-usb-dac-7.1"
UA = "OPPO-DAC-Windows/" + VERSION

WINDOWS = sys.platform == "win32"
SIMULATE = os.environ.get("OPPODAC_SIMULATE", "") == "1" or "--simulate" in sys.argv


def data_dir():
    base = os.environ.get("LOCALAPPDATA") or os.path.join(os.path.expanduser("~"), ".local", "share")
    d = os.path.join(base, APP_NAME)
    os.makedirs(d, exist_ok=True)
    return d


def resource(*parts):
    """A file shipped with the app (next to this package, or inside the PyInstaller bundle)."""
    frozen = getattr(sys, "_MEIPASS", None)
    base = os.path.join(frozen, "oppodac") if frozen else os.path.dirname(os.path.abspath(__file__))
    return os.path.join(base, *parts)


_log_lock = threading.Lock()
LOG = []


def log(*args):
    line = time.strftime("%H:%M:%S ") + " ".join(str(a) for a in args)
    with _log_lock:
        LOG.append(line)
        del LOG[:-500]
        try:
            with open(os.path.join(data_dir(), "oppodac.log"), "a", encoding="utf-8") as f:
                f.write(time.strftime("%Y-%m-%d ") + line + "\n")
        except OSError:
            pass
    try:
        print(line, flush=True)
    except (OSError, ValueError):
        pass


def read_json(path, default=None):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return default


def write_json(path, value):
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(value, f, ensure_ascii=False, indent=1)
    os.replace(tmp, path)


class Settings:
    """settings.json in the data folder: the OPPO's address, its SSH password if not the default, choices."""
    DEFAULTS = {"oppo_ip": "", "oppo_password": "", "serve_patch": True, "patch_port": 8099,
                "check_updates": True, "lang": "", "jailbreak": None, "player_region": ""}
    lock = threading.Lock()

    @classmethod
    def path(cls):
        return os.path.join(data_dir(), "settings-sim.json" if SIMULATE else "settings.json")

    @classmethod
    def get(cls):
        with cls.lock:
            s = dict(cls.DEFAULTS)
            s.update(read_json(cls.path(), {}) or {})
            return s

    @classmethod
    def update(cls, **changes):
        with cls.lock:
            s = dict(cls.DEFAULTS)
            s.update(read_json(cls.path(), {}) or {})
            s.update({k: v for k, v in changes.items() if k in cls.DEFAULTS})
            write_json(cls.path(), s)
            return s


def dac_target(t):
    """A firmware the app may write: OPPO's own 1.18, or one of this project's releases (3.40, 3.42...)."""
    return t == "1.18" or bool(re.fullmatch(r"3\.\d{2,3}", t or ""))


def version_key(v):
    """'3.40' -> (3, 40, 0, 1); '1.0.1-beta' -> (1, 0, 1, 0): a pre-release before its release."""
    m = re.match(r"^v?(\d+)\.(\d+)(?:\.(\d+))?(?:-([0-9A-Za-z.]+))?$", str(v or "").strip())
    if not m:
        return None
    return (int(m.group(1)), int(m.group(2)), int(m.group(3) or 0), 0 if m.group(4) else 1)


def http_get(url, timeout=20, accept=None):
    headers = {"User-Agent": UA}
    if accept:
        headers["Accept"] = accept
    with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=timeout) as r:
        return r.read()


class Release:
    """The latest release of the USB DAC 7.1 firmware on GitHub: its version, its zip (OPPO's driver installer and
    update tool, the firmware, the way back to OPPO's 0118, the player patch), kept in the data folder and fetched
    again only when the release changes. The app's own .exe comes with the same release."""
    lock = threading.Lock()
    info = None              # {"tag", "version", "zip_url", "stamp", "exe_url", "exe_name", "notes", "checked"}

    @classmethod
    def folder(cls):
        d = os.path.join(data_dir(), "release")
        os.makedirs(d, exist_ok=True)
        return d

    @classmethod
    def check(cls, force=False):
        with cls.lock:
            cached = cls.info or read_json(os.path.join(cls.folder(), "release.json"))
            if cached and not force and time.time() - cached.get("checked", 0) < 6 * 3600:
                cls.info = cached
                return cached
            if SIMULATE:
                cls.info = {"tag": "v3.40", "version": "3.40", "zip_url": "", "stamp": "sim", "exe_url": "",
                            "exe_name": "", "app_version": "0.1.1", "notes": "", "checked": int(time.time())}
                return cls.info
            try:
                api = os.environ.get("OPPODAC_RELEASE_API") or "https://api.github.com/repos/%s/releases/latest" % REPO   # tests
                rel = json.loads(http_get(api, accept="application/vnd.github+json"))
            except Exception as ex:          # noqa: BLE001 - offline: keep what we had
                log("release check failed:", repr(ex))
                return cached
            assets = rel.get("assets") or []
            z = next((a for a in assets if str(a.get("name", "")).endswith(".zip")), None)
            exe = next((a for a in assets if re.match(r"^OPPO-DAC-7\.1-\d[^-]*(-[a-z]+)?\.exe$", str(a.get("name", "")))), None)
            setup = next((a for a in assets if re.match(r"^OPPO-DAC-7\.1-Setup-.+\.exe$", str(a.get("name", "")))), None)
            app_version = None
            for a in (setup, exe):
                m = a and re.match(r"^OPPO-DAC-7\.1-(?:Setup-)?(.+)\.exe$", a["name"])
                if m:
                    app_version = m.group(1)
                    break
            tag = rel.get("tag_name") or ""
            cls.info = {"tag": tag, "version": tag.lstrip("v"), "zip_url": z and z["browser_download_url"],
                        "stamp": z and "%s %s" % (z.get("updated_at"), z.get("size")),
                        "exe_url": exe and exe["browser_download_url"], "exe_name": exe and exe["name"],
                        "setup_url": setup and setup["browser_download_url"], "setup_name": setup and setup["name"],
                        "app_version": app_version, "notes": rel.get("body") or "", "checked": int(time.time())}
            write_json(os.path.join(cls.folder(), "release.json"), cls.info)
            return cls.info

    @classmethod
    def unpacked(cls):
        """The release zip, unpacked in the data folder (downloaded when missing or changed). Returns its root."""
        info = cls.check()
        if not info or not info.get("zip_url"):
            raise RuntimeError("no_release")
        root = os.path.join(cls.folder(), "zip")
        mark = os.path.join(root, ".stamp")
        try:
            with open(mark, encoding="utf-8") as f:
                if f.read() == info["stamp"]:
                    return cls._top(root)
        except OSError:
            pass
        log("downloading", info["zip_url"])
        data = http_get(info["zip_url"], timeout=180)
        import shutil
        shutil.rmtree(root, ignore_errors=True)
        with zipfile.ZipFile(io.BytesIO(data)) as zf:
            for n in zf.namelist():
                if ".." in n.split("/") or n.startswith("/"):
                    continue
                zf.extract(n, root)
        with open(mark, "w", encoding="utf-8") as f:
            f.write(info["stamp"])
        return cls._top(root)

    @staticmethod
    def _top(root):
        subs = [d for d in os.listdir(root) if os.path.isdir(os.path.join(root, d))]
        return os.path.join(root, subs[0]) if len(subs) == 1 else root

    @classmethod
    def part(cls, prefix):
        """A folder of the unpacked zip by the start of its name: '0-USB-driver', '1-Firmware-update', …"""
        top = cls.unpacked()
        for d in os.listdir(top):
            if d.startswith(prefix):
                return os.path.join(top, d)
        raise RuntimeError("release_part_missing:" + prefix)
