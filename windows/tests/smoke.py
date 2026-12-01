"""The whole path in simulation, through the page's API: find and choose the OPPO, the player patch (network and stick),
the driver, the firmware there and back, a speaker, the remote, the format, the updates, the reset. Then the page and
its files are served. Runs anywhere (no OPPO, no Windows): python windows/tests/smoke.py [the .exe]"""
import json
import os
import socket
import subprocess
import sys
import time
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = 47290


def free(port):
    with socket.socket() as s:
        return s.connect_ex(("127.0.0.1", port)) != 0


def call(path, body=None, ok=True):
    req = urllib.request.Request("http://127.0.0.1:%d/api/%s" % (PORT, path), method="GET" if body is None else "POST",
                                 data=None if body is None else json.dumps(body).encode(), headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            return json.load(r)
    except urllib.error.HTTPError as ex:
        if ok:
            raise AssertionError("%s: %s %s" % (path, ex.code, ex.read().decode()))
        return {"_code": ex.code, **json.loads(ex.read().decode() or "{}")}


def wait_job(kind, timeout=60):
    end = time.time() + timeout
    while time.time() < end:
        j = call("job")
        if j.get("kind") == kind and j.get("phase") in ("done", "failed"):
            assert j["phase"] == "done", "%s failed: %s" % (kind, j)
            call("job/clear", {})
            return j
        time.sleep(0.3)
    raise AssertionError("%s did not end" % kind)


def main():
    assert free(PORT), "port %d busy" % PORT
    exe = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else None
    cmd = [exe] if exe else [sys.executable, "-m", "oppodac"]
    import shutil
    shutil.rmtree(os.path.join(HERE, ".smoke-data"), ignore_errors=True)        # each run from nothing
    env = dict(os.environ, OPPODAC_SIMULATE="1", OPPODAC_SIM="fresh", LOCALAPPDATA=os.path.join(HERE, ".smoke-data"))
    p = subprocess.Popen(cmd + ["--simulate", "--no-window", "--port", str(PORT)], cwd=os.path.dirname(HERE), env=env)
    try:
        for _ in range(450):            # a one-file .exe unpacks itself (and is scanned) first: up to 90 s
            if not free(PORT) or p.poll() is not None:
                break
            time.sleep(0.2)
        assert p.poll() is None, "the app ended at once (exit %s)" % p.returncode
        assert not free(PORT), "the app does not listen on %d after 90 s" % PORT
        s = call("state")
        assert s["simulated"] and s["scenario"] == "fresh" and not s["oppo"]["ip"], s
        assert call("signal", ok=False)["error"] == "no_oppo"
        found = call("find", {})["found"]
        assert found and found[0]["kind"] == "oppo", found
        call("select", {"ip": found[0]["ip"]})
        assert call("state")["oppo"]["power"] == "on"
        # the patch over the network, then removed with a stick, then back over the network
        call("patch/network", {})
        j = wait_job("patch")
        assert "INSTALLED" in j["result"], j
        assert call("state")["patch"]["version"] == "1.1"
        drive = call("drives")[0]["drive"]
        call("patch/stick", {"drive": drive, "uninstall": True})
        time.sleep(8.5)
        assert "REMOVED" in call("patch/stick?drive=" + drive)["result"]
        assert call("state")["patch"]["version"] is None
        call("patch/network", {"server": "http://192.168.1.20:8098"})
        assert any("192.168.1.20:8098" in ln for ln in wait_job("patch")["log"])
        # the firmware needs the driver
        assert call("firmware", {"target": "3.40"}, ok=False) and wait_fail("firmware") == "no_oppo_driver"
        call("driver/install", {})
        wait_job("driver")
        assert call("state")["driver"]["version"] == "3.34.0"
        call("action", {"name": "usb_dac"})
        call("firmware", {"target": "3.40"})
        assert call("firmware", {"target": "1.18"}, ok=False)["error"] == "busy"
        wait_job("firmware")
        assert call("state")["device"]["firmware"] == "3.40"
        call("test", {"channel": "lfe"})
        assert call("test", {"channel": "x"}, ok=False)["error"] == "unknown_channel"
        sig = call("signal")
        assert sig["dac_source"] == "USB" and sig["format"], sig
        # remote, format, settings
        call("action", {"name": "volume", "value": 55})
        assert call("oppo")["volume"] == 55
        assert call("format", {"mode": "auto"})["mode"] == "auto"
        st = call("state")["stream"]
        assert len(st["formats"]) == 3 and st["current"] == 65537, st
        assert call("stream", {"id": 65538})["stream"]["current"] == 65538
        assert call("stream", {"id": 1}, ok=False)["error"] == "unknown_format"
        # the all-in-one jailbreak stick: refused on an exFAT stick and an unknown region, made on a FAT32 one
        assert call("jailbreak/stick", {"drive": "F:\\", "region": "USA"}, ok=False)["error"] == "stick_not_fat32"
        assert call("jailbreak/stick", {"drive": "E:\\", "region": "XX"}, ok=False)["error"] == "unknown_region"
        call("jailbreak/stick", {"drive": "E:\\", "region": "USA"})
        wait_job("jailbreak")
        for _ in range(30):
            r = call("jailbreak/stick?drive=E%3A%5C")
            if r["done"]:
                break
            time.sleep(0.5)
        assert r["jailbroken"] and r["patched"] and r["backup"]["files"] == 24, r
        call("job/clear", {})
        assert call("state")["settings"]["player_region"] == "USA"          # (remembered for the way back)
        # the way back to OPPO's firmware
        assert call("undo/stick", {"drive": "F:\\", "region": "USA"}, ok=False)["error"] == "stick_not_fat32"
        call("undo/stick", {"drive": "E:\\", "region": "USA"})
        wait_job("undo")
        for _ in range(30):
            u = call("undo/stick?drive=E%3A%5C")
            if u["done"]:
                break
            time.sleep(0.5)
        assert u["done"] and "Undo JB successfuly done" in u["log"], u
        call("job/clear", {})
        # the jailbreak answer, kept
        assert call("settings", {"jailbreak": True})["settings"]["jailbreak"] is True
        # the driver page (OPPO's control panel): read, then a channel's volume and mute
        d = call("driver")
        assert d["driver"] == "3.34.0" and d["clock"]["valid"] and len(d["channels"]) == 9, d
        ch = call("channel", {"n": 3, "db": -6.4, "muted": True})["channels"][3]
        assert ch["db"] == -6 and ch["muted"] is True, ch
        assert call("channel", {"n": 3, "db": 12})["channels"][3]["db"] == 0          # never above 0 dB
        assert call("channel", {"n": 42, "db": 0}, ok=False)["error"] == "unknown_channel"
        call("channel", {"n": 3, "muted": False})
        d = call("buffers", {"usb_mode": 16, "asio_buffer": 512})
        assert d["usb_mode"] == 16 and d["asio_buffer"] == 512, d
        assert call("buffers", {"usb_mode": 5}, ok=False)["error"] == "unknown_mode"
        assert call("buffers", {"asio_buffer": 100}, ok=False)["error"] == "unknown_size"
        call("buffers", {"usb_mode": 12, "asio_buffer": 0})
        assert call("state")["panel"]["oppo_package"] is False
        assert call("panel", {"ours": True})["panel"]["ours"] is True
        assert call("state")["firewall"] is False
        assert call("firewall", {})["firewall"] is True and call("state")["firewall"] is True
        assert call("settings", {"serve_patch": False})["settings"]["serve_patch"] is False
        call("updates/app", {})
        wait_job("app_update")
        # reset: patch, format, firmware back to 1.18, driver
        call("reset", {"patch": True, "firmware": True, "format": True, "driver": True})
        wait_job("reset", timeout=90)
        s = call("state")
        assert s["patch"]["version"] is None and s["device"]["firmware"] == "1.18" and s["driver"] is None and s["format_mode"] is None, s
        assert s["panel"]["ours"] is False, s["panel"]
        # the page and its files; another site may not drive the app
        for f in ("/", "/app.js", "/fonts/inter-latin.woff2", "/icon.png"):
            with urllib.request.urlopen("http://127.0.0.1:%d%s" % (PORT, f), timeout=10) as r:
                assert r.status == 200 and r.read(), f
        bad = urllib.request.Request("http://127.0.0.1:%d/api/find" % PORT, method="POST", data=b"{}", headers={"Origin": "http://evil.example"})
        try:
            urllib.request.urlopen(bad, timeout=10)
            raise AssertionError("a foreign origin was let in")
        except urllib.error.HTTPError as ex:
            assert ex.code == 403
        print("smoke test: OK")
    finally:
        if os.name == "nt":          # a one-file .exe runs as two processes: both, or its file stays locked
            subprocess.run(["taskkill", "/T", "/F", "/PID", str(p.pid)], capture_output=True)
        p.terminate()
        try:
            p.wait(10)
        except subprocess.TimeoutExpired:
            p.kill()


def wait_fail(kind):
    end = time.time() + 20
    while time.time() < end:
        j = call("job")
        if j.get("kind") == kind and j.get("phase") == "failed":
            call("job/clear", {})
            return j.get("error")
        time.sleep(0.3)
    raise AssertionError("%s did not fail" % kind)


if __name__ == "__main__":
    try:
        main()
    except AssertionError as ex:
        print("::error title=smoke test::%s" % str(ex)[:500])      # shown in GitHub's annotations
        raise
