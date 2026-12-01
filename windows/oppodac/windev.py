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


def click_dfu_start(timeout=20):
    """Presses the update tool's start button (Windows UI Automation). False if it could not: the page then asks
    for the click."""
    try:
        from pywinauto import Desktop
    except ImportError:
        return False
    end = time.time() + timeout
    while time.time() < end:
        try:
            for w in Desktop(backend="uia").windows():
                if "Firmware Upgrade" not in (w.window_text() or ""):
                    continue
                for b in w.descendants(control_type="Button"):
                    if re.match(r"^(Start|Upgrade|Update|OK)\b", b.window_text() or "", re.I):
                        b.click_input()
                        log("update tool: pressed", b.window_text())
                        return True
        except Exception as ex:          # noqa: BLE001 - UI not ready yet
            log("update tool: no button yet:", repr(ex))
        time.sleep(1)
    return False


def dfu_status_text():
    """The text the update tool shows (its status line), for the page."""
    try:
        from pywinauto import Desktop
        for w in Desktop(backend="uia").windows():
            if "Firmware Upgrade" in (w.window_text() or ""):
                texts = [t.window_text() for t in w.descendants(control_type="Text")]
                return [t for t in texts if t][-6:]
    except Exception:          # noqa: BLE001
        pass
    return None
