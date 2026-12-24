# Changelog

## v3.43

- **Both DAC flash chips are supported.** OPPO's firmware (0115 and 0118) knows two flash chips for the DAC, an EN25F40 and a
  Winbond W25X40; versions 3.40 to 3.42 knew only the first. This is the probable cause of DACs that install 3.4x once and
  can then no longer be updated or put back to OPPO's firmware (error `0xEE000003`, "0 of N bytes"). The Winbond chip is
  described exactly as in OPPO's firmware, but **could not be tried: our player has the EN25F40.**
- **This version cannot repair a DAC that is already in that state**: it cannot be written to it. We have no working way back
  for those DACs yet.
- A failed update is now reported at once, with a DFU status code, instead of no answer for 5 seconds.
- No change to the audio code since 3.42.
- First installation: use this version, not 3.40 or 3.42.

Tested on one UDP-205: updates 3.42 to 3.43 and back, return to OPPO's factory firmware 1.12 and 3.43 again from there, and
every format family (PCM 2.0 to 768 kHz, 5.1 to 384 kHz, 7.1 to 192 kHz, DSD 2.0 to DSD512, DSD 5.1 to DSD128) accepted at the right
rate over USB from Linux (checked with silence, not by a listening test).

## v3.42 (follow-up)

Windows app 0.1.6 (13 December 2026, same firmware 3.42):
- **The app can write firmware 3.42.** Version 0.1.5 only knew the firmware "3.40" by name: with the 3.42 release its *Install* button
  was refused ("unknown firmware") and it could not install or update the DAC. It now writes whichever 3.x release it was given (3.40, 3.42,
  the next ones) and OPPO's 1.18 to go back, and waits for the DAC to come back on that version. If you updated by hand with
  OPPO's own update tool from the zip and it failed (error 0xEE000003 at "0 of 131072 bytes", seen with a DAC running 3.40), nothing
  was written: use the OPPO DAC 7.1 app, which writes the firmware itself, or OPPO USB Music (Raspberry Pi).

## v3.42

Player patch 1.7.0 (16 December 2026, same firmware 3.42; the Windows app is unchanged):
- new: **the Emby tile.** When Emby.Oppo (0.29.0-beta2 or later, the version with its TV page) installs the patch,
  over SSH or with the USB stick it prepares, it also writes `oppo-dac71/emby.conf` (the Emby server's address): the
  Home menu's *Favourites* tile becomes **Emby**, and OK on it opens Emby.Oppo's TV page on the player, without any
  input switch. In the player's memory only, like the *OPPO Music* tile, every place it uses checked first; without
  `emby.conf`, or if a check fails, *Favourites* stays as OPPO made it. With `emby.conf` the patch's menu is loaded
  (no `menu.off`); channels 3-8 stay off (`mch.off`) as in Emby.Oppo's other installs;
- **back to the Emby page after a film**: a film started from that page (a DLNA push) used to end on the Home menu;
  the page now opens again by itself at its stop (a player timer follows the application on top, memory reads only);
- automatic updates keep `emby.conf` as installed, never adding nor removing it: a patch that updates itself from an
  older version gets the tile once Emby.Oppo installs it again (its *Install* button or its USB stick). `UNINSTALL`
  removes it;
- **UDP-203 support**: the patch finds the model (`model.sh`: the player program's model, else the driver's model byte
  and DAC mask, both checked by their bytes). On a UDP-203, or when the model is not sure: no channels 3-8 (mchfix is
  never applied), no XMOS rows in the Setup category, the install gated by the player program's fingerprints; the
  rest (Setup category, vidinfo, DLNA disc images, the tiles) as on a UDP-205. On a UDP-205 the install, start and
  update do exactly what 1.6.0 did, but for a `model:` line in the logs. The UDP-203 support was tried against fake
  players only (the host tests below), not yet on a real UDP-203;
- tried on one player (UDP-205, RU 65-0131 jailbreak) with Emby.Oppo 0.29.0-beta2: the Emby tile, its TV page and the page back after a film;
- tests: host tests 1498 checks, tvtest (Setup, OMUSIC and the Emby source), nptest, rptest, dvtest, cptest,
  modeltest (`model.sh`, and `install.sh` / `dac71.sh` / `update.sh` on a fake UDP-203 and UDP-205 against 1.6.0),
  embytest (install, update and uninstall with `emby.conf`); the DLNA part's unchanged (47, dlnatest 31, srvtest 60);
  227 fingerprints for the menu and the tiles, 17 for DLNA, 4 for the model, all matching the RU 65-0131 player
  program; the build is reproducible (`omenu.bin` md5 9efad9ef..., `omdlna.bin` md5 ed46f7a8..., unchanged).

Firmware 3.42 (12 December 2026; 3.41 was never released, its work is included here):
- **PCM stereo at 768 kHz is clean.** With 3.40 a 768 kHz stream played clean for a tone but crackled on noise and
  music, and a tone had dropouts, while OPPO's own firmware 0118 played the same file clean and 705.6 kHz was clean.
  Two causes, found by flashing test builds one change at a time and listening to the same file each time:
  - the extra data line (1H, the copy of FL/FR that the stereo format drives next to the main line) is idle above
    384 kHz now: one data line, as in OPPO's firmware (every format up to 384 kHz is unchanged);
  - above 705.6 kHz stereo PCM runs in a minimal loop in the audio thread (LRCK, left, LRCK, right, then the sample
    transfer: what 0118 does). The full loop was within budget in the simulator but left only about 0.5 us for a late
    reply of the USB buffer task at the 1.302 us frame of 768 kHz; the minimal loop leaves about 0.86 us. Dropouts of a
    pure tone went away with it (a tone is the clearest test; noise hides them);
  - shifting the bit clock against the data (6 and 12 ns) changed nothing: not the cause;
- the version is 3.42 (bcdDevice 0x0342). The lib_xua patch carries both changes (`XUA_EXTRA_WIRE_MAX_FREQ`,
  `XUA_STEREO_FAST_MIN_FREQ`); the image is now a little over 64 KB, so it is 128 KB in the upgrade file;
- not checked yet: native DSD512 (it uses 768 kHz words too).

## v3.40

Player patch 1.6.0 (7 December 2026, same firmware; the Windows app is unchanged):
- new: **DLNA disc images** without oppo-dv-mkv. Blu-ray / UHD Blu-ray / DVD ISO files, BDMV / VIDEO_TS disc folders
  and Emby.Oppo's "movie only" reduced disc, pushed to the player's DLNA renderer (Emby.Oppo), play as discs through
  the jailbreak's ISO player, with nothing to set up and in every configuration (Emby.Oppo's vidinfo-only one too).
  A local server (`dlnaiso`, port 20480 on 127.0.0.1) shows the pushed file over NFS and reads it by HTTP Range
  requests; a disc folder is listed by WebDAV and served as a UDF image built in memory. Nothing is written to the
  player's flash besides the patch's own folder: the hook lives in the player's memory and is loaded at every start;
