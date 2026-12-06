# Live spectrum analyser on OMUSIC's TV page: study and test build (patch 1.5.10)

Goal: ~40 vertical bars with smooth decay, 20-30 repaints a second, drawn by the patch in OMUSIC's full-screen Player
view, fed by small level frames. Evidence: `firmware/map/01-wgl.md` (WGL), `02-gfx.md` (GL, canvas), `08-system.md`
(timers), the patch's own code. [V] verified in the maps, [I] inferred, [M] to be measured by this test build.

## 1. How moving parts are drawn, and what a frame costs

- **The progress bar today** (`omenu.c tv_clock`): one WGL icon widget (`c_wgl_create_widget` type 0x3c4, style 2) whose
  foreground image is a solid-colour image template (`tv_tpl`: `SURF_NEW` 0x6fd568 + `SURF_FILL` 0x6fe858 +
  `TPL_SURF_NEW` 0x6aee84). The icon draws its template from the top left, cut to the icon's size (0x645a4c), so moving
  the bar is only `c_wgl_move` 0x7402f0 to the new width (a rounded bar gets a new template at each width). The times
  are text widgets (`CMD_SETTEXT`). Then `c_wgl_repaint` 0x7403c8 of the page's frame.
- **What a repaint does** [V, 02 §2 "flush path", 01 §6, decompiled `x_wgl_repaint` 0x6bcca0 / `_paint_canvas`
  0x6b843c]: `do_cmd` / `set_visibility` / `move(…, 0)` only change state; `repaint(h, rect|NULL, sync)` paints the
  dirty rectangle: canvas semaphore + `wgl_lock`, the back surface cleared there, every widget that intersects it
  composed by the graphics engine (templates by `x_glib_pat_compose`, rule 7), then one hardware
  `x_glib_surface_blt(front, back, rect)` + `x_glib_gpu_flush`. `rect` is relative to the widget (converted to canvas
  coordinates by 0x6b57bc); NULL = the widget's own rectangle. `sync = 1` paints in the caller's thread; 0 posts to
  `wm_thread` (coalesced). The patch's existing repaints are async and full-page (`REPAINT(tv_frame, 0, 0)`).
- **Ceiling.** Timer: `x_timer_start` periodic, CLOCK_MONOTONIC, all callbacks in the one `osai_timer` thread [V 08];
  the page already runs a 40 ms tick while images decode (TV_FAST_MS), and its callback only posts one message
  (`oma_tick_cb`; never more than one queued, so a slow frame drops the next tick instead of piling up). So 25 Hz is
  available; 30 Hz (33 ms) would be the same mechanism. GPU: the per-frame work is a fill + a few composes + one blit of
  the box only (e.g. 1120 x 216 = 242 k pixels, ~1 MB), hardware, small against a full 1920 x 1080 page (2 M px) [I: a
  few ms]. CPU: the WGL tree walk (≈ 200 widgets under the page, `wgl_lock` dropped / taken around each paint proc) and
  the ≈ 80 `c_wgl_move` calls (each: lock, MOVE + SIZE messages) [I: probably the dominant part, well under 10 ms].
  The test build measures it: header +556 / +560 (ms per frame, sync repaint included), +564 / +568 (gaps, late frames)
  [M]. Image decoding (≈ 80 ms a batch) blocks the same thread: frames are late while a new scene's images decode.
