# OPPO DAC 7.1 for Windows

A Windows app for the OPPO UDP-205's USB DAC 7.1: a setup assistant, a control panel, updates and a way back to the
OPPO as it came. **Beta**: everything has been tried in simulation and on Windows 11; flashing through the app has not
been tried with a real player yet.

- **Setup assistant**: finds the OPPO on the network (IP control), installs the player patch (over the network with
  jb_overlay's SSH, or on a USB stick it prepares), installs OPPO's 3.34 driver, writes the USB DAC 7.1 firmware
  (OPPO's own update tool, started and driven by the app) and tests the 8 channels (two beeps per speaker).
- **Dashboard**: the OPPO, the DAC's firmware, the driver and the player patch, and the signal the DAC receives,
  read live on the OPPO (vidinfo).
- **Sound and channels**: the driver's format mode, OPPO's control panel, the speaker test.
- **Remote**: power, inputs, volume, mute, Pure Audio (IP control).
- **Updates**: the app, the firmware, the player patch, the driver; the app can serve the patch's own updates to the
  OPPO (it asks this PC at every start, while the app runs).
- **Reset**: removes the player patch, puts OPPO's 1.18 firmware back, sets the driver's format back to manual, and
  can uninstall OPPO's driver.

Nothing is written to the DAC or the OPPO without a click and a confirmation.

## Install

Download `OPPO-DAC-7.1-<version>.exe` from the latest release and run it (no installer; Windows 10 or 11, Edge). It is
not signed: Windows SmartScreen warns the first time ("More info", then "Run anyway"). Its settings and downloads go
to `%LOCALAPPDATA%\OPPO DAC 7.1`.

To try it without an OPPO: `OPPO-DAC-7.1-<version>.exe --simulate` (made-up answers; two starting points, "nothing
installed" and "all set", chosen in the app).

## Build

Python 3.13 on Windows:

    pip install -r requirements.txt pyinstaller pillow
    python -m oppodac                    # from this folder (--simulate, --no-window, --port N)
    python tests/smoke.py                # the whole path in simulation (also: python tests/smoke.py dist\the.exe)
    powershell -ExecutionPolicy Bypass -File build.ps1

The page is `oppodac/ui` (served on 127.0.0.1 only, shown in an Edge app window); the app's side is `oppodac/`:
`oppo.py` (network, IP control, vidinfo, the player patch over SSH or on a stick), `windev.py` (the USB device, OPPO's
driver, its format mode, OPPO's update tool), `tones.py` (the channel test, WASAPI exclusive), `core.py` (what the
page asks) and `sim.py` (the same, made up). GitHub builds the .exe and attaches it to the latest release when its
version changes (`.github/workflows/windows-app.yml`).

Fonts: Inter, Inter Tight and IBM Plex Mono (SIL Open Font License, `oppodac/ui/fonts`).
