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
    log("icon by the clock: on")
    return icon
