"""Simulation: the same answers as core.Real, made up, so that every screen and every task can be tried without an
OPPO (--simulate). Two starting points: "fresh" (nothing installed yet) and "ready" (all done, an update waiting)."""
import random
import threading
import time

from .common import APP_NAME, VERSION, Settings, dac_target
from .jobs import Job

SCENARIOS = {
    "fresh": {"oppo_found": True, "oppo_selected": False, "power": "on", "input_id": 0, "volume": 40, "muted": False,
              "ssh": False, "driver": None, "device": True, "firmware": "1.18", "patch": None, "mchfix": None,
              "format_mode": "manual", "secure_boot": True},
    "ready": {"oppo_found": True, "oppo_selected": True, "power": "on", "input_id": 5, "volume": 38, "muted": False,
              "ssh": True, "driver": "3.34.0", "device": True, "firmware": "3.40", "patch": "1.0", "mchfix": "on",
              "format_mode": "manual", "secure_boot": True},
}
SOURCES = ("BD-PLAYER", "HDMI-IN", "ARC-HDMI-OUT", "OPTICAL-IN", "COAXIAL-IN", "USB-AUDIO-IN", "HDMI-IN-BYPASS")
IP = "192.168.1.40"
LATEST = {"firmware": "3.42", "patch": "1.1", "app": "0.1.1"}


def job_progress(name, i):
    return (0.05 + 0.3 * (i + 1) / 10) if name.startswith("MAIN") else (0.35 + 0.3 * (i + 1) / 10)


