"""This app by the clock (Windows' notification area), in place of OPPO's control panel: open the app, the format
Windows is given (8, 2 or 6 channels), the sample rate in use, quit. Windows only (pystray)."""
import os
import threading

from .common import Settings, log, resource

TEXT = {
    "fr": {"upd_title": "OPPO DAC 7.1 : mise à jour", "upd_app": "l’application %s", "upd_fw": "le firmware du DAC %s",
           "upd_patch": "le patch du lecteur %s", "upd_text": "Disponible : %s. Ouvrez OPPO DAC 7.1 › Mises à jour.",
           "open": "Ouvrir OPPO DAC 7.1", "format": "Format du pilote", "channels": "%d canaux, %d bits",
           "rate": "Fréquence : %s", "none": "DAC non branché", "quit": "Quitter"},
    "en": {"upd_title": "OPPO DAC 7.1: an update", "upd_app": "the app %s", "upd_fw": "the DAC firmware %s",
           "upd_patch": "the player patch %s", "upd_text": "Available: %s. Open OPPO DAC 7.1 › Updates.",
           "open": "Open OPPO DAC 7.1", "format": "Driver format", "channels": "%d channels, %d-bit",
           "rate": "Sample rate: %s", "none": "DAC not connected", "quit": "Quit"},
}


def _lang():
    lang = Settings.get().get("lang") or ""
    if lang in TEXT:
        return lang
    try:
        import locale
        return "fr" if (locale.getlocale()[0] or "").lower().startswith("fr") else "en"
    except Exception:          # noqa: BLE001
        return "en"


def run(impl, open_window, quit_app):
    """Shows the icon; returns at once (its own thread)."""
    try:
        import pystray
        from PIL import Image
    except ImportError as ex:
        log("no icon by the clock:", repr(ex))
        return None
    t = TEXT[_lang()]
    state = {"stream": None}

    def refresh():
        try:
            state["stream"] = impl.state().get("stream")
        except Exception:          # noqa: BLE001
            state["stream"] = None

    def rate_text(_item):
        s = state["stream"] or {}
        r = s.get("rate")
        return t["rate"] % ("%g kHz" % (r / 1000.0) if r else "—") if s.get("formats") else t["none"]

    def formats_menu():
        def items():
            refresh()
            s = state["stream"] or {}
            for f in s.get("formats") or []:
                yield pystray.MenuItem(t["channels"] % (f["channels"], f["bits"]), choose(f["id"]),
                                       checked=lambda _i, fid=f["id"]: (state["stream"] or {}).get("current") == fid, radio=True)
        return pystray.Menu(items)

    def choose(fid):
        def act(_icon, _item):
            try:
                impl.set_stream_format(fid)
            except Exception as ex:          # noqa: BLE001
                log("tray: format not set:", repr(ex))
            refresh()
        return act

    menu = pystray.Menu(
        pystray.MenuItem(t["open"], lambda *_: open_window(), default=True),
        pystray.MenuItem(t["format"], formats_menu()),
        pystray.MenuItem(rate_text, None, enabled=False),
        pystray.Menu.SEPARATOR,
        pystray.MenuItem(t["quit"], lambda icon, *_: (icon.stop(), quit_app())),
    )
    image = Image.open(resource("ui", "tray.ico"))
    icon = _sharp(pystray)("oppo-dac-71", image, "OPPO DAC 7.1", menu)
    threading.Thread(target=icon.run, daemon=True).start()
    threading.Thread(target=promote, daemon=True).start()
    threading.Thread(target=watch_updates, args=(impl, icon), daemon=True).start()
    log("icon by the clock: on")
    return icon


