"""The page's server (127.0.0.1 only) and, for the OPPO, the player patch's update server (its three routes only)."""
import json
import mimetypes
import os
import threading
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from . import oppo
from .common import LOG, SIMULATE, Release, Settings, log, resource
from .jobs import Job

if SIMULATE:
    from .sim import Sim as Impl
else:
    from .core import Real as Impl


def body_json(handler):
    n = int(handler.headers.get("Content-Length") or 0)
    if not n:
        return {}
    try:
        return json.loads(handler.rfile.read(n).decode("utf-8") or "{}")
    except ValueError:
        return {}


SEEN = {"at": None}          # the page's last request (it asks every few seconds while its window is open)


class Page(BaseHTTPRequestHandler):
    server_version = "OPPO-DAC"

    def log_message(self, fmt, *args):
        pass

    def send(self, code, payload, ctype="application/json; charset=utf-8"):
        data = payload if isinstance(payload, bytes) else json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def guard(self):
        """Only this PC's own page: no other site in the browser may drive the app (DNS rebinding, CSRF)."""
        host = (self.headers.get("Host") or "").split(":")[0]
        if host not in ("127.0.0.1", "localhost"):
            self.send(403, {"error": "forbidden"})
            return False
        import time
        SEEN["at"] = time.time()
        origin = self.headers.get("Origin")
        if self.command == "POST" and origin and urllib.parse.urlparse(origin).hostname not in ("127.0.0.1", "localhost"):
            self.send(403, {"error": "forbidden"})
            return False
        return True

    def do_GET(self):
        if not self.guard():
            return
        url = urllib.parse.urlparse(self.path)
        q = urllib.parse.parse_qs(url.query)
        try:
            if url.path == "/api/state":
                return self.send(200, Impl.state())
            if url.path == "/api/job":
                return self.send(200, Job.view())
            if url.path == "/api/oppo":
                return self.send(200, Impl.oppo_status())
            if url.path == "/api/signal":
                return self.send(200, Impl.signal())
            if url.path == "/api/drives":
                return self.send(200, Impl.drives())
            if url.path == "/api/driver":
                return self.send(200, Impl.driver_panel())
            if url.path == "/api/patch/ssh":
                return self.send(200, Impl.patch_ssh())
            if url.path == "/api/patch/stick":
                return self.send(200, Impl.stick_result((q.get("drive") or [""])[0]))
            if url.path == "/api/jailbreak/stick":
                return self.send(200, Impl.jailbreak_result((q.get("drive") or [""])[0]))
            if url.path == "/api/undo/stick":
                return self.send(200, Impl.undo_result((q.get("drive") or [""])[0]))
            if url.path == "/api/log":
                return self.send(200, {"log": LOG[-200:]})
            if url.path.startswith("/api/"):
                return self.send(404, {"error": "not_found"})
            return self.static(url.path)
        except RuntimeError as ex:
            return self.send(409, {"error": str(ex)})
        except Exception as ex:          # noqa: BLE001
            log("GET %s: %r" % (url.path, ex))
            return self.send(500, {"error": "unexpected", "detail": repr(ex)})

    def do_POST(self):
        if not self.guard():
            return
        path, b = urllib.parse.urlparse(self.path).path, body_json(self)
        try:
            if path == "/api/find":
                return self.send(200, {"found": Impl.find()})
            if path == "/api/select":
                return self.send(200, Impl.select(str(b.get("ip") or "").strip()))
            if path == "/api/action":
                return self.send(200, Impl.action(str(b.get("name") or ""), b.get("value")))
            if path == "/api/driver/install":
                return self.send(200, Impl.install_driver())
            if path == "/api/format":
                return self.send(200, Impl.set_format_mode(b.get("mode")))
            if path == "/api/stream":
                return self.send(200, Impl.set_stream_format(b.get("id")))
            if path == "/api/buffers":
                return self.send(200, Impl.set_buffers(b.get("usb_mode"), b.get("asio_buffer")))
            if path == "/api/channel":
                return self.send(200, Impl.set_channel(b.get("n"), b.get("db"), b.get("muted")))
            if path == "/api/panel":
                return self.send(200, Impl.set_panel(b.get("ours"), b.get("replace_oppo")))
            if path == "/api/firewall":
                return self.send(200, Impl.allow_firewall())
            if path == "/api/test":
                return self.send(200, Impl.test_channel(str(b.get("channel") or "")))
            if path == "/api/patch/network":
                return self.send(200, Impl.patch_network(bool(b.get("uninstall")), str(b.get("server") or "") or None))
            if path == "/api/undo/stick":
                return self.send(200, Impl.undo_stick(str(b.get("drive") or ""), str(b.get("region") or "")))
            if path == "/api/jailbreak/stick":
                return self.send(200, Impl.jailbreak_stick(str(b.get("drive") or ""), str(b.get("region") or "")))
            if path == "/api/patch/stick":
                return self.send(200, Impl.patch_stick(str(b.get("drive") or ""), bool(b.get("uninstall"))))
            if path == "/api/firmware":
                return self.send(200, Impl.flash(str(b.get("target") or "")))
            if path == "/api/reset":
                return self.send(200, Impl.reset(bool(b.get("patch")), bool(b.get("firmware")), bool(b.get("format")),
                                                 bool(b.get("driver")), bool(b.get("panel", True))))
            if path == "/api/job/clear":
                Job.clear()
                return self.send(200, Job.view())
            if path == "/api/updates/check":
                Release.check(force=True)
                return self.send(200, Impl.state())
            if path == "/api/updates/app":
                return self.send(200, Impl.update_app())
            if path == "/api/settings":
                allowed = {k: b[k] for k in ("oppo_ip", "oppo_password", "serve_patch", "check_updates", "lang", "jailbreak", "player_region") if k in b}
                Settings.update(**allowed)
                PatchServer.apply()
                return self.send(200, Impl.state())
            if path == "/api/sim" and SIMULATE:
                from .sim import Sim
                return self.send(200, Sim.load(str(b.get("scenario") or "")))
            if path == "/api/quit":
                self.send(200, {"ok": True})
                threading.Timer(0.3, lambda: os._exit(0)).start()
                return None
            return self.send(404, {"error": "not_found"})
        except RuntimeError as ex:
            return self.send(409, {"error": str(ex)})
        except Exception as ex:          # noqa: BLE001
            log("POST %s: %r" % (path, ex))
            return self.send(500, {"error": "unexpected", "detail": repr(ex)})

    def static(self, path):
        if path in ("", "/"):
            path = "/index.html"
        root = os.path.realpath(resource("ui"))
        full = os.path.realpath(os.path.join(root, path.lstrip("/")))
        if not full.startswith(root + os.sep) or not os.path.isfile(full):
            return self.send(404, b"not found", "text/plain")
        with open(full, "rb") as f:
            data = f.read()
        ctype = mimetypes.guess_type(full)[0] or "application/octet-stream"
        if ctype.startswith("text/") or ctype.endswith("javascript"):
            ctype += "; charset=utf-8"
        return self.send(200, data, ctype)


