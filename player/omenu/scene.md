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
| `reopen <token>` | digits | (patch 1.5, read by the helper, even while the page is closed) a playback the page started switched the player to its USB input, whose own screen closed the page; the server sends the SETUP key (HOME would leave the USB input and stop the sound) and this line: the helper sets the page's reopen flag once per token and Setup's resume opens the page instead of Setup's menu (the flag is cleared after 45 s) |
| `exit <token>` | digits / token | (patch 1.5) once per new token while the page is open: the page closes; on the USB audio input the player then leaves that input to the Home menu exactly as HOME would (Setup paused, HOME sent to the input's screen; or back to the input the Home tile switched from, when it was not the disc player's); elsewhere as RETURN. Send it after RETURN (`back`) when nothing plays |
| `setup <token>` | digits / token | (patch 1.5) once per new token while the page is open: the page goes away and Setup's own menu shows (OPPO's settings while on the USB input); RETURN at Setup's top level (the category list) then brings the page back instead of closing Setup |
| `return close` / `return server` | | RETURN closes the page (default), or goes to the server as `back` |
| `pngopt <0\|1\|2>` | | the PNG decoder's option (`info[8]`) for this scene's PNG files; default 1, as OPPO's own PNG decoding (DLNA covers, WGL templates from a file); for the TV colour tests |
| `pngorder <order>` | four of `a r g b` | the byte order, from the lowest address, of the pixels the PNG decoder writes, put right by the CPU after decoding (e.g. `argb`); default none; for the TV colour tests |

Drawing order: images, then boxes and bars, then texts, then the focus frame; within a kind, by slot number. A slot
that the scene does not name is hidden.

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
