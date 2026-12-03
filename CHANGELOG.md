# Changelog

## Unreleased

Player patch 1.5 (not released), vidinfo alone for the Emby.Oppo plugin:
- `menu.conf` `app=emby` (Emby.Oppo's USB stick, or its install over SSH): vidinfo only, updated from the Emby server
  in `server.conf`; `menu.off` and `mch.off` are set (the stick carries them next to `server.conf`, and `app=emby`
  implies them), so nothing of the patch is loaded into the player program and channels 3-8 stay as OPPO has them.
  The installer now takes the flag files `menu.off` and `mch.off` found next to `server.conf`, and an update keeps
  them (they stay in `/mnt/ubi_boot/oppo-dac71`);
- an `app=emby` source never installs over a patch another app installed: result `ALREADY THERE`, nothing changed;
  installing from another app over an `app=emby` patch gives the menu and channels 3-8 back;
- a failed update was reported to the server as `updated`, and shown as a new version in the Setup menu (the
  installer's `NOT INSTALLED` matched `INSTALLED`).

Player patch 1.5 (not released), fixes of the OPPO Music page after its first try on the TV:
- texts are no longer cut after 32 characters (room for 512);
- images, boxes, the progress bar and the focus frame show (they were set as the icons' background, which our icons
  do not draw);
- the remote's keys reach the page (Setup took them first and passed only a few on);
- `omenu.sh status`: `images` counts the decoded images and its error says which slot and step failed, with the image
  library's own code;
- drawing order: images at the bottom, then boxes, texts and the focus frame (the first widget made was on top);
- images are decoded whole, at their own size, then cropped and scaled by the graphics engine (the decoder no longer
  crops nor scales up: a scene that asked it to hung the player); PNG files are decoded with OPPO's own option for
  PNG (their colours came out wrong);
- rounded focus: `hlround` gives style `f`'s fill rounded corners (a pill with a large radius), `hlring` draws the
  frame around covers as one rounded, antialiased ring;
- `probe` scene lines read decoded pixels back into `probe.txt`, with the canvases' colour mode (banding diagnosis).
- the Home tile *OPPO Music* first puts the player on its USB audio input (as IP control's `#SIS 5`), then opens the
  page over that input's screen: OPPO Music's playback no longer switches input, so that screen no longer closes the
  page.
- on the USB input, the SETUP key opens the page; the page's own buttons bring OPPO's Setup menu (`setup`) or leave
  the input to the Home menu as HOME does (`exit`, when nothing plays).

Player patch 1.4 (not released):
- with OPPO USB Music, a full-screen OPPO Music page over Setup, drawn by the player and filled by OPPO USB Music
  (scenes: images, texts, a progress bar, a focus frame moved by the arrows, the remote's keys sent to OPPO Music); it
  stays up while OPPO Music plays through the USB DAC. Opened by the Home tile and by Setup > OPPO Music > Ouvrir.
  See [player/omenu/scene.md](player/omenu/scene.md).

Player patch 1.3 (not released):
- when OPPO USB Music installed the patch, the player's Home menu has an 8th tile, *OPPO Music*, after *Favourites*,
  with its own icon: LEFT / RIGHT go through the 8 tiles (the row scrolls by one tile), OK opens Setup on the
  *OPPO Music* category without changing the input (USB DAC playback goes on). `tile.off` turns the tile off alone.
  See [docs/player-menu.md](docs/player-menu.md).

## v3.40

Player patch 1.2 and Windows app 0.1.5 (2 December 2026, same firmware):
- the player patch has its own category in the player's Setup menu, drawn by the player itself: *OPPO Music* when
  OPPO USB Music installed it, *USB DAC 7.1* when this app did. USB DAC multichannel on or off, automatic updates and a
  check now (when the patch has an update server), a restart of the patch, its version, the DAC's firmware as the
  player reads it, the update server. The page refreshes by itself. In the player's memory only (nothing in its
  firmware changes); it goes after oppo-dv-mkv's Extras page when that is installed; `menu.off` turns it off, and it
  turns itself off after two starts that went wrong. See [docs/player-menu.md](docs/player-menu.md);
- the patch's own vidinfo is no longer started when another one already serves its port (the player's `ps` shows no
  arguments, so the check never saw it), and the uninstaller stops it;
- "check for updates" from the menu asks even when automatic updates are off;
- the Windows app says so when it installs the patch (stick, network, all-in-one stick), so the menu is named
  *USB DAC 7.1*.

Windows app 0.1.4 (same firmware):
- a notification by the clock when a new app, DAC firmware or player patch is out (once per version, while checking
  for updates is on);
- the player patch's stick opens the tray when the install is done, as the all-in-one stick does.

Windows app 0.1.3 (1 December 2026, same firmware):
- the jailbreak page switches an OPPO in standby on, to read its firmware (and so its region) by itself.

Windows app 0.1.2 (1 December 2026, same firmware):
- after an update, the window already open takes the new version instead of a second window opening;
- a warning when the player patch was installed but did not start (another mod took its start-up slot), with the way
  to install it again;
- sizes in GB in English.

Windows app 0.1.1 (1 December 2026, same firmware):
- a real installer (`OPPO-DAC-7.1-Setup-0.1.1.exe`): OPPO's driver 3.34.0 alone (no OPPO control panel), the app in
  Program Files, start with Windows by the clock; it removes OPPO's own package first, and its uninstaller the driver;
- what OPPO's control panel did that matters, on the sound page (USB streaming mode, ASIO buffer, what plays, clock and
  volume alerts); ASIO hosts' "control panel" button opens it;
- the icon by the clock and on the app's window is OPPO's "O", drawn for each size Windows shows;
- setup starts with what the player needs, and guides one not jailbroken yet through the community's jailbreak (one
  USB stick, the player's memory backed up first, the player patch with it); the reset page has the way back to
  OPPO's own player firmware. Their files are the community's, unchanged, fetched from
  [oppo-udp20x-files](https://github.com/run51/oppo-udp20x-files) and checked by SHA-256;
- its window: Edge, else Chrome or Brave, else a tab of the default browser; usable at phone width;
- fixes: an update over the running app, the DAC found again after OPPO's package goes.

Player patch 1.1 (30 November 2026, same firmware):
- also starts vidinfo on port 8436 (what the USB receiver and the DAC are given, for apps that show the signal chain),
  unless oppo-dv-mkv already runs its own;
- updates itself when installed from [OPPO USB Music](https://github.com/run51/oppo-usb-music) (over the network, or
  with the USB stick the app prepares): at every start it asks the app for a newer patch, installs it, and tells the
  app its version and whether channels 3-8 are on (shown in the app's settings). Installed from this zip alone, it
  does not.

First public release (the code validated as 3.36 on 28 November 2026).

- USB formats: PCM 7.1 32-bit up to 192 kHz, PCM stereo 32-bit up to 768 kHz, PCM 5.1 24-bit up to 384 kHz, native
  DSD stereo up to DSD512, native DSD 5.1 up to DSD128 (also through an 8-channel raw format, for OPPO's Windows
  driver), DoP.
- Every channel on the 7.1 analog outputs; front left/right also on the stereo XLR/RCA outputs.
- Board switches set as OPPO's firmware does; internal player, coaxial and optical inputs unchanged.
- Finds the USB input by itself after an update.
- Safety nets back to the factory image (USB watchdog, player I2C command); OPPO's 0118 can be reflashed any time.
- USB product name: OPPO UDP-205 USB DAC 7.1.
- Player patch for channels 3-8 (jailbroken player, OPPO firmware 65-0131): standalone USB-stick installer, works with
  or without oppo-dv-mkv.
- Release zip with everything ready: OPPO's USB driver 3.34 (OPPO Japan's installer, accepted by Windows 10/11 with
  Secure Boot on), OPPO's DFU tool set up for this firmware, the player patch, and OPPO's 0118 to go back.
