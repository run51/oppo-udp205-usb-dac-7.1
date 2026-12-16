#!/bin/sh
# OPPO UDP-205 USB DAC 7.1 player patch - USB installer. Run by the player at start-up through AutoScript.TSS (USB stick
# in the rear port, folder AutoScript at its root), on a jailbroken UDP-205 (or UDP-203: see below).
# Installs (or, if AutoScript/UNINSTALL exists, removes) the patch that gives channels 3-8 of the 7.1 DAC their volume
# on the USB DAC input, which OPPO's driver mutes. It acts only with the multichannel XMOS firmware (version 3.x).
#   /mnt/ubi_boot/oppo-dac71/   mchfix.sh (the patch), dac71.sh (applies it at every start), bdpprog (boot wrapper),
#                               vidinfo (what the USB receiver and the DAC are given, port 8436; started by dac71.sh),
#                               update.sh (asks OPPO USB Music, or Emby.Oppo, for a newer patch at every start, when
#                               server.conf names it: the USB stick the app prepares has it), version, bdpprog.next
#                               (what the wrapper displaced, if anything), last.log, update.log;
#                               omenu.sh, omload.bin, omenu.bin (the patch's own row in the player's Setup menu, RAM
#                               only, loaded by dac71.sh from the next start; menu.log), tile.png (with app=music, the
#                               icon of its Home menu tile; tile-emby.png, the Emby tile's with emby.conf), and the
#                               flag files the menu or the user set: mch.off,
#                               vidinfo.off, update.off, menu.off, tile.off, bootmsg.off, omusic-app.on (menu.pending:
#                               its fail-safe count), stock-nowplaying (on-switch, absent by default: the player's own
#                               music page over the USB DAC input, under test; never created by this installer);
#                               menu.conf (app=music|dac|emby, from the app that installed the patch);
#                               emby.conf (EMBY=<Emby.Oppo's URL>, patch 1.7.0: the Home menu's Favourites tile
#                               becomes "Emby", tile-emby.png its icon; copied from a stick that carries it, else the
#                               installed one kept: no installer or update removes it, UNINSTALL does);
#                               dlna.sh, omdlna.bin, dlnaiso, LICENSE-oppo-dv-mkv (DLNA disc images: ISO files and
#                               BDMV / VIDEO_TS folders pushed over DLNA, e.g. by Emby.Oppo, play as discs; RAM only,
#                               loaded now and by dac71.sh at every start, whatever the app, unless dlna.off is there;
#                               dlna.log, dlna.pending: its fail-safe count; derived from oppo-dv-mkv, MIT). With
#                               oppo-dv-mkv's own DLNA Disc Images on, ours replaces its hook (the same, plus Seek and
#                               Stop from the control point); its options and files are left as they are
# app=emby (Emby.Oppo's USB stick, or its install over SSH): vidinfo alone, kept up to date from the Emby server named
# in server.conf. menu.off and mch.off are set (the stick carries them next to server.conf; app=emby implies them):
# no Setup row, no Home tile, nothing on channels 3-8, so nothing changes on the player's screen or sound (DLNA disc
# images are on: they act only on what Emby.Oppo pushes). Such a
# source never goes over a patch another app installed (menu.conf not app=emby): that one already runs vidinfo and
# keeps its own updates, it is left as it is. An app's install over an app=emby patch gives back the menu and
# channels 3-8 (the menu.off and mch.off that app=emby set are removed). app=emby with emby.conf (on the stick or
# installed): menu.off is not set (and the one app=emby set is removed), for the Emby tile and its TV page; mch.off is.
# Boot hook, without ever blocking the player: the wrapper goes where the jailbreak's launcher (or oppo-dv-mkv's
# wrapper) runs the next program, and runs that program after starting the patch in the background:
#   - oppo-dv-mkv installed: in /mnt/ubi_boot/bdpprog.prev (oppo-dv-mkv's wrapper runs it; its updates keep it);
#   - otherwise: in /mnt/ubi_boot/bdpprog (the jb_overlay boot script, if any, moves to oppo-dac71/bdpprog.next).
# Result: oppo-dac71-result.txt at the root of the USB stick; details: oppo-dac71.log.
# UDP-203 (unpublished, untried on one): the same firmware, program and driver as the UDP-205 (one "UDP20X" firmware,
# one jailbreak; the model is a byte of the front panel's MCU), without the 7.1 board's ES9038PRO nor the XMOS USB
# receiver. model.sh tells them apart (g_model 0x1342db8 in the player program, else the driver's own copy). On a
# UDP-203, or when the model is not found (unknown: nothing of the UDP-205's own), the player is accepted on the
# program's fingerprints (omenu.sh check or dlna.sh check) instead of mchfix.sh check, every file is installed (one
# package for both) but mchfix.sh is never applied (dac71.sh and the Setup menu do the same); vidinfo, updates, the
# Setup row and DLNA disc images as on a UDP-205. On a UDP-205 nothing changes. model.force next to server.conf (203
# or 205) overrides the detection (kept in /mnt/ubi_boot/oppo-dac71).
# 1.5.3: an unpublished test build (1.5.1, OMUSIC with omusic-app.on, stock now-playing with stock-nowplaying; neither
# without its flag file), numbered above 1.5.1 so that update.sh does not replace it with the published one (1.5.3:
# the stock now-playing hook finds the playback app's thread argument copy by the firmware's pointers; 1.5.4: OMUSIC's
# checks of app_mngr's handles; 1.5.5, unpublished test build too: OMUSIC shows the TV page itself, in its own thread)
# 1.5.6, unpublished test build too: no USB input screen when a track starts from OMUSIC's page (banner hidden, back at once)
# 1.5.7, unpublished test build too: OMUSIC's page closed, a playback from the phone: the helper asks the server for its
# "reopen" itself (GET /api/tv/reopen every second), so the server's SETUP opens OMUSIC, not Setup's own menu
# 1.5.8, unpublished test build too: that "reopen" also opens OMUSIC when it was not opened since boot (its first start)
# 1.5.9, unpublished test build too: that "reopen" acts by itself (no SETUP key, no Setup flash): OMUSIC over the USB
# input's screen as soon as the helper (polling every 0.5 s) sets the flag
# 1.5.10, unpublished test build too: with the flag file spectrum-test.on, the scene's "spectrum" box of OMUSIC's
# page shows fake level bars at 25 frames a second (look and repaint test; no data feed yet). update.sh reads it as 1.5.10
# 1.5.11, unpublished test build too: with that flag, the clock's second repaints only its texts and bar (the
# whole page before: a stutter every second or two), and the page's ticks are timed by phase (status: slow ... ring)
# 1.5.12, unpublished test build too: a playback started while the player's screen saver is on screen (the
# server's "reopen" for it) brings OMUSIC back over the saver, as a key would
# 1.5.13, unpublished test build too: the spectrum test's bars show the levels OPPO USB Music sends by UDP (port
# 47281; the fake pattern with spectrum-fake.on)
# 1.5.14, unpublished test build too: "reopen" also opens OMUSIC over the Home menu on the USB input (no SETUP
# key needed in any idle case) and every SETUP key within 6 s of it is eaten; the helper's reopen request says ?v=1514
# 1.5.15, unpublished test build too: no screen saver while a track plays in OMUSIC's page (the firmware's own
# hold-off, as for Roon); it comes as before when paused or stopped (saver-hold.off: never held)
# 1.5.16, unpublished test build too: the spectrum line's style field: 1 / 2 the segmented "LED meter" bars
# behind the page (over its background image only), 0 the thin bars as before
# 1.5.17, unpublished test build too: a playback's "reopen" over the screen saver makes the saver pause itself
# as a key does (it stayed on screen, sweeping, with OMUSIC resumed under it)
# 1.5.18, unpublished test build too: the saver woken by its own key path (its sweep's timer stopped and 100 ms
# before its pause message, as a key does); the wake's snapshots in omenu.sh status (apps on top, AM stack, results)
# 1.5.19, unpublished test build too: the spectrum's frames repaint only the rows that changed (the moved
# bars' columns), not the box's height
# 1.5.20, unpublished test build too: spectrum style 3 (mirrored), the mock-up's thick segments and peak lines
# for styles 1..3, a new colour per scene applied without rebuilding
# 1.5.21, unpublished test build too: spectrum styles 1..3 take 4..48 bars (thinner bars), one icon pool of
# 4 x 48 for the lower half and style 1's tracks, the frames' widget calls counted
# 1.5.22, unpublished test build too: spectrum styles 1..3 take an optional segment pitch from the scene (4..20
# px: thinner slices, the gap and slice scaled with it)
# 1.6.0: DLNA disc images (dlna.sh, omdlna.bin, dlnaiso: ISO files, BDMV / VIDEO_TS folders and the reduced disc
# pushed over DLNA play as discs, with Seek, Stop and disc replacement; oppo-dv-mkv's own hook taken over when on)
# 1.7.0: the Home menu's Emby tile in place of Favourites when emby.conf is there (written by Emby.Oppo's patch
# install; its TV page), back to that page after a film started from it; UDP-203 support (model.sh: no channels
# 3-8 nor XMOS rows there, the program's fingerprints as the gate)
VERSION=1.7.0
S=${DAC71_SRC:-/mnt/sda1/AutoScript}
L=${DAC71_LOG:-/mnt/sda1/oppo-dac71.log}
R=${DAC71_RESULT:-/mnt/sda1/oppo-dac71-result.txt}
U=${DAC71_UBI:-/mnt/ubi_boot}
LAUNCHER=${DAC71_LAUNCHER:-/usr/local/bin/bdpprog}
MCHFIX=${DAC71_MCHFIX:-sh $S/oppo-dac71/mchfix.sh}
MODELSH=${DAC71_MODEL:-sh $S/oppo-dac71/model.sh}; OMENUCHK=${DAC71_OMENUCHK:-sh $S/oppo-dac71/omenu.sh check}
DLNACHK=${DAC71_DLNACHK:-sh $S/oppo-dac71/dlna.sh check}
D=$U/oppo-dac71
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
exec >>$L 2>&1
mkdir ${DAC71_LOCK:-/tmp/oppo-dac71.lock} 2>/dev/null || { echo "=== installer already run during this start"; exit 0; }
# the model (model.sh: 203, 205 or unknown; a forced one on the stick first, else the installed one's)
[ -f $S/oppo-dac71/model.force ] && export MODEL_FORCE=$S/oppo-dac71/model.force || export MODEL_FORCE=$D/model.force
if [ -e $S/UNINSTALL ]; then MS=$($MODELSH 2>&1 | sed -n 1p); else MS=$($MODELSH wait 60 2>&1 | sed -n 1p); fi
MODEL=${MS%% *}; case "$MODEL" in 203|205) ;; *) MODEL=unknown;; esac
case $MODEL in 205) NAME="OPPO UDP-205 USB DAC 7.1 player patch";; 203) NAME="OPPO UDP-203 player patch";;
  *) NAME="OPPO UDP-203/205 player patch";; esac
