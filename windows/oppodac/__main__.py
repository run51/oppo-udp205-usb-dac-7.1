"""OPPO DAC 7.1 for Windows: starts the page's server on this PC and opens it in an app window (Edge's app mode, else
the default browser). One copy at a time: a second start only shows the window again.
  --simulate   no OPPO needed: made-up answers (also OPPODAC_SIMULATE=1)
  --no-window  the server only (tests)
  --tray       at Windows' start: by the clock (notification area), no window
  --asio       from an ASIO host's "control panel" button: the app's window, on its sound page (the buffers)
  --install-driver / --remove-driver   the installer's steps (administrator)
  --port N     another port than 47205"""
import os
import shutil
import socket
import subprocess
import sys
import threading
import webbrowser

from .common import SIMULATE, VERSION, data_dir, log

DEFAULT_PORT = 47205


def arg(name, default=None):
    if name in sys.argv:
        i = sys.argv.index(name)
        if i + 1 < len(sys.argv):
            return sys.argv[i + 1]
    return default


def running(port):
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=0.5):
            return True
    except OSError:
        return False


def open_window(url):
    """A window of its own (app mode, a profile of its own: closing it ends the app): Edge, which Windows has, else
    Chrome or Brave (the same engine); without any of them, a tab of the default browser."""
    roots = [os.environ.get(v, "") for v in ("ProgramFiles(x86)", "ProgramFiles", "LOCALAPPDATA")]
    candidates = [shutil.which("msedge")] + [os.path.join(r, p) for p in (
        r"Microsoft\Edge\Application\msedge.exe", r"Google\Chrome\Application\chrome.exe",
        r"BraveSoftware\Brave-Browser\Application\brave.exe") for r in roots if r]
    browser = next((c for c in candidates if c and os.path.isfile(c)), None)
    if browser:
        profile = os.path.join(data_dir(), "window-sim" if SIMULATE else "window")   # each its own browser
        return subprocess.Popen([browser, "--app=" + url, "--user-data-dir=" + profile, "--no-first-run",
                                 "--no-default-browser-check", "--window-size=1240,860"])
    webbrowser.open(url)
    return None


def page_still_open(wait=15):
    """After an update the window of the version before stays open (Edge is not this app's process): its page keeps
    asking every few seconds, now this version, and reloads itself on the new version. No second window then."""
    import time
    from .server import SEEN
    end = time.time() + wait
    while time.time() < end:
        if SEEN["at"]:
            return True
        time.sleep(0.5)
    return False


def main():
    # the installer's steps (run as administrator): the driver put in Windows, or taken out at the uninstall
    if "--install-driver" in sys.argv or "--remove-driver" in sys.argv:
        from . import windev
        d = windev.own_driver_dir()
        script = windev.driver_install_script(d) if "--install-driver" in sys.argv else windev.driver_remove_script(d)
        if d or "--remove-driver" in sys.argv:
            windev.powershell(script, timeout=600)
        return
    port = int(arg("--port", DEFAULT_PORT + (1 if SIMULATE else 0)))
    url = "http://127.0.0.1:%d/" % port + ("?sim=1" if SIMULATE else "") + ("#sound" if "--asio" in sys.argv else "")
    at_start = "--tray" in sys.argv          # with Windows: by the clock, no window
    if running(port):
        if "--no-window" not in sys.argv and not at_start:
            open_window(url)
        return
    from .server import serve
    httpd = serve(port)
    log("OPPO DAC 7.1 %s%s on %s" % (VERSION, " (simulation)" if SIMULATE else "", url))
    if SIMULATE:
        from .sim import Sim
        Sim.load(os.environ.get("OPPODAC_SIM", "ready"))
    if "--no-window" in sys.argv:
        httpd.serve_forever()
        return
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    icon = None
    if sys.platform == "win32":
        from . import tray
        from .server import Impl
        icon = tray.run(Impl, lambda: open_window(url), lambda: os._exit(0))
    if "--updated" in sys.argv and page_still_open():
        log("updated: the app's window already open takes the new version")
    elif not at_start:
        open_window(url)
    if icon:
        threading.Event().wait()              # by the clock until "Quit" (closing the window keeps it there)
    # Without the icon, the app ends when its page has been quiet for a while (its window closed). Edge's own
    # process cannot tell: with Edge already running in the background (its startup boost), the one started here
    # hands over and ends.
    from .server import SEEN
    import time
    started = time.time()
    while True:
        time.sleep(5)
        seen = SEEN["at"]
        if seen and time.time() - seen > 150:     # a minimised window asks only once a minute
            log("the page is closed: the app ends")
            break
        if not seen and time.time() - started > 600:
            log("no page in 10 minutes: the app ends")
            break
    os._exit(0)


if __name__ == "__main__":
    main()