- from the control point and from IP control: pause, resume and Seek; from the control point: Stop, and a disc
  pushed while another plays replaces it;
- with oppo-dv-mkv installed and its own DLNA Disc Images on, the patch takes that part over (the same, plus
  Seek, Stop and disc replacement): only when each place holds exactly oppo-dv-mkv's bytes and no disc plays; anything
  unexpected, nothing is written and oppo-dv-mkv's hook goes on. oppo-dv-mkv's options and files are never touched;
  `dlna.sh off` and the uninstaller give its hook back;
- `sh /mnt/ubi_boot/oppo-dac71/dlna.sh status` says who plays DLNA disc images (the patch, oppo-dv-mkv or nobody),
  the server and the hook's counters; `dlna.sh off` turns it off (an empty file `dlna.off`, kept through updates),
  `dlna.sh on` back. Fail-safe: a start whose hook was written and that did not run 150 s later is counted
  (`dlna.pending`); after two, the hook is skipped for one start. Every place it uses in the player program is
  checked first (17 fingerprints, RU 65-0131 player program); log `/mnt/ubi_boot/oppo-dac71/dlna.log`;
- derived from oppo-dv-mkv's `src/dlnaiso` (dlnaiso and dmrhook, MIT, by fandangos): the licence is installed with it
  (`oppo-dac71/LICENSE-oppo-dv-mkv`);
- tried on one player (UDP-205, RU 65-0131 jailbreak) with Emby.Oppo: a Dolby Vision BDMV folder, Dolby Vision and
  HDR10 UHD ISO files, a 1080p Blu-ray ISO, a UHD folder, a Dolby Vision movie-only reduced disc; pause, resume and
  Seek by IP control, Pause, Play, Seek and Stop from the control point, a disc pushed while another played; the
  take-over from oppo-dv-mkv at a cold start and `dlna.sh off` giving it back; MKV files unchanged. DVD discs (ISO
  and VIDEO_TS) and the player's on-screen DLNA browser are included but not yet tested on a real player; not tried
  either: other players or firmware versions;
