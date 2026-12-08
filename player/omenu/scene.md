# The TV page's scene format (player patch ↔ OPPO USB Music)

The player's TV page (player patch, `player/omenu`) is a generic renderer: OPPO USB Music renders the whole page as a
**scene** (text, one element per line), the patch's helper fetches it and its images into `/tmp/oppo-dac71/tv/`,
and the page draws it with the player's own widgets. The page moves the focus frame between the scene's items by
itself; every other key goes to the server, which answers with a new scene.

Sample used by the host tests on both sides: `player/omenu/tvsample/scene.txt` and its images `tvsample/*.png` (made by `tvsample/mksample.py`; the test server serves them as `/api/tv/img/<file>`); `player/omenu/tvtest.sh` plays the server for the helper.

## Transport (helper ↔ server)

- `GET $SERVER/api/tv/scene?lang=fr|en&scene=<version>` every second while the page is open, and at once after a
  key. `<version>` is the `scene` line of the last scene the helper has (empty at first).
  - `200`, `text/plain; charset=utf-8`: a new scene.
  - `204`: unchanged (the helper keeps its scene).
- `POST $SERVER/api/tv/key`, JSON `{"key": "<key>", "item": "<item or empty>", "section": "<section line or empty>"}`.
  The body of the answer is ignored; the helper fetches the scene right after it.
  Keys: `up down left right` (only when no item lies that way: the page moves between items itself), `ok`, `focus`
  (the page moved the focus frame to `item`; nothing to do unless the server wants to, e.g. a new background),
  `back` (RETURN, when the scene says `return server`), `red green yellow blue`, `toggle next prev stop`.
- Images: `get` lines (below). The helper deletes the files of the tv folder that the new scene does not name,
  writes `scene.txt` (tmp + rename), then downloads each file it does not have yet, up to 8 at a time (each to
  `<file>.tmp`, renamed when complete). The page shows a new scene at once and each image as soon as its file is
  there and decoded (patch 1.5). `/tmp/oppo-dac71/tv/timing`: the last new scene's fetch, images downloaded and their
  download time (ms), shown by `sh omenu.sh status` as `helper fetch <ms> get <n> dl <ms>`.
- The page asks the helper for all this with request files (`tv on <lang>` every 10 s while open, `tv off`,
  `tv key <key> [<item>]`); the helper stops polling by itself 30 s after the last `tv on`.
- Sources (the Emby tile, `emby.conf`, unpublished): the page opened from the Emby tile asks `tv on <lang> emby`;
  the helper then polls `EMBY=` of `emby.conf` instead of `server.conf`'s `SERVER` (same routes: `$EMBY/api/tv/scene`,
  `/key`, images), keeps the source in `tv/src`, and writes `src emby` as the first line of `scene.txt` (not sent by the
  server). A source other than the last one: the poller is stopped and the tv folder emptied first. The page applies
  only a `scene.txt` of its own source (no `src` line = OPPO Music) and starts blank when its source changed. The
  reopen and now-playing pollers stay on `SERVER`.
