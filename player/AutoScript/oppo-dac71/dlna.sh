#!/bin/sh
# OPPO UDP-205 player patch: DLNA disc images (Blu-ray / UHD / DVD ISO, BDMV / VIDEO_TS folders, Emby.Oppo's "movie
# only" reduced disc) pushed to the player's DLNA renderer play as discs through the jailbreak's ISO player (RAM only).
# Derived from oppo-dv-mkv's dlnaiso.sh and dmrhook.sh (MIT, (c) 2026 fandangos, see LICENSE-oppo-dv-mkv): the same
# server (dlnaiso, same process name), the same hook sites, our own port / paths / region; plus the fork's Seek, Stop
# from the control point and disc replacement (int-2.2).
# usage: sh dlna.sh boot | start | on | off | stop | status | check | publish NAME URL
#   boot     at start (dac71.sh, unless dlna.off is there): as start, with the fail-safe mark (dlna.pending)
#   start    load it now unless dlna.off is there (the installer, after copying the files)
#   on       remove dlna.off and load it now
#   off      create dlna.off and put the sites back now (oppo-dv-mkv's own hook, when installed and on, takes them back)
#   stop     as off without dlna.off (the uninstaller); also stops our server when no disc plays
#   status   who plays DLNA disc images now (patch / oppo-dv-mkv / nobody), the server, the hook's counters
#   check    is the running player program one the hook knows (reads only the program file and the sites)
#   publish  (the hook, through ipcd_exec and /tmp/oppo-dac71/dlnaiso.sh) URL as /mnt/oppo-dac71-iso/NAME
# How (as oppo-dv-mkv): dlnaiso, a local NFSv3 server on 127.0.0.1:20480 (register /tmp/oppo-dac71/iso, mounted on
# /mnt/oppo-dac71-iso), shows every published URL as a file, each read an HTTP Range request; a BDMV / VIDEO_TS folder
# link is listed by WebDAV and served as a UDF image built in RAM. The hook (omdlna.bin, 16 KiB RWX at 0x1b7c000,
# mapped by the menu's loader stub omload: GOT nanosleep 0x11d8b44, under the lock /tmp/oppo-dac71/omload.lock that
# omenu.sh takes too) catches the DLNA start 0x944484 and the control point's actions 0x946318 (8 bytes each:
# ldr.w pc,[pc] + its address), repoints the on-screen browser's literals 0xc04628 / 0xc04630 / 0xc05110, types
# 0xc045cc / 0xc045d4 / 0xc04fea, and the jailbreak's play_by_index beq 0x1c004ac (player/dlna/omdlna.c).
# oppo-dv-mkv: its own DLNA Disc Images (dlnaiso.sh + dmrhook.sh, cave 0x1c06000, the same sites) is a subset of
# this. When it is installed and on, dvmkv.sh's "dlnaiso" step is waited for (whichever boot script runs first), then
# its hook is replaced site by site: only when each site holds the stock bytes, ours, or exactly the bytes its own
# installed dmrhook.sh writes and its cave starts as its dmrhook.bin, and no disc plays; each site goes straight from
# its bytes to ours (a jump: its address word, one aligned write), so a site is always one hook's or the other's,
# never half of each. Its options and files are not touched; anything unexpected (or our fail-safe): nothing is
# written, its hook goes on. Its installer run later refuses its DLNA part (its check sees our bytes): ours goes on.
# RU 65-0131 player program and its jailbreak copies (the jailbreak's ISO player is needed): every place used is
# checked first (fingerprints of the program file, player/omenu/fp.py).
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
case "$0" in */*) D=${0%/*} ;; *) D=. ;; esac; D=$(cd "$D" && pwd)
CMD=$1
RUN=${DAC71_RUN:-/tmp/oppo-dac71}; PROC=${DLNA_PROC:-/proc}; UB=${DLNA_UBI:-/mnt/ubi_boot}; DV=$UB/oppo-dv-mkv
BIN=${DLNA_BIN:-$D/dlnaiso}; BLOB=${DLNA_BLOB:-$D/omdlna.bin}; LBIN=${DLNA_LBIN:-$D/omload.bin}
PORT=20480; REG=$RUN/iso; MNT=${DLNA_MNT:-/mnt/oppo-dac71-iso}; MOUNTS=${DLNA_MOUNTS:-/proc/mounts}
SLOG=$RUN/dlnaiso.log; LIMIT=${DLNA_WAIT:-300}; ISOMNT=/mnt/iso
log(){ echo "$*"; }
uptime_s(){ cut -d. -f1 /proc/uptime; }
srv_pid(){ p=; [ -f $RUN/dlnaiso.pid ] && read p < $RUN/dlnaiso.pid; case "$p" in ''|*[!0-9]*) return 1;; esac
  kill -0 $p 2>/dev/null && grep -q dlnaiso /proc/$p/cmdline 2>/dev/null && echo $p; }
# the server running and mounted (a mount left from an earlier server answers again, stable root handle: dropped
# only when it does not)
srv_start(){ mkdir -p $RUN $REG $MNT || return 1
  if [ -z "$(srv_pid)" ]; then
    [ -f $SLOG ] && [ $(wc -c < $SLOG) -gt 1048576 ] && mv -f $SLOG $SLOG.1
    $BIN serve -p $PORT -r $REG </dev/null >>$SLOG 2>&1 & echo $! > $RUN/dlnaiso.pid; sleep 1
    [ -n "$(srv_pid)" ] || { log "server did not start (see $SLOG)"; return 1; }
  fi
  grep -q " $MNT nfs" $MOUNTS && ! ls $MNT >/dev/null 2>&1 && umount $MNT 2>/dev/null
  grep -q " $MNT nfs" $MOUNTS || $BIN mount -p $PORT $MNT >>$SLOG 2>&1 || { log "mount $MNT failed (see $SLOG)"; return 1; }
  # what the hook runs (its command line is fixed): the publish below
  printf '#!/bin/sh\nexec sh %s/dlna.sh publish "$@"\n' "$D" > $RUN/dlnaiso.sh.tmp && chmod 755 $RUN/dlnaiso.sh.tmp \
    && mv -f $RUN/dlnaiso.sh.tmp $RUN/dlnaiso.sh; }
if [ "$CMD" = publish ]; then   # NAME URL (the hook: dmrN.iso, a URL without ' or control characters)
  case "$2" in ''|*[!A-Za-z0-9.]*) exit 2;; esac
  [ -n "$3" ] || exit 2
  srv_start >>$SLOG 2>&1 || exit 1
  for f in $REG/*.url; do [ -f "$f" ] && [ "$f" != "$REG/$2.url" ] && rm -f "$f"; done
  $BIN add -r $REG "$2" "$3" || exit 1
  echo "$(date +%T) publish $2" >>$SLOG
  exit 0
fi
case "$CMD" in boot|start|on|off|stop|status|check) ;; *) log "usage: sh dlna.sh boot | start | on | off | stop | status | check"; exit 2;; esac

# fingerprints (file offset:length:md5 of the running program; player/omenu/fp.py make-dlna): the ELF and program
# headers (the .bss end, the loader stub's page), the nanosleep PLT entry and x_thread_delay (the loader stub's
# import), then oppo-dv-mkv dmrhook.sh's (int-2.2): the PLT entries used, the player functions called (state, time,
# key, menu, playback handle, the DMR library's callback and state string setter), both hooked functions, the browser
# classifier and name code, the jailbreak's play_by_index and ISO player entry, the time search (Seek)
FPS="0x0:308:25dfb6e6070502fd48422003cf5ea5f3 0x29444:12:1b1222ff86af0902958f532c2632f717
0x7772a8:168:00042a44b51406ba34759c0fe404cc78 0x286f8:8808:9b3337a8cdb76f046fc7376875e9b4c5
0x132920:64:968614b9c53106e6d15362c91408bdcf 0x22fa0c:64:1baab91b8a1fdb1bb71712d388f9bc95
0x70c10c:64:a5fdd44eb751f536878d17f25b60a0c7 0x7d600c:64:001ca7a74d46c3bfdb367473c175ffca
0x9085c4:64:ac289c11d17e4866e1277a6ccb1ec7db 0xbfa00c:64:c83bd70d159120c47ab24eb64cddb96c
0xbfe7d4:64:84656a76d3f799415fcce0aee3ec1277 0x93c484:64:51a06903e2242bd204b97154ff34ff7c
0x93e318:64:c139128098377003b473d285c6205689 0xbfc500:3328:695a2d6bf7675af7ce094564f9e854bf
0x12783f4:284:425c0bdcbeb10feba182c6365b511618 0x127ad78:64:57a15ce0c2447946948fc3053900b902
0x8f4e70:64:1502d4d3ced3af1d31bb63a60d31a56a"
FPS=${DLNA_FPS:-$FPS}   # (host tests only: player/dlna/dlnatest.sh's fake program)
XR=$((0x1b7c000)); XRLEN=$((0x4000)); HDR=64
XL=$((0x1b0ec00)); XLEND=$((0x1b0f000)); GOT=$((0x11d8b44)); LOCK=$RUN/omload.lock
CAVE=$((0x1c06000))   # oppo-dv-mkv's hook
pid(){ ps 2>/dev/null | awk '$4 ~ /(^|\/)bdpprog\.1$/{print $1; exit}'; }
P=${DLNA_PID:-$(pid)}
while [ -z "$P" ] && { [ "$CMD" = boot ] || [ "$CMD" = start ]; } && [ "$(uptime_s)" -lt "$LIMIT" ]; do sleep 1; P=$(pid); done
[ -n "$P" ] || { log "player not running"; exit 1; }
X=$PROC/$P/exe; M=$PROC/$P/mem
fp(){ o=${1%%:*}; r=${1#*:}; [ "$(dd if=$X bs=1 skip=$((o)) count=${r%%:*} 2>/dev/null | md5sum | cut -d' ' -f1)" = ${r#*:} ]; }
for f in $FPS; do fp $f || { log "the running player program (md5 $(md5sum < $X | cut -d' ' -f1)) is not supported (${f%:*})"; exit 1; }; done
rdh(){ dd if=$M bs=1 skip=$(($1)) count=$2 2>/dev/null | hexdump -v -e "$2/1 \"%02x\""; }
# write hex bytes: aligned whole words one 4-byte write each, only the words that change (an 8-byte jump going from
# oppo-dv-mkv's to ours changes its address word alone: one write), else byte by byte
oct(){ b=; h=$1; while [ -n "$h" ]; do b="$b\\$(printf %03o $((0x${h%${h#??}})))"; h=${h#??}; done; printf %s "$b"; }
wrh(){ a=$(($1)); h=$2
  if [ $((a % 4)) = 0 ] && [ $((${#h} % 8)) = 0 ]; then
    while [ -n "$h" ]; do w=${h%${h#????????}}; h=${h#????????}
      [ "$(rdh $a 4)" = $w ] || printf "$(oct $w)" | dd of=$M bs=4 seek=$((a / 4)) count=1 conv=notrunc 2>/dev/null
      a=$((a + 4)); done
  else printf "$(oct $h)" | dd of=$M bs=1 seek=$a conv=notrunc 2>/dev/null; fi; }
rd32(){ dd if=$M bs=4 skip=$(($1 / 4)) count=1 2>/dev/null | hexdump -v -e '1/4 "%u"'; }
wr32(){ v=$2; printf "\\$(printf %03o $((v & 255)))\\$(printf %03o $((v >> 8 & 255)))\\$(printf %03o $((v >> 16 & 255)))\\$(printf %03o $((v >> 24 & 255)))" \
        | dd of=$M bs=4 seek=$(($1 / 4)) count=1 conv=notrunc 2>/dev/null; }
le32(){ hexdump -v -s $2 -n 4 -e '1/4 "%u"' $1; }      # u32 at an offset of a local file
lehex(){ printf '%02x%02x%02x%02x' $(($1 & 255)) $(($1 >> 8 & 255)) $(($1 >> 16 & 255)) $(($1 >> 24 & 255)); }

# the sites, address:stock:ours (hex bytes), ours built from the hook's header (+8 dmr_entry, +12 dmc_entry,
# +16 jb_isofix, +20 ".iso", +24 "blurayiso"): the two jumps, then the browser's literals, types and the jailbreak's beq
[ "$(le32 $BLOB 0)" = 1279544655 ] || { log "omdlna.bin: not the hook"; exit 1; }
T_DMR=$(( $(le32 $BLOB 8) | 1 )); T_DMC=$(( $(le32 $BLOB 12) | 1 )); T_JB=$(le32 $BLOB 16); T_ISO=$(le32 $BLOB 20); T_BD=$(le32 $BLOB 24)
for t in $T_DMR $T_DMC $T_JB $T_ISO $T_BD; do [ $t -ge $XR ] && [ $t -lt $((XR + XRLEN)) ] || { log "omdlna.bin: a target outside its region"; exit 1; }; done
JBB=$(( 0x0a000000 | (((T_JB - 0x1c004b4) >> 2) & 0xffffff) ))   # beq jb_isofix from 0x1c004ac (pc + 8)
JUMP="0x944484:2de9f0430446c3b0:dff800f0$(lehex $T_DMR)"
JUMP2="0x946318:2de9f0410026c0b0:dff800f0$(lehex $T_DMC)"
LITS="0xc04628:915d1101:$(lehex $T_ISO) 0xc04630:965d1101:$(lehex $T_BD) 0xc045cc:2324:3b24 0xc045d4:2524:3b24
0xc04fea:72:49 0xc05110:965d1101:$(lehex $T_ISO) 0x1c004ac:1300000a:$(lehex $JBB)"
# oppo-dv-mkv's own sites as its installed dmrhook.sh writes them (address:stock:its bytes), when it is there
DVS=; [ -f $DV/dmrhook.sh ] && DVS=$(sed -n '/^JUMP=/,/^P=/p' $DV/dmrhook.sh | tr ' "' '\n\n' | grep -E '^0x[0-9a-f]+:[0-9a-f]+:[0-9a-f]+$')
dvnew(){ for s in $DVS; do [ "${s%%:*}" = $1 ] && { r=${s#*:}; [ "${r%%:*}" = $2 ] && echo ${r#*:}; return; }; done; }
# a site's state: on (ours), off (stock), dv (oppo-dv-mkv's own bytes), bad (anything else)
state(){ a=${1%%:*}; r=${1#*:}; o=${r%%:*}; n=${r#*:}; c=$(rdh $a $((${#o} / 2)))
  if [ "$c" = "$n" ]; then echo on; elif [ "$c" = "$o" ]; then echo off
  elif [ -n "$c" ] && [ "$c" = "$(dvnew $a $o)" ]; then echo dv; else echo bad; fi; }
states(){ r=; for s in $JUMP $JUMP2 $LITS; do r="$r $(state $s)"; done; echo $r; }
put(){ a=${1%%:*}; r=${1#*:}; o=${r%%:*}; n=${r#*:}
  [ "$(state $1)" = $2 ] && return 0
  if [ $2 = on ]; then wrh $a $n; else wrh $a $o; fi
  [ "$(state $1)" = $2 ] || { log "write failed at $a"; exit 1; }; }
# oppo-dv-mkv's cave holds its hook: the first KiB (strings, entries, code; its variables come later) as its dmrhook.bin
dv_cave(){ [ -f $DV/dmrhook.bin ] || return 1; n=$(wc -c < $DV/dmrhook.bin); [ $n -gt 1024 ] && n=1024
  [ "$(rdh $CAVE $n)" = "$(head -c $n $DV/dmrhook.bin | hexdump -v -e '/1 "%02x"')" ]; }
who(){ case "$(states)" in
  "on on on on on on on on on") echo patch;;
  "off off off off off off off off off") echo nobody;;
  dv\ dv*) echo oppo-dv-mkv;;
  *) echo "mixed ($(states))";; esac; }
opt(){ [ -f $DV/options.txt ] && tr -d '\r' < $DV/options.txt | grep -v '^[[:space:]]*#' \
  | sed -n "s/^[[:space:]]*$1[[:space:]]*=[[:space:]]*\([A-Za-z0-9_-]*\).*/\1/p" | sed -n '$p' | tr A-Z a-z; }