- tests: host tests 1228 checks, tvtest (Setup and OMUSIC), nptest, rptest, dvtest, cptest; the DLNA part's own
  (47 checks of the hook's URL classification, dlnatest 31 checks of `dlna.sh` against a fake player, srvtest 60
  checks of `dlnaiso` against a fake HTTP / WebDAV server); the build is reproducible (`omenu.bin` md5 3f91e5c9...,
  unchanged, `omdlna.bin` md5 ed46f7a8...).

Player patch 1.5.22 (6 December 2026, same firmware; the Windows app is unchanged; versions 1.5.10 to 1.5.21 were
test builds, never released):
- optional, off by default, with OMUSIC: a **live spectrum** in the full-screen player of the OPPO Music TV page.
  `sh /mnt/ubi_boot/oppo-dac71/omenu.sh spectrum on` (over SSH; or an empty file `spectrum-test.on` in that folder)
  turns it on from the page's next open, `spectrum off` goes back. OPPO USB Music sends the levels by UDP (port 47281,
  25 times a second, 4 to 48 bands) and the page draws them as bars: the thin bars, or the segmented "LED meter" bars
  of the Zidoo look (with or without their track), or the mirrored bars; the scene sets the number of bars (4 to 48),
  their colour (taken from the cover) and the height of a segment. Nothing is drawn without OPPO USB Music's levels
  (they exist for what MPD plays through the Raspberry Pi, not for AirPlay, Roon, Spotify or Tidal Connect to the DAC).
  The frames repaint only the rows that changed in the moved bars' columns. `spectrum fake` draws a test pattern
  instead of the real levels;
- the player's screen saver: it is held off while a track plays in OMUSIC (the firmware's own hold-off; `sh omenu.sh
  saverhold off` gives the saver back), and it is woken, as a key would, when a playback starts or the page is opened
  while it is on top;
- OMUSIC opens over the Home menu too, when the input is already the USB one, without OPPO's Setup menu flashing
  (the helper says `?v=1514` or newer to the server, which then sends no SETUP key);
- tried on one player (UDP-205, RU 65-0131 jailbreak), with OPPO USB Music 1.0.31-beta and MPD on a Raspberry Pi:
  the bars with PCM files and with DSD64 files, the three looks of the server's page, the delay between
  sound and bars (set on the server), the screen saver woken by a playback, hold-off and return after a pause. Not
  tried: other players or firmware versions, and the spectrum for sources other than MPD on the Raspberry Pi;
- `sh omenu.sh status` also says the spectrum's state (`spectrum`, its frame counters: late frames, lost datagrams,
  widgets in use); host tests 1228 checks, tvtest (Setup and OMUSIC), nptest, rptest, dvtest, cptest; header
  version 27, the build is reproducible (`omenu.bin` md5 3f91e5c9...). See [docs/player-menu.md](docs/player-menu.md)
  and [player/omenu/scene.md](player/omenu/scene.md).

Player patch 1.5.9 (6 December 2026, same firmware; the Windows app is unchanged; versions 1.5.2 to 1.5.8 were
test builds, never released):
- fix: the TV page's right-aligned texts were drawn with the previous text's alignment (OPPO's widget library refused
  the value the page gave it); an image made from a scratch surface could lose its pixels (the surface was freed
  before the graphics engine had copied it);
- optional, off by default: *OMUSIC*, the OPPO Music TV page as an application of the player's own instead of a page
  inside Setup. `sh /mnt/ubi_boot/oppo-dac71/omenu.sh app on` (over SSH; or an empty file `omusic-app.on` in that
  folder) turns it on from the next start, `app off` goes back. With it, OK on the Home tile opens OMUSIC (the same
  page, in its own thread and screen); HOME, RETURN, standby and the page's *OPPO settings* button (OPPO's Setup over
  the page, RETURN brings the page back) work as with the player's own applications; a track started from the page
  switches the player to its USB audio input without that input's screen showing first; and when the page is closed,
  a playback started from the phone (OPPO USB Music) brings OMUSIC back over the USB input's screen by itself, without
  OPPO's Setup menu flashing first. That last part needs an OPPO USB Music that answers `GET /api/tv/reopen` (newer
  than 1.0.29-beta): the patch asks it every 0.5 s while the page is closed, every 5 s while it gets no answer. Tried
  on one player (UDP-205, RU 65-0131 jailbreak): the tile, the page and its images, HOME, RETURN, SETUP, standby, the
  USB input switch without its screen, the reopening from the phone. Not tried yet:
  the audio while OMUSIC is on top and the player's screen saver starts; OPPO USB Music's settings through the
  player's HTTP interface (port 436) while OMUSIC is on top. The always-on TV-page fixes (right-aligned text, image
  template flush) were tried through OMUSIC's page; the page in Setup's menu, which is what you get without the flag
  file, was not run again with this build. See [player/omenu/scene.md](player/omenu/scene.md);