- **Tearing** [V 02 §2, §8.5]: the back → front copy is not vsync-locked (OPPO's own menus are the same). With only the
  box copied (≈ 1 ms of blit), a tear line can show inside the box now and then, never elsewhere. Truly tear-free would
  need the screensaver's way (own plane views + `x_gl_plane_flip_vsync` 0x4d0224), bypassing WGL: not for a first try.
- **Cheapest way for ~40 bars at 25 fps: WGL icons moved / resized** (implemented). One solid template of the bar's full
  height shared by all bars, one 4 px template for the peak caps; each frame only `c_wgl_move` the icons whose height
  changed (`set_visibility` for empty ones) and one synchronous `c_wgl_repaint(tv_frame, box, 1)`. No pixel is touched
  by the CPU, no template is made per frame, no new firmware place.
  The alternative, one canvas surface per frame (lock a box-sized template, CPU-draw the bars, unlock, repaint), costs
  per frame a GPU flush + cache invalidate and clean of ~1 MB plus ~250 k CPU pixel writes (≈ 25 MB/s of writes and
  cache maintenance on the Cortex-A9), and needs two templates swapped to avoid a paint reading a half-drawn one (02
  §8.5). It only pays off for looks WGL cannot do (gradients per bar, anti-aliased round tops, a mirror); a vertical
  gradient can still be had with icons later (a gradient template anchored at the top of each bar shows the top of
  the gradient on every bar).

## 2. A 25 Hz data feed

What the patch's C code can do itself: raw Linux syscalls (`sc3`: open, read, write, close, lseek, rename, access…),
so also `socket` (281), `bind` (282) and `fcntl` (55, O_NONBLOCK): all 3-argument calls, and `read()` works on a UDP
socket. The helper (`dac71.sh`) is busybox sh + curl, polling files.

- **Proposed: UDP straight to the patch, no helper.** OMUSIC's page opens a UDP socket (port e.g. 47290, non-blocking)
  while a scene has a `spectrum` line, and closes it with the page. Each tick (40 ms) it drains the socket with `read()`
  until EAGAIN and keeps the newest valid frame. The server, while it serves a scene with `spectrum` (it knows the
  player's address: IP control), sends 25 datagrams a second: `"OMSP"`, u16 seq, u8 n, u8 flags, n bytes of levels
  0..255 (≤ 56 bytes), computed from the audio it plays to the USB DAC and delayed by the output latency. Loss and
  reordering are harmless (seq: older dropped; no frame for 200 ms: targets 0, bars fall). Cost on the player: 25
  small datagrams a second in the kernel and ≤ 25 `read()` calls, a 64-byte buffer, ≈ 1 KiB of code; no process, no
  file, no tmpfs growth. Unknowns: a firewall on the player (none seen so far: SSH/telnet of the jailbreak answer),
  the server's container sending UDP to the LAN (host network: yes).
- **Fallback with the helper**: `curl -sN $SERVER/api/tv/spectrum -o /tmp/oppo-dac71/tv/spectrum.bin` (the server
  streams fixed 64-byte frames and ends the stream every 60 s; the helper restarts it while the page is alive; the
  file stays ≤ 96 KiB). The C timer keeps the fd open and reads the last whole frame (`lseek(SEEK_END)`, aligned to
  64, magic checked). Cost: one curl process (≈ 2 MB RSS) for as long as the page shows, 1.6 KB/s written to tmpfs.
  A named pipe is worse: a reader that stops (page closed) blocks curl, and a blocking open/read in OMUSIC's thread
  would freeze the page.
- **Memory**: the region is 192 KiB (0x1b40000..0x1b70000). Before this build .bss ended at 0x1b60660 (63.9 KiB free);
  with the spectrum test 0x1b617f0 (58.0 KiB free). A real feed adds ≈ 1-2 KiB.

## 3. The test build (1.5.10)

- Scene line `spectrum <x> <y> <w> <h> <bars> <colour>` (scene.md), drawn only with the flag file
  `/mnt/ubi_boot/oppo-dac71/spectrum-test.on` (read at each open of OMUSIC's page; `sh omenu.sh spectrum on|off`) and
  only in OMUSIC (not the Setup-hosted page). Without the flag nothing is made and the tick stays 250 ms.
- Levels FAKE (`omcore.h spec_fake`: tilt to the low bars, a kick every 512 ms on the lowest quarter, two waves across
  the bars, noise every 32 ms). Dynamics (`spec_step`): instant rise, fall by the box's height in 0.7 s, peak caps held
  0.5 s then falling by the height in 1.4 s, never under the bar. Caps: the bar colour halfway to white.
- Widgets: 48 bars + 48 caps made at the first spectrum, inserted over box 15 (over images and boxes, under the focus
  fill and texts; `c_wgl_insert(w, box15, 0, 0)`, first use of a reference widget in the patch).
- Status (`sh omenu.sh status`, header version 16): `spectrum <state> err <e> frames <n> avg <ms> max <ms> gap <ms>
  late <n>`; state 2 = drawing.
- Server side for the try (not in this branch): add to the full-screen scene, e.g. in `TvScene.player_page` while a
  track plays, `cv.lines.append("spectrum 720 600 1120 216 40 9ccaff")` (the free band between the mode pills, y 576,
  and the progress bar, y 836).

## Risks

- Repaint cost unknown until measured: if `avg` is over ~20 ms the thread spends half its time painting (keys still
  handled between ticks); fall back to 12.5 Hz (TV_FAST_MS 80) or fewer bars / no caps.
- If `frames` counts but no bar shows: the z-order insert did not do what map 01 says (bars under the background
  image); the next build would insert them differently.
- Tearing lines inside the box (not vsync-locked); flicker should not happen (off-screen composition).
- 96 more AEE handles in OMUSIC (quota 0x400; the page uses ≈ 200).

## 1.5.10 on the TV, and 1.5.11

Seen: bars right, ~25 frames a second, avg 18 ms, max 138 ms, ~1.2 late frames a second, unchanged with the helper
stopped (not its curl load). Cause found in the code: every second the clock's tick (`{e}`, `{r}`, the bar) repainted the
whole page (`REPAINT(tv_frame, 0, 0)`: wm_thread composes 1920 x 1080 with the blurred background and every widget),
and the spectrum's synchronous box repaint of the next tick waited for it on the canvas semaphore; a rounded bar also
gets a new template at each width (`tv_shape`: a surface, a GPU flush, a lock and a CPU pass). 1.5.11, flag file
only: the clock's second repaints only the timed texts' and bars' rectangles, synchronously, after the spectrum's box,
and every tick is timed by phase (status `slow`, `waits`, `phmax`, a ring of the last 16 slow ticks).

## 1.5.13: the real levels

The UDP feed of §2 as built: port 47281, `OMSP` + seq (u32 BE) + n + flags + n levels (scene.md "Spectrum levels by
UDP"); socket opened by raw syscalls (socket, fcntl FD_CLOEXEC + O_NONBLOCK, bind) with the spectrum box, drained every
tick, closed with the page. Idle after 1 s without a valid frame or with flags bit 0 clear (bars fall, then no repaint
at all). `spectrum-fake.on` keeps the fake pattern. Test sender: `spectrumsend.py`. 48 bands make 58 bytes (10 + n).

## 1.5.21: 4..48 bars in styles 1..3, the cost model

Per frame the work is (omenu.c `sp_frame`): one `c_wgl_move` per bar whose segment count changed and one per peak
that changed row (+ a `set_visibility` when one appears; x 2 in style 3), then one synchronous repaint (two in style
3) of the moved bars' columns (first to last) times the changed rows. Each bar is one icon on a striped template, so
the segments cost nothing per row: the cost is not bars x rows. In the same box, more bars are thinner: the
repainted area stays the box's width times the changed rows, and the bars' pixels composed stay about the same; what
doubles from 24 to 48 bars is the per-bar part (widget calls, icons walked and composed one by one). No safe cut
found beyond what is there (only changed bars / peaks moved, only changed rows repainted).
Estimate fitted on the two measured points (1.5.10: 242 Kpx + ~96 calls in 18 ms; 1.5.17: 1248 Kpx + ~32 calls in
60 ms): ~0.042 ms per Kpx + ~0.08 ms per widget call (an estimate: the split between the two terms is not measured).
Worst frames (fake pattern: every bar and peak moved, the whole box repainted), 14 rows:

| bars | 1120 x 216, style 2 | 1760 x 260, style 2 | 1760 x 260, style 3 |
|---|---|---|---|
| 24 | ~14 ms | ~23 ms | ~26 ms |
| 36 | ~16 ms | ~25 ms | ~30 ms |
| 44 | ~17 ms | ~26 ms | ~32 ms |
| 48 | ~18 ms | ~27 ms | ~33 ms |

Status `moves_per_frame` (header +1176) with `avg` and `per_frame` at 24 and 48 bars measures the real split.

## 1.5.22: the scene's segment pitch (thinner slices)

The owner's verdict on 1.5.21: 48 bars are right; what is too thick is the slices (D: 14 rows of 20 px). The scene's
`spectrum` line takes an optional pitch after the style (scene.md "Spectrum styles": 4..20 px, absent or 0 = the
1.5.20 rule, so the server's current lines draw exactly as in 1.5.21: host test against 1.5.21's geometry over every
style, 32..1080 px heights and 4..48 bars). Gap 2/7 of the pitch rounded (>= 2 px), slice the rest (>= 2 px), peak
line 4 px (the slice under 4 px), style 3's centre gap 2 x (gap + 2). Pitch too big for the box: lowered until 3 rows.

| pitch | slice + gap | D 1760 x 260 style 2 rows | G style 3 rows a half |
|---|---|---|---|
| auto | 14 + 4 (18) | 14 | 7 |
| 7 | 5 + 2 | 37 | 18 |
| 8 | 6 + 2 | 32 | 16 |
| 9 | 6 + 3 | 29 | 14 |
| 10 | 7 + 3 | 26 | 12 |

Cost, looked at again for more rows:

- **Templates**: still one striped template per role (bars, peaks, style 1's track / style 3's lower bars, style 3's
  lower peaks) shared by every bar, made once per colour (per track) or geometry; never one per segment or bar. Its
  size is bar width x bar range, whatever the pitch: D at 48 bars, pitch 8: 31 x 248 px = 30.8 KB (peaks 31 x 4 =
  0.5 KB); G (style 3): 2 x 31 x 120 = 2 x 14.9 KB + 2 x 0.5 KB; style 1's track 31 x 254 = 31.5 KB. Firmware
  surfaces (the GL heap), not the patch's region. The stripes pass clears gap / pitch of the lines with the CPU once
  (pitch 8: 62 lines of 124 bytes): nothing next to a tv_tpl fill.
- **Region**: 49,416 bytes free (.bss end 0x1b63ef8 of 0x1b70000; 1.5.21: 49,816): +400 bytes of code, 4 of header.
- **Repaint granularity**: already one rectangle per frame (style 3: two, the changed rows and their mirror), the
  moved bars' columns times the span of the changed rows; never one per row or per segment. More rows do not add
  repaint calls. Merging style 3's two rectangles was not done: the 1.5.21 fit (0.042 ms / Kpx + 0.08 ms / call:
  185 Kpx and 27 calls give 10.0 ms, the measured average) leaves no room for a fixed per-repaint cost worth the
  centre gap's extra pixels.
- **What grows with finer rows**: a level crosses row boundaries more often, so more bars and peaks move per frame
  (widget calls); the repainted span grows a little (more of the moved bars change in the same frame). The fake
  pattern simulated on the host (sp_frame's placement, 20 s, G 1760 x 260 style 3): calls per frame x 1.69 at pitch
  9 (14 rows a half), x 2.02 at 7 (18), x 2.32 at 4 (32), against pitch 18; Kpx x 1.08 / 1.11 / 1.16. Style 2 (D):
  calls x 1.34 / 1.42 / 1.61, Kpx x 1.09 / 1.10 / 1.13. 48 bars against 40: calls x 1.2..1.24, Kpx x 1.01..1.02.

Estimated average frame, scaled from the 1.5.21 TV measure (40 bars, style 3, 7 rows a half: 10 ms, 27 calls, 185
Kpx) with the ratios above and the same fit (an estimate; rows = all rows, both halves in style 3):

| rows (pitch) | G style 3, 40 bars | G style 3, 48 bars | D style 2, 40 bars | D style 2, 48 bars |
|---|---|---|---|---|
| 14 (18) | 10.0 ms (27 calls, 185 Kpx) | 10.6 ms (34, 189) | ~10.2 ms (23, 199) | ~10.7 ms (28, 201) |
| 28 (9) | ~12.0 ms (46, 199) | ~12.9 ms (56, 201) | ~11.6 ms (31, 217) | ~12.2 ms (37, 219) |
| 35 (7) | ~13.0 ms (55, 205) | ~14.0 ms (66, 208) | ~11.9 ms (32, 221) | ~12.4 ms (39, 222) |

(D's 28 / 35 rows are its 29 / 37 at pitch 9 / 7; G's its 2 x 14 / 2 x 18.) The worst frame (every bar and peak
moved, the whole box repainted) does not depend on the rows: ~27 ms (D) / ~33 ms (G) at 48 bars, as in 1.5.21's
table, under the 40 ms tick. The TV's `moves_per_frame`, `per_frame` and `avg` at pitch 18 / 9 / 7 check the fit.