echo "=== $NAME $VERSION, $(date)"
echo "model: ${MS:-unknown (no model.sh)}"
result(){ echo "$NAME $VERSION: $*" > $R; echo "$*"; sync; }
fail(){ result "NOT INSTALLED - $*. Nothing was changed."; exit 1; }
wrap(){ grep -q "oppo-dac71 boot wrapper" "$1" 2>/dev/null; }
dvmkv(){ grep -q "oppo-dv-mkv boot wrapper" "$1" 2>/dev/null; }
put(){ cp "$1" "$2.tmp" && chmod 755 "$2.tmp" && sync && mv "$2.tmp" "$2" && sync; }   # atomic replace
# processes whose command line starts with $1 (a pattern; arguments separated by spaces); $2: a word in it, to grep.
# The player's ps (procps 3.2.8) shows no arguments: /proc is read. Anchored: a shell that names them is not them.
pids(){ for f in $(grep -l "$2" /proc/[0-9]*/cmdline 2>/dev/null); do
  c=$( { tr '\0' ' ' < $f; } 2>/dev/null); case "$c" in $1*) p=${f#/proc/}; echo ${p%/cmdline};; esac; done; }

grep -q "/mnt/ubi_boot/bdpprog" $LAUNCHER 2>/dev/null || fail "this player is not jailbroken (its launcher does not start /mnt/ubi_boot/bdpprog)"

# the app of this source (menu.conf next to server.conf; an update brings the installed one) and of the patch in place
app(){ sed -n 's/^app=//p' "$1" 2>/dev/null | sed -n '$p' | tr -cd 'a-z'; }
SRCAPP=$(app $S/oppo-dac71/menu.conf); HAVEAPP=$(app $D/menu.conf)
if [ "$SRCAPP" = emby ] && [ ! -e $S/UNINSTALL ] && [ -f $D/version ] && [ "$HAVEAPP" != emby ]; then
  echo "patch $(cat $D/version) in place (menu.conf: app=${HAVEAPP:-none}, updates from: $(sed -n 's/^SERVER=//p' $D/server.conf 2>/dev/null)), left alone"
  result "ALREADY THERE - this player has the patch $(cat $D/version) from another app, with vidinfo; it keeps its own updates. Nothing was changed. Remove the USB stick."
  exit 0
fi

if [ -e $S/UNINSTALL ]; then
  [ -f $D/mchfix.sh ] && echo "patch: $(sh $D/mchfix.sh off)"
  for p in $(pids "$D/vidinfo serve " vidinfo); do kill $p && echo "vidinfo stopped"; done
  [ -f $D/dlna.sh ] && echo "DLNA disc images: $(sh $D/dlna.sh stop 2>&1 | tr '\n' ' ')"   # the sites back (oppo-dv-mkv's hook back, if on)
  for p in $(pids "sh $D/dac71.sh watch" dac71); do kill $p && echo "menu helper stopped"; done
  rm -rf ${DAC71_RUN:-/tmp/oppo-dac71}
  for slot in $U/bdpprog $U/bdpprog.prev; do
    wrap $slot || continue
    if [ -x $D/bdpprog.next ]; then put $D/bdpprog.next $slot && echo "$slot given back"; else rm -f $slot && echo "$slot removed"; fi
  done
  rm -f $D/emby.conf                           # the Emby tile's option (Favourites back at the next start)
  wrap $U/bdpprog || wrap $U/bdpprog.prev || { rm -rf $D; sync; }
  result "REMOVED. The patch's row in the Setup menu goes at the next start. Remove the USB stick."
  exit 0
fi

if [ $MODEL = 205 ]; then
  C=$($MCHFIX check 2>&1)
  echo "player check: $C"
  case "$C" in compatible*) ;; *) fail "player firmware not supported ($C); the patch needs OPPO's last UDP-205 firmware (65-0131)";; esac