- inactive, for later: the code for the player's own music page (its ID3V2 view) over the USB DAC input, fed by OPPO
  USB Music, is in the patch but does nothing without the flag file `stock-nowplaying`, which nothing creates; it
  needs a server side that is not released and was never tried on a player;
- `sh omenu.sh status` also says OMUSIC's state (`app`, `switch`, `watch`) and the music page's (`np`);
  `player/omenu/session-check.sh` reads them; 211 fingerprints of the player program, all checked at every start as
  before (the menu does not load when one differs).

Player patch 1.5.1 (4 December 2026, same firmware; the Windows app is unchanged):
- a boot message: at every start, once the Home menu is up, *OPPO Music · patch 1.5.1* (or *USB DAC 7.1 · patch
  1.5.1*, after `menu.conf`; `label=` names it as the Setup category) in the middle of the screen for about 5 s, with
  a second line only when a part of the patch did not load (the Setup row or the Home tile, with its error). It comes
  after oppo-dv-mkv's own boot message, never over it. A new Setup row, *Boot message* On / Off (`bootmsg.off`),
  turns it off from the next start on. Nothing with Emby.Oppo's vidinfo-only install (`menu.off`). See
  [docs/player-menu.md](docs/player-menu.md);
- fix: with oppo-dv-mkv v2.4.3 and its `bootdebug` file, the Setup category could load before oppo-dv-mkv's *Extras*
  page (its log's `xtmenu: start` was taken for the end of that step), and *Extras* then failed for that start;
- `sh omenu.sh status` also says the boot message's state; `sh omenu.sh bootmsg` shows it (once per start).

Player patch 1.5 (3 December 2026, same firmware; the Windows app is unchanged):
- with [OPPO USB Music](https://github.com/run51/oppo-usb-music), the player's Home menu has an 8th tile,
  *OPPO Music*, after *Favourites*, with its own icon (LEFT / RIGHT go through the 8 tiles, the row scrolls by one
  tile; `tile.off` turns it off alone). See [docs/player-menu.md](docs/player-menu.md);
- with OPPO USB Music, a full-screen *OPPO Music* page on the TV, drawn by the player itself and filled by OPPO USB
  Music: library, Tidal, radios and search, now playing, the signal chain. It stays up while OPPO Music plays through
  the USB DAC. The tile opens it: the player goes to its USB audio input first and the page comes over that input's
  screen, without the screen flashing before it; it also opens from Setup > *OPPO Music* > *Open*, and with the SETUP
  key while the player is on the USB audio input. RETURN keeps the page while music plays and goes back to the Home
  menu when nothing plays (OPPO USB Music decides); the page's *OPPO settings* button shows OPPO's Setup menu, where
  RETURN at its top level brings the page back. A new screen shows at once and its images as they come (downloaded
  several at a time, decoded images kept for the next screens); rounded focus (ring, fill, capsule), rounded boxes
  and bars. In the player's memory only, as the Setup category. See [player/omenu/scene.md](player/omenu/scene.md);

  <img src="https://raw.githubusercontent.com/run51/oppo-udp205-usb-dac-7.1/main/docs/images/tv-home.jpg" width="640" alt="The OPPO Music page on the TV">
  <img src="https://raw.githubusercontent.com/run51/oppo-udp205-usb-dac-7.1/main/docs/images/tv-album-sacd.jpg" width="640" alt="A hybrid SACD's album page">

- with [Emby.Oppo](https://github.com/run51/emby-oppo-remote), a vidinfo-only install (`menu.conf` `app=emby`, with
  `menu.off` and `mch.off`): no Setup category, no tile, no page, channels 3-8 as OPPO has them; vidinfo starts at
  every start and the patch updates itself from the Emby server. It never goes over a patch another app installed
  (`ALREADY THERE`); installing from OPPO USB Music or the Windows app afterwards gives the menu and channels 3-8
  back. The installer takes the flag files `menu.off` and `mch.off` found next to `server.conf`, and updates keep
  them;
- fix: a failed update was reported to the server as updated and shown as a new version in the Setup menu (the
  installer's `NOT INSTALLED` was taken for `INSTALLED`);
- `sh omenu.sh status` also counts the tile's, the page's and the image cache's activity, with the last screen's
  timings.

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