dv_on(){ [ -f $DV/dlnaiso.sh ] && [ "$(opt dlna_iso)" != off ]; }    # oppo-dv-mkv's DLNA Disc Images installed and on
dvmkv_running(){ grep -l '[o]ppo-dv-mkv/dvmkv[.]sh' $PROC/[0-9]*/cmdline 2>/dev/null | grep -q .; }
# oppo-dv-mkv's boot step "dlnaiso" over (its log line, written once the step has run; not "dlnaiso: start" of its
# bootdebug), or dvmkv.sh not running (patches skipped this boot), or the limit
dv_wait(){ dv_on || return 0
  while :; do
    l=$(grep "dlnaiso:" $DV/dvmkv.log 2>/dev/null | grep -v ': start$' | sed -n '$p'); [ -n "$l" ] && { log "oppo-dv-mkv: $l"; return 0; }
    dvmkv_running || { log "oppo-dv-mkv: dvmkv.sh does not run"; return 0; }
    [ "$(uptime_s)" -ge $LIMIT ] && { log "oppo-dv-mkv: its DLNA step still not over after $LIMIT s of uptime, going on"; return 0; }
    sleep 2
  done; }
disc_on(){ grep -q " $ISOMNT " $MOUNTS; }   # the jailbreak's ISO player has a disc (ours or oppo-dv-mkv's)

