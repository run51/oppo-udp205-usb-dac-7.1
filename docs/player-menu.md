# The player patch's Setup menu

Player patch 1.7.0 (the Setup category since 1.2, the Home tile and the TV page since 1.5, the boot message since 1.5.1, OMUSIC since 1.5.9, the spectrum since 1.5.22, the Emby tile and the UDP-203 since 1.7.0). Source: `player/omenu/`; on the player:
`/mnt/ubi_boot/oppo-dac71/omenu.sh`, `omload.bin`, `omenu.bin`, `tile.png`.

The player patch adds its own category to the player's **Setup** menu, next to OPPO's categories (and next to
oppo-dv-mkv's *Extras* when that is installed). It lives in the player's memory only: nothing of OPPO's firmware
is changed on disk, and it is gone at the next start if the patch is removed or the menu switched off.

## What it shows

The category's name comes from `menu.conf`, which the app that installed the patch writes next to `server.conf`:

| `menu.conf` | Name |
|---|---|
| `app=music` (OPPO USB Music installed the patch) | **OPPO Music** |
| `app=dac` (the OPPO DAC 7.1 Windows app), or no `menu.conf` | **USB DAC 7.1** |
| `app=emby` (Emby.Oppo installed the patch: vidinfo alone) | none: `menu.off` is always set, nothing is loaded |
| `app=emby` with `emby.conf` (Emby.Oppo 0.29.0-beta2 or later installed patch 1.7.0 or later) | **USB DAC 7.1** (**OPPO Music** on a UDP-203): the menu is loaded for the Home menu's Emby tile (below), `mch.off` stays set |
| `label=...` (printable ASCII, up to 23 characters) | that name |

An update keeps the `menu.conf` that is installed (`update.sh` copies it into the new patch before installing it).

The page (English and French; the other menu languages show English for now):

| Row | Values | Kept in | Takes effect |
|---|---|---|---|
| USB DAC Multichannel (channels 3-8) | On / Off | `mch.off` (Off) | at once (`mchfix.sh on` / `off`); On only acts on the USB DAC input with the DAC 7.1 firmware, other sources are unchanged. If what mchfix reports differs from the setting, it says so, e.g. "On (not supported)" |
| Boot message | On / Off | `bootmsg.off` (Off) | at the next start (below) |
| Automatic updates (*) | On / Off | `update.off` | at the next start |
| Check for updates (*) | Start | | at once (one try); shows the result of the last `update.log` line: "Up to date (1.2)", "Updated (1.3)", "No answer", "Failed" |
| Restart the patch | Start | | at once: channels 3-8 applied again, the patch's vidinfo restarted; "Done" or "Failed" |
| Patch version | | `version` | |
| USB DAC firmware | "USB-xxxx", asked from the driver as OPPO's own firmware page does (3.x: multichannel) | | |
| Update server (*) | host:port; "OPPO Music Server" when `app=music` | `server.conf` | |

vidinfo has no row: it is automatic (this patch's starts only when no other vidinfo serves port 8436); `vidinfo.off` still turns this patch's off.

(*) Only when the patch has a server to update from (`server.conf`).

Switching to the USB DAC input from the menu is planned once OPPO USB Music has an endpoint for it.

## The boot message

At every start, once the Home menu is up, a short message in the middle of the screen for about 5 seconds says that
the patch is loaded: **OPPO Music · patch 1.5.9** (`app=music`), **USB DAC 7.1 · patch 1.5.9** (`app=dac` or no
`menu.conf`), or `label=` followed by " · patch 1.5.9"; the version is the installed `version` file's. A second,
smaller line only when a part of the patch did not load: "Setup row unavailable (error N)", "tile unavailable
(error N)" (French: "menu Setup indisponible (erreur N)", "tuile indisponible (erreur N)"; the player's Setup
language). Nothing with `app=emby` without `emby.conf` or with `menu.off` (nothing of the patch is loaded then), nor with `bootmsg.off` (the
Setup row *Boot message*: Off).

It never goes over oppo-dv-mkv's own boot message ("OPPO-DV-MKV v2.4.3-beta / by Vitor Dall'Acqua", in the player's
tip popup from 25 s of uptime on, about 10 s): `dac71.sh` asks for ours (`omenu.sh bootmsg`) only once oppo-dv-mkv's
`dvmkv.sh` is past the step that starts its message (its last step, `sleep 90`, runs; or it no longer runs) and no
`bootmsg.sh show` / `bigmsg.sh show` runs, 3 checks a second apart in a row (at most until 240 s of uptime). The menu
also waits while the tip popup is on screen, and if a tip comes over ours, ours goes and comes back once after it.