- A film started from the Emby page (the server's DLNA push): at its stop the player itself brings back the Home menu
  on the Emby tile; the patch then opens the page again by itself (header version 29, `omenu.c` `fw_*`: the page open,
  then "playback" on top, then the Home menu still on the Emby tile), as the tile's OK does: `tv on <lang> emby`
  again, the scene as the server serves it then. Nothing to send for it (no `reopen`, no key).

## The page in OMUSIC (patch 1.5.5, flag file `omusic-app.on`)

With the flag file, the Home tile opens OMUSIC, an application of the player's own, which draws the same scenes with
the same code in its own thread and screen instead of Setup's. Nothing changes for the server (same requests, scenes,
images, keys; no field says which app hosts the page). Differences on the player: the tile does not switch the player
to its USB audio input first, so the first playback started from the page does (the server's `#SIS 5`) and that
input's screen comes over OMUSIC; the server's `reopen` and SETUP key then bring OMUSIC back over it (Setup is paused
at once, not shown). `setup` resumes Setup over OMUSIC: leaving Setup (its Exit, RETURN at its top level) comes back
to the page. `exit` and RETURN (with `return close`) leave OMUSIC to what was under it (the Home menu, or the USB
input's screen, which then gets HOME for `exit` as before). The SETUP key over the USB input's screen opens Setup's
own menu, not the page, unless the server's `reopen` is pending: a playback started from the phone while the page is
closed (the Home menu on the TV) also gets `reopen` and SETUP; the helper then reads `reopen` from
`GET /api/tv/reopen` (patch 1.5.7: every second while the page is not alive; 200 `reopen <digits>` while pending, at
most 30 s, else 204) and Setup's resume opens OMUSIC, also when OMUSIC was not opened since boot (patch 1.5.8: its
first start, as the Home tile does it; when the player's application budget refuses it, Setup's menu stays).

Patch 1.5.9 (the reopen watch): with the page closed the SETUP key is no longer needed. The helper polls
`GET /api/tv/reopen` every 0.5 s; once it has set the flag, the patch itself resumes OMUSIC over the USB input's
screen (no key, nothing of Setup shown), usually within a second of the server's switch. What the server must do
for it: in that case (the page closed: the scene not polled when the playback starts) switch to the USB input as
before and make `reopen <token>` pending (a new token each time, kept up to 30 s) with no SETUP key; making it
pending before `#SIS 5` rather than after lets the patch also hide that input's banner before its screen comes. A
SETUP key would now open Setup's own menu over OMUSIC. With the page open when the server switches the input (a
playback from the page, or from the phone while the page is on screen), nothing changes: `reopen` and the SETUP key
as before (the patch comes back by itself at the switch and consumes that key; the watch leaves that flag alone). When the patch cannot open OMUSIC (the page already made in
Setup this boot, the application budget), the USB input's screen stays.

Patch 1.5.12 (the screen saver): the player's screen saver pauses OMUSIC on its idle timer (also while the USB
DAC input plays); the page is then closed (no more `tv on`, the helper's scene polls stop 30 s later and its reopen
poller takes over). A `reopen` that comes while the saver is on screen now resumes OMUSIC over it at once (as a key
would), whatever the input. What the server must do for it: make `reopen <token>` pending at every playback start
while the page is not polled (no `GET /api/tv/scene` for a few seconds), **also when the input is already the USB one**
(no switch, no SETUP key needed then). Without a `reopen` (paused, stopped) the saver stays.

Patch 1.5.17: over the saver the patch now pauses the saver as a key does (before, OMUSIC was resumed under the
saver, which kept sweeping on screen); the app under it comes back (OMUSIC when it was there; else as below).
Patch 1.5.18: the saver is woken by its own key path: its sweep's timer stopped, 100 ms, then its key message
(the pause by the saver's own thread), a second time 1 s later with the hold-off message if it is still on top; the
wake's snapshots (app on top, the application manager's stack, the calls' results, 1 s and 3 s after) are in
`omenu.sh status`. Nothing changes for the server.

Patch 1.5.14: the patch needs no SETUP key in any idle case. With `reopen` pending and OMUSIC not on top it
resumes OMUSIC itself over the USB input's screen, the screen saver, or the Home menu when the input is already the USB
one (after 1 s, so that a switch's own screen goes the usual way); any other screen (Setup, menus) is left alone. Every
SETUP key within 6 s of such a resume (or of a SETUP it ate) is eaten, so servers that still send SETUP keep working.
The helper's request is `GET /api/tv/reopen?v=<patch>` (major * 1000 + minor * 100 + patch: `v=1514`; 0 unknown):
**from v=1514 on the server should send no SETUP key after `reopen`** (older patches still need it).

Patch 1.5.15: while OMUSIC is on top with its page open and the scene's clock says playing (`time <el> <du> 1`,
counted on by the page and stopped at `du`), the patch holds the player's screen saver off (the firmware's own
hold-off, every 5 s); paused (`time ... 0`), stopped, the track over, OMUSIC left: the saver is allowed again at once.
So the server's scene must say `0` in `time` as soon as the playback pauses or stops (a new scene), or the saver stays
held until the track's duration is reached. Flag file `saver-hold.off` (`sh omenu.sh saverhold off`): never held.

