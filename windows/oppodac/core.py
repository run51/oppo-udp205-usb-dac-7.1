"""What the page asks, for real: the OPPO on the network, Windows' side of the DAC, the player patch, the firmware, the
updates. sim.py answers the same questions without an OPPO."""
import os
import re
import socket
import subprocess
import sys
import time

from . import oppo, tones, windev
from .common import APP_NAME, VERSION, Release, Settings, data_dir, http_get, log, version_key
from .jobs import Job


def this_pc_address(towards):
    """This PC's address that the OPPO can reach (what the patch calls for its updates): one in the OPPO's own /24 if
    this PC has one (a VPN such as Tailscale may route the OPPO's network through itself), else the way there."""
    try:
        import ipaddress
        net = ipaddress.ip_network((towards or "") + "/24", strict=False)
        for a in sorted({i[4][0] for i in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET)}):
            if ipaddress.ip_address(a) in net:
                return a
    except (OSError, ValueError):
        pass
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect((towards or "192.0.2.1", 9))
        a = s.getsockname()[0]
        s.close()
        return a
    except OSError:
        return None


_cache = {}


def cached(key, ttl, fn):
    """fn() at most every ttl seconds (PowerShell and the OPPO's port 23 are slow to ask)."""
    hit = _cache.get(key)
    if hit and time.time() - hit[0] < ttl:
        return hit[1]
    value = fn()
    _cache[key] = (time.time(), value)
    return value


def forget(*keys):
    for k in keys:
        _cache.pop(k, None)