It is drawn in the media centre's own thread (the Home menu's app; a widget belongs to its app's thread): a frame of
the patch's own, child of the media centre's full-screen frame (`mc+0x418`) and put last in its list, 1320 × 120
(two lines: 180) centred on the screen as oppo-dv-mkv's message used to be, with a rounded dark box and centred
texts. A player timer (500 ms, its timer thread: memory reads and one message) takes the request and posts ticks to
the media centre's thread, which shows it when the media centre is on top with its tile row shown, and hides it after
5 s or as soon as the Home menu goes (Setup, the TV page, a disc...; those are other apps' widgets, nothing of
theirs is touched). Its image is freed when it is hidden.

## The Home tile (OPPO USB Music installs only)

When OPPO USB Music installed the patch (`menu.conf` has `app=music`) and `tile.off` is not there, the Home menu gets
an 8th tile after *Favourites*: **OPPO Music**, with its own icon. Nothing of it with `app=dac` or without `menu.conf`.

- **LEFT / RIGHT** go through the 8 tiles. RIGHT on *Favourites* scrolls the tile row one tile to the left (as the
  row is wider than the screen, the first tile goes out on the left); RIGHT on OPPO Music goes back to *Disc*, LEFT on
  *Disc* goes to OPPO Music, each with OPPO's own wrap animation and the row moved back or forth by one tile.
