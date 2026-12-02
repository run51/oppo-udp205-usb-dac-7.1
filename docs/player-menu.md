# The player patch's Setup menu

Player patch 1.2 (not released yet; not yet tried on a player). Source: `player/omenu/`; on the player:
`/mnt/ubi_boot/oppo-dac71/omenu.sh`, `omload.bin`, `omenu.bin`.

The player patch adds its own category to the player's **Setup** menu, next to OPPO's categories (and next to
oppo-dv-mkv's *Extras* when that is installed). It lives in the player's memory only: nothing of OPPO's firmware
is changed on disk, and it is gone at the next start if the patch is removed or the menu switched off.

## What it shows

The category's name comes from `menu.conf`, which the app that installed the patch writes next to `server.conf`:

| `menu.conf` | Name |
|---|---|
| `app=music` (OPPO USB Music installed the patch) | **OPPO Music** |
| `app=dac` (the OPPO DAC 7.1 Windows app), or no `menu.conf` | **USB DAC 7.1** |
| `label=...` (printable ASCII, up to 23 characters) | that name |

An update keeps the `menu.conf` that is installed (`update.sh` copies it into the new patch before installing it).

The page (English and French; the other menu languages show English for now):

| Row | Values | Kept in | Takes effect |
|---|---|---|---|
| USB DAC Multichannel (channels 3-8) | On / Off | `mch.off` (Off) | at once (`mchfix.sh on` / `off`); On only acts on the USB DAC input with the DAC 7.1 firmware, other sources are unchanged. If what mchfix reports differs from the setting, it says so, e.g. "On (not supported)" |
| Signal info (vidinfo) | "On" / "Off" for this patch's vidinfo ("Stopped" when it is on but none runs); when oppo-dv-mkv's vidinfo serves port 8436 the row reads "oppo-dv-mkv" and is read-only (this patch's never starts then) | `vidinfo.off` | at once for the patch's own vidinfo (oppo-dv-mkv's is never touched) |
| Automatic updates (*) | On / Off | `update.off` | at the next start |
| Check for updates (*) | Start | | at once (one try); shows the result of the last `update.log` line: "Up to date (1.2)", "Updated (1.3)", "No answer", "Failed" |
| Restart the patch | Start | | at once: channels 3-8 applied again, the patch's vidinfo restarted; "Done" or "Failed" |
| Patch version | | `version` | |
| USB DAC firmware | "USB-xxxx", asked from the driver as OPPO's own firmware page does (3.x: multichannel) | | |
| Update server (*) | host:port; "OPPO Music Server" when `app=music` | `server.conf` | |

(*) Only when the patch has a server to update from (`server.conf`).

Switching to the USB DAC input from the menu is planned once OPPO USB Music has an endpoint for it.

## Where it goes in Setup

- **Setup as OPPO made it** (no Extras): the row goes before *Exit*, and Setup shows 8 rows, as oppo-dv-mkv's
  Extras page makes it.
- **With oppo-dv-mkv's Extras page**: the row goes after *Extras*, in *Exit*'s place; *Exit* is pushed below the
  8 visible rows and cannot be reached (OPPO's own key handling wraps after the 8th row). Setup is left with the
  Return, Setup or Home key, as from any page. The category box and the rest of the layout stay as Extras made
  them.

Extras's own code only loads into a Setup nobody changed, so the menu always loads **after** it: it waits until
Extras is on (or failed), until this start's `dvmkv.log` says the Extras step is done, or until `dvmkv.sh` no longer
runs (at most until 240 s of uptime).

## What it changes in the player's memory

All of it is in the running player program only, and every place is checked against the program first
(`omenu.sh`: 44 fingerprints of the program file, the same RU 65-0131 program family as oppo-dv-mkv's).

| Where | What |
|---|---|
| `0x1b0ec00` (172 bytes) | the loader stub, in the unused end of the program's `.bss` page (`.bss` ends at `0x1b0ebd0`; nothing in the program points past it) |
| GOT slot of `nanosleep` (`0x11d8b44`) | points at the stub only while `omenu.sh` has a request pending (twice per start), then put back. `nanosleep` is called only by `x_thread_delay`, from ~1100 places in many threads |
| `0x1b40000` (64 KiB) | mapped by the stub (`mmap` without `MAP_FIXED`: it never replaces anything; any other address is undone and refused); the menu's code and data |
| Setup's app record, +0xd0 | Setup's message handler: ours, which hands every other message on to the one that was there (OPPO's, or Extras's) |
| menu callback registry | the page's callbacks (menu ids `0x300`..`0x308`); the category list's select / highlight / focus callbacks replaced by ours, which call the previous ones for every other row |
| Setup's category list | one row inserted (rows are never taken out again) |
| without Extras only | what Extras itself does: OPPO's UP/DOWN wrap limits (`0x3f2b2`, `0x3f8ea`) and box reset (`0x840516`) one row further, the list's 8-row window, the category box one row taller, the key hints 56 px lower |
| with Extras only | the list's window set to rows 0..7 again after the insert, and one line widget (the line under the category for row 7, a copy of OPPO's row-6 line) |

None of oppo-dv-mkv's places is used: not its `usleep` hook, not its stubs in the jailbreak's `.text1`
(`0x1c03a00`, `0x1c06000`.., `0x1c07800`, `0x1c07b00`, `0x1c07c00`), not its regions from `0x1b80000` up.

## How it is loaded

At every start the patch's boot script (`dac71.sh`, started by the boot wrapper) runs `omenu.sh on` in the
background after channels 3-8 and vidinfo, unless `menu.off` is there:

1. wait for the player program and its Setup menu, then for Extras (above);
2. write the loader stub, point the `nanosleep` slot at it, have it map the 64 KiB region, write `omenu.bin`;
3. have it run the menu's init: it only puts its message handler in Setup's record and sends Setup a message;
4. in Setup's own thread (as all widget work must be): pick the mode, register the callbacks, insert the row.

Then `dac71.sh` starts the menu's **helper** (`sh dac71.sh watch`): the menu writes what has to happen at once as
small request files (`/tmp/oppo-dac71/req.NNNNNN`, one word each: `status`, `mch`, `vidinfo`, `update`,
`restart`); the helper runs them and writes `/tmp/oppo-dac71/menu.status`, which the page shows (it is read again
when the page is entered and at each move on it). Its log: `/tmp/oppo-dac71/helper.log`.

## Switching it off

- `sh /mnt/ubi_boot/oppo-dac71/omenu.sh off` (or an empty file `/mnt/ubi_boot/oppo-dac71/menu.off`): no row from
  the next start on. The row in memory stays until then. `sh omenu.sh on` loads it again and removes `menu.off`.
- Removing the patch (the USB stick with `UNINSTALL`) removes all its files; the row goes at the next start.

**Fail-safe:** `menu.pending` counts the starts that loaded the menu and did not reach 150 s after it. At 2, the
menu is skipped for one start (`menu.log` says so) and the count starts again. A crash that happens later (when Setup
is used) is not caught by it: switch the menu off as above. Note that oppo-dv-mkv's own wrapper switches its patches
off when the player dies within 120 s of a start, whatever the cause.

## Logs and checks

`/mnt/ubi_boot/oppo-dac71/last.log` (the start), `menu.log` (the menu's loading), `/tmp/oppo-dac71/helper.log`;
`sh omenu.sh status` (`status 2` = on, `mode 1` without Extras / `mode 2` after it, `row`, request and setting
counters); `player/omenu/session-check.sh` prints all of it and reads nothing else (it writes nothing).

## Build and tests

    cd player/omenu && ZIG=<zig 0.14.1>/zig sh build.sh

Zig 0.14.1 (clang 19, LLD 19.1.7) from ziglang.org, `zig-x86_64-linux-0.14.1.tar.xz`, SHA-256
`24aeeec8af16c381934a6cd7d95c807a8cb2cf7df9fa40d359aa884195c4716c`, minisign key
`RWSGOq2NVecA2UPNdBUZykf1CCb147pkmdtYxgb3Ti+JO/wCYvhbAb/U`. The build is reproducible; it prints the md5 of
`omload.bin` and `omenu.bin` (committed in `player/AutoScript/oppo-dac71/`), then builds and runs the host tests
(`test_host.c`: settings files, requests, status parsing, every text in every language, the rows a page has, the
mode decision with the values read on a UDP-205). `fp.py make|check <program>` writes or checks `omenu.sh`'s
fingerprints (run it with `python3 -I`: the program file is not ours).

Checked so far, without changing anything on a player:
- all 44 fingerprints against the RU 65-0131 jailbreak program and against the program running on a UDP-205
  (jb_overlay's copy, the same file), and every value the menu relies on before it acts (the `nanosleep` slot,
  the free `.bss` tail and region, Setup's record, Extras's header, the list's window, the free menu ids);
- `omenu.sh on` against a simulated player (both modes, the refusals: place in use, `mmap` elsewhere, an unknown
  program), the Extras wait, the helper's requests, and install / update / uninstall on a fake `/mnt/ubi_boot`.

Not tried yet: anything on a player (the first test is done with someone at the TV).

## Credits

`player/omenu` is derived from oppo-dv-mkv's Setup > Extras page (`src/setupmenu`, v2.4.3) by Vitor DallAcqua
(fandangos), MIT licence (`player/omenu/LICENSE-oppo-dv-mkv`).