## Lines

Fields are separated by one or more spaces; a line that does not parse is ignored; unknown first words are ignored
(room for later). Coordinates: the TV's 1920 x 1080, top left 0,0. Colours: 8 hex digits `aarrggbb` (alpha 00
transparent .. ff opaque). Text: UTF-8, the rest of the line, at most 199 bytes.

| Line | Fields | Meaning |
|---|---|---|
| `scene <version>` | token, ≤ 39 chars | the scene's version: the helper sends it back as `scene=`; the page redraws everything when it changes |
| `section <name>` | token | passed back with every key (`section` in the JSON) |
| `get <file> <url>` | file ≤ 39 chars of `A-Za-z0-9._-`; url: a path on `$SERVER` (`/api/...`) or a full `http://` URL | an image the scene uses: downloaded once to `/tmp/oppo-dac71/tv/<file>`. **Name files by content** (e.g. `c-<id>-172.jpg`, `bg-<hash>.jpg`): a new picture must have a new file name, the page decodes a slot again only when its file name changes |
| `img <n> <x> <y> <w> <h> <file> [<sx> <sy> <sw> <sh>]` | slot 0..23 | image slot n: the file decoded and scaled to w x h (≤ 1920 x 1080) at x, y; with a source rectangle, only that part of the file (one cover out of a strip) |
| `box <n> <x> <y> <w> <h> <colour>` | slot 0..15 | a solid rectangle |
| `bar <n> <x> <y> <w> <h> <colour>` | slot 0..15 (the same slots as box) | a progress bar: the clock's elapsed / duration of w, from x |
| `box` / `bar` … `[<radius>]` | px (patch 1.5) | an optional 8th field: rounded corners (a bar: both ends of its moving part round, the radius at most half its height) |
| `txt <n> <x> <y> <w> <h> <font> <colour> <align> <text>` | slot 0..63; font `s0 s1 s2 d0 d1 d2 b0 b1 b2`; align `l c r` | one line of text in the box x, y, w, h (vertically centred). Fonts: OPPO's `fnt_Small` (s), `fnt_Default` (d), `fnt_DefaultBig` (b), each in its three sizes 0 / 1 / 2 (pixel sizes to be measured on the TV: see the calibration scene). Text longer than the box is cut by the box: shorten it on the server. In the text, `{e}` is the clock's elapsed time, `{r}` the remaining time ("−3:22"), `{d}` the duration ("m:ss" or "h:mm:ss") |
| `time <elapsed> <duration> <play>` | seconds, seconds, 0/1 | the clock: counted on by the page every second while play is 1 (resynchronised when a scene says more than 2 s otherwise) |
| `item <x> <y> <w> <h> <name> [<style>]` | ≤ 64 items; name ≤ 23 chars of `A-Za-z0-9._-`; style `f` or `n` (patch 1.5), `o` (patch 1.5) | a place the focus can go to; arrows go to the nearest item in that direction (its centre), OK sends `ok` with its name. Its highlight when focused: the frame (`hl`, no style), a fill of the item's rectangle under the texts (`f`, colour `hlfill`: rows, buttons, keys), nothing (`n`: the scene shows it), or the frame as a capsule (`o`: the ring of `hl`'s width with outer radius h / 2 + width, whatever `hlring` says, around a pill-shaped item such as a tab; the square four-sided frame where the ring cannot be cut out) |
| `focus <name>` | | the focused item when this scene comes; if absent, the item focused before (same name) stays, else the first |
| `hl <colour> <width>` | width 1..16 px | the focus frame (default `ffffffff 4`), drawn outside the item's rectangle |
| `hlfill <colour>` | | the fill under a focused item of style `f` (default `40ffffff`), over images and boxes, under texts |
| `hlround <px>` | 0..540 (patch 1.5) | the corner radius of style `f`'s fill: a rounded pill of the item's size, radius min(h / 2, hlround), antialiased; 0 (default) square corners |
| `hlring <px>` | 0..540 (patch 1.5) | the outer corner radius of the frame around a focused item without style (not `o`, which is a capsule): drawn as one rounded ring of width `hl`'s width outside the item (inner radius hlring − width), over images and boxes, under texts; default: `hlround`; 0 the four-sided square frame |
| `probe <slot> <x> <y>` | ≤ 8 (patch 1.5) | diagnosis: when the image slot is decoded, its pixel at x, y of the slot is read back from the decoder's output and from the slot, into `probe.txt` in the helper's folder (`/tmp/oppo-dac71`), with the colour mode and size of WGL's canvases |
| `reopen <token>` | digits | (patch 1.5, read by the helper while the page polls; with `omusic-app.on` and the page closed, patch 1.5.7, the helper asks `GET /api/tv/reopen` every second instead: 200 `reopen <digits>` while one is pending, at most 30 s, else 204) a playback the page started switched the player to its USB input, whose own screen closed the page; the server sends the SETUP key (HOME would leave the USB input and stop the sound) and this line: the helper sets the page's reopen flag once per token and Setup's resume opens the page instead of Setup's menu (the flag is cleared after 45 s); with OMUSIC and the page closed (patch 1.5.9, polled every 0.5 s) no SETUP key: the patch opens OMUSIC over the USB input's screen by itself |
| `exit <token>` | digits / token | (patch 1.5) once per new token while the page is open: the page closes; on the USB audio input the player then leaves that input to the Home menu exactly as HOME would (Setup paused, HOME sent to the input's screen; or back to the input the Home tile switched from, when it was not the disc player's); elsewhere as RETURN. Send it after RETURN (`back`) when nothing plays |
| `setup <token>` | digits / token | (patch 1.5) once per new token while the page is open: the page goes away and Setup's own menu shows (OPPO's settings while on the USB input); RETURN at Setup's top level (the category list) then brings the page back instead of closing Setup |
| `return close` / `return server` | | RETURN closes the page (default), or goes to the server as `back` |
| `spectrum <x> <y> <w> <h> <bars> <colour> [<style> [<pitch>]]` | box inside the screen; bars 4..48 (slots of at least 3 px); colour `rrggbb` (opaque) or `aarrggbb` | (patch 1.5.10, TEST ONLY: drawn only with the flag file `spectrum-test.on` in OMUSIC's page) a level analyser: `bars` vertical bars, each `w / bars` px wide less a gap of a fifth, rising from the box's bottom, with a 4 px cap over each (the colour halfway to white) that holds its peak 0.5 s then falls; bars fall by the box's height in 0.7 s. The levels come by UDP (patch 1.5.13, below; before: FAKE, still with the flag file `spectrum-fake.on`); the page's tick runs every 40 ms while the box shows and repaints the box alone (patch 1.5.11: the clock's second then repaints only the timed texts and bars, not the whole page). Drawn over the images and boxes, under the focus fill and the texts. `spectrum-study.md`: the study and the data feed proposed. Style and pitch (1.5.16, 1.5.22): below |
| `pngopt <0\|1\|2>` | | the PNG decoder's option (`info[8]`) for this scene's PNG files; default 1, as OPPO's own PNG decoding (DLNA covers, WGL templates from a file); for the TV colour tests |
| `pngorder <order>` | four of `a r g b` | the byte order, from the lowest address, of the pixels the PNG decoder writes, put right by the CPU after decoding (e.g. `argb`); default none; for the TV colour tests |

Drawing order: images, then boxes and bars, then texts, then the focus frame; within a kind, by slot number. A slot
that the scene does not name is hidden.

## Spectrum styles (patch 1.5.16)

`spectrum <x> <y> <w> <h> <bars> <colour> [<style>]`: style `0` (or absent) the thin bars above; `1` the segmented
"LED meter" look: a few wide bars (4..24, slots of at least 8 px, a gap of slot / 16, 2..8 px), each a stack of thin
horizontal segments (pitch max(4, h / 64) px, segments 3/5 of it), lit up to the level in whole segments, the unlit
ones shown faintly (a track at a quarter of the colour's alpha), and a thin peak line (one segment high, brighter, alpha
x 1.5) held 0.8 s then falling slowly (the box's height in 2.5 s); `2` the same without the track (less to paint).
The colour's alpha makes it translucent (e.g. `60ffffff`). Example over the lower 60 % of the screen:
`spectrum 0 430 1920 650 16 60ffffff 1`.

Patch 1.5.20 (the owner's mock-up, looks C, D and G): styles 1..3 have thick segments: pitch h / 14 px (8..20),
a gap of pitch / 4 (at least 2) between segments, slots' gap 3/20 of the slot (2..12 px); the peak line is 4 px in the
middle of its segment row, shown only above the bar. **Style `3`, mirrored**: the box's horizontal centre line
(y + h / 2) is the axis; each bar grows up and down from it by the same number of segments (each half h / 2 less a
centre gap of pitch / 4 + 2 px each side), the lower half dimmer (alpha x 17/32), a peak line each side (the lower one
alpha x 20/32); bars 4..24 (4..48 from 1.5.21), at least 64 px high; no track. The centre line itself is not drawn: send a box for it if
wanted (e.g. `box <x> <y + h/2 - 1> <w> 3 4d<rrggbb>`: boxes are above the bars and the line falls in the gap). The
colour may change with every scene (a new track's colour from its cover): only the templates are made again in the new
colour and swapped in (no widget made, the bars keep their levels; status `recolours`). Lines for the three looks:
C `spectrum 760 340 1080 460 24 <colour> 2` (pitch 20, 23 segments), D `spectrum 80 560 1760 260 22 <colour> 2`
(pitch 18, 14 segments), G `spectrum 80 560 1760 260 22 <colour> 3` (pitch 18, 7 segments each way). Widgets (1.5.20):
always the same 96 (bars and peaks; style 3 uses icon i for the upper half and icon 24 + i for the lower one), + 24
once style 1 was drawn; templates alive: 2 (styles 0, 2), 3 (style 1), 4 (style 3).

Patch 1.5.21, **thinner bars**: styles 1..3 take **4..48 bars** (as style 0 and the UDP datagram's bands), still
slots of at least 8 px (`w >= 8 x bars`; 48 bars need 384 px). The slots' gap rule is kept, 3/20 of the slot in 2..12
px: it scales with the bars (1760 px: 22 bars slot 80 / bar 68, 44 bars 40 / 34, 48 bars 36 / 31; 1120 px at 48 bars:
23 / 20; 8 px slots: a 6 px bar). D thinner: `spectrum 80 560 1760 260 44 <colour> 2`. Icon pool: 48 bar icons + 48
peak icons (96 widgets) at the first spectrum, and a lower set of as many (icons 48 + i: style 3's lower half, style
1's tracks; its peak icons unused there) made the first time style 1 or 3 is drawn: 192 widgets then, never more
(`widgets` in the status). Still one icon per bar and per peak (a striped template shows the segments), never one per
segment.

Patch 1.5.22, **thinner slices** (the owner: 14 rows of 20 px are too thick; the Zidoo look is many thin
slices): `spectrum <x> <y> <w> <h> <bars> <colour> <style> [<pitch>]`, an optional 9th field after the style, the
segment pitch in px (one slice + the gap under it). It needs the style written (positional). Absent or `0`: the rule
of 1.5.20 unchanged (pitch h / 14 in 8..20, gap pitch / 4 at least 2), so a server that does not send it gets exactly
the same bars as 1.5.21. Given: `1`..`3` taken as 4, over 20 as 20; not digits (or 4 digits): the line is not drawn;
style 0 ignores it. The gap between slices is then 2/7 of the pitch rounded (25..33 %), at least 2 px; the slice the
rest (at least 2 px); the peak line stays 4 px (the slice's height when the slice is under 4 px), in the middle of its
row; style 3's centre gap scales with it (2 x (gap + 2) px). A pitch too big for the box (fewer than 3 rows: style 1 / 2
under 3 rows, style 3 under 3 a half) is lowered one px at a time until 3 rows fit. Rows = (h + gap) / pitch (style 3:
(h / 2 - gap - 2 + gap) / pitch a half; the top row is the peak line's only). A new pitch is a new geometry (templates
made again, bars placed again); status `pitch <p> slice <s> gap <g> rows <r>` (header version 27, +1180).

| pitch | slice + gap (px) | D / C style 2 rows (1760 x 260 / 1080 x 460) | G style 3 rows a half (1760 x 260) |
|---|---|---|---|
| absent (h / 14) | D, G 14 + 4 (18); C 15 + 5 (20) | 14 / 23 | 7 |
| 4 | 2 + 2 | 65 / 115 | 32 |
| 6 | 4 + 2 | 43 / 77 | 21 |
| 7 | 5 + 2 | 37 / 66 | 18 |
| 8 | 6 + 2 | 32 / 57 | 16 |
| 9 | 6 + 3 | 29 / 51 | 14 |
| 10 | 7 + 3 | 26 / 46 | 12 |
| 12 | 9 + 3 | 21 / 38 | 10 |
| 20 | 14 + 6 | 13 / 23 | 6 |

Lines for the Zidoo look (pitch 8: 6 px slices, 2 px gaps): D `spectrum 80 560 1760 260 48 <colour> 2 8`, C
`spectrum 760 340 1080 460 48 <colour> 2 8` (or 10 for 7 + 3 px), G `spectrum 80 560 1760 260 48 <colour> 3 8`.

A new scene with another style rebuilds the bars at once (no widgets made
again, the templates replaced): a key can cycle the styles. Switching always hides style 1's tracks and repaints
the whole page in that same tick, so styles 0 and 2 never keep a track or an old box drawn.

Cost (patch 1.5.19): each frame repaints only the moved bars' columns times the rows that changed (between a
bar's old and new tops, a peak's old and new lines), so falling bars cost a few rows. The page's own pixels in that
rectangle are composed again too, so the box's area is what costs: 1.5.17 drew style 1 at 1920 x 650 in 60 ms per
frame on average (too heavy at 40 ms a tick); the recommended box is about 0.24 Mpx, e.g.
`spectrum 720 600 1120 216 20 9ccaff 2` (style 2, opaque, 20 bars; from 1.5.20: 15 px rows, 14 segments). `omenu.sh status` prints
`kpx` and `per_frame` (Kpx repainted per frame; the whole box would be 236), and from 1.5.20 `bars` and `recolours`.
Style 3 repaints the changed rows and their mirror (two rectangles, not the unchanged rows between them).
From 1.5.21 `moves_per_frame`: the frames' widget calls (c_wgl_move / set_visibility; a moved bar and its peak 2,
x 2 in style 3). The repainted rectangle spans the moved bars (first to last) times the changed rows, so its area
does not grow with the bar count (more bars in the same box are thinner); what grows is the calls and the icons
composed in it, both per bar: frame ms against `per_frame` and `moves_per_frame` at 24 and 48 bars separate the two.

Z-order: style 0 over the images and boxes, under the focus fill and texts (as before); styles 1 / 2 just over image
slot 0, under every other image (slots 1..23), box, focus and text. So for styles 1 / 2 **slot 0 must be the page's
background** and whatever must stay above the bars must not be painted into it: send the cover as its own image slot
(e.g. `img 1 80 190 560 560 c-<id>-560.png`; a PNG keeps its alpha, so rounded corners are a PNG with transparent
corners; a JPEG is square), and the other parts drawn into the background now (top bar, pills, chain capsules) either
as their own images (each costs its decoding and w x h x 4 bytes) or accepted under the translucent bars. Boxes (the
progress bar) and texts are always above.

## Spectrum levels by UDP (patch 1.5.13, with `spectrum-test.on`)

While OMUSIC's page shows a scene with a `spectrum` line, the patch listens on **UDP port 47281** (any address; opened
with the box, closed with the page or the box) and reads its socket every 40 ms, keeping the newest frame. The server
sends 25 datagrams a second to the player's address while it serves such a scene:

| Bytes | Field |
|---|---|
| 0..3 | `OMSP` |
| 4..7 | seq, u32 big-endian, +1 per datagram (wraps) |
| 8 | n, the bands: 4..48 |
| 9 | flags: bit 0 audio flowing (0: the bars fall and stay down) |
| 10..10+n-1 | n levels, 0 (nothing) .. 255 (the box's full height), lowest band first |

10 + n bytes (14..58): a shorter datagram is bad (counted), a longer one is taken and its tail ignored (room for later
fields). The bands are spread over the scene's bars: a bar shows the loudest of its bands (n > bars), or a band
covers several bars (n < bars); send as many bands as bars. The patch does the falling and the peak caps (a bar rises
at once to its level, falls by the box's height in 0.7 s): send the levels as they are, no smoothing needed, delayed
by the audio's output latency so that they match what is heard. A frame whose seq is not after the last one taken is
dropped (old); after 1 s without a valid frame, or with flags bit 0 clear, the bars go down and the box is no longer
repainted until levels come. `sh omenu.sh status`: `src 1 sock 1 rx <taken> lost <gaps> old <n> bad <n> age <ms>
flags <f> bands <n> still <idle ticks>`. Test sender without the server: `python3 -I spectrumsend.py <player IP>`.

## Limits and costs (UDP-205, measured where marked)

- Slots: 24 images, 16 boxes / bars, 64 texts, 64 items; scene file ≤ 16 KB.
- Images: JPEG (baseline) or PNG (alpha is kept: badges, rounded corners and glass can be PNG overlays). Each image
  slot holds a decoded copy of w x h x 4 bytes in the driver's memory pool (245 MB, of which the player maps ~108 MB
  today, measured): keep the page's slots under about 32 MB in total (a 1920 x 1080 background is 8.3 MB, a 172 px
  cover 118 KB). Decoding runs in Setup's thread, after the scene is on screen: a few images per tick (40 ms
  ticks, ~80 ms of decoding each, the page repainted after each batch, keys handled in between), the covers first,
  a large slot (≥ half the screen) that changes at the same place and size last (it keeps its previous picture
  meanwhile; other changed slots stay empty until decoded). Decoded images are kept by what was decoded (file, slot
  size, source rectangle) across scenes, up to 64 and 32 MiB with those on screen (least recently used first): a
  section seen before comes back without decoding; when the page closes, only the images on screen stay.
  `sh omenu.sh status`: `scene <read>/<applied>/<repainted>` ms, `decoded <n> in <ms> max <ms> batches <n>`,
  `hits` (from the cache), `waited` (files not downloaded yet), `done <ms>` (from reading the scene to its last image
  on screen), `cache <templates>/<KiB>`.
- How an image is drawn: the file is decoded whole, at its own size (scaled down only when it is larger than
  1920 x 1080), into a scratch surface, and the slot's source rectangle is then stretched into the slot by the
  graphics engine. The decoder never crops nor scales up (the PNG decoder refused to scale up, -14; a scene that had
  the JPEG decoder crop and scale up hung the player). Scaling up by the graphics engine is not verified on the TV yet
  (`t08`, `t09`, `t11`): send images at the slot's size to be safe.
- A 1920 x 1080 background takes, while it is decoded, a second 8.6 MB for the scratch surface (freed at once).
- Boxes are plain rectangles (no rounded corners, no blur): draw the glass panels, chips and pills into the
  background image and put only what changes as text, boxes and small images.
- The page reads `scene.txt` 4 times a second while it is open; a key reaches the server within ~0.2 s (helper
  request poll) and its scene is on screen ~0.3 s after the server answers.

## One-image test scenes (TV sessions, in this order)

`tvsample/t01-text.txt` .. `t13-png-bg.txt`: each shows one thing (or none: t01), labelled at the top, with two
items (`a`, `b`) for the focus frame. Serve them one at a time and read `sh omenu.sh status` after each: `images
<decoded>/<last error>` should say `1/0` (`0/0` for t01, `2/0` for t08 / t09), `keys` count the presses.
t03 / t04 / t06 are the colour tests: red, green, blue quarters and a white one (alpha 128 in the PNG) over grey.
`t14-levels` (16 boxes one grey level apart, no decoder), `t15-ramp-png` and `t16-ramp-jpg` (grey ramps, with probes)
are the banding tests; `t17-round` the rounded focus (pills on rows and a button, rings on two covers).

## Calibration scene (for the first TV session)

`tvsample/calibration.txt`: the nine fonts with their names, a ruler every 100 px, colour samples, an image with a
source rectangle, a bar; photographed on the TV it gives the fonts' pixel heights and widths for the server's
layout.

`tvsample/calibration-jpeg.txt` (images made by `tvsample/mksample.py` with Pillow): the background as a baseline
JPEG, a cover in four coloured quarters as JPEG and PNG at its size, scaled down, cropped to its top left quarter
(at that size and scaled up), a PNG with alpha, a 220 px JPEG in a 172 px slot, a 480 x 270 JPEG in a 960 x 540 slot,
two boxes (opaque, half transparent), the bar, a 160-character line. On the player, `sh omenu.sh status` then says
`images <decoded>/<last error>`, the error being -(slot * 1000 + step * 100 + the image library's code), steps
1 open, 2 template or scratch surface, 3 size, 4 decode, 5 stretch into the slot, 6 PNG byte order (e.g. -7408:
slot 7's decode said -8). This scene hung the player with patch 1.5's first build (the decoder cropped and scaled):
serve it only after the one-image scenes all passed.

## Stock now-playing (flag file `stock-nowplaying`, off by default)

Not the scene: the player's own music page (the playback app's ID3V2 view: 636 x 636 cover, title, artist, album,
elapsed / total time, progress bar, play / pause icon) shown over the USB DAC input's screen while OPPO USB Music plays
to it (`omenu.c` / `omcore.h` "stock now-playing"; supervised first try: `stock-nowplaying-checklist.md`). The layout
is OPPO's: the server only gives the data. **Server side not implemented yet**; the helper codes against this:

- `GET $SERVER/api/tv/nowplaying` every second while the player is on its USB DAC input with the flag file (and at once
  after a key).
  - `200`, `text/plain; charset=utf-8`, what the server plays to the USB DAC now:

    ```
    np <version>                      token <= 39 chars; must change whenever title, artist, album or cover change
    time <elapsed> <duration> <play>  whole seconds, whole seconds (0 unknown), 1 playing / 0 paused
    title <text>                      UTF-8, the rest of the line (the player shows at most 102 characters of each)
    artist <text>
    album <text>
    cover <file> <url>                optional; file: A-Za-z0-9._-, <= 39 chars, NAMED BY CONTENT; url: /api/... or http://
    ```

    `np`, `time` and at least one of title / artist / album are required, else the page is not shown. At most 1279
    bytes in all (the patch reads no more, patch 1.5.5): cut each text to the 102 characters the player shows. Unknown
    lines are ignored. The page counts the time on by itself between two answers and takes the server's when it is more
    than 2 s off (or play / duration change), so `time` may be sent every second.
  - `204`: nothing of the server's plays to the USB DAC (another source, stopped): the page goes and the input's own
    screen is back.
- Cover: a baseline JPEG or a PNG, ideally 636 x 636 (the firmware fits it into 636 x 636 keeping its aspect; larger is
  scaled down by its decoder; scaling up is not verified), under 2 MiB.
- Keys: `POST $SERVER/api/tv/key` `{"key": "<key>", "item": "", "section": "stock-nowplaying"}` (the TV page's endpoint;
  the server must accept this section with no scene). Keys: `left right up down ok toggle next prev red green yellow
  blue` (the keys the firmware leaves free on that screen; STOP, RETURN, DISPLAY and the others stay OPPO's). What
  they do is the server's choice (e.g. toggle / next / prev the transport, left / right seek).