- **OK** opens Setup as OPPO's *Config* tile does, with the **OPPO Music category highlighted** (its page shown as
  the preview); RIGHT or OK enters it. Return leaves Setup to the Home menu, on the OPPO Music tile. With the TV page
  (patch 1.5) OK opens the page instead, and first puts the player on its **USB audio input** (the one OPPO Music
  plays through), as IP control's `#SIS 5` does (`avinput_set_source_idx` `0xac6370`, called in the media centre's
  thread as its own code does at `0x94450a`): the input's USB AUDIO screen (the `playback` app) comes on top, and as
  soon as it is there (a 250 ms timer reads the application manager's app on top) the media centre resumes Setup over
  it with the page; the input and its sound stay (HOME on that screen would leave the input). That screen's banner
  (the input's name and format, the HDMI outputs: two bars of the `playback` app's view, `0x1348200` +0x128 / +0x12c)
  is hidden just before the switch and shown again once Setup is over it (the app is paused then, its view hidden),
  so it does not flash before the page; it shows as before when the page goes away, and at once when Setup does not
  come (10 s). Already on the USB input (`*0x19a93fc` = 5): the page at once. RETURN from the page goes back to the
  USB AUDIO screen.
  While the player is on the USB input, Setup resumed by its SETUP key also opens the page (its *Réglages* button,
  the server's `setup`, shows Setup's own menu). The server's `exit` closes the page and leaves the input as HOME
  does: Setup is paused, and once the USB AUDIO screen is back on top (the same timer) the media centre's thread
  sends it HOME (`x_iom_send_evt`, as IP control's `#HOM` does), or switches back to the input the tile came from.
- The label is "OPPO Music" in every language.

Opening Setup does not change the input: OPPO's media centre switches back to the disc input when it is left only
when an HDMI input without signal was being shown (`_mc_app_pause`, the switch-back after `0x958536`, is skipped while
avinput's source byte `0x134a12c` is 0; the media-in code sets it to 1 only for the two HDMI inputs without a signal,
and to 0 for the USB DAC, optical and coaxial inputs). The tile takes the same path as the *Config* tile, so it
keeps USB DAC playback started by OPPO USB Music going, as the Music tile does.

The tile is OPPO's own hidden 8th tile: the player creates it at every start (widget, icon, text, image slots) but
its keys stop at the 7th tile and its OK does nothing. The patch only completes it:

| What | How |
|---|---|
| icon | `tile.png` (66 x 66, 8-bit RGBA, white on transparent, as OPPO's tile icons) made into an image template; without a usable `tile.png`, OPPO's Music icon |
| highlighted and background images | the Music tile's (OPPO's highlighted tile image is transparent; the background is the full-screen picture behind the menu) |
| label | the tile's text widget's handler is wrapped: any text set on it becomes "OPPO Music", also after a language change |
| OK | the tile's handler is wrapped: OK as the *Config* tile, then our category; every other key goes on to OPPO's |
| LEFT / RIGHT | OPPO's two functions (`0x950878`, `0x950920`) get an 8-byte jump to 8-column versions that drive OPPO's own animations (step, scroll, wrap); everything else is OPPO's logic |
| the row's position | OPPO's code that puts the selection back by itself (the Home reset, ...) knows only the first 7 tiles: if it runs while the row is scrolled, the row is put back at once (`fixes` in `omenu.sh status`) |

The icon is drawn from the owner-approved SVG (`player/omenu/tile.svg`: a circle with a music note and two short
strokes, white, stroke 5 on a 100 x 100 view box) by `player/omenu/mkicon.py`, a small dependency-free rasterizer
(8 x 8 samples per pixel, pixel data stored uncompressed in the PNG so that the bytes do not depend on the zlib):

    cd player/omenu && python3 -I mkicon.py tile.svg ../AutoScript/oppo-dac71/tile.png

`build.sh` renders it again and checks that the committed `tile.png` is the same file.

## The TV page (OPPO USB Music installs only)

A full-screen page over Setup, drawn by the player itself, that OPPO USB Music fills: it stays on screen while OPPO
Music plays through the USB DAC (Setup does not change the input). Opened by OK on the Home tile *OPPO Music* and by
the first row of our Setup category, *OPPO Music* → *Ouvrir* / *Open*. RETURN closes it (back to the Home menu when
it was opened from the tile), unless the scene hands RETURN to the server.

The page knows no layout: OPPO USB Music renders the page as a **scene** (images, rectangles, progress bars, texts,
focusable items, a clock), see [player/omenu/scene.md](../player/omenu/scene.md). The page moves the focus frame
between the scene's items by itself and counts the clock on; every other key (OK, colour keys, transport keys,
arrows past the last item) goes to the server, which answers with the next scene. Images are decoded by the
player's own image library (as the Music browser's now-playing cover) into image templates; limits and costs are in
scene.md.

The patch's helper does the network part: while the page is open (it asks `tv on <lang>` every 10 s, `tv off` when
it closes) it asks the server for the scene every second (`GET /api/tv/scene`, `204` unchanged) and right after a
key (`POST /api/tv/key`), deletes the images the new scene no longer names, writes `scene.txt`, then downloads the
images it names into `/tmp/oppo-dac71/tv/` (up to 8 at a time). The page shows a new scene at once (images already
decoded included) and decodes its new images a few at a time from its timer, as their files come, keys handled in
between; decoded images are kept across scenes (64, 32 MiB). It stops by itself 30 s after the page's last `tv on`.

In the player's memory: one frame (child of Setup's root frame) with 24 image, 16 rectangle, 64 text and 4
highlight widgets, made the first time the page opens (from the top down: on screen, the first child made in a
container is on top, so the focus frame is made first and the image slots last); Setup's own frames are hidden while it
shows. Images and solid colours are image templates set as the icons' foreground image; an image file is decoded
whole, at its own size, into a scratch surface, then cropped and scaled into its slot by the graphics engine; texts
have room for 512 characters. The focus's rounded shapes (`hlround`, `hlring`) are templates filled with the colour
whose pixels outside the shape get their alpha scaled down by the CPU (the alpha byte found once by a probe fill). The keys
are taken in Setup's message handler, before Setup (it passes only a few keys on to the focused widget): the arrows,
OK, RETURN, the transport and colour keys; every other key is Setup's as before.
The menu's region is 128 KiB (it was 64).

