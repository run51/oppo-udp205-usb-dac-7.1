# OPPO DAC 7.1 for Windows

A Windows app for the OPPO UDP-205's USB DAC 7.1: a setup assistant, a control panel, updates and a way back to the
OPPO as it came, in place of OPPO's own control panel. **Beta**: tried in simulation, on Windows 11 and with a real
UDP-205 (firmware written both ways, the driver's settings, remote, player patch over the network). The all-in-one
jailbreak stick has been tried in a mock player and on Windows, not yet on a player that was never jailbroken.

- **Setup assistant**: starts with what it needs (a jailbroken UDP-205 on firmware 65-0131); for a player not
  jailbroken yet, it prepares **one USB stick that does it all**: the backup of the player's memory, the community's
  free automatic jailbreak (AVForums, "FREE Oppo and Clones Jailbreak", Liwil's Auto_jb) for the player's region, and
  the player patch, the player restarting once by itself. Then it finds the OPPO on the network (IP control), installs
  the player patch (over SSH when the OPPO has it, or on a USB stick it prepares), writes the USB DAC 7.1 firmware (by
  the driver's own library: no other window, the progress and a detailed log in the app) and tests the 8 channels
  (two beeps per speaker).
- **Dashboard**: the OPPO, the DAC's firmware, the driver and the player patch, and the signal the DAC receives,
  read live on the OPPO (vidinfo).
- **Sound and channels**: the format the driver gives Windows (8, 2 or 6 channels), its format mode, playback and
  buffers (what OPPO's control panel did that matters: what plays, the USB streaming mode, the ASIO buffer with the
  smallest safe size; an alert if the DAC's clock is not locked or its own volume is lowered), start with Windows,
  the speaker test. ASIO hosts' "control panel" button opens this page.
- **By the clock**: the app stays in the notification area, OPPO's "O" (open, format, sample rate, quit).
- **Remote**: power, inputs, volume, mute, Pure Audio (IP control).
- **Updates**: the app, the firmware, the player patch, the driver; the app can serve the patch's own updates to the
  OPPO (it asks this PC at every start, while the app runs).
- **Reset**: removes the player patch, puts OPPO's 1.18 firmware back, sets the driver's format back to manual, takes
  the app off Windows' start, can uninstall OPPO's driver; and prepares the stick that puts OPPO's own player firmware
  back (the community's Auto_ujb, undoing the jailbreak).

The jailbreak's files (OPPO's 65-0131 firmware per region, the community's Auto_jb and Auto_ujb) are not part of this
app: it downloads them, unchanged, from the release of
[oppo-udp20x-files](https://github.com/run51/oppo-udp20x-files) (else from the thread's own links) and checks each one
against its SHA-256 before writing a stick. Unofficial firmware: at your own risk.

Nothing is written to the DAC or the OPPO without a click and a confirmation.

## Install

Download `OPPO-DAC-7.1-Setup-<version>.exe` from the latest release and run it (Windows 10 or 11, x64, Edge; as
administrator, since it installs a driver). It installs:

- the app, in `Program Files\OPPO DAC 7.1` (Start menu, Settings > Apps, and if chosen, start with Windows by the clock);
- OPPO's USB DAC driver 3.34.0 alone (signed by Microsoft), taken out of OPPO's own setup: the driver, its ASIO
  library (registered for ASIO hosts) and the API library the app uses. Not OPPO's control panel, update tool or spy
  tool: the app does their work. If OPPO's own package is installed, it is removed first.

Uninstalling removes the app and the driver. Updates come from the app itself. Neither file is signed: Windows
SmartScreen warns the first time ("More info", then "Run anyway"). Settings and downloads go to
`%LOCALAPPDATA%\OPPO DAC 7.1`.

`OPPO-DAC-7.1-<version>.exe` (the app alone, no installer) still runs as it is, with OPPO's own driver package.

To try it without an OPPO: `OPPO-DAC-7.1-<version>.exe --simulate` (made-up answers; two starting points, "nothing
installed" and "all set", chosen in the app).

## Build

Python 3.13 on Windows:

    pip install -r requirements.txt pyinstaller pillow py7zr
    python -m oppodac                    # from this folder (--simulate, --no-window, --port N)
    python tests/smoke.py                # the whole path in simulation (also: python tests/smoke.py dist\the.exe)
    powershell -ExecutionPolicy Bypass -File build.ps1   # the .exe, then the installer (Inno Setup 6 or 7)
    powershell -ExecutionPolicy Bypass -File tests\install_test.ps1 dist\OPPO-DAC-7.1-Setup-<version>.exe   # as admin

The page is `oppodac/ui` (served on 127.0.0.1 only, shown in an Edge app window); the app's side is `oppodac/`:
`oppo.py` (network, IP control, vidinfo, the player patch over SSH or on a stick), `windev.py` (the USB device, the
driver's install, its format mode), `tusb.py` (the driver's API library: firmware, formats, everything OPPO's control
panel did), `jailbreak.py` (the all-in-one stick and the way back), `tones.py` (the channel test, WASAPI exclusive), `tray.py`, `core.py` (what the page asks) and `sim.py`
(the same, made up). The installer is `installer/oppodac.iss`; `installer/get_driver.py` downloads OPPO's driver setup
(SHA-256 checked) and takes the driver out of it. GitHub builds both, tries the installer, and attaches them to the
latest release when the version changes (`.github/workflows/windows-app.yml`).

Fonts: Inter, Inter Tight and IBM Plex Mono (SIL Open Font License, `oppodac/ui/fonts`).