# ---- the loader stub (as omenu.sh; serialised with it by the lock) ---------------------------------------------------
lock(){ mkdir -p $RUN; n=0
  until mkdir $LOCK 2>/dev/null; do
    p=; { read p < $LOCK/pid; } 2>/dev/null
    case "$p" in ''|*[!0-9]*) [ $n -ge 10 ] && rm -rf $LOCK;; *) kill -0 $p 2>/dev/null || rm -rf $LOCK;; esac
    n=$((n + 1)); [ $n -gt 600 ] && { log "the loader stub stays locked"; return 1; }; sleep 0.2
  done; echo $$ > $LOCK/pid; }
unlock(){ rm -rf $LOCK; }
stub(){ N=$(wc -c < $LBIN); [ $((XL + N)) -le $XLEND ] || { log "omload.bin too big"; return 1; }
  C=$(hexdump -v -e '/1 "%02x"' $LBIN); c=$(rdh $XL $N)
  if [ -n "$(echo "$c" | tr -d 0)" ] && [ "$(echo $c | cut -c81-)" != "$(echo $C | cut -c81-)" ]; then
    log "place $(printf %x $XL) in use by something else"; return 1; fi
  ORIG=$(rd32 $GOT); HOOK=$(le32 $LBIN 40); MMAPF=$(le32 $LBIN 44); MUNMAPF=$(le32 $LBIN 48)
  [ $ORIG -ge $((0x40000000)) ] || { log "nanosleep import not resolved or in use ($(printf %x $ORIG))"; return 1; }
  dd if=$LBIN of=$M bs=1 seek=$XL conv=notrunc 2>/dev/null
  wr32 $((XL + 8)) $ORIG; wr32 $((XL + 4)) 0; }