class Real:
    simulated = False

    # ---------------------------------------------------------------------------------------------- state

    @classmethod
    def state(cls):
        st = Settings.get()
        ip = st.get("oppo_ip") or ""
        out = {"simulated": False, "app": {"name": APP_NAME, "version": VERSION, "frozen": bool(getattr(sys, "frozen", False))},
               "settings": {k: st[k] for k in ("oppo_ip", "serve_patch", "patch_port", "check_updates", "lang")}}
        # the OPPO
        o = {"ip": ip or None}
        if ip:
            o.update(cached("oppo:" + ip, 3, lambda: dict(oppo.IpControl.status(ip), ssh=oppo.port_open(ip, 22),
                                                          vidinfo=oppo.port_open(ip, oppo.VIDINFO_PORT))))
        out["oppo"] = o
        # Windows: the device and the driver
        try:
            out["device"] = cached("device", 4, windev.device)
            out["driver"] = cached("driver", 10, windev.driver_package)
            out["format_mode"] = cached("format", 10, windev.format_mode) if out["driver"] else None
            out["secure_boot"] = cached("secure_boot", 3600, windev.secure_boot)
        except RuntimeError as ex:
            out["device"], out["driver"], out["windows_error"] = {"present": False}, None, str(ex)
        # the patch (its last report to this PC, else read over SSH when allowed)
        rep = oppo.Patch.report()
        out["patch"] = {"version": (rep or {}).get("version"), "mchfix": (rep or {}).get("mchfix"),
                        "reported_at": (rep or {}).get("at"), "source": "report" if rep else None, "server": None}
        if ip and o.get("ssh"):
            # read over SSH (every 10 min at most): its version, and which server it updates from
            try:
                r = cached("patch_ssh:" + ip, 600, lambda: oppo.patch_status_ssh(ip, st.get("oppo_password") or None))
                if not rep:
                    out["patch"].update(version=r.get("version"), mchfix=r.get("mchfix"), source="ssh")
                out["patch"]["server"] = r.get("server")
                out["patch"]["dvmkv"] = r.get("dvmkv")
            except Exception as ex:          # noqa: BLE001 - wrong password, SSH busy: the report only
                _cache["patch_ssh:" + ip] = (time.time(), {})
                log("patch over SSH:", repr(ex))
        out["patch"]["this_pc"] = cls.server_url()
        rel = Release.check() or {}
        out["release"] = {"firmware": rel.get("version"), "app": rel.get("app_version")}
        try:
            out["release"]["patch"] = oppo.Patch.meta()["version"] if rel.get("zip_url") else None
        except Exception:          # noqa: BLE001 - offline, or no release yet
            out["release"]["patch"] = None
        if st.get("serve_patch"):
            port = st.get("patch_port") or 8099
            out["firewall"] = cached("firewall", 30, lambda: windev.firewall_allowed(port))
        out["job"] = Job.view()
        return out

    @classmethod
    def allow_firewall(cls):
        if not windev.allow_firewall(Settings.get().get("patch_port") or 8099):
            raise RuntimeError("not_allowed")
        forget("firewall")
        return {"firewall": True}

    @classmethod
    def patch_ssh(cls):
        st = Settings.get()
        if not st.get("oppo_ip"):
            raise RuntimeError("no_oppo")
        r = oppo.patch_status_ssh(st["oppo_ip"], st.get("oppo_password") or None)
        return r

    # ---------------------------------------------------------------------------------------------- the OPPO

    @classmethod
    def find(cls):
        return oppo.find_oppos()

    @classmethod
    def select(cls, ip):
        r = oppo.probe23(ip, timeout=2)
        if not r:
            raise RuntimeError("no_ip_control")
        if r["kind"] != "oppo":
            raise RuntimeError("telnet" if r["kind"] == "telnet" else "not_an_oppo")
        Settings.update(oppo_ip=ip)
        forget("oppo:" + ip)
        return r

    @classmethod
    def oppo_status(cls):
        ip = Settings.get().get("oppo_ip")
        if not ip:
            raise RuntimeError("no_oppo")
        return oppo.IpControl.status(ip)

    @classmethod
    def action(cls, name, value=None):
        ip = Settings.get().get("oppo_ip")
        if not ip:
            raise RuntimeError("no_oppo")
        if not name.startswith("power") and "ON" not in oppo.IpControl.send(ip, "#QPW").upper():
            raise RuntimeError("oppo_off")
        before = oppo.IpControl.status(ip).get("volume") if name in ("volume", "volume_up", "volume_down") else None
        reply = oppo.IpControl.action(ip, name, value)
        forget("oppo:" + ip)
        out = {"reply": reply}
        if before is not None:
            # the OPPO set to a fixed volume (its audio setup) says OK and stays where it is
            time.sleep(0.6)
            after = oppo.IpControl.status(ip).get("volume")
            wanted = int(value) if name == "volume" else None
            if after == before and (wanted is None or wanted != before):
                out["fixed"] = True
        return out

    @classmethod
    def signal(cls):
        ip = Settings.get().get("oppo_ip")
        if not ip:
            raise RuntimeError("no_oppo")
        try:
            return oppo.signal_view(oppo.vidinfo_audio(ip))
        except OSError:
            raise RuntimeError("no_vidinfo")

    # ---------------------------------------------------------------------------------------------- Windows

    @classmethod
    def drives(cls):
        return windev.removable_drives()

    @classmethod
    def install_driver(cls):
        """OPPO's installer as administrator, silently; done once Windows has the driver."""
        def work(job):
            job.add("OPPO's driver installer (3.34.0, signed by Thesycon): Windows asks for administrator rights")
            name = windev.start_driver_install()
            job.add("started: " + name)
            end = time.time() + 300
            while time.time() < end:
                time.sleep(2)
                pkg = windev.driver_package()
                if pkg:
                    forget("driver", "device", "format")
                    job.add("driver %s installed (%s)" % (pkg.get("version"), pkg.get("inf")))
                    job.progress(1.0)
                    return {}
            raise RuntimeError("driver_timeout")
        return Job.start("driver", work)

    @classmethod
    def set_format_mode(cls, mode):
        if not windev.device_seen():
            raise RuntimeError("no_device_seen")
        if not windev.set_format_mode(mode == "auto"):
            raise RuntimeError("not_allowed")
        forget("format", "device")
        return {"mode": windev.format_mode()}

    @classmethod
    def control_panel(cls):
        if not windev.oppo_control_panel():
            raise RuntimeError("no_control_panel")
        return {}

    @classmethod
    def test_channel(cls, channel):
        tones.play(channel)
        return {}

    # ---------------------------------------------------------------------------------------------- the player patch

    @classmethod
    def server_url(cls):
        st = Settings.get()
        if not st.get("serve_patch"):
            return None
        a = this_pc_address(st.get("oppo_ip"))
        return a and "http://%s:%d" % (a, st.get("patch_port") or 8099)

    @classmethod
    def patch_network(cls, uninstall=False, server=None):
        st = Settings.get()
        ip = st.get("oppo_ip")
        if not ip:
            raise RuntimeError("no_oppo")
        if server and not re.match(r"^http://[A-Za-z0-9.\-]+(:\d+)?$", server):
            raise RuntimeError("bad_server")

        def work(job):
            job.add(("removing" if uninstall else "installing") + " the player patch over the network")
            r = oppo.patch_over_ssh(ip, st.get("oppo_password") or None, None if uninstall else (server or cls.server_url()),
                                    uninstall, job.add)
            forget("patch_ssh:" + ip)
            if not r["ok"]:
                raise RuntimeError("patch_failed: " + (r["result"] or "no result"))
            if not uninstall:
                oppo.Patch.record("have=%s&mchfix=on" % r["version"], ip, "check")
            return {"result": r["result"], "default_password": r["default_password"]}
        return Job.start("patch", work, uninstall=uninstall)

    @classmethod
    def patch_stick(cls, drive, uninstall=False):
        files = oppo.Patch.write_stick(drive, None if uninstall else cls.server_url(), uninstall)
        return {"drive": drive, "files": len(files)}

    @classmethod
    def stick_result(cls, drive):
        return {"result": oppo.Patch.stick_result(drive)}

    # ---------------------------------------------------------------------------------------------- the firmware

    @classmethod
    def flash(cls, target):
        if target not in ("3.40", "1.18"):
            raise RuntimeError("unknown_firmware")

        def work(job):
            d = windev.device()
            if not d.get("present"):
                raise RuntimeError("no_device")
            if not d.get("oppo_driver"):
                raise RuntimeError("no_oppo_driver")
            before = d.get("firmware")
            job.set(before=before, target=target)
            job.add("DAC now: %s" % before)
            exe = windev.prepare_dfu(target)
            job.add("OPPO's update tool ready: %s" % os.path.basename(os.path.dirname(exe)))
            cls.start_tool(job, exe)
            return cls.follow_flash(job, target, before)
        return Job.start("firmware", work, target=target)

    @classmethod
    def start_tool(cls, job, exe):
        """OPPO's update tool, hidden, its Start pressed by the app; shown only if the app cannot press it."""
        windev.close_dfu()
        windev.launch_dfu(exe)
        windev.hide_dfu()
        job.progress(0.02, "tool")
        if windev.click_dfu_start():
            job.add("update started")
        else:
            windev.show_dfu()
            job.set(phase="waiting", waiting="click_start")
            job.add("the update tool does not see the DAC: its window is shown, click Start once it does")

    @classmethod
    def follow_flash(cls, job, target, before):
        """Until the DAC answers with `target`: the tool's progress bar and messages in the job's log."""
        end, seen, popups, finished = time.time() + 600, [], [], False
        while time.time() < end:
            time.sleep(1)
            info = windev.dfu_info()
            if info:
                for line in info["status"]:
                    if line not in seen:
                        seen.append(line)
                        job.add("OPPO's tool: " + line)
                        low = line.lower()
                        if "finished successfully" in low:
                            finished = True
                        elif "fail" in low or "error" in low:
                            windev.show_dfu()
                            raise RuntimeError("flash_failed: " + line)
                if info["progress"]:
                    job.progress(0.05 + 0.85 * info["progress"], "writing")
                    job.set(phase="running", waiting=None)
            for p in windev.dfu_popups():
                if p not in popups:
                    popups.append(p)
                    windev.show_dfu()
                    job.add("OPPO's tool asks: " + " | ".join(p))
                    job.set(waiting="tool_question", question=p)
            now = windev.device()
            if not now.get("present"):
                job.progress(0.92, "restart")
                continue
            # done: the DAC answers with the new firmware (it may come back too fast to be seen gone)
            if now.get("firmware") == target and (finished or before != target):
                forget("device")
                job.progress(1.0, "done")
                job.add("DAC now: %s" % target)
                windev.close_dfu()
                return {"after": target, "waiting": None}
        raise RuntimeError("flash_timeout")

    # ---------------------------------------------------------------------------------------------- reset

    @classmethod
    def reset(cls, patch=True, firmware=True, fmt=True, driver=False):
        st = Settings.get()

        def work(job):
            if patch:
                ip = st.get("oppo_ip")
                if ip and oppo.port_open(ip, 22):
                    r = oppo.patch_over_ssh(ip, st.get("oppo_password") or None, None, True, job.add)
                    job.add("player patch: " + (r["result"] or "?"))
                else:
                    job.add("player patch: no SSH on the OPPO, use the USB stick (Reset > stick)")
            if fmt:
                job.add("format mode: manual" if windev.set_format_mode(False) else "format mode: not changed (refused)")
            if firmware:
                d = windev.device()
                if d.get("present") and d.get("firmware") != "1.18":
                    job.add("firmware: back to OPPO's 1.18")
                    exe = windev.prepare_dfu("1.18")
                    cls.start_tool(job, exe)
                    cls.follow_flash(job, "1.18", d.get("firmware"))
                    job.add("firmware: 1.18")
                else:
                    job.add("firmware: %s" % ("already 1.18" if d.get("present") else "DAC not connected, left as it is"))
            if driver:
                job.add("OPPO's driver: removed" if windev.uninstall_driver() else "OPPO's driver: not removed (refused)")
                forget("driver", "device", "format")
            return {}
        return Job.start("reset", work)

    # ---------------------------------------------------------------------------------------------- the app's update

    @classmethod
    def update_app(cls):
        rel = Release.check(force=True) or {}
        if not rel.get("exe_url"):
            raise RuntimeError("no_app_update")
        if not getattr(sys, "frozen", False):
            raise RuntimeError("not_installed")

        def work(job):
            job.add("downloading %s" % rel["exe_name"])
            data = http_get(rel["exe_url"], timeout=300)
            new = os.path.join(data_dir(), "update", rel["exe_name"])
            os.makedirs(os.path.dirname(new), exist_ok=True)
            with open(new, "wb") as f:
                f.write(data)
            me = sys.executable
            args = " ".join('"%s"' % a for a in sys.argv[1:])
            cmd = os.path.join(data_dir(), "update", "swap.cmd")
            # waits for this app to end (the .exe stays locked until both its processes are gone: copy until it
            # works, 60 s at most), puts the new one in its place, starts it with the same options
            with open(cmd, "w", encoding="mbcs" if os.name == "nt" else "ascii", errors="replace") as f:
                f.write('@echo off\r\n'
                        'for /l %%%%i in (1,1,60) do (\r\n'
                        '  copy /y "%s" "%s" >nul 2>&1 && goto started\r\n'
                        '  ping -n 2 127.0.0.1 >nul\r\n'
                        ')\r\n'
                        'exit /b 1\r\n'
                        ':started\r\n'
                        'start "" "%s" %s\r\n' % (new, me, me, args))
            # a fresh start for the new .exe: without this, it would take PyInstaller's variables of this one (its
            # unpacked folder, about to go) and hang
            env = {k: v for k, v in os.environ.items() if not k.startswith(("_PYI", "_MEI"))}
            env["PYINSTALLER_RESET_ENVIRONMENT"] = "1"
            subprocess.Popen(["cmd.exe", "/c", cmd], creationflags=0x08000000, env=env)
            job.add("restarting")
            threading_exit()
            return {}
        return Job.start("app_update", work)


def threading_exit():
    import threading
    threading.Timer(1.5, lambda: os._exit(0)).start()
