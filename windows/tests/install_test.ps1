# The installer, silently: installed for this user (Start menu, start with Windows, Settings > Apps), the installed
# app tried in simulation (tests/smoke.py), then uninstalled with nothing left. Run on Windows from windows\:
#   powershell -ExecutionPolicy Bypass -File tests\install_test.ps1 dist\OPPO-DAC-7.1-Setup-<version>.exe
param([Parameter(Mandatory = $true)][string]$Setup)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
$py = if ($env:PYTHON) { $env:PYTHON } else { "python" }
$app = "$env:LOCALAPPDATA\Programs\OPPO DAC 7.1"
$exe = "$app\OPPO DAC 7.1.exe"
$startup = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Startup\OPPO DAC 7.1.lnk"
$menu = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\OPPO DAC 7.1.lnk"
function Check($ok, $what) { if (-not $ok) { Write-Host "::error title=install test::$what"; exit 1 }; Write-Host "ok: $what" }
function Entry { Get-ItemProperty "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*" -ErrorAction SilentlyContinue | Where-Object { $_.DisplayName -eq "OPPO DAC 7.1" } }

$p = Start-Process (Resolve-Path $Setup) -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", '/TASKS="startup"' -PassThru
$p.WaitForExit()
Check ($p.ExitCode -eq 0) "setup exit code 0"
Check (Test-Path $exe) "the app in $app"
Check (Test-Path $menu) "Start menu entry"
$l = (New-Object -ComObject WScript.Shell).CreateShortcut($startup)
Check ((Test-Path $startup) -and $l.Arguments -eq "--tray" -and $l.TargetPath -eq $exe) "starts with Windows, by the clock (--tray)"
Check ($null -ne (Entry)) "in Settings > Apps"
& $py tests\smoke.py $exe
Check ($LASTEXITCODE -eq 0) "the installed app, in simulation"
$p = Start-Process "$app\unins000.exe" -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART" -PassThru
$p.WaitForExit()
Start-Sleep 3
Check (-not (Test-Path $exe)) "uninstalled: the app"
Check (-not (Test-Path $startup) -and -not (Test-Path $menu)) "uninstalled: Start menu and Windows' start"
Check ($null -eq (Entry)) "uninstalled: Settings > Apps"
Write-Host "install test: OK"
