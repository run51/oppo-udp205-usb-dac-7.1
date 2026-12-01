# Builds OPPO-DAC-7.1-<version>.exe (one file, no console) in dist\. Run on Windows from this folder:
#   powershell -ExecutionPolicy Bypass -File build.ps1
# Needs Python 3.13 with: pip install -r requirements.txt pyinstaller pillow py7zr
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$py = if ($env:PYTHON) { $env:PYTHON } else { 'python' }
$version = (Select-String -Path oppodac\common.py -Pattern '^VERSION = "(.+)"').Matches[0].Groups[1].Value
& $py -c "from PIL import Image; Image.open('oppodac/ui/icon.png').save('icon.ico', sizes=[(16,16),(24,24),(32,32),(48,48),(64,64),(128,128),(256,256)])"
& $py -m PyInstaller --noconfirm --clean --onefile --noconsole --name "OPPO-DAC-7.1-$version" --icon icon.ico `
    --add-data "oppodac\ui;oppodac\ui" --collect-data sounddevice `
    run.py
if ($LASTEXITCODE -ne 0) { throw "PyInstaller failed" }
Get-Item "dist\OPPO-DAC-7.1-$version.exe" | ForEach-Object { "{0}  {1:N1} MB" -f $_.FullName, ($_.Length / 1MB) }
# the installer (Inno Setup 6 or 7), when its compiler is there
$iscc = @(foreach ($v in 7, 6) { "$env:ProgramFiles\Inno Setup $v\ISCC.exe"; "${env:ProgramFiles(x86)}\Inno Setup $v\ISCC.exe"; "$env:LOCALAPPDATA\Programs\Inno Setup $v\ISCC.exe" }) | Where-Object { Test-Path $_ } | Select-Object -First 1
if ($iscc) {
    & $py installer\get_driver.py          # OPPO's driver alone, out of OPPO's own setup (installer\driver\)
    if ($LASTEXITCODE -ne 0) { throw "OPPO's driver not taken out of its setup" }
    & $iscc /Q "/DAppVersion=$version" "/DAppExe=..\dist\OPPO-DAC-7.1-$version.exe" installer\oppodac.iss
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed" }
    Get-Item "dist\OPPO-DAC-7.1-Setup-$version.exe" | ForEach-Object { "{0}  {1:N1} MB" -f $_.FullName, ($_.Length / 1MB) }
} else { "no Inno Setup: the installer is not built" }
