# OPPO UDP-205 USB DAC 7.1

Replacement firmware for the XMOS XU216 USB audio chip of the OPPO UDP-205. OPPO's own firmware (build 0118) makes
the USB DAC input stereo only. The board, however, is wired to every data line of the player's 7.1 DAC: this
firmware uses them, and turns the UDP-205 into a 7.1 USB DAC with native DSD.

**Version 3.43**, tested on a UDP-205 in November and December 2026 (details below). Unofficial: not affiliated with OPPO, XMOS
or Thesycon. Use at your own risk.

> [!WARNING]
> **Install version 3.43 or later, never 3.40 or 3.42.** On some UDP-205 players, versions 3.40 to 3.42 install and play
> normally, but afterwards the DAC can no longer be updated or put back to OPPO's firmware (error `0xEE000003`, "0 of N bytes").
> Confirmed on two players of one owner. Probable cause: these versions support only one of the two DAC flash chips OPPO's
> firmware knows; 3.43 supports both, but we could only try it on the first one (EN25F40), not on the Winbond W25X40. It cannot
> repair a DAC that is already in that state, and we have no working way back for those yet. If your update from 3.40 or 3.42 fails
> this way, nothing is changed and the DAC keeps working: please tell us, with the output of
> [`tools/dfu_slow.py --diag`](tools/dfu_slow.md).

## What you get

