"""Windows' side of the DAC: the USB device (its firmware version is its USB revision), OPPO's driver (Thesycon 3.34),
its stream format mode, the removable drives for the player patch's stick, and OPPO's own update tool."""
import glob
import json
import os
import re
import shutil
import subprocess
import time

from .common import WINDOWS, Release, data_dir, log

VID_PID = "VID_22D9&PID_0461"
NO_WINDOW = 0x08000000


def powershell(script, timeout=30):
    """Runs a PowerShell snippet (hidden), returns its stdout."""
    if not WINDOWS:
        raise RuntimeError("not_windows")
    r = subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command", script],
                       capture_output=True, timeout=timeout, creationflags=NO_WINDOW)
    return r.stdout.decode("utf-8", "replace")


def ps_json(script, timeout=30):
    out = powershell("[Console]::OutputEncoding=[Text.Encoding]::UTF8; " + script, timeout).strip()
    if not out:
        return None
    try:
        return json.loads(out)
    except ValueError:
        log("PowerShell gave no JSON:", out[:300])
        return None


def device():
    """The OPPO's USB device as Windows sees it now: present, firmware (USB revision), driver, problem code."""
    d = ps_json(r"""
$d = Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object { $_.InstanceId -like 'USB\VID_22D9&PID_0461\*' } | Select-Object -First 1
if (-not $d) { '{"present":false}'; exit }
function P($k) { (Get-PnpDeviceProperty -InstanceId $d.InstanceId -KeyName $k -ErrorAction SilentlyContinue).Data }
@{ present = $true; instance = $d.InstanceId; name = $d.FriendlyName; status = "$($d.Status)"; class = $d.Class;
   hardware_ids = @(P 'DEVPKEY_Device_HardwareIds'); problem = (P 'DEVPKEY_Device_ProblemCode');
   service = (P 'DEVPKEY_Device_Service'); driver_version = (P 'DEVPKEY_Device_DriverVersion');
   driver_provider = (P 'DEVPKEY_Device_DriverProvider') } | ConvertTo-Json -Compress
""") or {"present": False}
    if d.get("present"):
        rev = next((m.group(1) for h in d.get("hardware_ids") or [] for m in [re.search(r"REV_([0-9A-Fa-f]{4})", h)] if m), None)
        d["firmware"] = firmware_from_rev(rev)
        d["oppo_driver"] = (d.get("service") or "").lower().startswith("oppousbaudio")
    return d


def firmware_from_rev(rev):
    """bcdDevice -> the version the update tool shows: 0x0340 -> "3.40", 0x0118 -> "1.18", 0x0112 -> "1.12"."""
    if not rev:
        return None
    v = int(rev, 16)
    return "%d.%02x" % (v >> 8, v & 0xFF)


def driver_package():
    """OPPO's driver in Windows' driver store (installed even with the OPPO unplugged): its version, from the INF."""
    if not WINDOWS:
        return None
    for inf in glob.glob(os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "INF", "oem*.inf")):
        try:
            with open(inf, "rb") as f:
                raw = f.read(200000)
            text = raw.decode("utf-16") if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else raw.decode("latin-1")
        except (OSError, UnicodeDecodeError):
            continue
        if "USB\\" + VID_PID not in text.upper().replace("/", "\\"):
            continue
        m = re.search(r"DriverVer\s*=\s*([^,\r\n]+),\s*([0-9.]+)", text)
        return {"inf": os.path.basename(inf), "version": m and ".".join(m.group(2).split(".")[:3]), "date": m and m.group(1).strip()}
    return None


def format_mode():
    """StreamFormatSelectionMode of OPPO's driver (Device Parameters\\Settings): 2 automatic, else manual."""
    v = ps_json(r"""
$r = Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB\VID_22D9&PID_0461' -ErrorAction SilentlyContinue | ForEach-Object {
  (Get-ItemProperty (Join-Path $_.PSPath 'Device Parameters\Settings') -ErrorAction SilentlyContinue).StreamFormatSelectionMode } | Select-Object -First 1
@{ mode = $r } | ConvertTo-Json -Compress
""")
    m = (v or {}).get("mode")
    return "auto" if m == 2 else "manual"