class PatchFeed(BaseHTTPRequestHandler):
    """What the player patch's update.sh asks at every start of the OPPO (it was installed with this PC's address)."""
    server_version = "OPPO-DAC"

    def log_message(self, fmt, *args):
        pass

    def do_GET(self):
        url = urllib.parse.urlparse(self.path)
        try:
            if url.path == "/api/oppo-patch/manifest":
                oppo.Patch.record(url.query, self.client_address[0], "check")
                m = oppo.Patch.meta()
                data = ("version=%s\nmd5=%s\n" % (m["version"], m["md5"])).encode()
                return self.reply(200, data, "text/plain")
            if url.path == "/api/oppo-patch/bundle.tar.gz":
                return self.reply(200, oppo.Patch.bundle(), "application/gzip")
            if url.path == "/api/oppo-patch/report":
                q = urllib.parse.parse_qs(url.query)
                oppo.Patch.record(url.query, self.client_address[0], (q.get("event") or ["check"])[0][:20])
                return self.reply(200, b"ok\n", "text/plain")
        except Exception as ex:          # noqa: BLE001
            log("patch feed: %r" % ex)
            return self.reply(503, b"unavailable\n", "text/plain")
        return self.reply(404, b"not found\n", "text/plain")

    def reply(self, code, data, ctype):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


class PatchServer:
    server = None

    @classmethod
    def apply(cls):
        st = Settings.get()
        want = bool(st.get("serve_patch")) and not SIMULATE
        if want and not cls.server:
            try:
                cls.server = ThreadingHTTPServer(("0.0.0.0", int(st.get("patch_port") or 8099)), PatchFeed)
                cls.server.daemon_threads = True
                threading.Thread(target=cls.server.serve_forever, daemon=True).start()
                log("serving the player patch on port", st.get("patch_port"))
            except OSError as ex:
                log("cannot serve the player patch:", repr(ex))
                cls.server = None
        elif not want and cls.server:
            cls.server.shutdown()
            cls.server = None


def serve(port):
    httpd = ThreadingHTTPServer(("127.0.0.1", port), Page)
    httpd.daemon_threads = True
    PatchServer.apply()
    return httpd
