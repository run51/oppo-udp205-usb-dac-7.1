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


def own_driver_dir():
    """The driver installed with this app (its installer puts it next to the .exe), or None."""
    import sys
    d = os.path.join(os.path.dirname(sys.executable), "driver")
    return d if os.path.isfile(os.path.join(d, "OPPOUSBAudio.inf")) else None


OPPO_PACKAGE_DIR = r"$env:ProgramFiles\OPPO\OPPO_USB_Audio_Driver"


def driver_install_script(d):
    """PowerShell (administrator): OPPO's own package removed if there (its control panel, its tools, its start
    entries: this app does their work), then the driver of this app's folder put in Windows' driver store and
    installed, its API and ASIO libraries registered (64 and 32-bit hosts)."""
    q = d.replace("'", "''")
    return r"""
$old = "%s"
if (Test-Path "$old\uninstall.exe") {
  Stop-Process -Name OPPOUSBAudioCplApp -Force -ErrorAction SilentlyContinue
  Start-Process "$old\uninstall.exe" -ArgumentList '/S', "_?=$old" -Wait
  Remove-Item -Recurse -Force $old -ErrorAction SilentlyContinue
  $parent = Split-Path $old
  if (-not (Get-ChildItem $parent -ErrorAction SilentlyContinue)) { Remove-Item $parent -ErrorAction SilentlyContinue }
}
$d = '%s'
pnputil /add-driver "$d\OPPOUSBAudio.inf" /install | Out-Null
pnputil /add-driver "$d\OPPOUSBAudioks.inf" /install | Out-Null
& "$env:SystemRoot\System32\regsvr32.exe" /s "$d\OPPOUSBAudioapi_x64.dll"
& "$env:SystemRoot\System32\regsvr32.exe" /s "$d\OPPOUSBAudioasio_x64.dll"
& "$env:SystemRoot\SysWOW64\regsvr32.exe" /s "$d\OPPOUSBAudioapi.dll"
& "$env:SystemRoot\SysWOW64\regsvr32.exe" /s "$d\OPPOUSBAudioasio.dll"
# OPPO's uninstaller takes the DAC's device out of Windows: found again, it gets the driver just put in
pnputil /scan-devices | Out-Null
""" % (OPPO_PACKAGE_DIR, q)


def driver_remove_script(d=None):
    """PowerShell (administrator): the driver out of Windows (its ASIO and API libraries unregistered, its packages
    deleted from the driver store; the DAC then falls back to Windows' own USB Audio driver)."""
    unreg = ""
    if d:
        q = d.replace("'", "''")
        unreg = r"""
$d = '%s'
& "$env:SystemRoot\System32\regsvr32.exe" /u /s "$d\OPPOUSBAudioasio_x64.dll"
& "$env:SystemRoot\System32\regsvr32.exe" /u /s "$d\OPPOUSBAudioapi_x64.dll"
& "$env:SystemRoot\SysWOW64\regsvr32.exe" /u /s "$d\OPPOUSBAudioasio.dll"
& "$env:SystemRoot\SysWOW64\regsvr32.exe" /u /s "$d\OPPOUSBAudioapi.dll"
""" % q
    return unreg + r"""
Get-ChildItem "$env:SystemRoot\INF\oem*.inf" | Where-Object { (Get-Content $_.FullName -Raw) -match 'VID_22D9&PID_0461' } |
  ForEach-Object { pnputil /delete-driver $_.Name /uninstall /force | Out-Null }
"""


def install_driver_elevated():
    """This app's driver, as administrator (Windows asks once). True when it ran to the end."""
    d = own_driver_dir()
    if not d:
        raise RuntimeError("driver_with_installer")
    return run_elevated(driver_install_script(d), timeout=600)


def uninstall_driver():
    """OPPO's driver out of Windows (administrator). OPPO's own package too, when it was installed by it."""
    script = driver_remove_script(own_driver_dir())
    script = (r"""
$old = "%s"
if (Test-Path "$old\uninstall.exe") { Stop-Process -Name OPPOUSBAudioCplApp -Force -ErrorAction SilentlyContinue
  Start-Process "$old\uninstall.exe" -ArgumentList '/S', "_?=$old" -Wait; Remove-Item -Recurse -Force $old -ErrorAction SilentlyContinue }
""" % OPPO_PACKAGE_DIR) + script
    return run_elevated(script)


def oppo_package():
    """OPPO's own driver package (with its control panel) installed on this PC?"""
    return WINDOWS and os.path.exists(os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "OPPO", "OPPO_USB_Audio_Driver", "uninstall.exe"))


OUR_LINK = r"%APPDATA%\Microsoft\Windows\Start Menu\Programs\Startup\OPPO DAC 7.1.lnk"


def our_autostart():
    return WINDOWS and os.path.exists(os.path.expandvars(OUR_LINK))


def set_our_autostart(on):
    """This app with Windows (this user's Startup folder: no rights needed), by the clock, no window."""
    import sys
    link = os.path.expandvars(OUR_LINK)
    if not on:
        try:
            os.remove(link)
        except OSError:
            pass
        return
    if not getattr(sys, "frozen", False):
        raise RuntimeError("not_installed")
    powershell("$s = (New-Object -ComObject WScript.Shell).CreateShortcut('%s'); $s.TargetPath = '%s'; $s.Arguments = '--tray'; "
               "$s.WorkingDirectory = '%s'; $s.Description = 'OPPO DAC 7.1'; $s.Save()"
               % (link.replace("'", "''"), sys.executable.replace("'", "''"), os.path.dirname(sys.executable).replace("'", "''")))


# ------------------------------------------------------------------------------------------------ the firmware files

def firmware_file(target):
    """The firmware of the release: "3.40" (USB DAC 7.1), or "1.18" (OPPO's own, to go back)."""
    folder = Release.part("Revert-to-OPPO-0118" if target == "1.18" else "1-Firmware-update")
    for f in sorted(os.listdir(folder)):
        if f.lower().endswith(".bin"):
            return os.path.join(folder, f)
    raise RuntimeError("firmware_missing")