def device_seen():
    """Has the OPPO's USB DAC ever been plugged into this PC? (its driver settings exist only then)"""
    v = ps_json(r"@{ v = [bool](Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB\VID_22D9&PID_0461' -ErrorAction SilentlyContinue) } | ConvertTo-Json -Compress")
    return bool((v or {}).get("v"))


def set_format_mode(auto):
    """Writes the mode for every OPPO this PC knows and restarts the device: needs administrator rights (UAC)."""
    script = (r"$v = %d; Get-ChildItem 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB\VID_22D9&PID_0461' | ForEach-Object { "
              r"$k = Join-Path $_.PSPath 'Device Parameters\Settings'; New-Item $k -Force | Out-Null; "
              r"New-ItemProperty $k -Name StreamFormatSelectionMode -Value $v -PropertyType DWord -Force | Out-Null }; "
              r"Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -like 'USB\VID_22D9&PID_0461\*' } | "
              r"ForEach-Object { pnputil /restart-device $_.InstanceId | Out-Null }") % (2 if auto else 1)
    return run_elevated(script)


def run_elevated(script, timeout=120):
    """A PowerShell snippet as administrator (Windows asks). True when it ran to the end."""
    stamp = int(time.time() * 1000)
    mark = os.path.join(data_dir(), "elevated-%d.ok" % stamp)
    path = os.path.join(data_dir(), "elevated-%d.ps1" % stamp)
    with open(path, "w", encoding="utf-8-sig") as f:
        f.write("$ErrorActionPreference = 'Stop'\r\n%s\r\nSet-Content -LiteralPath '%s' -Value ok\r\n" % (script, mark.replace("'", "''")))
    try:
        powershell("Start-Process powershell.exe -Verb RunAs -WindowStyle Hidden -Wait -ArgumentList "
                   "'-NoProfile','-ExecutionPolicy','Bypass','-File','\"%s\"'" % path.replace("'", "''"), timeout=timeout)
    except subprocess.TimeoutExpired:
        return False
    finally:
        try:
            os.remove(path)
        except OSError:
            pass
    ok = os.path.exists(mark)
    if ok:
        os.remove(mark)
    return ok


FIREWALL_RULE = "OPPO DAC 7.1 - player patch updates"


def program_path():
    """The program Windows' firewall sees listening: the .exe, or python.exe when run from the source."""
    import sys
    return sys.executable


def firewall_allowed(port):
    """Is there an inbound rule of ours for this program and port? (reading the rules needs no rights)"""
    v = ps_json(r"""
$r = Get-NetFirewallRule -DisplayName '%s' -ErrorAction SilentlyContinue | Where-Object { $_.Enabled -eq 'True' }
$ok = $false
foreach ($x in $r) { $a = $x | Get-NetFirewallApplicationFilter; $p = $x | Get-NetFirewallPortFilter
  if ($a.Program -eq '%s' -and "$($p.LocalPort)" -eq '%d') { $ok = $true } }
@{ ok = $ok } | ConvertTo-Json -Compress
""" % (FIREWALL_RULE, program_path().replace("'", "''"), int(port)))
    return bool((v or {}).get("ok"))


def allow_firewall(port):
    """The inbound rule, replacing an older one of ours: for this program and port, from the local network only (any
    network category: many home networks are classed "Public"). Administrator (Windows asks)."""
    return run_elevated(r"""
Remove-NetFirewallRule -DisplayName '%s' -ErrorAction SilentlyContinue
New-NetFirewallRule -DisplayName '%s' -Direction Inbound -Action Allow -Protocol TCP -LocalPort %d -Program '%s' -Profile Any -RemoteAddress LocalSubnet | Out-Null
""" % (FIREWALL_RULE, FIREWALL_RULE, int(port), program_path().replace("'", "''")))


def secure_boot():
    """Secure Boot on? (readable without rights from the registry)"""
    v = ps_json(r"@{ v = (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\SecureBoot\State' -ErrorAction SilentlyContinue).UEFISecureBootEnabled } | ConvertTo-Json -Compress")
    x = (v or {}).get("v")
    return None if x is None else bool(x)


