OPPO UDP-205 USB DAC 7.1 - firmware @VERSION@
https://github.com/run51/oppo-udp205-usb-dac-7.1

Replacement firmware for the USB DAC chip (XMOS) of the OPPO UDP-205: PCM 7.1 up to 192 kHz, PCM 5.1 up to
384 kHz, PCM stereo up to 768 kHz, native DSD stereo up to DSD512 and 5.1 up to DSD128. No MQA.
Unofficial project, not affiliated with OPPO. Use at your own risk.

0. USB DRIVER (Windows PC)
   - Run "0-USB-driver (Windows)\oppo_usb_dac_DriverSetup_v3.34.0.exe" (OPPO's driver 3.34, OPPO Japan's installer,
     unchanged). It installs on Windows 10/11 with Secure Boot on. Restart Windows if it asks.
   - Had OPPO's older 3.34 zip (Ver3.34_build23) or 2.24 installed? Windows refuses the first when Secure Boot is
     on ("Code 52": Windows cannot verify the digital signature), and with the second the update tool stops with
     "The driver DLL required to access the device is not compatible with this application version". Device
     Manager > Uninstall device, tick "Attempt to remove the driver", restart, then run the installer above.
   - Still Code 52: the driver is only needed for the update, so start Windows once without the signature check:
     hold Shift and click Restart > Troubleshoot > Advanced options > Startup Settings > Restart, press 7 (F7),
     "Disable driver signature enforcement". Then connect the player and run the update. The next restart turns
     the check back on. Still Code 52: turn off Windows Security > Device security > Core isolation > Memory
     integrity for the update.

1. FIRMWARE UPDATE (Windows PC with the driver above)
   - Player: select its USB DAC input. Connect the PC to the player's USB DAC port.
   - Easiest: the OPPO DAC 7.1 Windows app (OPPO-DAC-7.1-Setup-x.y.z.exe, a separate download on the release page):
     its Firmware step writes the firmware itself. Other ways: OPPO USB Music with a Raspberry Pi.
   - By hand with OPPO's own tool: run "1-Firmware-update (Windows)\OPPOUSBAudioDfu.exe" and start the update. Do not
     unplug or switch off. This tool is checked from OPPO's own firmware (1.18) to ours, not from one of our firmware
     to another: if it stops at "0 of ... bytes transferred" (error 0xEE000003), nothing was written and the DAC keeps
     its firmware. Switch the player off and on, then use one of the other ways.
   - Done: Windows now shows "OPPO UDP-205 USB DAC 7.1". Stereo works from here.

2. PLAYER PATCH, for channels 3-8 (centre, subwoofer, surrounds) - jailbroken player only
   OPPO's player software mutes channels 3-8 on the USB DAC input. This patch gives them their volume, only with
   this firmware.
   - Copy the folder "2-Player-patch (USB stick)\AutoScript" to the root of a FAT32 USB stick.
   - Player switched off: plug the stick into the rear USB port, switch the player on, wait 1 minute.
   - The stick now has oppo-dac71-result.txt: it should say INSTALLED. Remove the stick.
   - No result file: the script did not run. Check FAT32, AutoScript at the root, rear port, and make it a
     cold start (player set to Quick Start: unplug the mains, plug the stick, plug the mains back, switch on).
   - Works with or without the oppo-dv-mkv mod. Needs OPPO's last player firmware (65-0131).
   - It also starts vidinfo (port 8436): what the USB receiver and the DAC are given, for apps that show the
     signal chain (OPPO Music). If oppo-dv-mkv already runs its own, the patch leaves it alone.
   - It also plays Blu-ray / UHD / DVD ISO files and disc folders pushed over DLNA (Emby.Oppo) as discs. Derived
     from oppo-dv-mkv (MIT licence, see AutoScript\oppo-dac71\LICENSE-oppo-dv-mkv).
   - On a UDP-203 (no XMOS chip) it installs too, without channels 3-8: Setup menu, vidinfo, DLNA disc images
     (patch 1.7.0; tried on fake players only so far).
   - To remove it: put an empty file named UNINSTALL in the AutoScript folder and do the same.

WINDOWS SETTINGS (OPPO USB Audio control panel, Format tab)
   - 8 channels (recommended): PCM up to 7.1 192 kHz, native DSD stereo and 5.1 up to DSD128.
   - 2 channels: PCM stereo up to 768 kHz, native DSD stereo up to DSD512.
   - 6 channels 24-bit: PCM 5.1 up to 384 kHz.
   Native DSD needs ASIO and a player that asks for it (tested: JRiver Media Center).
   Linux (Raspberry Pi, streamers): nothing to set.

GOING BACK TO OPPO'S FIRMWARE
   The OPPO DAC 7.1 Windows app (its reset page), or run Revert-to-OPPO-0118\OPPOUSBAudioDfu.exe (error 0xEE000003:
   nothing was written, use the app).

OPPOUSBAudioDfu.exe and the 0118 firmware are OPPO's own files, from OPPO's UDP-205 DFU package, unchanged.
The driver installer is OPPO Japan's own file, unchanged.
