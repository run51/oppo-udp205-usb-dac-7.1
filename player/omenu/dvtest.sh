#!/bin/sh
# Host test of the boot message's shell side: the patch helper's wait for oppo-dv-mkv's own boot message before ours
# (dac71.sh dvwait: a fake /proc with oppo-dv-mkv's dvmkv.sh, its bootmsg.sh show and its last step's "sleep 90"), and
# omenu.sh bootmsg against the menu's header in a fake player memory. sh dvtest.sh (player/omenu).
set -e
cd "$(dirname "$0")"
T=$(mktemp -d /tmp/omenu-dvtest-XXXXXX)
mkdir -p $T/dv $T/proc
cp ../AutoScript/oppo-dac71/dac71.sh $T/
fail=0; ok(){ if eval "$1"; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi; }
proc(){ mkdir -p $T/proc/$1; printf "$2" > $T/proc/$1/cmdline; echo "PPid:	${3:-1}" > $T/proc/$1/status; }
# (the limit above any host's uptime: 100000 s failed on a host up 37 h)
run(){ DAC71_DV=$T/dv DAC71_PROC=$T/proc DAC71_DVSTEP=0.1 DAC71_BM_LIMIT=999999999 sh $T/dac71.sh dvwait > $T/out 2>&1; }
# no oppo-dv-mkv: at once
run; ok "[ ! -s $T/out ]" "oppo-dv-mkv not installed: no wait"
touch $T/dv/dvmkv.sh
# installed, not running (done, or not started): after 3 checks, no message seen
run; ok "grep -qx \"oppo-dv-mkv's message none\" $T/out" "dvmkv.sh not running: no message, going on"
# running, not at its last step yet: waits; at its last step with its message on: waits; message over: goes on
proc 200 'sh\0/mnt/ubi_boot/oppo-dv-mkv/dvmkv.sh\0'
proc 210 'grep\0-l\0oppo-dv-mkv/dvmkv[.]sh\0'
proc 211 'sleep\0001\0' 200
( run; touch $T/done ) & B=$!
sleep 1; ok "[ ! -f $T/done ]" "dvmkv.sh before its last step: waiting"
proc 201 'sleep\00090\0' 200
proc 202 'sh\0/mnt/ubi_boot/oppo-dv-mkv/bootmsg.sh\0show\0OPPO-DV-MKV v2.4.3-beta\\nby ...\00010000\0' 200
rm -rf $T/proc/211
sleep 1; ok "[ ! -f $T/done ]" "its boot message on: waiting"
rm -rf $T/proc/202
n=0; while [ ! -f $T/done ] && [ $n -lt 30 ]; do sleep 0.1; n=$((n + 1)); done
ok "[ -f $T/done ] && grep -qx \"oppo-dv-mkv's message over\" $T/out" "its message over: going on ($(cat $T/out))"
wait $B 2>/dev/null || true
# a "sleep 90" of another process does not count; bigmsg.sh show waits too
rm -rf $T/proc/201; proc 220 'sleep\00090\0' 1; proc 221 'sh\0/tmp/oppo-dv-mkv-msg/bigmsg.sh\0show\0X\0' 1
rm -f $T/done; ( run; touch $T/done ) & B=$!
sleep 1; ok "[ ! -f $T/done ]" "someone else's sleep 90: still waiting"
proc 201 'sleep\00090\0' 200
sleep 1; ok "[ ! -f $T/done ]" "bigmsg.sh show on: waiting"
rm -rf $T/proc/221
n=0; while [ ! -f $T/done ] && [ $n -lt 30 ]; do sleep 0.1; n=$((n + 1)); done
ok "[ -f $T/done ]" "bigmsg.sh over: going on"
wait $B 2>/dev/null || true
# the uptime limit
rm -rf $T/proc/201
DAC71_DV=$T/dv DAC71_PROC=$T/proc DAC71_DVSTEP=0.1 DAC71_BM_LIMIT=0 sh $T/dac71.sh dvwait > $T/out 2>&1
ok "grep -q 'still busy at 0 s' $T/out" "the uptime limit"
# omenu.sh bootmsg: the request word only when the loaded menu's boot message is armed (header +312 = 1)
mkdir -p $T/p/99; truncate -s $((0x1b40000)) $T/p/99/mem; cat ../AutoScript/oppo-dac71/omenu.bin >> $T/p/99/mem
w32(){ printf "\\$(printf %03o $2)\\000\\000\\000" | dd of=$T/p/99/mem bs=1 seek=$((0x1b40000 + $1)) conv=notrunc 2>/dev/null; }
r32(){ hexdump -s $((0x1b40000 + $1)) -n 4 -e '1/4 "%u"' $T/p/99/mem; }
bm(){ OMENU_PROC=$T/p OMENU_PID=99 sh ../AutoScript/oppo-dac71/omenu.sh bootmsg; }
ok "[ \$(r32 4) -ge 10 ] && [ \$(r32 312) = 0 ]" "omenu.bin: header version 10 or later, boot message off until armed"
ok "[ \$(r32 4) = 30 ] && [ \$(r32 332) = 0 ] && [ \$(r32 408) = 0 ] && [ \$(r32 456) = 0 ] && [ \$(r32 496) = 0 ] && [ \$(r32 500) = 0 ] && [ \$(r32 508) = 0 ] && [ \$(r32 512) = 0 ] && [ \$(r32 540) = 0 ] && [ \$(r32 544) = 0 ] && [ \$(r32 568) = 0 ] && [ \$(r32 572) = 0 ] && [ \$(r32 740) = 0 ] && [ \$(r32 744) = 0 ] && [ \$(r32 756) = 0 ] && [ \$(r32 760) = 0 ] && [ \$(r32 792) = 0 ] && [ \$(r32 796) = 0 ] && [ \$(r32 800) = 0 ] && [ \$(r32 804) = 0 ] && [ \$(r32 816) = 0 ] && [ \$(r32 820) = 0 ] && [ \$(r32 832) = 0 ] && [ \$(r32 836) = 0 ] && [ \$(r32 840) = 0 ] && [ \$(r32 1160) = 0 ] && [ \$(r32 1164) = 0 ] && [ \$(r32 1168) = 0 ] && [ \$(r32 1172) = 0 ] && [ \$(r32 1176) = 0 ] && [ \$(r32 1180) = 0 ] && [ \$(r32 1184) = 0 ] && [ \$(r32 1188) = 0 ] && [ \$(r32 1196) = 0 ] && [ \$(r32 1200) = 0 ] && [ \$(r32 1204) = 0 ] && [ \$(r32 1208) = 0 ] && [ \$(r32 1224) = 0 ] && [ \$(r32 1236) = 0 ] && [ \$(r32 1252) = 0 ] && [ \$(r32 1256) = 0 ] && [ \$(r32 1260) = 0 ] && [ \$(r32 1264) = 0 ] && [ \$(r32 1356) = 0 ]" "omenu.bin: header version 30, OMUSIC (+332), stock now-playing (+408), the page's host (+456..+496), the switch under it (+500..+508), the reopen watch (+512..+540), the spectrum test (+544..+568) its slow ticks (+572..+740), the saver woken (+744..+756), the spectrum's real levels (+760..+792), Home / SETUPs eaten (+796..+800), the saver hold (+804..+816), the spectrum's styles (+820..+832), the wake's snapshots (+836..+1163), the spectrum's repaint (+1164), bars and colours (+1168..+1172), widget calls (+1176), segments (+1180), the Emby tile and the page's source (+1184..+1200), back to the Emby page after a film (+1204..+1252), its transitions (+1256..+1359) off"
ok "! bm >/dev/null && [ \$(r32 316) = 0 ]" "bootmsg: refused while off"
w32 312 1; ok "bm | grep -q asked && [ \$(r32 316) = 1 ]" "bootmsg: armed -> the request word set"
w32 316 0; w32 312 4; ok "bm | grep -q 'already asked (state 4)' && [ \$(r32 316) = 0 ]" "bootmsg: over -> nothing written"
[ $fail = 0 ] && echo "dvtest: passed" || echo "dvtest: FAILED ($T)"
[ $fail = 0 ] && rm -rf $T
exit $fail