def removable_drives():
    """USB sticks: letter, label, file system, size."""
    v = ps_json(r"""
@(Get-CimInstance Win32_LogicalDisk -Filter 'DriveType=2' | ForEach-Object {
  @{ drive = $_.DeviceID + '\'; label = $_.VolumeName; fs = $_.FileSystem; size = $_.Size; free = $_.FreeSpace } }) | ConvertTo-Json -Compress
""")
    if isinstance(v, dict):
        v = [v]
    return v or []


def oppo_control_panel():
    """OPPO's own control panel (its Format tab), when the driver is installed."""
    for p in glob.glob(r"C:\Program Files*\OPPO*\*\OPPOUSBAudioCplApp.exe") + glob.glob(r"C:\Program Files*\OPPO*\OPPOUSBAudioCplApp.exe"):
        subprocess.Popen([p])
        return True
    return False


def driver_installer():
    """OPPO Japan's 3.34.0 installer from the release zip (signed by Thesycon: passes Secure Boot)."""
    folder = Release.part("0-USB-driver")
    exe = next((os.path.join(folder, f) for f in os.listdir(folder) if f.lower().endswith(".exe")), None)
    if not exe:
        raise RuntimeError("driver_installer_missing")
    return exe


def start_driver_install():
    """Runs it as administrator (Windows asks first), silently (/S): it installs the driver and its control panel."""
    exe = driver_installer()
    try:
        os.startfile(exe, "runas", "/S")
    except OSError as ex:
        if getattr(ex, "winerror", None) == 1223:          # "No" to Windows' question
            raise RuntimeError("not_allowed")
        raise
    return os.path.basename(exe)


DRIVER_DIR = r"$env:ProgramFiles\OPPO\OPPO_USB_Audio_Driver"


def uninstall_driver():
    """OPPO's own uninstaller, silently and in place (its folder, its entry in Installed apps, the driver), then
    whatever it left in Windows' driver store. Administrator (Windows asks). True when it ran to the end."""
    return run_elevated(r"""
Stop-Process -Name OPPOUSBAudioCplApp -Force -ErrorAction SilentlyContinue
$d = "%s"
if (Test-Path "$d\uninstall.exe") {
  Start-Process "$d\uninstall.exe" -ArgumentList '/S', "_?=$d" -Wait
  Remove-Item -Recurse -Force $d -ErrorAction SilentlyContinue
  $parent = Split-Path $d
  if (-not (Get-ChildItem $parent -ErrorAction SilentlyContinue)) { Remove-Item $parent -ErrorAction SilentlyContinue }
}
Get-ChildItem "$env:SystemRoot\INF\oem*.inf" | Where-Object { (Get-Content $_.FullName -Raw) -match 'VID_22D9&PID_0461' } |
  ForEach-Object { pnputil /delete-driver $_.Name /uninstall /force | Out-Null }
""" % DRIVER_DIR)


# ------------------------------------------------------------------------------------------------ OPPO's update tool

def prepare_dfu(target):
    """OPPO's update tool (Thesycon's DFU wizard) in a folder of its own, set to write one firmware: "3.40" (the
    release's), or "1.18" (OPPO's, to go back). Its XML names the file; the tool opens with it chosen."""
    if target == "1.18":
        src = Release.part("Revert-to-OPPO-0118")
    else:
        src = Release.part("1-Firmware-update")
    dest = os.path.join(data_dir(), "dfu", target)
    shutil.rmtree(dest, ignore_errors=True)
    shutil.copytree(src, dest)
    exe = next((os.path.join(dest, f) for f in os.listdir(dest) if f.lower().endswith(".exe")), None)
    if not exe:
        raise RuntimeError("dfu_tool_missing")
    return exe


def launch_dfu(exe):
    return subprocess.Popen([exe], cwd=os.path.dirname(exe))


# OPPO's update tool is a plain Windows dialog (Thesycon's DFU wizard), read and driven with Windows' own calls:
# its controls, as found on its window (2026-12-01).
DFU_TITLE = "OPPO USB Audio Firmware Upgrade"
DFU_START, DFU_EXIT, DFU_STATUS, DFU_FILE, DFU_PROGRESS = 1031, 1032, 1051, 1025, 1029
DFU_DEVICE = {1040: "manufacturer", 1041: "product", 1042: "vid_pid", 1043: "serial", 1044: "firmware"}