class Sim:
    simulated = True
    lock = threading.Lock()
    w = dict(SCENARIOS["ready"])
    scenario = "ready"
    stick = {}

    @classmethod
    def load(cls, name):
        with cls.lock:
            cls.scenario = name if name in SCENARIOS else "ready"
            cls.w = dict(SCENARIOS[cls.scenario])
            cls.stick = {}
        Settings.update(oppo_ip=IP if cls.w["oppo_selected"] else "", jailbreak=None if name == "fresh" else True)
        Job.clear()
        return {"scenario": cls.scenario}

    @classmethod
    def state(cls):
        w, st = cls.w, Settings.get()
        o = {"ip": st.get("oppo_ip") or None}
        if o["ip"]:
            o.update(cls.oppo_status(), ssh=w["ssh"], vidinfo=bool(w["patch"]))
        return {
            "simulated": True, "scenario": cls.scenario,
            "app": {"name": APP_NAME, "version": VERSION, "frozen": False},
            "settings": {k: st[k] for k in ("oppo_ip", "serve_patch", "patch_port", "check_updates", "lang", "jailbreak", "player_region")},
            "oppo": o,
            "device": {"present": w["device"], "firmware": w["firmware"] if w["device"] else None,
                       "name": "OPPO UDP-205 USB AUDIO 2.0 Device" if w["driver"] else "USB Audio Device",
                       "oppo_driver": bool(w["driver"]), "problem": None, "status": "OK"} if w["device"] else {"present": False},
            "driver": {"version": w["driver"], "inf": "oem14.inf"} if w["driver"] else None,
            "format_mode": w["format_mode"] if w["driver"] else None,
            "secure_boot": w["secure_boot"],
            "patch": {"version": w["patch"], "mchfix": w["mchfix"], "reported_at": int(time.time()) - 3600 if w["patch"] else None,
                      "source": "report" if w["patch"] else None,
                      "server": "http://192.168.1.20:8099" if w["patch"] else None, "this_pc": cls.server_url(), "dvmkv": True},
            "release": dict(LATEST),
            "stream": {"formats": [{"id": 65537, "bits": 32, "channels": 8, "name": "OPPO UDP-205 USB DAC 7.1"},
                                   {"id": 65538, "bits": 32, "channels": 2, "name": "OPPO UDP-205 USB DAC 7.1"},
                                   {"id": 65542, "bits": 24, "channels": 6, "name": "OPPO UDP-205 USB DAC 7.1"}],
                       "current": w.get("stream", 65537), "rate": 96000} if w["driver"] and w["device"] else None,
            "panel": {"ours": w.get("ours", False), "oppo_package": False, "installed": True},
            "firewall": w.get("firewall", False) if st.get("serve_patch") else None,
            "job": Job.view(),
        }

    @classmethod
    def patch_ssh(cls):
        return {"version": cls.w["patch"], "mchfix": cls.w["mchfix"], "server": "http://192.168.1.20:8099",
                "dvmkv": True, "default_password": True}

    # the OPPO
    @classmethod
    def find(cls):
        time.sleep(1.5)
        return [{"ip": IP, "kind": "oppo", "power": cls.w["power"]}] if cls.w["oppo_found"] else []

    @classmethod
    def select(cls, ip):
        if ip != IP:
            raise RuntimeError("not_an_oppo")
        Settings.update(oppo_ip=ip)
        cls.w["oppo_selected"] = True
        return {"ip": ip, "kind": "oppo", "power": cls.w["power"]}

    @classmethod
    def need_oppo(cls):
        if not Settings.get().get("oppo_ip"):
            raise RuntimeError("no_oppo")

    @classmethod
    def oppo_status(cls):
        cls.need_oppo()
        w = cls.w
        if w["power"] != "on":
            return {"power": "off", "input": None, "input_id": None, "volume": None, "muted": None}
        return {"power": "on", "input_id": w["input_id"], "input": SOURCES[w["input_id"]],
                "volume": None if w["muted"] else w["volume"], "muted": w["muted"], "firmware": "UDP20X-65-0131"}

    @classmethod
    def action(cls, name, value=None):
        cls.need_oppo()
        w = cls.w
        if name == "power_on":
            w["power"] = "on"
        elif name == "power_off":
            w["power"] = "off"
        elif w["power"] != "on":
            raise RuntimeError("oppo_off")
        elif name == "usb_dac":
            w["input_id"] = 5
        elif name == "player":
            w["input_id"] = 0
        elif name == "hdmi_in":
            w["input_id"] = 1
        elif name == "mute":
            w["muted"] = not w["muted"]
        elif name == "volume_up":
            w["volume"] = min(100, w["volume"] + 1)
        elif name == "volume_down":
            w["volume"] = max(0, w["volume"] - 1)
        elif name == "volume":
            w["volume"] = max(0, min(100, int(value)))
        elif name == "pure_audio":
            w["pure"] = not w.get("pure")
        return {"reply": "OK"}

    @classmethod
    def signal(cls):
        cls.need_oppo()
        w = cls.w
        if not w["patch"]:
            raise RuntimeError("no_vidinfo")
        if w["input_id"] != 5 or w["power"] != "on":
            return {"rate": None, "format": None, "dsd": None, "dac_mode": None, "dac_source": "player",
                    "muted": True, "volume": None, "vidinfo": "sim"}
        t = int(time.time() / 20) % 3
        rate, fmt, dsd = [(96000, "PCM", None), (44100, "PCM", None), (2822400, "DSD", "DSD64")][t]
        return {"rate": rate, "format": fmt, "dsd": dsd, "mqa": 0, "dac_mode": "DSD" if dsd else "PCM", "dac_source": "USB",
                "muted": w["muted"], "volume": w["volume"], "age": round(random.uniform(1, 40), 1), "vidinfo": "sim"}

    # Windows
    @classmethod
    def drives(cls):
        return [{"drive": "E:\\", "label": "CLE USB", "fs": "FAT32", "size": 16008609792, "free": 15800000000},
                {"drive": "F:\\", "label": "SANDISK", "fs": "exFAT", "size": 64023257088, "free": 60000000000}]

    @classmethod
    def install_driver(cls):
        def work(job):
            job.add("OPPO's driver 3.34.0 (signed by Microsoft): Windows asks for administrator rights")
            for i in range(1, 6):
                time.sleep(0.8)
                job.progress(i / 5)
            cls.w["driver"] = "3.34.0"
            job.add("driver 3.34.0 installed (oem14.inf), ASIO registered")
            return {}
        Job.start("driver", work)
        return {"started": "oppo_usb_dac_DriverSetup_v3.34.0.exe"}

    @classmethod
    def set_format_mode(cls, mode):
        time.sleep(1.0)
        cls.w["format_mode"] = "auto" if mode == "auto" else "manual"
        return {"mode": cls.w["format_mode"]}

    @classmethod
    def set_stream_format(cls, format_id):
        if int(format_id) not in (65537, 65538, 65542):
            raise RuntimeError("unknown_format")
        time.sleep(0.5)
        cls.w["stream"] = int(format_id)
        return {"stream": cls.state()["stream"]}

    @classmethod
    def driver_panel(cls):
        w = cls.w
        if not (w["driver"] and w["device"]):
            raise RuntimeError("no_device_seen")
        chans = w.setdefault("chans", {n: [0.0, False] for n in range(9)})
        ch = [dict({"n": n, "name": "master" if n == 0 else "Analogue %d" % n, "volume": True, "mute": True, "min": -127.0,
                    "max": 0.0, "step": 1.0}, db=chans[n][0], muted=chans[n][1]) for n in range(9)]
        return {"api": "4.8", "driver": "3.34.0", "rate": 96000, "rates": [44100, 48000, 88200, 96000, 176400, 192000],
                "device": {"vid": "22D9", "pid": "0461", "firmware": w.get("firmware", "3.40"), "maker": "OPPO",
                           "product": "OPPO UDP-205 USB DAC 7.1"},
                "clocks": [{"id": 41, "valid": True, "rate": 96000, "name": "OPPO Internal Clock"}],
                "clock": {"id": 41, "valid": True, "rate": 96000, "name": "OPPO Internal Clock"},
                "usb_mode": w.get("usb_mode", 12), "asio_buffer": w.get("asio_buffer", 0),
                "asio_min": 1268 * w.get("usb_mode", 12) // 12, "clients": {"streaming": False, "wdm": 0, "asio": 0},
                "channels": ch, "driver_flags": 0, "usb_modes": [1, 2, 4, 8, 12, 16, 32],
                "asio_sizes": [0, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384]}

    @classmethod
    def set_buffers(cls, usb_mode=None, asio_buffer=None):
        d = cls.driver_panel()
        if usb_mode is not None and int(usb_mode) not in d["usb_modes"]:
            raise RuntimeError("unknown_mode")
        if asio_buffer is not None and int(asio_buffer) not in d["asio_sizes"]:
            raise RuntimeError("unknown_size")
        if usb_mode is not None:
            cls.w["usb_mode"] = int(usb_mode)
        if asio_buffer is not None:
            cls.w["asio_buffer"] = int(asio_buffer)
        return cls.driver_panel()

    @classmethod
    def set_channel(cls, n, db=None, muted=None):
        cls.driver_panel()
        c = cls.w["chans"].get(int(n))
        if c is None:
            raise RuntimeError("unknown_channel")
        if db is not None:
            c[0] = float(max(-127, min(0, round(float(db)))))
        if muted is not None:
            c[1] = bool(muted)
        return {"channels": cls.driver_panel()["channels"]}

    @classmethod
    def set_panel(cls, ours=None, replace_oppo=None):
        if ours is not None:
            cls.w["ours"] = bool(ours)
        return {"panel": cls.state()["panel"]}

    @classmethod
    def allow_firewall(cls):
        time.sleep(0.8)
        cls.w["firewall"] = True
        return {"firewall": True}

    @classmethod
    def test_channel(cls, channel):
        from .tones import CHANNELS
        if channel not in CHANNELS:
            raise RuntimeError("unknown_channel")
        if not cls.w["device"]:
            raise RuntimeError("no_oppo_output")
        if not str(cls.w["firmware"]).startswith("3."):
            raise RuntimeError("not_8_channels")
        time.sleep(5.3)        # 4 s of silence, then the two beeps
        return {}

    # the player patch
    @classmethod
    def server_url(cls):
        return "http://192.168.1.20:8099" if Settings.get().get("serve_patch") else None

    @classmethod
    def patch_network(cls, uninstall=False, server=None):
        cls.need_oppo()
        def work(job):
            job.add("SSH root@%s: connected (jb_overlay's default password)" % IP)
            time.sleep(0.8)
            job.add("sent: player patch %s" % LATEST["patch"])
            for line in (["=== OPPO UDP-205 USB DAC 7.1 player patch 1.1", "patch: off", "vidinfo stopped",
                          "/mnt/ubi_boot/bdpprog.prev given back"] if uninstall else
                         ["=== OPPO UDP-205 USB DAC 7.1 player patch 1.1", "player check: compatible (65-0131)",
                          "updates from: " + (server or cls.server_url() or "-"), "boot: hooked after oppo-dv-mkv (bdpprog.prev)",
                          "patch now: on", "vidinfo: one already runs (oppo-dv-mkv's), left alone"]):
                time.sleep(0.5)
                job.add(line)
            cls.w["patch"], cls.w["mchfix"] = (None, None) if uninstall else (LATEST["patch"], "on")
            return {"result": "REMOVED." if uninstall else "INSTALLED (hooked after oppo-dv-mkv (bdpprog.prev)).",
                    "default_password": True}
        return Job.start("patch", work, uninstall=uninstall)

    @classmethod
    def patch_stick(cls, drive, uninstall=False):
        cls.stick[drive] = {"uninstall": uninstall, "at": time.time()}
        return {"drive": drive, "files": 7}

    @classmethod
    def stick_result(cls, drive):
        s = cls.stick.get(drive)
        if not s or time.time() - s["at"] < 8:          # "plugged into the OPPO" for a few seconds
            return {"result": None}
        if s["uninstall"]:
            cls.w["patch"], cls.w["mchfix"] = None, None
            return {"result": "OPPO UDP-205 USB DAC 7.1 player patch 1.1: REMOVED. Remove the USB stick."}
        cls.w["patch"], cls.w["mchfix"] = LATEST["patch"], "on"
        return {"result": "OPPO UDP-205 USB DAC 7.1 player patch 1.1: INSTALLED (hooked in /mnt/ubi_boot/bdpprog). Remove the USB stick."}

    # the all-in-one jailbreak stick
    @classmethod
    def jailbreak_stick(cls, drive, region):
        from .jailbreak import PACKAGES
        if region not in PACKAGES:
            raise RuntimeError("unknown_region")
        if drive.upper().startswith("F"):
            raise RuntimeError("stick_not_fat32")

        def work(job):
            job.add("player patch of the release: 9 files, updates from http://192.168.1.20:8099/")
            job.add("MEGA: the %s package" % region)
            from .jailbreak import PKG
            for name, n in [(w[0], w[2] // 1000000) for w in PKG[("jailbreak", region)][1] if w[0].endswith(".bin")]:
                job.add("downloading %s (%d MB)" % (name, n))
                for i in range(10):
                    time.sleep(0.25)
                    job.progress(job_progress(name, i), "stick")
                job.add("%s: checked (SHA-256)" % name)
            job.add("writing the stick %s" % drive)
            for i in range(8):
                time.sleep(0.25)
                job.progress(0.65 + 0.33 * i / 8, "stick")
            job.add("  AutoScript: all.sh, jb_stk_bdpprog.sh, the player patch")
            job.add("the stick is ready: OPPO off, the stick at the back, switch on, leave it until the tray opens")
            job.progress(1.0)
            cls.stick[drive] = {"jailbreak": True, "at": time.time()}
            return {"drive": drive}
        Settings.update(player_region=region)                  # (a jailbroken player then says "20XRU" whatever its region)
        return Job.start("jailbreak", work, drive=drive, region=region)

    @classmethod
    def undo_stick(cls, drive, region):
        from .jailbreak import PKG
        if ("undo", region) not in PKG:
            raise RuntimeError("unknown_region")
        if drive.upper().startswith("F"):
            raise RuntimeError("stick_not_fat32")

        def work(job):
            files = PKG[("undo", region)][1]
            for i, w in enumerate(files):
                job.add("downloading %s (%d MB)" % (w[1], w[2] // 1000000))
                time.sleep(0.4)
                job.add("%s: checked (SHA-256)" % w[0])
                job.progress(0.05 + 0.6 * (i + 1) / len(files), "stick")
            job.add("writing the stick %s" % drive)
            time.sleep(1)
            job.add("the stick is ready: OPPO on (jailbroken), the stick at the back, then leave it: it restarts twice, the tray opens at the end")
            job.progress(1.0)
            cls.stick[drive] = {"undo": True, "at": time.time()}
            return {"drive": drive}
        return Job.start("undo", work, drive=drive, region=region)

    @classmethod
    def undo_result(cls, drive):
        s = cls.stick.get(drive)
        if not s or not s.get("undo") or time.time() - s["at"] < 8:
            return {"log": None, "done": False}
        cls.w["patch"], cls.w["mchfix"] = None, None
        return {"log": "Install stock ubiboot bdpprog\nFlag Ubiboot stock bdpprog\nRevert to stock FW\nRemove ubiboot stock bdpprog\n"
                       "Restore initial ubiboot bdpprog\nRemove ubiboot stock bdpprog flag installation\nUndo JB successfuly done", "done": True}

    @classmethod
    def jailbreak_result(cls, drive):
        s = cls.stick.get(drive)
        if not s or not s.get("jailbreak") or time.time() - s["at"] < 8:
            return {"setup": None, "jailbreak": None, "patch": None, "done": False, "jailbroken": False, "patched": False, "backup": None}
        cls.w["ssh"] = False
        cls.w["patch"], cls.w["mchfix"] = LATEST["patch"], "on"
        return {"setup": "start 1: OPPO's own firmware\nbackup of the player's memory\nbackup: done\njailbreak (Auto_jb)\n"
                         "jailbreak: started, the player updates and restarts by itself (then the patch)\nstart 2: jailbroken\n"
                         "patch: INSTALLED\nALL DONE",
                "jailbreak": "Jailbreak installation\nJB successfuly done", "done": True, "jailbroken": True, "patched": True,
                "patch": "OPPO UDP-205 USB DAC 7.1 player patch 1.1: INSTALLED (hooked in /mnt/ubi_boot/bdpprog). Remove the USB stick.",
                "backup": {"files": 24, "size": 514600000, "kept": "C:\\Users\\you\\AppData\\Local\\OPPO DAC 7.1\\player-backup\\3f2a9c71d0_2026-12-01_2140"}}

    # the firmware
    @classmethod
    def _flash(cls, job, target):
        w = cls.w
        if not w["device"]:
            raise RuntimeError("no_device")
        if not w["driver"]:
            raise RuntimeError("no_oppo_driver")
        job.set(before=w["firmware"], target=target)
        job.add("DAC now: %s" % w["firmware"])
        size = 105216 if target == "1.18" else 131072
        job.add("firmware %s: %s (%d bytes)" % (target, "oppo205_xmos_mch_%s.bin" % target.replace(".", "") if target != "1.18" else "fw_udp205_dac_build0118.bin", size))
        for line in ("driver library: API 4.8", "devices on OPPO's driver: 1", "firmware loaded: %d bytes" % size,
                     "update started", "DAC: initializing", "DAC: entering upgrade mode", "DAC: writing"):
            time.sleep(0.4)
            job.add(line)
        for k in range(1, 21):
            time.sleep(0.3)
            job.progress(0.1 + 0.8 * k / 20, "writing")
            if k % 2 == 0:
                job.add("  %d of %d bytes" % (size * k // 20, size))
        job.add("DAC: starting the new firmware")
        job.add("DAC: finished")
        job.add("written: the DAC restarts")
        job.progress(0.92, "restart")
        time.sleep(1.5)
        w["firmware"] = target
        job.progress(1.0, "done")
        job.add("DAC now: %s" % target)

    @classmethod
    def flash(cls, target):
        if not dac_target(target):
            raise RuntimeError("unknown_firmware")
        return Job.start("firmware", lambda job: cls._flash(job, target) or {"after": target}, target=target)

    @classmethod
    def reset(cls, patch=True, firmware=True, fmt=True, driver=False, panel=True):
        def work(job):
            w = cls.w
            if patch:
                time.sleep(1)
                if w["patch"]:
                    w["patch"], w["mchfix"] = None, None
                    job.add("player patch: REMOVED")
                else:
                    job.add("player patch: not installed")
            if fmt:
                time.sleep(0.6)
                w["format_mode"] = "manual"
                job.add("format mode: manual")
            if firmware:
                if w["firmware"] != "1.18":
                    job.add("firmware: back to OPPO's 1.18")
                    cls._flash(job, "1.18")
                else:
                    job.add("firmware: already 1.18")
            if panel:
                w["ours"] = False
                job.add("OPPO DAC 7.1: no longer starts with Windows")
            if driver:
                time.sleep(0.8)
                w["driver"] = None
                job.add("OPPO's driver: removed")
            return {}
        return Job.start("reset", work)

    @classmethod
    def update_app(cls):
        def work(job):
            job.add("downloading OPPO-DAC-7.1-%s.exe" % LATEST["app"])
            for i in range(1, 6):
                time.sleep(0.4)
                job.progress(i / 5)
            job.add("(simulation: the app is not replaced)")
            return {}
        return Job.start("app_update", work)