## The Emby tile (patch 1.7.0, Emby.Oppo installs)

With `emby.conf` next to `menu.conf` (`EMBY=<Emby.Oppo's URL>`, written by Emby.Oppo 0.29.0-beta2 or later when it
installs the patch over SSH or on its USB stick), the Home menu's *Favourites* tile (column 6) becomes **Emby**: OPPO's
own tile with the patch's icon (`tile-emby.png`) and label, in the player's memory only, every place checked first.
OK opens the TV page above with the Emby server as its source (`EMBY=` instead of `server.conf`'s `SERVER`, the same
routes), without any input switch. A film started from that page (a DLNA push) brings the page back by itself at its
stop, when the Home menu comes back on the Emby tile. No `emby.conf`, a file without a usable URL or a failed check:
*Favourites* stays as OPPO made it. An update keeps `emby.conf` as installed (never added nor removed); `UNINSTALL`
removes it. With `app=emby` and `emby.conf`, `menu.off` is not set (the tile needs the menu); `mch.off` is.

## OMUSIC (optional, off by default)

`sh /mnt/ubi_boot/oppo-dac71/omenu.sh app on` (or an empty file `/mnt/ubi_boot/oppo-dac71/omusic-app.on`) from the
next start on; `sh omenu.sh app off` removes the file. The menu then registers *OMUSIC* with the player's application
manager, as one of the player's own applications, and the TV page belongs to it instead of Setup: the same scenes,
images and keys, in OMUSIC's own thread, screen and root frame. OK on the Home tile opens OMUSIC (the tile still opens
the page in Setup when OMUSIC could not register); HOME, RETURN and standby behave as with the player's own
applications; the page's *OPPO settings* button resumes Setup over it. Before it registers, the menu reads how many
application handles the player has left and refuses below 4 (`app ... err` in `sh omenu.sh status`).

- A track started from the page switches the player to its USB audio input under the page: the input's banner is
  hidden and OMUSIC is resumed at once, so the input's screen does not show (`switch`, `back` in the status).
- The page closed, a playback started from elsewhere (OPPO USB Music's phone app): the helper asks the server
  `GET /api/tv/reopen` every 0.5 s (every 5 s after 5 failures; only with `omusic-app.on`), sets the menu's reopen
  flag when the server answers a new `reopen <token>`, and the menu's reopen watch (a 100 ms player timer) resumes
  OMUSIC over the USB input's screen by itself, no key sent (`watch` in the status). It needs an OPPO USB Music that
  serves `/api/tv/reopen`.

Tried on one player; not tried yet: the audio while OMUSIC is on top and the screen saver starts, and OPPO USB Music's settings through the player's HTTP interface (port 436) while OMUSIC is on top.

The flag file `stock-nowplaying` (absent by default, created by nothing) would show the player's own music page over
the USB DAC input instead; that code is inactive and was never tried on a player
([player/omenu/stock-nowplaying-checklist.md](../player/omenu/stock-nowplaying-checklist.md)).

## The spectrum (optional, off by default, with OMUSIC)

In the full-screen player of the OPPO Music page the scene can ask for level bars: the line
`spectrum <x> <y> <w> <h> <bars> <colour> <style> [<pitch>]` (see [../player/omenu/scene.md](../player/omenu/scene.md)).
`sh omenu.sh spectrum on` (creates `spectrum-test.on`) lets the page draw it from its next open; `spectrum off` removes
the file. Without the file the line is ignored.

- The levels come from OPPO USB Music by UDP to port 47281 of the player: a datagram `OMSP`, a sequence number, the
  number of bands (4 to 48), a flags byte (bit 0: audio playing) and one level byte per band (255 = a full-scale sine in
  that band), 25 a second, at most 58 bytes. The bands are spread over the bars (more bands than bars: the loudest;
  fewer: a band covers several bars). `spectrum real` (the default) draws them; `spectrum fake` draws a test pattern.
- Styles: 0 thin bars; 1 segmented with a track; 2 segmented without a track; 3 mirrored around a centre line. In styles
  1 to 3 the optional pitch (4 to 20 px) sets the height of one segment (the gap is
  2/7 of it, 2 px at least): a small pitch gives the thin slices of the Zidoo look.
- Only the rows that changed in the moved bars' columns are repainted. `omenu.sh status` shows the counters (frames,
  late frames, datagrams lost, widgets in use, pitch, slice, gap, rows).