else
  # UDP-203 or unknown: the player program, by its fingerprints (the Setup row's, else the DLNA hook's), not the
  # UDP-205's audio driver
  if C=$($OMENUCHK 2>&1); then echo "player check: menu: $C"
  elif C2=$($DLNACHK 2>&1); then echo "player check: menu: $C; DLNA disc images: $C2"
  else fail "player firmware not supported (menu: $C; DLNA disc images: $C2); the patch needs OPPO's last firmware (65-0131), jailbroken"; fi
fi

# files first, the boot hook last
mkdir -p $D || fail "cannot create $D"
for f in mchfix.sh dac71.sh bdpprog vidinfo update.sh omenu.sh omload.bin omenu.bin tile.png tile-emby.png dlna.sh omdlna.bin dlnaiso LICENSE-oppo-dv-mkv model.sh; do put $S/oppo-dac71/$f $D/$f || fail "cannot write $D/$f"; done
[ -f $S/oppo-dac71/model.force ] && cp $S/oppo-dac71/model.force $D/model.force && echo "model forced: $(tr -cd '0-9' < $D/model.force)"
# the server it updates from, OPPO USB Music or Emby.Oppo (written by the app: its USB stick, or its install over SSH)
if [ -f $S/oppo-dac71/server.conf ]; then cp $S/oppo-dac71/server.conf $D/server.conf.tmp && mv $D/server.conf.tmp $D/server.conf && echo "updates from: $(sed -n 's/^SERVER=//p' $D/server.conf)"; fi
# which app installed the patch (app=music: OPPO USB Music, app=dac: OPPO DAC 7.1), for the Setup menu's name: written
# by that app next to server.conf; an update keeps the one installed (update.sh copies it into the new patch)
if [ -f $S/oppo-dac71/menu.conf ]; then cp $S/oppo-dac71/menu.conf $D/menu.conf.tmp && mv $D/menu.conf.tmp $D/menu.conf && echo "menu: $(tr '\n' ' ' < $D/menu.conf)"; fi
# the Emby tile's option (the Favourites tile becomes "Emby"): from the stick when it carries one, else the installed
# one stays (an update keeps it: update.sh)
if [ -f $S/oppo-dac71/emby.conf ]; then cp $S/oppo-dac71/emby.conf $D/emby.conf.tmp && mv $D/emby.conf.tmp $D/emby.conf; fi
[ -f $D/emby.conf ] && echo "emby: $(sed -n 's/^EMBY=//p' $D/emby.conf | sed -n '$p' | tr -cd '\41-\176')"
# flag files next to server.conf (menu.off, mch.off: Emby.Oppo's stick) are set; app=emby always sets these two (but
# menu.off with emby.conf: the Emby tile needs the menu), and an app taking over from app=emby removes them (the user's
# own choices in the Setup menu otherwise stay as they are)
[ "$HAVEAPP" = emby ] && [ -n "$SRCAPP" ] && [ "$SRCAPP" != emby ] && { rm -f $D/menu.off $D/mch.off; echo "app=emby before: menu and channels 3-8 back"; }
EMBYMENU=; [ "$SRCAPP" = emby ] && [ -f $D/emby.conf ] && EMBYMENU=1
[ -n "$EMBYMENU" ] && [ -e $D/menu.off ] && rm -f $D/menu.off && echo "app=emby with emby.conf: menu.off removed"
for f in menu.off mch.off; do
  [ $f = menu.off ] && [ -n "$EMBYMENU" ] && continue
  if [ -e $S/oppo-dac71/$f ] || [ "$SRCAPP" = emby ]; then : > $D/$f && echo "flag: $f"; fi
