@echo off
rem OPPO UDP-205 USB DAC 7.1 - Windows helper for OPPO's USB audio driver (Thesycon based, version 3.34).
rem
rem That driver shows Windows one stream format at a time. Out of the box it is in manual mode: the format picked in
rem its control panel (Format tab) stays, so the 8-channel format cannot carry PCM above 192 kHz or DSD256/512, and the
rem 2-channel one cannot carry 7.1. In its automatic mode (registry value StreamFormatSelectionMode = 2, "most channels
rem first") the driver picks the format for each stream: 7.1 or stereo up to 192 kHz and DSD64/128 on the 8-channel
rem formats, stereo above 192 kHz and DSD256/512 on the 2-channel ones.
rem
rem This script sets that value for every OPPO UDP-205 (USB VID 22D9, PID 0461) known to this PC, then restarts the
rem device so that the driver reads it. Run it as administrator (right click, Run as administrator), with the player
rem on its USB DAC input.
rem
rem THIS SCRIPT puts the driver's default (manual) mode back (StreamFormatSelectionMode = 1): the format is then the
rem one picked in the Format tab of OPPO's control panel. oppo205-auto-format.cmd turns the automatic mode on.

setlocal EnableExtensions EnableDelayedExpansion
set "MODE=1"
if /i "%~1"=="auto" set "MODE=2"
set "ROOT=HKLM\SYSTEM\CurrentControlSet\Enum\USB\VID_22D9&PID_0461"

net session >nul 2>&1
if errorlevel 1 (
    echo Please run this script as administrator ^(right click, Run as administrator^).
    pause
    exit /b 1
)

set "FOUND=0"
for /f "delims=" %%K in ('reg query "%ROOT%" 2^>nul ^| findstr /b /i "HKEY_LOCAL_MACHINE"') do (
    set "KEY=%%K"
    reg add "!KEY!\Device Parameters\Settings" /v StreamFormatSelectionMode /t REG_DWORD /d %MODE% /f >nul
    if errorlevel 1 (
        echo Could not write !KEY!\Device Parameters\Settings
    ) else (
        set "FOUND=1"
        set "INST=!KEY:HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Enum\=!"
        echo !INST!: StreamFormatSelectionMode = %MODE%
        pnputil /restart-device "!INST!" >nul 2>&1
        if errorlevel 1 echo   Unplug and plug the USB cable again ^(or restart Windows^) to apply it.
    )
)

if "%FOUND%"=="0" (
    echo No OPPO UDP-205 found. Install OPPO's USB audio driver, connect the player's USB DAC input to this PC,
    echo select that input on the player, then run this script again.
    pause
    exit /b 1
)
if "%MODE%"=="2" (echo Automatic format selection is on.) else (echo Manual format selection is back.)
pause
