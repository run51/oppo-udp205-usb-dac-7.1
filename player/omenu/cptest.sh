#!/bin/sh
# Host test of session-check.sh's way to an AEE app's thread argument copy (patch 1.5.3): aeecopy (by the firmware's
# pointers, as the patch's aee_copy_find), mapof and cpscan (the count of the playback app's copy pattern in a heap
# mapping), against a fake player memory file laid out as read on the player (1.5.2), moved to low addresses.
# sh cptest.sh (player/omenu).
set -e
cd "$(dirname "$0")"
T=$(mktemp -d /tmp/omenu-cptest-XXXXXX)
fail=0; ok(){ if eval "$1"; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi; }
M=$T/mem; MAPS=$T/maps
SC_LIB=1 . ./session-check.sh
# a 32-bit little-endian word at an address of the fake memory
put(){ printf "$(printf '\\%03o\\%03o\\%03o\\%03o' $(($2 & 255)) $(($2 >> 8 & 255)) $(($2 >> 16 & 255)) $(($2 >> 24 & 255)))" |
  dd of=$M bs=1 seek=$(($1)) conv=notrunc 2>/dev/null; }
H=$((0xb65c9)); O=$((0x12620)); R=$((0x126e0)); C=$((0x116d0)); Q=$((0x11850))
copy(){ put $(($1 - 4)) ${3:-0x3d}; put $1 0x8bdffd; put $(($1 + 4)) 0x8be261; put $(($1 + 8)) 0x8bd42d
  put $(($1 + 12)) 0x8bd2ed; put $(($1 + 16)) ${4:-0x8bd715}; put $(($1 + 20)) $2; put $(($1 + 24)) 0x1175c; put $(($1 + 28)) 0x114; }
fresh(){ rm -f $M; dd if=/dev/zero of=$M bs=4096 count=20 2>/dev/null   # 0x0 .. 0x14000
  put $((O + 4)) $H; put $((O + 0x10)) $Q; put $((O + 0x14)) $R
  put $((R + 0x74)) 0x6dd524; put $((R + 0x7c)) 0x10; put $((R + 0x80)) $O; put $((R + 0x84)) $H; put $((R + 0x88)) 0xb6aeb0
  put $((R + 0x8c)) $C; copy $C $Q; }
printf '00008000-00010000 r-xp 00000000 00:00 0\n00010000-00014000 rwxp 00000000 00:00 0\n' > $MAPS
scan(){ cpscan $((0x10000)) $((0x14000)) $Q | tr '\n' ' '; }
fresh
ok '[ "$(aeecopy $H $O)" = "$C $R" ]' "by pointers: the copy and the thread record"
ok '[ "$(mapof $O)" = "65536 81920 rwxp" ] && [ -z "$(mapof $((0x14000)))" ]' "the object's mapping, nothing past it"
ok '[ "$(scan)" = "116d0 " ]' "scan: one match, the copy"
copy $((0x13000)) $Q
ok '[ "$(scan)" = "116d0 13000 " ]' "scan: two matches"
fresh; copy $((0x13000)) $Q 0x41
ok '[ "$(scan)" = "116d0 " ]' "scan: a wrong chunk size word is not a match"
fresh; copy $((0x13000)) $((Q + 0x100))
ok '[ "$(scan)" = "116d0 " ]' "scan: another queue (cross-check) is not a match"
fresh; copy $((0x13000)) $Q 0x39 0x962f85
ok '[ "$(scan)" = "116d0 " ]' "scan: another handler is not a match"
fresh; put $((C + 16)) 0x1b44e3f
ok '[ "$(scan)" = "116d0 " ]' "scan: ours in the handler's place (hooked) is still the copy"
put $((C + 4)) 0
ok '[ -z "$(scan)" ]' "scan: zero matches (exit word changed)"
ok '[ "$(cpscan $((0x10000)) $((0x14000)) $((Q + 4)))" = "" ]' "scan: zero matches (no copy with that queue)"
fresh; put $((O + 4)) $((H + 1))
ok '[ "$(aeecopy $H $O)" = "- 1" ]' "by pointers: not that handle's object (step 1)"
fresh; put $((O + 0x14)) 0
ok '[ "$(aeecopy $H $O)" = "- 2" ]' "by pointers: no thread record (step 2)"
fresh; put $((R + 0x74)) 0x6dd525
ok '[ "$(aeecopy $H $O)" = "- 3" ]' "by pointers: not the AEE thread entry (step 3)"
fresh; put $((R + 0x88)) 0
ok '[ "$(aeecopy $H $O)" = "- 4" ]' "by pointers: not app_main_loop's argument (step 4)"
fresh; put $((R + 0x8c)) 2
ok '[ "$(aeecopy $H $O)" = "- 5" ]' "by pointers: no copy pointer (step 5)"
fresh; put $((C + 0x14)) $((Q + 0x100))
ok '[ "$(aeecopy $H $O)" = "- 6" ]' "by pointers: another app's queue (step 6)"
rm -rf $T
[ $fail = 0 ] && echo "cptest: passed" || { echo "cptest: FAILED"; exit 1; }
