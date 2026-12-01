"""This app by the clock (Windows' notification area), in place of OPPO's control panel: open the app, the format
Windows is given (8, 2 or 6 channels), the sample rate in use, quit. Windows only (pystray)."""
import os
import threading

from .common import Settings, log, resource

TEXT = {
    "fr": {"open": "Ouvrir OPPO DAC 7.1", "format": "Format du pilote", "channels": "%d canaux, %d bits",
           "rate": "Fréquence : %s", "none": "DAC non branché", "quit": "Quitter"},
    "en": {"open": "Open OPPO DAC 7.1", "format": "Driver format", "channels": "%d channels, %d-bit",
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
    image = Image.open(resource("ui", "icon.png"))
    icon = pystray.Icon("oppo-dac-71", image, "OPPO DAC 7.1", menu)
    threading.Thread(target=icon.run, daemon=True).start()
    threading.Thread(target=promote, daemon=True).start()
    log("icon by the clock: on")
    return icon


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