def _user32():
    import ctypes
    return ctypes, ctypes.windll.user32


def _text(h):
    ctypes, u = _user32()
    buf = ctypes.create_unicode_buffer(4096)
    u.SendMessageW(h, 0x000D, 4096, buf)           # WM_GETTEXT (works across processes)
    return buf.value


def dfu_window():
    """The update tool's window, or None."""
    if not WINDOWS:
        return None
    ctypes, u = _user32()
    h = u.FindWindowW("#32770", DFU_TITLE)
    return h or None


def dfu_info(h=None):
    """What the tool shows: its status lines, the DAC it sees, the Start button, the progress (0-1)."""
    h = h or dfu_window()
    if not h:
        return None
    ctypes, u = _user32()
    item = lambda i: u.GetDlgItem(h, i)
    status = [ln.strip() for ln in _text(item(DFU_STATUS)).splitlines() if ln.strip()]
    bar = item(DFU_PROGRESS)
    lo, hi = u.SendMessageW(bar, 0x0407, 1, 0), u.SendMessageW(bar, 0x0407, 0, 0)   # PBM_GETRANGE low, high
    pos = u.SendMessageW(bar, 0x0408, 0, 0)                                        # PBM_GETPOS
    progress = (pos - lo) / float(hi - lo) if hi > lo else None
    start = item(DFU_START)
    return {"status": status[-6:], "device": {k: _text(item(i)).strip() for i, k in DFU_DEVICE.items()},
            "start_enabled": bool(start and u.IsWindowEnabled(start)), "progress": progress,
            "file": _text(item(DFU_FILE)).strip()}


def dfu_popups():
    """Message boxes the tool opens (a question, an error): their texts, for the page."""
    if not WINDOWS:
        return []
    ctypes, u = _user32()
    import ctypes.wintypes as W
    main = dfu_window()
    pid = ctypes.c_ulong()
    if main:
        u.GetWindowThreadProcessId(main, ctypes.byref(pid))
    found = []
    proc = ctypes.WINFUNCTYPE(ctypes.c_bool, W.HWND, W.LPARAM)

    def each(h, _):
        p = ctypes.c_ulong()
        u.GetWindowThreadProcessId(h, ctypes.byref(p))
        if h != main and p.value == pid.value and u.IsWindowVisible(h):
            cls = ctypes.create_unicode_buffer(64)
            u.GetClassNameW(h, cls, 64)
            if cls.value == "#32770":
                texts = []
                kid = proc(lambda c, __: texts.append(_text(c)) or True)
                u.EnumChildWindows(h, kid, 0)
                found.append([t for t in texts if t.strip()])
        return True
    if main:
        u.EnumWindows(proc(each), 0)
    return found


def click_dfu_start(timeout=30):
    """Presses Start once the tool sees the DAC (the button is greyed until then). False if it never could."""
    end = time.time() + timeout
    while time.time() < end:
        h = dfu_window()
        if h:
            ctypes, u = _user32()
            b = u.GetDlgItem(h, DFU_START)
            if b and u.IsWindowEnabled(b):
                u.PostMessageW(b, 0x00F5, 0, 0)          # BM_CLICK
                log("update tool: Start pressed")
                return True
        time.sleep(0.5)
    return False


def hide_dfu(timeout=15):
    """Hides the tool's window as soon as it shows (it is driven from the app, its messages shown in the app's log)."""
    end = time.time() + timeout
    while time.time() < end:
        h = dfu_window()
        if h:
            ctypes, u = _user32()
            u.ShowWindow(h, 0)                           # SW_HIDE
            return True
        time.sleep(0.2)
    return False


def show_dfu():
    """Shows the tool's window again (the app could not drive it: the user takes over)."""
    h = dfu_window()
    if h:
        ctypes, u = _user32()
        u.ShowWindow(h, 5)                               # SW_SHOW
        u.SetForegroundWindow(h)


def close_dfu():
    h = dfu_window()
    if h:
        ctypes, u = _user32()
        u.PostMessageW(h, 0x0010, 0, 0)                  # WM_CLOSE


def dfu_status_text():
    info = dfu_info()
    return info and info["status"]
