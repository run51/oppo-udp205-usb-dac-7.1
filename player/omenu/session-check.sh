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
# the Home tile: the media centre's and Setup's records, tile 8's widget handlers and image slots, OPPO's LEFT / RIGHT
# entries (4823b538 / 4b244823 as OPPO made them, f000f8df with ours), the Home column / window / position
T=$(w 0x13127d4); obj(){ i=$(($1 & 0xffff)); w $((T + i * 0x1c + 4)); }; MC=$((0x13e0588))
x(){ printf %x $(w $1); }
r=$(obj $(w 0x134e520)); s=$(obj $(w 0x1345120))
echo "== Home tile: media centre +d0 $(x $((r + 0xd0))) (OPPO 962f85), Setup +cc $(x $((s + 0xcc))) (OPPO 8231b5)," \
     "tile 8 proc $(x $(($(obj $(w $((MC + 0x45c)))) + 0x74))) (OPPO a02a69), text proc $(x $(($(obj $(w $((MC + 0xd60)))) + 0x74))) (OPPO 64cab4)"
echo "== Home tile: slots 2480/2484/2488 $(x $((MC + 0x2480))) $(x $((MC + 0x2484))) $(x $((MC + 0x2488))) (Music's 205c/2028: $(x $((MC + 0x205c))) $(x $((MC + 0x2028))))," \
     "LEFT/RIGHT $(x 0x950878) $(x 0x950920), column $(w 0x13f4718) window $(w 0x13f471c) position $(w 0x13f4720)"
# the USB input's banner (the playback app's view 0x1348200): its top / bottom bars (+0x128 / +0x12c) and its root (+0x14),
# 2 = shown (WGL flags +0xc, bit 1); the tile's OK hides the bars during the input switch: 2 again once Setup is over it
PB=$((0x1348200)); vis(){ o=$(obj $(w $1)); echo $(( $(w $((o + 0xc))) & 2 )); }
echo "== USB banner: bars $(vis $((PB + 0x128))) $(vis $((PB + 0x12c))), root $(vis $((PB + 0x14))) (2 = shown)"
echo "== files: $(cd $D && ls 2>/dev/null | tr '\n' ' ')"
for f in menu.conf server.conf menu.pending tile.off; do [ -f $D/$f ] && echo "-- $f: $(tr '\n' ' ' < $D/$f)"; done
echo "-- last.log:"; cat $D/last.log 2>/dev/null
echo "-- menu.log:"; cat $D/menu.log 2>/dev/null
echo "-- menu.status:"; cat $RUN/menu.status 2>/dev/null
echo "-- tv: $(ls -l $RUN/tv 2>/dev/null | tail -n +2 | awk '{print $NF "(" $5 ")"}' | tr '\n' ' ')"; sed -n '1,3p' $RUN/tv/scene.txt 2>/dev/null
echo "-- probe.txt:"; cat $RUN/probe.txt 2>/dev/null
echo "-- helper.log (last 15):"; awk '{a[NR]=$0} END {for (i = NR > 15 ? NR - 14 : 1; i <= NR; i++) print a[i]}' $RUN/helper.log 2>/dev/null
echo "-- dvmkv.log (xtmenu, message):"; grep -E "xtmenu|message|not loaded" $DV/dvmkv.log 2>/dev/null
echo "-- processes: $(for f in $(grep -l -e vidinfo -e dac71 /proc/[0-9]*/cmdline 2>/dev/null); do c=$( { tr '\0' ' ' < $f; } 2>/dev/null); case "$c" in */vidinfo\ serve*|sh\ $D/dac71.sh*) p=${f#/proc/}; printf '[%s %s] ' ${p%/cmdline} "$c";; esac; done)"