| Over USB | OPPO firmware 0118 | This firmware |
|---|---|---|
| PCM stereo | up to 768 kHz | up to 768 kHz / 32-bit |
| PCM 7.1 | - | up to 192 kHz / 32-bit |
| PCM 5.1 | - | up to 384 kHz / 24-bit (DXD) |
| Native DSD stereo | up to DSD512 | up to DSD512 |
| Native DSD 5.1 | - | up to DSD128 |
| DoP | yes | yes (stereo up to DSD256, 5.1 DSD64) |
| MQA | yes | **no** (OPPO's decoder cannot be kept) |

Every channel reaches the 7.1 analog outputs. Front left/right also reach the stereo XLR/RCA outputs, as with OPPO's
firmware. The player's own playback (discs, files, network) and its coaxial/optical inputs are unchanged.

The limits are those of USB 2.0 (1024 bytes every 125 us): 8 channels of 32-bit PCM stop at 192 kHz and 8 channels
of DSD at DSD128, which is why the highest stereo rates use separate stereo formats.

## Requirements

- An OPPO UDP-205 (USB product 22D9:0461). The UDP-203 has no XMOS chip. The player patch (1.7.0) also installs on a
  jailbroken UDP-203 for the parts that are not the DAC's (Setup menu, vidinfo, DLNA disc images, the Emby tile);
  that support was tried against fake players only, not yet on a real UDP-203.
- **For channels 3-8, a jailbroken player on OPPO's last player firmware (65-0131).** OPPO's player software mutes
  channels 3-8 of the 7.1 DAC on the USB input, since its own firmware only sends two. The player patch of this
  release gives them the volume of channels 1-2, only when this firmware is present (it reads the XMOS version
  register: 3.x); it runs on a jailbroken player, with or without the oppo-dv-mkv mod. Without it, stereo works and
  channels 3-8 stay silent. The jailbreak is not part of this project: it is the community's (AVForums thread
  [FREE Oppo and Clones Jailbreak](https://www.avforums.com/threads/free-oppo-and-clones-jailbreak.2332399/), first
  post), unofficial, at your own risk.
- Windows 10 or 11 (x64) for the firmware update. With the Windows app, nothing else: its installer brings OPPO's
  driver. By hand: OPPO's USB audio driver **3.34** (in the release zip; see [Driver notes](#driver-notes)).
- Linux, macOS: nothing to install to use the DAC.

## Install

### With the Windows app (beta)

1. Download `OPPO-DAC-7.1-Setup-<version>.exe` from the [latest release](../../releases/latest) and run it (as
   administrator: it installs OPPO's driver 3.34, signed by Microsoft, with the app; Windows SmartScreen may warn
   the first time: "More info", then "Run anyway").
2. The app opens on its setup assistant. It checks what the player needs first, then, step by step: finds the OPPO
   on the network (IP control on: Setup › Network), installs the player patch (over the network when the OPPO has
   SSH, else with a USB stick it prepares), writes the USB DAC 7.1 firmware (player on its USB DAC input, PC
   connected to its USB DAC port; about ten seconds, no other window) and tests the 8 channels.
3. Afterwards it stays by the clock: the dashboard shows the player, the DAC's firmware, the driver, the patch and
   the signal the DAC receives; the sound page sets the format Windows is given and the driver's buffers; updates
   come from the app; the reset page puts everything back as it came.

<p align="center">
  <img src="docs/images/windows-dashboard.png" alt="The app's dashboard" width="49%">
  <img src="docs/images/windows-setup.png" alt="The setup assistant: the player patch" width="49%">
  <img src="docs/images/windows-sound.png" alt="Sound and channels: the driver's format, buffers, speaker test" width="49%">
  <img src="docs/images/windows-updates.png" alt="Updates" width="49%">
</p>

More in [`windows/README.md`](windows/README.md).

### By hand

Download `OPPO-UDP205-USB-DAC-7.1-v3.40.zip` from the release and unzip it.

**0. Driver** (Windows PC): run `0-USB-driver (Windows)\oppo_usb_dac_DriverSetup_v3.34.0.exe` (see
[Driver notes](#driver-notes) if an older OPPO driver is installed).

**1. Firmware** (Windows PC): player on its USB DAC input, PC connected to the player's USB DAC port. Use the
[Windows app](#with-the-windows-app-beta) (its *Firmware* step writes the firmware itself), or OPPO USB Music with a Raspberry
Pi. The zip also holds OPPO's own update tool, `1-Firmware-update (Windows)\OPPOUSBAudioDfu.exe`
(set up for this firmware): it is checked from OPPO's own firmware (1.18) to ours, **not** from one of our firmware to
another. If it stops at "0 of ... bytes transferred" (error 0xEE000003), nothing was written and the DAC keeps its
firmware: power the player off and on, then use one of the methods above. The firmware then finds by itself that
the player is on its USB input: nothing else to do. Windows shows the device as "OPPO UDP-205 USB DAC 7.1".

**2. Player patch** (jailbroken player, for channels 3-8): copy the folder `2-Player-patch (USB stick)\AutoScript`
to the root of a FAT32 USB stick. Player off, plug the stick into the rear USB port, switch the player on and wait:
the tray opens when it is done (about a minute), and `oppo-dac71-result.txt` on the stick says INSTALLED. No tray
opening and no result file means the script did not run: check that the stick is FAT32 with `AutoScript` at its root, use the rear port, and make it a cold
start (with the player set to Quick Start, switching on from standby does not restart it: unplug the mains, plug the
stick, plug the mains back, switch on). Remove the stick. The patch is on at once and at
every start. To remove it, add an empty file named `UNINSTALL` to the `AutoScript` folder and do the same again.

The player patch also starts **vidinfo** (port 8436), a small read-only service that says over HTTP what the USB
receiver and the DAC are given (`GET /audio`: USB rate and format, the DAC's PCM/DSD mode, mute, volume, MQA), for apps
that show the signal chain, such as OPPO Music. If oppo-dv-mkv already runs its own vidinfo (the same program, which
started there), the patch leaves it alone. To keep it off, create an empty file `/mnt/ubi_boot/oppo-dac71/vidinfo.off`.
Source: `player/vidinfo/` (static ARM build, `build.sh`).

**Setup menu** (player patch 1.2, 1.5 for the tile and the TV page, 1.5.1 for the boot message, 1.5.9 for OMUSIC, 1.5.22 for the spectrum). The patch adds its own category to the player's Setup menu,
named *OPPO Music* when OPPO USB Music installed the patch and *USB DAC 7.1* otherwise: channels 3-8 on or off,
vidinfo (and which one runs), automatic updates and a check now (when the patch has a server), a restart of the
patch, its version and the DAC's firmware. It lives in the player's memory only and goes after oppo-dv-mkv's Extras
page when that is installed. With OPPO USB Music it also adds an *OPPO Music* tile to the Home menu, which opens a
full-screen OPPO Music page on the TV (drawn by the player, filled by OPPO USB Music: browsing, now playing, the signal
chain). At start-up it says on the TV for a few seconds that it is loaded (*OPPO Music · patch 1.5.9*, after
oppo-dv-mkv's own message; a Setup row turns it off). Optional and off by default, *OMUSIC* (`omenu.sh app on`) makes
the page an application of the player's own. What it changes, how to switch it off (`menu.off`, `tile.off`,
`bootmsg.off`) and its fail-safe:
[docs/player-menu.md](docs/player-menu.md).

The OPPO Music TV page (renderings of the scenes the player draws, with a real library):

<img src="docs/images/tv-home.jpg" width="820" alt="OPPO Music page on the TV: home rows, now playing panel and signal chain">

<p>
  <img src="docs/images/tv-library.jpg" width="405" alt="Library: filters, album grid and A-Z bar">
  <img src="docs/images/tv-album-sacd.jpg" width="405" alt="A hybrid SACD's album page with its Multichannel / Stereo choice">
  <img src="docs/images/tv-tidal.jpg" width="405" alt="Tidal: mixes, new releases and favourite albums">
  <img src="docs/images/tv-tabs.jpg" width="405" alt="The top bar with the focus on a tab">
</p>

**Automatic updates of the player patch.** Installed from [OPPO USB Music](https://github.com/run51/oppo-usb-music)
(over the network, or with the USB stick the app prepares, which holds the server's address in
`oppo-dac71/server.conf`), the patch asks that server at every start whether a newer version is there, and installs it
by itself (`update.sh`, with the player's own `curl`; log `/mnt/ubi_boot/oppo-dac71/update.log`). Installed from this
zip alone, it does nothing of the sort. To turn it off: an empty file `/mnt/ubi_boot/oppo-dac71/update.off`.

**vidinfo alone, for Emby.Oppo** (player patch 1.5). The
[Emby.Oppo plugin](https://github.com/run51/emby-oppo-remote) installs this patch (over SSH, or with a USB stick it
prepares) in a vidinfo-only configuration: `menu.conf` says `app=emby`, with `menu.off` and `mch.off` next to
`server.conf` (the Emby server, which answers the same update requests as OPPO USB Music). No Setup category, no Home
tile, nothing on channels 3-8: nothing changes on the player's screen or sound; vidinfo starts at every start and the
patch updates itself from Emby. Such an install never goes over a patch another app installed (that one already runs
vidinfo: left as it is, result `ALREADY THERE`); installing from OPPO USB Music or the Windows app afterwards gives
the menu and channels 3-8 back.

**Emby tile** (player patch 1.7.0, with Emby.Oppo 0.29.0-beta2 or later). When Emby.Oppo installs the patch, it also
writes `oppo-dac71/emby.conf`: the Home menu's *Favourites* tile becomes **Emby** and opens Emby.Oppo's TV page on the
player (no input switch); after a film started from that page, the page comes back by itself. Channels 3-8 stay off
(`mch.off`), the Setup category is there. Automatic updates keep `emby.conf` as it is: a patch updated by itself from
an older version gets the tile once Emby.Oppo installs it again. Details: [docs/player-menu.md](docs/player-menu.md).

**DLNA disc images** (player patch 1.6.0). Blu-ray / UHD / DVD ISO files and disc folders pushed over DLNA
(Emby.Oppo) play as discs through the jailbreak's ISO player, with nothing to set up, in every configuration (the
vidinfo-only one too). If oppo-dv-mkv is installed, nothing to do either: the patch takes that part over (the same,
plus Seek and Stop from the control point) and leaves oppo-dv-mkv's own in place if anything looks unexpected;
`sh /mnt/ubi_boot/oppo-dac71/dlna.sh status` says which one plays them, `dlna.sh off` turns ours off (`on` back).
DVD discs and the player's on-screen DLNA browser are included but not yet tested on a real player.

How the player patch starts: a small boot wrapper (`/mnt/ubi_boot/oppo-dac71/`) starts the patch in the background,
then runs what was there before (the jailbreak's boot script). With oppo-dv-mkv installed, it sits behind
oppo-dv-mkv's wrapper (`bdpprog.prev`), which keeps it through its updates; installed first, oppo-dv-mkv's installer
chains it the same way. It never holds the player up.

Other mods that use the same slot: some of the community's own replace or delete `/mnt/ubi_boot/bdpprog` without
keeping what was there (jb_overlay installed after the patch, jb_overlay's uninstaller, the "Switch_RU/CN_Firmware"
and "Remove_Second_Firmware" modules). The player still works, but channels 3-8 are silent again: install the patch
again afterwards, and it chains the new mod. (Installed before the patch, they are kept.) The Windows app warns when
the patch was installed but did not start.

### Going back to OPPO's firmware

With the Windows app: its reset page. By hand: run `Revert-to-OPPO-0118\OPPOUSBAudioDfu.exe` from the release zip
(OPPO's own files, unchanged; if it stops with error 0xEE000003 nothing was written: use the Windows app's reset page). Should the USB side
ever stop working, two safety nets bring back the chip's factory image (OPPO 1.12), from which the tool works again:
- if a computer keeps resetting the USB bus without ever configuring the device for 5 minutes after power-up, the
  firmware erases itself;
- the same happens when the player writes 0xA5 then 0x5A to register 0x1F of the XMOS (I2C address 0x3C).

### Driver notes

OPPO's USB audio driver 3.34 in the release zip (`0-USB-driver (Windows)`) is the installer from OPPO Japan's driver
page, [oppo_usb_dac_DriverSetup_v3.34.0.exe](https://dl.oppodigital.jp/driver/oppo_usb_dac_DriverSetup_v3.34.0.exe)
([page](https://www.oppodigital.jp/support/usb-driver-software/); Wayback Machine copy:
[installer](https://web.archive.org/web/20240823062519/https://dl.oppodigital.jp/driver/oppo_usb_dac_DriverSetup_v3.34.0.exe)):
a later, Thesycon-signed package of the same driver, which installs on Windows 10/11 with Secure Boot on (the Windows
app installs the driver out of this same package).
OPPO's older 3.34 zip ([OPPO_USB_Audio_Dac_Driver_release_Ver3.34_build23.zip](https://web.archive.org/web/20220215003653id_/http://download.oppodigital.com/drivers/OPPO_USB_Audio_Dac_Driver_release_Ver3.34_build23.zip))
carries a 2016 OPPO signature that Windows refuses when Secure Boot is on: Device Manager shows "OPPO UDP-205 USB
AUDIO 2.0 Device" with *Windows cannot verify the digital signature for the drivers required for this device
(Code 52)*. If you installed that one, uninstall it (Device Manager, *Uninstall device*, tick *Attempt to remove the
driver*), restart, and run the installer above. An older driver, such as 2.24, makes the update tool stop with "The
driver DLL required to access the device is not compatible with this application version".
Fallback if the driver still shows Code 52: the driver is only needed for the update, so start Windows once
without the signature check:
1. Hold Shift and click Restart; then Troubleshoot › Advanced options › Startup Settings › Restart.
2. Press 7 (or F7), *Disable driver signature enforcement*. Windows starts normally.
3. Connect the player (USB DAC input), check that the device no longer shows the warning, and run the update.
4. Restart: the signature check is back on by itself.

Still Code 52 in that mode: turn off *Windows Security › Device security › Core isolation › Memory integrity*,
restart, repeat (turn it back on after the update).

## Using it

### Linux (Raspberry Pi, Zidoo and other streamers, PCs)

The kernel (snd-usb-audio) picks the format by channel count and sample format for each stream: nothing to set. It
already flags OPPO devices (vendor 22D9) for native DSD: every raw format appears as `DSD_U32_BE`. Tested from a
Zidoo Z3000 Pro: PCM 352.8 to 768 kHz stereo and native DSD64 to DSD512 stereo.

### Windows

OPPO's driver shows Windows one format at a time, chosen in the **Format** tab of the OPPO USB Audio control panel:

| Format tab | Plays |
|---|---|
| **8 channels** (recommended) | PCM stereo, 5.1 and 7.1 up to 192 kHz; native DSD stereo and 5.1 up to DSD128 |
| **2 channels** | PCM stereo up to 768 kHz; native DSD stereo up to DSD512 |
| **6 channels, 24-bit** | PCM 5.1 up to 384 kHz; native DSD 5.1 up to DSD128 |

- Native DSD needs ASIO and a player that asks for it: tested with JRiver Media Center (output "OPPO USB AUDIO 2.0
  ASIO Driver", DSD bitstreaming). foobar2000's ASIO Proxy (foo_dsd_asio 0.9.4) sends DoP even when set to native.
- WASAPI shared mode resamples to the device's default format (Sound settings, device properties, Advanced): use
  exclusive mode or ASIO for bit-perfect playback.
- The driver also has an automatic format mode (registry value `StreamFormatSelectionMode` = 2 under the device's
  `Device Parameters\Settings` key; `tools/windows/oppo205-auto-format.cmd` sets it, `oppo205-manual-format.cmd`
  undoes it). It is **not recommended**: JRiver hangs when the driver switches from 8 to 2 channels.

### macOS

Not tested. The device is USB Audio Class 2.0: PCM and DoP should work with the built-in driver.

## Tested

- Internal player: stereo and 5.1, unchanged.
- Coaxial input (Zidoo, 96 kHz): unchanged. The optical input takes the same path (not tested, no cable).
- Player patch: installed from a USB stick behind oppo-dv-mkv, both active after a restart.
- Zidoo Z3000 Pro over USB: PCM 352.8 / 384 / 705.6 / 768 kHz stereo and native DSD64 / 128 / 256 / 512 stereo, both
  DACs locked at the exact rates, DSD then PCM in a row.
- Windows (OPPO driver 3.34, JRiver): 7.1 PCM 192 kHz / 32-bit, 5.1 PCM 352.8 kHz / 24-bit, native DSD512 stereo,
  native DSD128 5.1, DoP DSD64 5.1; channel order checked by ear on every multichannel format.

## How it works

### USB formats

| Alt | Format | Up to | Max packet |
|---|---|---|---|
| 1 | PCM 32-bit, 8 ch (FL FR FC LFE BL BR SL SR) | 192 kHz | 800 B |
| 2 | PCM 32-bit, 2 ch | 768 kHz | 776 B |
| 3 | raw (DSD), 2 ch | 768 kHz words (DSD512) | 776 B |
| 4 | raw (DSD), 6 ch (FL FR FC LFE BL BR) | 176.4 kHz words (DSD128) | 576 B |
| 5 | raw (DSD), 8 ch (channels 7-8 unused) | 192 kHz words (DSD128) | 800 B |
| 6 | PCM 24-bit in 3 bytes, 6 ch | 384 kHz | 882 B |

OPPO's Windows driver offers native DSD for the raw format with the same channel count as the selected PCM format,
hence alt 5. Its packet-size check is ceil(rate / 8000) + 1 samples per microframe.

### Board

- XU216-512-TQ128, USB on tile 1, audio on tile 0; master clocks 45.1584 / 49.152 MHz, selected by pin 93.
- I2S/DSD lines (tile 0): BCLK / DSD clock 1O (pin 5), LRCK / DSD0 1N (pin 4), DATA0 1M (pin 3), and 1F, 1E, 1G, 1H
  (pins 63, 62, 64, 66), through the MT8581/XMOS switches U401/U402, then the PCM/DSD switches U403/U404 to the 7.1
  board.
  - PCM: 1M FL/FR, 1F FC/LFE, 1E BL/BR, 1G SL/SR, and 1H a copy of FL/FR for the stereo DAC.
  - DSD: 1N FL, 1M FR, 1F FC, 1G LFE, 1E BL, 1H BR.
- Board switches on ports 4E/4F, set as OPPO's firmware does from the player's writes: 4F1 USB, 4F2 PCM/DSD, 4F3
  stereo DAC I2S-DSD or S/PDIF, 4E2 optical/coaxial, 4E0 master clock family.
- Link to the player: I2C slave 0x3C on tile-1 pins 121/122 with OPPO's register map (2/3 version, 5 rate code,
  7 DSD; the player writes 0x14 source and 0x15 PCM/DSD) and the interrupt line on pin 7 (active low) after each
  format change. Added registers: 0x17 USB input found by the firmware itself, 0x18 master clock (MHz), 0x1C clock
  family check, 0x1D stream mode (0 PCM, 1 DoP, 2 native DSD), 0x1F revert command.

### Software

XMOS's open-source USB audio stack (lib_xua 5.2.0, from sw_usb_audio 9.2.0) with a patch
(`patches/lib_xua-5.2.0-oppo.patch`) for:
- up to six output formats, each with its own highest rate, channel map and packet size;
- only the stream's channels exchanged between the USB and audio threads, with unused DSD lines on DSD silence;
- streams of up to six channels exchanged one frame ahead: otherwise the audio thread waits for the USB side at
  every frame, which broke 768 kHz stereo and 352.8 kHz 5.1;
- the DSD mode following each stream format (lib_xua kept native DSD after a native stream, so the next PCM stream
  played as DSD);
- the master clock inverted at the input, as OPPO's firmware does.

The application (`app_oppo205_mch`) adds the player's I2C registers, the board switches and the safety nets.

## Build

    ./sandbox_setup.sh        # once: the XMOS libraries of sw_usb_audio v9.2.0 and the lib_xua patch, in ./sandbox
    source <XTC 15.3.1>/SetEnv
    cd app_oppo205_mch && cmake -G Ninja -B build && ninja -C build app_oppo205_mch_mch.xe
    xflash --factory-version 14.3 --upgrade 1 bin/mch/app_oppo205_mch_mch.xe -o oppo205_xmos_mch.bin

The release zip comes from `tools/release_zip.py` (OPPO's DFU package and driver installer in, zip out); GitHub builds
it with each release, taking OPPO's files from OPPO's own server.

`mch` is the release build. The other configurations are diagnostic builds and simulator builds (`sim*`, for xsim:
forced rates and channel counts, data patterns, timing probes); see `CMakeLists.txt`.

## Licence and credits

- This firmware's own code (`app_oppo205_mch`, `tools`, `player`): MIT licence, see `LICENSE`. `player/vidinfo` was
  written for oppo-dv-mkv (also MIT) by this repository's author; `player/omenu` is derived from oppo-dv-mkv's
  Setup > Extras page (MIT, by fandangos); `player/dlna` (DLNA disc images: the dlnaiso server and the player hook) is
  derived from oppo-dv-mkv's `src/dlnaiso` (MIT, by fandangos; `LICENSE-oppo-dv-mkv` is installed with it).
- lib_xua and the other XMOS libraries are under the XMOS Public Licence version 1; `patches/` keeps that licence.
- OPPO, XMOS and Thesycon names and products belong to their owners. The release zip carries, unchanged and for
  convenience, OPPO Japan's USB driver installer 3.34.0 and OPPO's DFU tool and firmware 0118 from OPPO's public UDP-205
  DFU package, downloaded from OPPO when the release is built; they are not part of this repository.
- Thanks to Vitor DallAcqua ([fandangos](https://github.com/fandangos)) for [oppo-dv-mkv](https://github.com/fandangos/oppo-dv-mkv),
  which opened the UDP-205 to this kind of work; the player patch is made to live alongside it.