def _sharp(pystray):
    """pystray's icon, with tray.ico loaded at the size Windows shows by the clock (16 px at 100 %, 20 at 125 %…),
    from the picture drawn for that size: pystray would load the 32-pixel one and let Windows shrink it."""
    import ctypes
    try:
        ctypes.windll.shcore.SetProcessDpiAwareness(2)        # (the true size: this process has no other window)
    except Exception:          # noqa: BLE001 - set already, or an older Windows
        pass
    user32 = ctypes.windll.user32
    user32.LoadImageW.restype = ctypes.c_void_p
    user32.LoadImageW.argtypes = [ctypes.c_void_p, ctypes.c_wchar_p, ctypes.c_uint, ctypes.c_int, ctypes.c_int, ctypes.c_uint]

    class Icon(pystray.Icon):
        def _assert_icon_handle(self):
            if self._icon_handle:
                return
            n = user32.GetSystemMetrics(49)                     # SM_CXSMICON
            self._icon_handle = user32.LoadImageW(None, resource("ui", "tray.ico"), 1, n, n, 0x10)   # IMAGE_ICON, LR_LOADFROMFILE
            if not self._icon_handle:
                super()._assert_icon_handle()
    return Icon


def promote():
    """Windows 11 puts a new icon in the hidden part of the notification area (^). Like OPPO's own panel, this one is
    put in the bar, once: as soon as Windows has its entry (HKCU\\Control Panel\\NotifyIconSettings, written once the
    taskbar shows it, not while the screen is locked), IsPromoted = 1, unless there is a choice already (the user's)."""
    import sys
    import time
    import winreg
    me = os.path.join(os.path.basename(os.path.dirname(sys.executable)), os.path.basename(sys.executable)).lower()
    root = r"Control Panel\NotifyIconSettings"
    while True:                                                 # (until the user first sees the taskbar)
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, root) as k:
                for i in range(winreg.QueryInfoKey(k)[0]):
                    name = winreg.EnumKey(k, i)
                    with winreg.OpenKey(k, name, 0, winreg.KEY_READ | winreg.KEY_SET_VALUE) as e:
                        try:
                            path = winreg.QueryValueEx(e, "ExecutablePath")[0]
                        except OSError:
                            continue
                        if not str(path).lower().endswith("\\" + me):
                            continue
                        try:
                            winreg.QueryValueEx(e, "IsPromoted")
                            return                              # chosen already
                        except OSError:
                            winreg.SetValueEx(e, "IsPromoted", 0, winreg.REG_DWORD, 1)
                            log("icon by the clock: shown in the bar")
                            return
        except OSError:
            return                                              # (no such key: Windows 10, the icon shows as it is)
        time.sleep(10)


def updates(state):
    """What the release has that this PC, the DAC and the player have not: [(kind, version)] (as the page counts them)."""
    from .common import version_key
    r, out = state.get("release") or {}, []
    newer = lambda a, b: bool(a and b and version_key(a) and version_key(b) and version_key(a) > version_key(b))
    if newer(r.get("app"), (state.get("app") or {}).get("version")):
        out.append(("upd_app", r["app"]))
    fw = (state.get("device") or {}).get("firmware")
    if fw and r.get("firmware") and fw != r["firmware"] and str(fw).startswith("3."):
        out.append(("upd_fw", r["firmware"]))
    if newer(r.get("patch"), (state.get("patch") or {}).get("version")):
        out.append(("upd_patch", r["patch"]))
    return out


def watch_updates(impl, icon, first=120, every=6 * 3600):
    """A Windows notification by the clock when something new is out (once per version, while "check for updates"
    is on): the app, the DAC firmware (the DAC on 3.x only: OPPO's 1.18 is a choice), the player patch."""
    import json
    import time
    from .common import data_dir
    seen_file = os.path.join(data_dir(), "notified.json")
    time.sleep(first)
    while True:
        try:
            if Settings.get().get("check_updates"):
                found = updates(impl.state())
                try:
                    with open(seen_file, encoding="utf-8") as f:
                        seen = json.load(f)
                except (OSError, ValueError):
                    seen = []
                new = [u for u in found if "%s %s" % u not in seen]
                if new:
                    t = TEXT[_lang()]
                    icon.notify(t["upd_text"] % ", ".join(t[k] % v for k, v in found), t["upd_title"])
                    with open(seen_file, "w", encoding="utf-8") as f:
                        json.dump(sorted(set(seen) | {"%s %s" % u for u in found}), f)
                    log("updates told by the clock:", ", ".join("%s %s" % u for u in found))
        except Exception as ex:          # noqa: BLE001 - offline: next time
            log("update check by the clock:", repr(ex))
        time.sleep(every)