- The screen saver is held off while a track plays in OMUSIC (`saverhold off` gives it back) and woken when a playback
  starts or the page is opened under it.

## Where it goes in Setup

- **Setup as OPPO made it** (no Extras): the row goes before *Exit*, and Setup shows 8 rows, as oppo-dv-mkv's
  Extras page makes it.
- **With oppo-dv-mkv's Extras page**: the row goes after *Extras*, in *Exit*'s place; *Exit* is pushed below the
  8 visible rows and cannot be reached (OPPO's own key handling wraps after the 8th row). Setup is left with the
  Return, Setup or Home key, as from any page. The category box and the rest of the layout stay as Extras made
  them.

Extras's own code only loads into a Setup nobody changed, so the menu always loads **after** it: it waits until
Extras is on (or failed), until this start's `dvmkv.log` says the Extras step is done (not its `xtmenu: start`,
which oppo-dv-mkv v2.4.3 logs before the step while its `bootdebug` file is there), or until `dvmkv.sh` no longer
runs (at most until 240 s of uptime).

## What it changes in the player's memory

All of it is in the running player program only, and every place is checked against the program first
(`omenu.sh`: 140 fingerprints of the program file, the same RU 65-0131 program family as oppo-dv-mkv's).

| Where | What |
|---|---|
| `0x1b0ec00` (172 bytes) | the loader stub, in the unused end of the program's `.bss` page (`.bss` ends at `0x1b0ebd0`; nothing in the program points past it) |
| GOT slot of `nanosleep` (`0x11d8b44`) | points at the stub only while `omenu.sh` has a request pending (twice per start), then put back. `nanosleep` is called only by `x_thread_delay`, from ~1100 places in many threads |
| `0x1b40000` (128 KiB) | mapped by the stub (`mmap` without `MAP_FIXED`: it never replaces anything; any other address is undone and refused); the menu's code and data |
| Setup's app record, +0xd0 | Setup's message handler: ours, which hands every other message on to the one that was there (OPPO's, or Extras's); while the TV page is on, it takes the page's keys first |
| menu callback registry | the page's callbacks (menu ids `0x300`..`0x30a`); the category list's select / highlight / focus callbacks replaced by ours, which call the previous ones for every other row |
| Setup's category list | one row inserted (rows are never taken out again) |
| without Extras only | what Extras itself does: OPPO's UP/DOWN wrap limits (`0x3f2b2`, `0x3f8ea`) and box reset (`0x840516`) one row further, the list's 8-row window, the category box one row taller, the key hints 56 px lower |
| with Extras only | the list's window set to rows 0..7 again after the insert, and one line widget (the line under the category for row 7, a copy of OPPO's row-6 line) |
| the player's timers | one timer (`x_timer_create`, 32 bytes), started once a second only while the page or its preview is on screen (below) |
| Home tile or boot message: the media centre's app record, +0xd0 | its message handler: ours, which takes our messages (the tile put in, the boot message's ticks, in the media centre's thread) and hands every other one on to OPPO's, then checks the row's position (with the tile) |
| boot message only | one more timer (500 ms, until the message is over), a frame with a box and two texts in the media centre's full-screen frame (hidden after 5 s) and its image while it shows |
| Home tile only: Setup's app record, +0xcc | Setup's resume: OPPO's, then, only after the tile's OK, our message to Setup (our row highlighted) |
| Home tile only: the 8th tile's widgets | the handlers of its tile and text widgets wrapped, its icon set; the media centre's image slots for tile 8 (`mc+0x2480`, `+0x2484`, `+0x2488`) |
| Home tile only: `0x950878`, `0x950920` | 8 bytes each (`ldr.w pc, [pc]` and our address), written with the code page writable for that time |
| Home tile only: an image template | `tile.png` decoded by the player's image library (`c_wgl_img_tpl_create`) |
| TV page only (app=music) | Setup's resume (+0xcc) wrapped (the page is put away when Setup comes back); the page's widgets and image templates (surfaces in the driver's memory, up to ~32 MB while it shows) |

None of oppo-dv-mkv's places is used: not its `usleep` hook, not its stubs in the jailbreak's `.text1`
(`0x1c03a00`, `0x1c06000`.., `0x1c07800`, `0x1c07b00`, `0x1c07c00`), not its regions from `0x1b80000` up.

## How it is loaded

At every start the patch's boot script (`dac71.sh`, started by the boot wrapper) runs `omenu.sh on` in the
background after channels 3-8 and vidinfo, unless `menu.off` is there:

1. wait for the player program and its Setup menu, then for Extras (above);
2. write the loader stub, point the `nanosleep` slot at it, have it map the 128 KiB region, write `omenu.bin`;
3. have it run the menu's init: it only puts its message handler in Setup's record and sends Setup a message (with
   the Home tile: the same with the media centre's record);
4. in Setup's own thread (as all widget work must be): pick the mode, register the callbacks, insert the row; in the
   media centre's own thread: the Home tile.

Then `dac71.sh` starts the menu's **helper** (`sh dac71.sh watch`): the menu writes what has to happen at once as
small request files (`/tmp/oppo-dac71/req.NNNNNN`, one word each: `status`, `mch`, `vidinfo`, `update`,
`restart`); the helper runs them and writes `/tmp/oppo-dac71/menu.status`, which the page shows. Its log:
`/tmp/oppo-dac71/helper.log`.

The page refreshes by itself. While it, or its preview (our category row highlighted), is on screen, one of the
player's timers ticks once a second (`x_timer_start`, mode 2). Its callback runs in the player's timer thread and only
does this:
- it reads the application manager's "app on top";
- if Setup is no longer on top, it stops the timer;
- otherwise it posts one message to Setup (never two waiting).

The message comes back through our handler in Setup's own thread. There, `menu.status` is read again (every second
while "Check for updates" or "Restart the patch" waits for the helper's answer, else every 5 seconds), and only the
values that changed are rewritten and repainted. The timer stops when another category is highlighted, when the page
is no longer visible, or when Setup closes. The page is also read again when it is entered and at each move on it, as
before.

## Switching it off

- `sh /mnt/ubi_boot/oppo-dac71/omenu.sh off` (or an empty file `/mnt/ubi_boot/oppo-dac71/menu.off`): no row from
  the next start on. The row in memory stays until then. `sh omenu.sh on` loads it again and removes `menu.off`.
- `sh omenu.sh tile off` (or an empty file `/mnt/ubi_boot/oppo-dac71/tile.off`): no Home tile from the next start
  on, the Setup category stays. `sh omenu.sh tile on` removes `tile.off`.
- `sh omenu.sh app off`: no OMUSIC from the next start on (the tile opens the page in Setup again).
- Setup > the patch's category > *Boot message*: Off (an empty file `/mnt/ubi_boot/oppo-dac71/bootmsg.off`): no boot
  message from the next start on.
- Removing the patch (the USB stick with `UNINSTALL`) removes all its files; the row goes at the next start.

**Fail-safe:** `menu.pending` counts the starts that loaded the menu and did not reach 150 s after it. At 2, the
menu is skipped for one start (`menu.log` says so) and the count starts again. A crash that happens later (when Setup
is used) is not caught by it: switch the menu off as above. Note that oppo-dv-mkv's own wrapper switches its patches
off when the player dies within 120 s of a start, whatever the cause.

## Logs and checks

`/mnt/ubi_boot/oppo-dac71/last.log` (the start), `menu.log` (the menu's loading), `/tmp/oppo-dac71/helper.log`;
`sh omenu.sh status` (`status 2` = on, `mode 1` without Extras / `mode 2` after it, `row`, request and setting
counters, `ticks` posted by the timer and the `repaints` they caused; `tile 2` = the Home tile on, `0` = not wanted,
`3` failed with `err`, `icon 1` = `tile.png`, `2` = OPPO's Music icon, `opens` = OK on the tile, `gotos` = Setup put
on our category after it, `fixes` = the row's position set right; `input` = the tile and the USB audio input: `1`
switching, `2` Setup asked over its screen, `3` already on it, `-1` its screen did not come within 10 s, `-2` not a
UDP-205; `exits` / `setups` the server's exit / setup done, `usbsetup` Setup's SETUP key over the USB input that
opened the page; `banner` = times the tile hid the USB input's banner / how it was shown again the last time: `1`
Setup over it, `2` Setup not asked or refused, `3` after the timer's 10 s); `backs` RETURN at Setup's top level that
brought the page back; the last new scene's timings in ms (`scene` read / applied / first repaint, `decoded` images in
total ms, `max` the slowest, `batches`, `hits` from the cache, `waited` not downloaded yet, `done` from reading it to
its last image on screen), `cache` templates / KiB, and the helper's (`helper fetch` ms, `get` images, `dl` ms);
`bootmsg` = the boot message: `0` off, `1` waiting for the helper's request, `2` asked (waiting for the Home menu),
`3` on screen, `4` over, `5` dropped, `6` failed with `err`; `shows`; `end` how it ended: `1` its 5 s, `2` the Home
menu left, `3` a second tip over it, `4` no Home menu within 2 min of the request, `5` no request within 5 min
(`menu.log` says when the helper asked: `boot message: ...`);
`player/omenu/session-check.sh` prints all of
it and reads nothing else (it writes nothing).

## Build and tests

    cd player/omenu && ZIG=<zig 0.14.1>/zig sh build.sh

Zig 0.14.1 (clang 19, LLD 19.1.7) from ziglang.org, `zig-x86_64-linux-0.14.1.tar.xz`, SHA-256
`24aeeec8af16c381934a6cd7d95c807a8cb2cf7df9fa40d359aa884195c4716c`, minisign key
`RWSGOq2NVecA2UPNdBUZykf1CCb147pkmdtYxgb3Ti+JO/wCYvhbAb/U`. The build is reproducible; it prints the md5 of
`omload.bin` and `omenu.bin` (committed in `player/AutoScript/oppo-dac71/`), then builds and runs the host tests
(`test_host.c`: settings files, requests, status parsing, every text in every language, the rows a page has, when
the page reads `menu.status` again, the mode decision with the values read on a UDP-205; for the Home tile: when it
is wanted, `tile.png` and its image description, LEFT / RIGHT over 8 tiles step by step and with random keys, where
the highlight and the row go, the row-position check, the USB input timer's steps; the boot message's texts and
steps), `tvtest.sh` (the helper's TV page data, with Setup and with OMUSIC as the page's host), `rptest.sh` (the reopen
poller), `nptest.sh` and `cptest.sh` (the inactive music page's data and its way into the player) and `dvtest.sh` (the helper's wait for oppo-dv-mkv's boot message,
on a fake `/proc`). `fp.py make|check <program>` writes or checks `omenu.sh`'s
fingerprints (run it with `python3 -I`: the program file is not ours).

Checked so far, without changing anything on a player:
- all 211 fingerprints against the RU 65-0131 jailbreak program, the 97 of patch 1.5's first build also against
  the program running on a UDP-205 (jb_overlay's copy, the same file), and every value the menu relies on before it acts (the `nanosleep` slot,
  the free `.bss` tail and region, Setup's record, Extras's header, the list's window, the free menu ids, the
  application manager's app on top);
- `omenu.sh on` against a simulated player (both modes, the refusals: place in use, `mmap` elsewhere, an unknown
  program), the Extras wait, the helper's requests, and install / update / uninstall on a fake `/mnt/ubi_boot`.

On the player (December 2026): loaded at every start, row 8 after Extras, every row; the page's own refresh is
not tried on the TV yet. The Home tile is not tried on a player yet (read-only checks only: the media centre's
record and message handler, tile 8's widgets, handlers and image slots, OPPO's LEFT / RIGHT code, the Home window).

## Credits

`player/omenu` is derived from oppo-dv-mkv's Setup > Extras page (`src/setupmenu`, v2.4.3) by Vitor DallAcqua
(fandangos), MIT licence (`player/omenu/LICENSE-oppo-dv-mkv`).