call(){ wr32 $((XL + 12)) $1; wr32 $((XL + 16)) ${2:-0}; wr32 $((XL + 20)) ${3:-0}; wr32 $((XL + 24)) ${4:-0}; wr32 $((XL + 28)) ${5:-0}
  wr32 $((XL + 4)) 1; wr32 $GOT $HOOK; n=0
  while [ "$(rd32 $((XL + 4)))" != 3 ] && [ $n -lt 100 ]; do sleep 0.1; n=$((n + 1)); done
  wr32 $GOT $ORIG; RET=$(rd32 $((XL + 32)))
  [ "$(rd32 $((XL + 4)))" = 3 ] && { wr32 $((XL + 4)) 0; return 0; }
  log "the player did not run the request (state $(rd32 $((XL + 4))))"; return 1; }
mapped1(){ m=$(cat $PROC/$P/maps) || return 2
  while read r x; do
    case $r in *[!0-9a-f-]*|*-*-*|-*|*-) return 2;; *-*) ;; *) return 2;; esac
    s=$((0x${r%-*})); e=$((0x${r#*-})); [ $s -lt $2 ] && [ $e -gt $1 ] && return 0
  done <<EOM
$m
EOM
  return 1; }
mapped(){ n=0; while [ $n -lt 5 ]; do mapped1 $1 $2; r=$?; [ $r -lt 2 ] && return $r; n=$((n + 1)); sleep 1; done; return 0; }
BN=$(wc -c < $BLOB); BC=$(hexdump -v -e '/1 "%02x"' $BLOB)
# the region: ours (this omdlna.bin: its header's fixed part and everything after the counters), old (another
# version: an update while it is loaded), none
region(){ [ "$(rdh $XR 4)" = 4f4d444c ] || { echo none; return; }
  c=$(rdh $XR $BN)
  [ "$(echo $c | cut -c1-56)" = "$(echo $BC | cut -c1-56)" ] && [ "$(echo $c | cut -c$((HDR * 2 + 1))-)" = "$(echo $BC | cut -c$((HDR * 2 + 1))-)" ] \
    && echo ours || echo old; }
load(){ case $(region) in
  ours) return 0;;
  old) log "another version of the hook is loaded (an update): the new one from the next start"; return 3;;
  esac
  mapped $XR $((XR + XRLEN)) && { log "place $(printf %x $XR) already in use"; return 1; }
  lock || return 1
  stub || { unlock; return 1; }
  call $MMAPF $XR $XRLEN 7 $((0x22)) || { unlock; return 1; }   # PROT_RWX, MAP_PRIVATE|ANONYMOUS, no MAP_FIXED
  if [ "$RET" != $XR ]; then
    MR=$RET; [ $MR -lt $((0xfffff000)) ] && call $MUNMAPF $MR $XRLEN; unlock
    log "mmap gave $(printf %x $MR), not $(printf %x $XR): nothing loaded"; return 1
  fi
  unlock
  dd if=$BLOB of=$M bs=1 seek=$XR conv=notrunc 2>/dev/null
  [ $(region) = ours ] || { log "writing the hook failed"; return 1; }; }
