#!/bin/sh
# Read-only state of the player patch's Setup menu, for test sessions (run on the player: sh session-check.sh).
# It only reads files, /proc and the player's memory (small dd reads); it writes nothing and changes nothing.
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
D=/mnt/ubi_boot/oppo-dac71; RUN=/tmp/oppo-dac71; DV=/mnt/ubi_boot/oppo-dv-mkv
w(){ dd if=$M bs=4 skip=$(($1 / 4)) count=1 2>/dev/null | hexdump -v -e '1/4 "%u"'; }
# An AEE app's thread argument copy (patch 1.5.3: the 0x34 bytes app_main_loop 0xb6aeb0 reads its callbacks from at
# every message; the stock now-playing hook writes the playback app's +0x10). aeecopy HANDLE OBJECT: "copy record" by
# the firmware's pointers, as the patch's np_init (omcore.h aee_copy_find: the object's handle +0x04 and queue +0x10,
# its OSAI thread record +0x14: entry +0x74 = 6dd524, argument size +0x7c = 0x10, argument +0x80 = {object, handle,
# b6aeb0, copy}; the copy's +0x14 = the queue), or "- step" (1..6, as the patch's np err -41..-46).
aeecopy(){ _o=$2; [ "$(w $((_o + 4)))" = "$(($1))" ] || { echo "- 1"; return; }
  _t=$(w $((_o + 0x14))); [ -n "$_t" ] && [ "$_t" -ge 65536 ] && [ $((_t & 3)) = 0 ] || { echo "- 2"; return; }
  [ "$(w $((_t + 0x74)))" = $((0x6dd524)) ] && [ "$(w $((_t + 0x7c)))" = 16 ] || { echo "- 3"; return; }
  [ "$(w $((_t + 0x80)))" = "$_o" ] && [ "$(w $((_t + 0x84)))" = "$(($1))" ] && [ "$(w $((_t + 0x88)))" = $((0xb6aeb0)) ] ||
    { echo "- 4"; return; }
  _c=$(w $((_t + 0x8c))); [ -n "$_c" ] && [ "$_c" -ge 65536 ] && [ $((_c & 3)) = 0 ] || { echo "- 5"; return; }
  [ "$(w $((_c + 0x14)))" = "$(w $((_o + 0x10)))" ] || { echo "- 6"; return; }
  echo "$_c $_t"; }
