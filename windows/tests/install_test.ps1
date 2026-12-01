# The installer, silently (as administrator): the app in Program Files with OPPO's driver alone (in Windows' driver
# store, ASIO registered, its control panel button on the app), Start menu, start with Windows, Settings > Apps; the
# installed app tried in simulation (tests/smoke.py); then uninstalled with nothing left, the driver included. Run on Windows from windows\:
#   powershell -ExecutionPolicy Bypass -File tests\install_test.ps1 dist\OPPO-DAC-7.1-Setup-<version>.exe
param([Parameter(Mandatory = $true)][string]$Setup)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
$py = if ($env:PYTHON) { $env:PYTHON } else { "python" }
$app = "$env:ProgramFiles\OPPO DAC 7.1"
$exe = "$app\OPPO DAC 7.1.exe"
$startup = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Startup\OPPO DAC 7.1.lnk"
$menu = "$env:ProgramData\Microsoft\Windows\Start Menu\Programs\OPPO DAC 7.1.lnk"
function Check($ok, $what) { if (-not $ok) { Write-Host "::error title=install test::$what"; exit 1 }; Write-Host "ok: $what" }
function Entry { Get-ItemProperty "HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*" -ErrorAction SilentlyContinue | Where-Object { $_.DisplayName -eq "OPPO DAC 7.1" } }
function DriverInfs { @(Get-ChildItem "$env:SystemRoot\INF\oem*.inf" | Where-Object { (Get-Content $_.FullName -Raw) -match 'VID_22D9&PID_0461' }).Count }
function Asio { Test-Path "HKLM:\SOFTWARE\ASIO\OPPO USB AUDIO 2.0 ASIO Driver" }

$p = Start-Process (Resolve-Path $Setup) -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", '/TASKS="startup"' -PassThru
$p.WaitForExit()
Check ($p.ExitCode -eq 0) "setup exit code 0"
Check (Test-Path $exe) "the app in $app"
Check (Test-Path $menu) "Start menu entry"
$l = (New-Object -ComObject WScript.Shell).CreateShortcut($startup)
Check ((Test-Path $startup) -and $l.Arguments -eq "--tray" -and $l.TargetPath -eq $exe) "starts with Windows, by the clock (--tray)"
Check ($null -ne (Entry)) "in Settings > Apps"
Check ((DriverInfs) -eq 2) "OPPO's driver in Windows' driver store (2 packages)"
Check (Asio) "ASIO registered"
Check ((Get-Content "$app\driver\custom.ini" -Raw) -match [regex]::Escape("$app\OPPO DAC 7.1.exe")) "ASIO's control panel button: the app"
Check (-not (Test-Path "$app\driver\OPPOUSBAudioCplApp.exe")) "no OPPO control panel"
Check (-not (Test-Path "$env:ProgramFiles\OPPO\OPPO_USB_Audio_Driver\OPPOUSBAudioCplApp.exe")) "OPPO's own package gone (if it was there)"
Check (-not (Test-Path "$env:ProgramData\Microsoft\Windows\Start Menu\Programs\StartUp\OPPO USB Audio Control Panel Autostart.lnk")) "OPPO's control panel no longer starts with Windows"
& $py tests\smoke.py $exe
Check ($LASTEXITCODE -eq 0) "the installed app, in simulation"
# installed again over the app while it runs (an update): the setup stops it first
$run = Start-Process $exe -ArgumentList "--simulate", "--no-window", "--port", "47296" -PassThru
Start-Sleep 8
$p = Start-Process (Resolve-Path $Setup) -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART" -PassThru
$p.WaitForExit()
Check ($p.ExitCode -eq 0) "installed again over the running app"
Check ($run.HasExited) "the running app stopped for it"
$p = Start-Process "$app\unins000.exe" -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART" -PassThru
$p.WaitForExit()
# (the uninstaller goes on from a copy of itself, taking the driver out, then the folder)
for ($i = 0; $i -lt 120 -and (Test-Path $app); $i++) { Start-Sleep 1 }
Check (-not (Test-Path $app)) "uninstalled: the app, its folder"
Check (-not (Test-Path $startup) -and -not (Test-Path $menu)) "uninstalled: Start menu and Windows' start"
Check ($null -eq (Entry)) "uninstalled: Settings > Apps"
Check ((DriverInfs) -eq 0) "uninstalled: OPPO's driver"
Check (-not (Asio)) "uninstalled: ASIO"
Write-Host "install test: OK"