counters(){ [ "$(rdh $XR 4)" = 4f4d444c ] || return 0
  echo " pushes $(rd32 $((XR + 28))) started $(rd32 $((XR + 32))) fallbacks $(rd32 $((XR + 36))) switches $(rd32 $((XR + 40)))" \
       "actions $(rd32 $((XR + 44))) seeks $(rd32 $((XR + 48))) stops $(rd32 $((XR + 56))) refused $(rd32 $((XR + 60)))"; }
status(){ s=$(srv_pid); m=no; grep -q " $MNT nfs" $MOUNTS && m=yes
  [ -n "$s" ] && s="pid $s" || s=stopped
  echo "DLNA disc images: $(who); our server $s, mounted $m$(counters)"; }
# oppo-dv-mkv's own hook back, when installed and on, once the sites are stock (its own script: server, mount, hook)
handback(){ dv_on || return 0; [ "$(states)" = "off off off off off off off off off" ] || return 0
  log "oppo-dv-mkv: $(sh $DV/dlnaiso.sh --boot 2>&1 | tr '\n' ' ')"; }

# ---- apply: everything checked before the first site is written ----------------------------------------------------
apply(){
  [ -f $BIN ] || { log "dlnaiso missing"; return 1; }
  dv_wait
  [ "$(region)" = old ] && { log "another version of the hook is loaded (an update): the new one from the next start; $(status)"; return 0; }
  st=$(states)
  case " $st " in *" bad "*) log "a site holds unexpected bytes ($st): nothing changed, DLNA disc images: $(who)"; return 1;; esac
  case " $st " in *" dv "*) dv_cave || { log "oppo-dv-mkv's hook is not the one its files describe: nothing changed"; return 1; };; esac
  [ "$st" = "on on on on on on on on on" ] && [ "$(region)" = ours ] && { srv_start || return 1; log "already on: $(status)"; return 0; }
  srv_start || return 1
  load; r=$?; [ $r = 3 ] && return 0; [ $r = 0 ] || return 1
  # a disc playing (the hook's own state thread, or oppo-dv-mkv's, would lose its control point): wait until it ends
  n=0; while disc_on; do [ $n = 0 ] && log "a disc plays: the hook goes on after it"; n=$((n + 1)); sleep 5; done
  [ -n "$PENDING" ] && { c=$(cat $PENDING 2>/dev/null); case "$c" in ''|*[!0-9]*) c=0;; esac; echo $((c + 1)) > $PENDING; sync; }
  # oppo-dv-mkv's sites: each one straight from its bytes to ours (its jumps: their address word, one write each, its
  # dmc jump first; no disc plays, so neither hook has a session); stock sites: the literals, then the jumps
  case " $st " in *" dv "*) rep=" (oppo-dv-mkv's hook replaced)";; esac
  for s in $LITS; do put $s on; done
  put $JUMP2 on; put $JUMP on
  log "on: DLNA disc images by the patch$rep; $(status)"; }

case "$CMD" in
check) st=$(states); case " $st " in *" bad "*) log "a site holds unexpected bytes ($st)"; exit 1;; esac
  log "supported (now: $(who))";;
status) status;;
boot|start)
  [ -e $D/dlna.off ] && { log "off (dlna.off); DLNA disc images: $(who)"; exit 0; }
  [ $CMD = boot ] && PENDING=$D/dlna.pending
  apply || exit 1;;
on) rm -f $D/dlna.off; sync; apply || exit 1;;
off|stop)
  [ $CMD = off ] && { touch $D/dlna.off; sync; }
  [ "$(state $JUMP)" = dv ] && { log "$CMD: oppo-dv-mkv's own hook is on, left as it is; $(status)"; exit 0; }
  for s in $JUMP $JUMP2 $LITS; do [ "$(state $s)" = on ] && put $s off; done
  handback
  if [ $CMD = stop ]; then
    if disc_on; then log "a disc plays: our server stays until the next start"
    else grep -q " $MNT nfs" $MOUNTS && umount $MNT 2>/dev/null; s=$(srv_pid); [ -n "$s" ] && kill $s; rm -f $RUN/dlnaiso.pid; fi
  fi
  log "$CMD: $(status)";;
esac