done
[ -e $S/oppo-dac71/dlna.off ] && : > $D/dlna.off && echo "flag: dlna.off"   # only when a stick carries it (tests)
echo $VERSION >$D/version
rm -f $D/disable
if wrap $U/bdpprog || wrap $U/bdpprog.prev; then
  for slot in $U/bdpprog $U/bdpprog.prev; do wrap $slot && { put $D/bdpprog $slot || fail "cannot update $slot"; }; done
  HOW="boot hook already in place, updated"
elif dvmkv $U/bdpprog; then
  if [ -e $U/bdpprog.prev ]; then put $U/bdpprog.prev $D/bdpprog.next || fail "cannot save $U/bdpprog.prev"; fi
  put $D/bdpprog $U/bdpprog.prev || fail "cannot write $U/bdpprog.prev"
  HOW="hooked after oppo-dv-mkv (bdpprog.prev)"
else
  if [ -e $U/bdpprog ]; then put $U/bdpprog $D/bdpprog.next || fail "cannot save $U/bdpprog"; fi
  put $D/bdpprog $U/bdpprog || fail "cannot write $U/bdpprog"
  HOW="hooked in /mnt/ubi_boot/bdpprog$([ -e $D/bdpprog.next ] && echo ', the previous boot script chained')"
fi
echo "boot: $HOW"
if [ -n "$EMBYMENU" ]; then echo "patch now: not applied (app=emby with emby.conf: vidinfo and the Emby tile)"; CH="vidinfo and the Home menu's Emby tile (Favourites replaced), for Emby.Oppo: nothing changes on the sound; it updates itself from Emby at every start"
elif [ "$SRCAPP" = emby ]; then echo "patch now: not applied (app=emby: vidinfo only)"; CH="vidinfo only, for Emby.Oppo: nothing changes on the player's screen or sound; it updates itself from Emby at every start"
elif [ $MODEL = 203 ]; then echo "patch now: not applied (UDP-203: no 7.1 ES9038PRO, no USB DAC input)"; CH="UDP-203: vidinfo, updates, the Setup row and DLNA disc images; nothing changes on the sound"
elif [ $MODEL != 205 ]; then echo "patch now: not applied (model not found: $MS)"; CH="The player model was not found: channels 3-8 are not touched (model.force with 205 next to server.conf, on a UDP-205)"
elif [ -e $D/mch.off ]; then echo "patch now: off (mch.off, set in the player's Setup menu)"; CH="Channels 3-8 stay off (set in Setup > OPPO Music)"
else echo "patch now: $(sh $D/mchfix.sh on 2>&1)"; CH="Channels 3-8 are on now and at every start"; fi
if [ -n "$(pids "*/vidinfo serve " vidinfo)" ]; then echo "vidinfo: one already runs, left alone"
elif [ ! -e $D/vidinfo.off ]; then $D/vidinfo serve -p 8436 </dev/null >/tmp/vidinfo-dac71.log 2>&1 & echo "vidinfo: started now (port 8436)"; fi
# the patch's row in the Setup menu: loaded by dac71.sh from the next start (a menu loaded now stays as it is); its
# name: menu.conf's label, else OPPO Music (app=music, or not a UDP-205: as omenu.c) or USB DAC 7.1
label(){ l=$(sed -n 's/^label=//p' $D/menu.conf 2>/dev/null | sed -n '$p' | tr -cd '\40-\176')
  [ -n "$l" ] && { echo "$l"; return; }; { [ $MODEL != 205 ] || grep -q '^app=music' $D/menu.conf 2>/dev/null; } && echo "OPPO Music" || echo "USB DAC 7.1"; }
