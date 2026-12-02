#!/bin/sh
# Read-only state of the player patch's Setup menu, for test sessions (run on the player: sh session-check.sh).
# It only reads files, /proc and the player's memory (small dd reads); it writes nothing and changes nothing.
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
D=/mnt/ubi_boot/oppo-dac71; RUN=/tmp/oppo-dac71; DV=/mnt/ubi_boot/oppo-dv-mkv
P=$(ps 2>/dev/null | awk '$4 ~ /(^|\/)bdpprog\.1$/{print $1; exit}')
echo "== uptime $(cut -d' ' -f1 /proc/uptime) s, player pid ${P:-none}, patch $(cat $D/version 2>/dev/null)"
[ -n "$P" ] || exit 0
M=/proc/$P/mem
w(){ dd if=$M bs=4 skip=$(($1 / 4)) count=1 2>/dev/null | hexdump -v -e '1/4 "%u"'; }
echo "== menu:   $(sh $D/omenu.sh status 2>&1)"
grep -q "^01b80000" /proc/$P/maps && echo "== Extras: magic $(printf %x $(w 0x1b80000)) version $(w 0x1b80004) status $(w 0x1b8000c) (oppo-dv-mkv)"
echo "== category rows: $(dd if=$M bs=2 skip=$(( (0x126aed4 + 0x1a) / 2 )) count=1 2>/dev/null | hexdump -v -e '1/2 "%u"')"
echo "== nanosleep GOT $(printf %x $(w 0x11d8b44)) (libc: 7xxxxxxx), usleep GOT $(printf %x $(w 0x11d9224))"
echo "== files: $(cd $D && ls 2>/dev/null | tr '\n' ' ')"
for f in menu.conf server.conf menu.pending; do [ -f $D/$f ] && echo "-- $f: $(tr '\n' ' ' < $D/$f)"; done
echo "-- last.log:"; cat $D/last.log 2>/dev/null
echo "-- menu.log:"; cat $D/menu.log 2>/dev/null
echo "-- menu.status:"; cat $RUN/menu.status 2>/dev/null
echo "-- helper.log (last 15):"; awk '{a[NR]=$0} END {for (i = NR > 15 ? NR - 14 : 1; i <= NR; i++) print a[i]}' $RUN/helper.log 2>/dev/null
echo "-- dvmkv.log (xtmenu, message):"; grep -E "xtmenu|message|not loaded" $DV/dvmkv.log 2>/dev/null
echo "-- processes: $(for f in $(grep -l -e vidinfo -e dac71 /proc/[0-9]*/cmdline 2>/dev/null); do c=$( { tr '\0' ' ' < $f; } 2>/dev/null); case "$c" in */vidinfo\ serve*|sh\ $D/dac71.sh*) p=${f#/proc/}; printf '[%s %s] ' ${p%/cmdline} "$c";; esac; done)"
