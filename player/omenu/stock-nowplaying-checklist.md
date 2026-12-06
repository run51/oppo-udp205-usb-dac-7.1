# Stock now-playing: first supervised try

The player's own music page (the playback app's ID3V2 view) over the USB DAC input, fed by OPPO USB Music. Off unless
the flag file `/mnt/ubi_boot/oppo-dac71/stock-nowplaying` exists. Code: `omenu.c` / `omcore.h` "stock now-playing",
helper `dac71.sh` (`np_*`), server contract `scene.md` (last section).

## Before setting the flag

1. The server answers `GET /api/tv/nowplaying` as `scene.md` says (or a stand-in serves a fixed answer with a
   636 x 636 baseline JPEG): `curl -i $SERVER/api/tv/nowplaying` from the network.
2. The patch with this build (1.5.3: `omenu.bin` md5 e8c8a254cd0cb959f5e86cc34b2eee24, `omenu.sh` md5
   0f5ab2401c83f67d8547cce9e6814ee5) is loaded and as before: `sh /mnt/ubi_boot/oppo-dac71/omenu.sh status` ends with
   `np 0 ...` (no flag file: nothing hooked, nothing changed).
3. Read the playback app's thread argument copy before the hook (patch 1.5.3; 1.5.2 looked at its object + 0xc0,
   which is not the copy for this app: `np 3 err -3`, nothing written). `session-check.sh` prints, with the flag off,
   `== playback copy: <copy> (thread record <record>), words 8bdffd 8be261 8bd42d 8bd2ed 8bd715 ..., object <object>
   queue <queue>, scan of <start>-<end> rwxp: 1 match(es): <copy> (the same)`. It must show: the copy found by
   pointers (not `- (step N)`), its five words exactly those, and the scan of the object's heap mapping finding
   exactly one match, at the same address. On the 1.5.2 read the copy was 4b85d6d0, the queue 4b85d850 and the record
   expected at 4b8666e0 (the object + 0xc0). Also `== media centre copy: ... (object + 0xc0: yes), Setup copy: ...
   (object + 0xc0: yes)` (the same way confirmed on the two copies the patch already hooks). If any of this does not
   hold, the hook stays out (`np 3 err -3`, or `-41`..`-46` for the step that refused): nothing breaks, but stop and
   report.
4. Note the screen saver's delay and the front display's normal look on the USB DAC input (for comparison).

## Turning it on

`touch /mnt/ubi_boot/oppo-dac71/stock-nowplaying`, then restart the player (power cord, as usual): the hook is
installed at start only. `omenu.sh status`: `np 2 err 0` (on), `ticks` growing by one per second while the USB DAC
input is selected.

## What the owner should see (take a TV photo of each)

1. Play from OPPO USB Music to the USB DAC input: within about 2 s the OPPO music page shows: cover at the left
   (636 x 636 box), title as the header line and title / artist / album in big lines at the right, elapsed / total time
   with the progress bar, the play icon. `status`: `shown 1`, `shows 1`, `covers 1/0`, `img 0`.
2. **Open question: is the page above the input's banner bars, and is its background opaque?** Press DISPLAY to show
   the banner, photograph. If the bars draw over the page or the input's screen shows through, report it (the page
   is created after the banner's frame, so above it, but that is not verified).
3. The time advances every second; pause from OPPO USB Music: the pause icon within about 1 s, the time stops.
   If the time never moves: `status` `aud` value (2 = the firmware skips that update; report it).
4. Next track: new texts, then the new cover (`tracks` and `covers` count up).
5. Keys on the page: OK, arrows, PLAY/PAUSE, NEXT, PREV, colour keys must not show OPPO's "forbidden" icon; `keys`
   counts them and the helper log (`/tmp/oppo-dac71/helper.log`) says `np: key <word>`; what they do depends on the
   server. STOP, RETURN, DISPLAY, HOME, SETUP must behave exactly as before.
6. Screen saver: does not start while playing; may start after its delay while paused.
7. Front display: shows the elapsed time while the page is up (as with Roon); after the page goes, it is as before.
8. The page goes at once (`hides` counts up) when: HOME, another input, a disc, a DLNA push, stopping the server's
   playback (`204`), and within about 3 s if the server becomes unreachable. Afterwards: a local music file and a
   DLNA push show their own page normally (cover and texts their own), and the USB DAC input without the server's
   playback shows the plain input screen.
9. SETUP over the page (the patch's TV page or OPPO's menu), then back: the page reappears with the right time.
10. Standby and power on: no page left over.

## Backing out

- Live: `rm /mnt/ubi_boot/oppo-dac71/stock-nowplaying` hides the page within a second (`np` stays 2 until the next
  start, but it does nothing; the helper stops polling).
- From the next start on nothing of it is hooked: the player behaves exactly as without this code.
- If the player misbehaves before it can be reached: unplug the power cord; the flag file is the only switch.