# mapof ADDRESS: "start end permissions" of the mapping of $MAPS that holds it (decimal), or nothing
mapof(){ while read _r _p _x; do _s=$((0x${_r%-*})); _e=$((0x${_r#*-}))
    [ $_s -le $1 ] && [ $1 -lt $_e ] && { echo "$_s $_e $_p"; return; }; done < $MAPS; }
# cpscan START END QUEUE: the start (hex) of each copy of the playback app's callbacks in [START, END) of $M: a malloc
# chunk size word 0x38..0x3f just before (malloc(0x34)), init 8bdffd, exit 8be261, pause 8bd42d, resume 8bd2ed, the
# handler 8bd715 (or ours, 0x1b40000..0x1b6ffff, once hooked), then +0x14 = QUEUE (the AEE object's +0x10)
cpscan(){ dd if=$M bs=4096 skip=$(($1 / 4096)) count=$((($2 - $1) / 4096)) 2>/dev/null | hexdump -v -e '1/4 "%08x\n"' |
  awk -v b=$1 -v q=$(printf %08x $3) '{ w[NR % 8] = $1 }
    NR >= 7 && $1 == q && w[(NR - 5) % 8] == "008bdffd" && w[(NR - 4) % 8] == "008be261" && w[(NR - 3) % 8] == "008bd42d" &&
    w[(NR - 2) % 8] == "008bd2ed" && w[(NR - 6) % 8] ~ /^0000003[89a-f]$/ &&
    w[(NR - 1) % 8] ~ /^(008bd715|01b[456][0-9a-f][0-9a-f][0-9a-f][0-9a-f])$/ { printf "%x\n", b + (NR - 6) * 4 }'; }
[ -n "$SC_LIB" ] && return 0                     # sourced by cptest.sh (host test): the functions only
P=$(ps 2>/dev/null | awk '$4 ~ /(^|\/)bdpprog\.1$/{print $1; exit}')
echo "== uptime $(cut -d' ' -f1 /proc/uptime) s, player pid ${P:-none}, patch $(cat $D/version 2>/dev/null)"
[ -n "$P" ] || exit 0
M=/proc/$P/mem; MAPS=/proc/$P/maps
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
# the Emby tile (emby.conf): Favourites' tile mc+0x458 and text mc+0xd5c procs (ours once installed), its icon slot
# mc+0x204c (ours, else Favourites'), Network's icon mc+0x2068 (the fallback), the helper's page source
echo "== Emby tile: tile 6 proc $(x $(($(obj $(w $((MC + 0x458)))) + 0x74))) (OPPO a02a69), text proc" \
     "$(x $(($(obj $(w $((MC + 0xd5c)))) + 0x74))) (OPPO 64cab4), slot 204c $(x $((MC + 0x204c))) (Network 2068: $(x $((MC + 0x2068))))," \
     "page source $(cat $RUN/tv/src 2>/dev/null || echo music)"
# the USB input's banner (the playback app's view 0x1348200): its top / bottom bars (+0x128 / +0x12c) and its root (+0x14),
# 2 = shown (WGL flags +0xc, bit 1); the tile's OK hides the bars during the input switch: 2 again once Setup is over it
PB=$((0x1348200)); vis(){ o=$(obj $(w $1)); echo $(( $(w $((o + 0xc))) & 2 )); }
echo "== USB banner: bars $(vis $((PB + 0x128))) $(vis $((PB + 0x12c))), root $(vis $((PB + 0x14))) (2 = shown)"
# OMUSIC (omapp.h, only with omusic-app.on): the application manager t_g_am 0x13412c4: apps (+0x118, 19 stock), active
# app (+0x120), stack mode (+0x54c), system-key trigger (+0x14), the names (+0x128 + 17 i, OMUSIC last once registered)
# and their handles (+0x28 + 4 i, 0 = not started); app_mngr's AEE app object (its handle at +0): handles left +0x72
# and their low mark +0x92 of 32 (INFERRED to be what each started app takes), its name +0xa0 (app_mngr)
h16(){ dd if=$M bs=2 skip=$(($1 / 2)) count=1 2>/dev/null | hexdump -v -e '1/2 "%u"'; }
b8(){ dd if=$M bs=1 skip=$1 count=1 2>/dev/null | hexdump -v -e '1/1 "%u"'; }
str(){ dd if=$M bs=1 skip=$1 count=16 2>/dev/null | tr -d '\000'; }
AMO=$(obj $(w 0x13412c4)); NA=$(w $((0x13412c4 + 0x118)))
echo "== OMUSIC: flag $( [ -f $D/omusic-app.on ] && echo on || echo off ), apps $NA, active $(w $((0x13412c4 + 0x120)))," \
     "stack mode $(b8 $((0x13412c4 + 0x54c))), key trigger $(b8 $((0x13412c4 + 0x14)))," \
     "app_mngr handles left $(h16 $((AMO + 0x72))) low $(h16 $((AMO + 0x92))) (object $(printf %x $AMO) name $(str $((AMO + 0xa0))))"
# the TV page's host (header version 13: +456 0 none yet / 1 Setup / 2 OMUSIC) and the page in OMUSIC (+460 opens, scenes,
# images, key requests, +476 last error, ticks, stale repeats, setups, exits, reopens); OMUSIC on top now (active id)
if [ "$(w 0x1b40000)" = 1431194959 ] && [ "$(w 0x1b40004)" -ge 13 ]; then
  oi=$(w $((0x13412c4 + 0x120))); on=$(str $((0x13413ec + 17 * oi)))
  sg(){ _v=$(w $1); [ "$_v" -ge $((0x80000000)) ] && _v=$((_v - 0x100000000)); echo $_v; }; e=$(sg 0x1b401dc)
  echo "== OMUSIC page: host $(w 0x1b401c8) (0 none, 1 Setup, 2 OMUSIC), on top: $on, opens $(w 0x1b401cc) scenes $(w 0x1b401d0)" \
       "images $(w 0x1b401d4) keys $(w 0x1b401d8) err $e ticks $(w 0x1b401e0) stale $(w 0x1b401e4) setups $(w 0x1b401e8)" \
       "exits $(w 0x1b401ec) reopens $(w 0x1b401f0)$([ "$(w 0x1b40004)" -ge 14 ] && echo " switch $(w 0x1b401f4) back $(w 0x1b401f8) eaten $(w 0x1b401fc)"); tv $(w $((0x1b40000 + 204))) err $(sg $((0x1b40000 + 208)))," \
       "req files $(ls $RUN/req.* 2>/dev/null | wc -l), tv/alive $(cat $RUN/tv/alive 2>/dev/null)"
  # the reopen watch (header version 15, patch 1.5.9: +512 0 off / 1 asked / 2 on / 3 failed, its error, OMUSIC asked
  # by the flag alone, refused or expired, skipped, banners hidden before the switch, the last flag's end (1 asked,
  # 2 refused, 3 resume refused, 4 expired, 5 skipped, 6 cleared first), its ms); the flag (+232) and the input now
  [ "$(w 0x1b40004)" -ge 15 ] && echo "== reopen watch: $(w 0x1b40200) err $(sg 0x1b40204) autos $(w 0x1b40208)" \
       "fails $(w 0x1b4020c) skips $(w 0x1b40210) hides $(w 0x1b40214) last $(w 0x1b40218) ms $(w 0x1b4021c)," \
       "flag $(w 0x1b400e8), input $(w 0x19a93fc) (5 USB), reopen.last $(cat $RUN/tv/reopen.last 2>/dev/null)"
  # the screen saver woken by a playback (header version 18, patch 1.5.12: flags with the saver on top, wakes,
  # the last one's end 1 asked / 2 refused / 3 resume refused, its ms) and OMUSIC's saver messages (+392 app_savers)
  [ "$(w 0x1b40004)" -ge 18 ] && echo "== saver: flags $(w 0x1b402e8) wakes $(w 0x1b402ec) last $(w 0x1b402f0) ms $(w 0x1b402f4)" \
       "$([ "$(w 0x1b40004)" -ge 20 ] && echo "homes $(w 0x1b4031c) eaten6s $(w 0x1b40320) syskeys $(w 0x1b40180)")$([ "$(w 0x1b40004)" -ge 21 ] && echo " hold $(w 0x1b40324) holds $(w 0x1b40328) allows $(w 0x1b4032c) held_s $(w 0x1b40330)")"
  # the spectrum's real levels (header version 19, patch 1.5.13: source 1 UDP / 2 fake, socket, rx, lost, old,
  # bad, ms since the last frame, flags | bands << 8, idle ticks)
  [ "$(w 0x1b40004)" -ge 19 ] && echo "== spectrum udp: src $(w 0x1b402f8) sock $(sg 0x1b402fc) rx $(w 0x1b40300) lost $(w 0x1b40304)" \
       "old $(w 0x1b40308) bad $(w 0x1b4030c) age $(sg 0x1b40310) flags $(w 0x1b40314) still $(w 0x1b40318)" \
       "$([ "$(w 0x1b40004)" -ge 22 ] && echo "style $(w 0x1b40334) widgets $(w 0x1b40338) tpls $(w 0x1b4033c) rebuilds $(w 0x1b40340)")"
  # the spectrum test (header version 16, patch 1.5.10: +544 0 off / 1 flag / 2 drawing / 3 failed, its error,
  # frames, ms in all, longest frame ms, longest gap ms, late frames)
  [ "$(w 0x1b40004)" -ge 16 ] && echo "== spectrum: $(w 0x1b40220) err $(sg 0x1b40224) frames $(w 0x1b40228) ms $(w 0x1b4022c)" \
       "max $(w 0x1b40230) gap $(w 0x1b40234) late $(w 0x1b40238), flag $(ls /mnt/ubi_boot/oppo-dac71/spectrum-test.on 2>/dev/null)"
  # its slow ticks (header version 17, patch 1.5.11: +572 ticks over 60 ms, +576 waits, +584.. each phase's max ms)
  [ "$(w 0x1b40004)" -ge 17 ] && echo "== spectrum slow $(w 0x1b4023c) waits $(w 0x1b40240) records $(w 0x1b40244)" \
       "phmax $(w 0x1b40248)/$(w 0x1b4024c)/$(w 0x1b40250)/$(w 0x1b40254)/$(w 0x1b40258)/$(w 0x1b4025c)/$(w 0x1b40260)/$(w 0x1b40264)" \
       "(spec clock cpaint read apply decode full other; ring: sh omenu.sh status)"
fi
i=0; l=""; while [ $i -lt "$NA" ] && [ $i -lt 40 ]; do l="$l $i:$(str $((0x13413ec + 17 * i)))/$(printf %x $(w $((0x13412c4 + 0x28 + 4 * i))))"; i=$((i + 1)); done
echo "== apps:$l"
# the copies (1.5.3), with the flag off as well, so that the way the hook takes is checked before it is used: the
# playback app's by pointers, its words, and the count of the pattern in its object's heap mapping (one match, the same
# address, expected; at most 16 MiB scanned, a readable mapping only); the media centre's and Setup's by pointers,
# against object + 0xc0 where the patch hooks them (heap adjacency)
PR=$(obj $(w 0x134814c))
set -- $(aeecopy $(w 0x134814c) $PR); PC=$1
if [ "$PC" = - ]; then cl="- (step $2)"; else
  cl="$(printf %x $PC) (thread record $(printf %x $2)), words $(x $PC) $(x $((PC + 4))) $(x $((PC + 8))) $(x $((PC + 12))) $(x $((PC + 16)))"
fi
set -- $(mapof $PR)
if [ -n "$3" ] && [ $(($2 - $1)) -le 16777216 ] && [ "${3#r}" != "$3" ]; then
  ml=$(cpscan $1 $2 $(w $((PR + 0x10))) | tr '\n' ' ')
  set -- $(printf %x $1) $(printf %x $2) $3 $ml; cs="scan of $1-$2 $3: $(($# - 3)) match(es)"; shift 3
  cs="$cs${*:+: $*}$( [ $# = 1 ] && [ "$PC" != - ] && [ $1 = $(printf %x $PC) ] && echo ' (the same)')"
else cs="scan: no readable mapping of at most 16 MiB holds the object ($*)"; fi
echo "== playback copy: $cl (8bdffd 8be261 8bd42d 8bd2ed 8bd715; the last one ours once hooked), object $(printf %x $PR)" \
     "queue $(x $((PR + 0x10))), $cs"
cadj(){ set -- $(aeecopy $1 $2) $2; [ "$1" = - ] && { echo "- (step $2)"; return; }
  echo "$(printf %x $1) (object + 0xc0: $( [ $1 = $(($3 + 0xc0)) ] && echo yes || echo NO))"; }
echo "== media centre copy: $(cadj $(w 0x134e520) $r), Setup copy: $(cadj $(w 0x1345120) $s)"
# stock now-playing (only with the flag file stock-nowplaying): the playback app's message handler (its copy's +0x10,
# above: OPPO 8bd715, ours once hooked: om_pbmsg), its handle 0x134814c, the current media's playback state word
# 0x19afa74, Roon's flag 0x134e509, the helper's want / np.txt (the counters are on the menu line: np ...)
echo "== stock now-playing: flag $( [ -f $D/stock-nowplaying ] && echo on || echo off ), playback handler" \
     "$( [ "$PC" = - ] && echo - || x $((PC + 16))) (OPPO 8bd715), aud $(w 0x19afa74), roon $(b8 0x134e509)," \
     "want $( [ -f $RUN/np/want ] && echo yes || echo no ), np.txt $(sed -n 1p $RUN/np/np.txt 2>/dev/null)"
echo "== files: $(cd $D && ls 2>/dev/null | tr '\n' ' ')"
for f in menu.conf server.conf emby.conf menu.pending tile.off bootmsg.off omusic-app.on stock-nowplaying; do [ -f $D/$f ] && echo "-- $f: $(tr '\n' ' ' < $D/$f)"; done
echo "-- last.log:"; cat $D/last.log 2>/dev/null
echo "-- menu.log:"; cat $D/menu.log 2>/dev/null
echo "-- menu.status:"; cat $RUN/menu.status 2>/dev/null
echo "-- tv: $(ls -l $RUN/tv 2>/dev/null | tail -n +2 | awk '{print $NF "(" $5 ")"}' | tr '\n' ' ')"; sed -n '1,3p' $RUN/tv/scene.txt 2>/dev/null
echo "-- probe.txt:"; cat $RUN/probe.txt 2>/dev/null
echo "-- helper.log (last 15):"; awk '{a[NR]=$0} END {for (i = NR > 15 ? NR - 14 : 1; i <= NR; i++) print a[i]}' $RUN/helper.log 2>/dev/null
echo "-- dvmkv.log (xtmenu, message):"; grep -E "xtmenu|message|not loaded" $DV/dvmkv.log 2>/dev/null
echo "-- processes: $(for f in $(grep -l -e vidinfo -e dac71 /proc/[0-9]*/cmdline 2>/dev/null); do c=$( { tr '\0' ' ' < $f; } 2>/dev/null); case "$c" in */vidinfo\ serve*|sh\ $D/dac71.sh*) p=${f#/proc/}; printf '[%s %s] ' ${p%/cmdline} "$c";; esac; done)"