MENU=
if [ -e $D/menu.off ]; then echo "menu: off (menu.off)"
elif C=$(sh $D/omenu.sh check 2>&1); then echo "menu: $C, from the next start"; MENU=" Setup > $(label) from the next start."
  grep -q '^app=music' $D/menu.conf 2>/dev/null && [ ! -e $D/tile.off ] && { echo "menu: Home tile OPPO Music too"; MENU="$MENU Home menu tile OPPO Music too."; }
  grep -q '^EMBY=http://' $D/emby.conf 2>/dev/null && { echo "menu: Home tile Emby (Favourites replaced)"; MENU="$MENU Home menu tile Emby (in place of Favourites) too."; }
else echo "menu: $C"; fi
# DLNA disc images: loaded now in the background (it waits for oppo-dv-mkv's boot step and for a disc playing to end;
# its result in dlna.log), and by dac71.sh at every start
if [ -e $D/dlna.off ]; then echo "DLNA disc images: off (dlna.off)"
elif C=$(sh $D/dlna.sh check 2>&1); then echo "DLNA disc images: $C, loading now (dlna.log)"
  ( sh $D/dlna.sh start </dev/null > $D/dlna.log 2>&1 & )
else echo "DLNA disc images: $C"; fi
result "INSTALLED ($HOW). $CH.$MENU Remove the USB stick."
