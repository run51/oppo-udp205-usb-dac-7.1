#!/bin/sh
# OPPO UDP-205 USB DAC 7.1 player patch - USB installer. Run by the player at start-up through AutoScript.TSS (USB stick
# in the rear port, folder AutoScript at its root), on a jailbroken UDP-205.
# Installs (or, if AutoScript/UNINSTALL exists, removes) the patch that gives channels 3-8 of the 7.1 DAC their volume
# on the USB DAC input, which OPPO's driver mutes. It acts only with the multichannel XMOS firmware (version 3.x).
#   /mnt/ubi_boot/oppo-dac71/   mchfix.sh (the patch), dac71.sh (applies it at every start), bdpprog (boot wrapper),
#                               vidinfo (what the USB receiver and the DAC are given, port 8436; started by dac71.sh),
#                               update.sh (asks OPPO USB Music for a newer patch at every start, when server.conf
#                               names it: the USB stick the app prepares has it), version, bdpprog.next (what the
#                               wrapper displaced, if anything), last.log, update.log
# Boot hook, without ever blocking the player: the wrapper goes where the jailbreak's launcher (or oppo-dv-mkv's
# wrapper) runs the next program, and runs that program after starting the patch in the background:
#   - oppo-dv-mkv installed: in /mnt/ubi_boot/bdpprog.prev (oppo-dv-mkv's wrapper runs it; its updates keep it);
#   - otherwise: in /mnt/ubi_boot/bdpprog (the jb_overlay boot script, if any, moves to oppo-dac71/bdpprog.next).
# Result: oppo-dac71-result.txt at the root of the USB stick; details: oppo-dac71.log.
VERSION=1.1
S=${DAC71_SRC:-/mnt/sda1/AutoScript}
L=${DAC71_LOG:-/mnt/sda1/oppo-dac71.log}
R=${DAC71_RESULT:-/mnt/sda1/oppo-dac71-result.txt}
U=${DAC71_UBI:-/mnt/ubi_boot}
LAUNCHER=${DAC71_LAUNCHER:-/usr/local/bin/bdpprog}
MCHFIX=${DAC71_MCHFIX:-sh $S/oppo-dac71/mchfix.sh}
D=$U/oppo-dac71
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
exec >>$L 2>&1
mkdir ${DAC71_LOCK:-/tmp/oppo-dac71.lock} 2>/dev/null || { echo "=== installer already run during this start"; exit 0; }
echo "=== OPPO UDP-205 USB DAC 7.1 player patch $VERSION, $(date)"
result(){ echo "OPPO UDP-205 USB DAC 7.1 player patch $VERSION: $*" > $R; echo "$*"; sync; }
fail(){ result "NOT INSTALLED - $*. Nothing was changed."; exit 1; }
wrap(){ grep -q "oppo-dac71 boot wrapper" "$1" 2>/dev/null; }
dvmkv(){ grep -q "oppo-dv-mkv boot wrapper" "$1" 2>/dev/null; }
put(){ cp "$1" "$2.tmp" && chmod 755 "$2.tmp" && sync && mv "$2.tmp" "$2" && sync; }   # atomic replace

grep -q "/mnt/ubi_boot/bdpprog" $LAUNCHER 2>/dev/null || fail "this player is not jailbroken (its launcher does not start /mnt/ubi_boot/bdpprog)"

if [ -e $S/UNINSTALL ]; then
  [ -f $D/mchfix.sh ] && echo "patch: $(sh $D/mchfix.sh off)"
  for p in $(ps | grep "[o]ppo-dac71/vidinfo" | sed "s/^ *//; s/ .*//"); do kill $p && echo "vidinfo stopped"; done
  for slot in $U/bdpprog $U/bdpprog.prev; do
    wrap $slot || continue
    if [ -x $D/bdpprog.next ]; then put $D/bdpprog.next $slot && echo "$slot given back"; else rm -f $slot && echo "$slot removed"; fi
  done
  wrap $U/bdpprog || wrap $U/bdpprog.prev || { rm -rf $D; sync; }
  result "REMOVED. Remove the USB stick."
  exit 0
fi

C=$($MCHFIX check 2>&1)
echo "player check: $C"
case "$C" in compatible*) ;; *) fail "player firmware not supported ($C); the patch needs OPPO's last UDP-205 firmware (65-0131)";; esac

# files first, the boot hook last
mkdir -p $D || fail "cannot create $D"
for f in mchfix.sh dac71.sh bdpprog vidinfo update.sh; do put $S/oppo-dac71/$f $D/$f || fail "cannot write $D/$f"; done
# the OPPO USB Music server it updates from (written by the app: its USB stick, or its install over the network)
if [ -f $S/oppo-dac71/server.conf ]; then cp $S/oppo-dac71/server.conf $D/server.conf.tmp && mv $D/server.conf.tmp $D/server.conf && echo "updates from: $(sed -n 's/^SERVER=//p' $D/server.conf)"; fi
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
echo "patch now: $(sh $D/mchfix.sh on 2>&1)"
if ps | grep -q "[v]idinfo serve"; then echo "vidinfo: one already runs (oppo-dv-mkv's), left alone"
elif [ ! -e $D/vidinfo.off ]; then $D/vidinfo serve -p 8436 </dev/null >/tmp/vidinfo-dac71.log 2>&1 & echo "vidinfo: started now (port 8436)"; fi
result "INSTALLED ($HOW). Channels 3-8 are on now and at every start. Remove the USB stick."
