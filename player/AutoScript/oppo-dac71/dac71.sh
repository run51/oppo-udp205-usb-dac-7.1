#!/bin/sh
# OPPO UDP-205 USB DAC 7.1 player patch, run at every start by the boot wrapper: waits for the player's driver, then
# applies mchfix.sh (channels 3-8 of the 7.1 DAC for the USB DAC input, only with the multichannel XMOS firmware)
# unless mch.off is there; starts vidinfo (port 8436: what the USB receiver and the DAC are given, for apps like
# OPPO Music) unless one already runs (oppo-dv-mkv starts its own earlier at boot) or vidinfo.off is there; asks its
# server (server.conf: OPPO USB Music or Emby.Oppo) for updates; then loads the patch's own row in the player's Setup
# menu (omenu.sh; named OPPO Music or USB DAC 7.1 after menu.conf) unless menu.off is there, and runs the menu's
# helper; then, unless bootmsg.off is there, asks the menu for its boot message (after oppo-dv-mkv's own one).
# With menu.off (always with app=emby, Emby.Oppo's vidinfo-only install, unless emby.conf asks for the Emby tile)
# nothing of the menu is loaded into the player program: no Setup row, no Home tile, no TV page, no boot message, no
# helper; mch.off leaves channels 3-8 as OPPO has them.
# DLNA disc images (dlna.sh, patch 1.6.0; even with menu.off, unless dlna.off is there): ISO files and BDMV / VIDEO_TS
# folders pushed over DLNA (Emby.Oppo) play as discs; when oppo-dv-mkv's own DLNA Disc Images is on, its boot step is
# waited for and its hook replaced (ours does the same, plus Seek, Stop and a disc pushed over another). Fail-safe:
# dlna.pending counts the starts whose hook was written and that did not run 150 s after it; at 2, it is skipped for
# one start (and the count starts again). Its log: /mnt/ubi_boot/oppo-dac71/dlna.log.
# UDP-203 (unpublished, untried on one; install.sh): model.sh first (at most 120 s; its answer in $RUN/model when
# sure); mchfix.sh only on a UDP-205, and there exactly as before (the wait for its driver check, then on / off). On a
# UDP-203, or when the model stays unknown: no kernel patch and no wait for the UDP-205's audio driver, the rest as on a
# UDP-205; the helper's "mch" / "restart" and menu.status's mch= say n/a.
# Logs of the last start: /mnt/ubi_boot/oppo-dac71/last.log, menu.log; the helper's: /tmp/oppo-dac71/helper.log
#   sh dac71.sh           at start (the boot wrapper)
#   sh dac71.sh watch     the menu's helper: runs what the menu asks (/tmp/oppo-dac71/req.NNNNNN, one line each:
#                         status, mch, vidinfo, update, restart; tv on <fr|en> [emby], tv off, tv key <key> [<item>]) and
#                         writes what it shows (/tmp/oppo-dac71/menu.status; the TV page's /tmp/oppo-dac71/tv/:
#                         scene.txt and its images, player/omenu/scene.md); with the flag file stock-nowplaying, also
#                         the stock now-playing page's data (/tmp/oppo-dac71/np/: np.txt, its cover; its keys);
#                         with omusic-app.on, the reopen poller while the page is closed (rp_poll)
#   sh dac71.sh dvwait    (tests) wait as the boot message does for oppo-dv-mkv's own message
# Menu fail-safe: menu.pending counts the starts that loaded the menu and did not run 150 s after it; at 2, the menu
# is skipped for one start (and the count starts again).
D=${DAC71_D:-/mnt/ubi_boot/oppo-dac71}
RUN=${DAC71_RUN:-/tmp/oppo-dac71}
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin

# which vidinfo serves port 8436: patch (ours), oppo-dv-mkv, other, stopped. The player's ps (procps 3.2.8) shows no
# arguments, so the command lines are read from /proc; a server's starts with its program ($1: a path or a pattern),
# then "serve" (anchored, so that no shell whose command line merely names it is taken for it)
vidinfo_pids(){ for f in $(grep -l "vidinfo" /proc/[0-9]*/cmdline 2>/dev/null); do
  c=$( { tr '\0' ' ' < $f; } 2>/dev/null); case "$c" in $1" serve "*) p=${f#/proc/}; echo ${p%/cmdline};; esac; done; }
vidinfo_who(){
  [ -n "$(vidinfo_pids $D/vidinfo)" ] && { echo patch; return; }
  [ -n "$(vidinfo_pids "*/oppo-dv-mkv/vidinfo")" ] && { echo oppo-dv-mkv; return; }
  [ -n "$(vidinfo_pids "*/vidinfo")" ] && { echo other; return; }
  grep -q ":20F4 00000000:0000 0A" /proc/net/tcp 2>/dev/null && { echo other; return; }   # something on 8436
  echo stopped; }
vidinfo_start(){ [ -x $D/vidinfo ] || return; $D/vidinfo serve -p 8436 </dev/null >/tmp/vidinfo-dac71.log 2>&1 & }
vidinfo_stop(){ for p in $(vidinfo_pids $D/vidinfo); do kill $p; done; }
# the model: $RUN/model (written at start when model.sh is sure), else one look (kept when sure): 203 | 205 | unknown
model(){ m=; [ -f $RUN/model ] && read m < $RUN/model; case "$m" in 203|205) echo $m; return;; esac
  m=$(sh $D/model.sh 2>/dev/null | sed -n '1s/ .*//p'); case "$m" in 203|205) mkdir -p $RUN; echo $m > $RUN/model;; *) m=unknown;; esac
  echo $m; }
mch_na(){ m=$(model); [ $m = 205 ] && return 1; echo "n/a (UDP-$m)" | sed 's/UDP-unknown/model unknown/'; }
mch_apply(){ mch_na && return; if [ -e $D/mch.off ]; then sh $D/mchfix.sh off 2>&1; else sh $D/mchfix.sh on 2>&1; fi; }
clean(){ tr -cd '\40-\176' | cut -c1-46; }   # what the menu can show: printable ASCII, one value

# ---- the TV page's data ------------------------------------------------------------------------------------------------
# OPPO USB Music renders the page as a scene (player/omenu/scene.md). While the page is open it asks "tv on <lang>"
# every 10 s; a poller asks the server for the scene every second (GET $SERVER/api/tv/scene?lang=..&scene=<version>,
# 204 = unchanged) and at once after a key, deletes the images no longer named, writes scene.txt (tmp + rename: the
# page shows its texts at once and decodes its images as they come), then downloads the images its "get" lines name
# that are not there yet, up to 8 at a time (each to <file>.tmp, renamed when complete), all in $RUN/tv/. It stops by
# itself 30 s after the last "tv on", or at once with "tv off". Keys: POST $SERVER/api/tv/key {"key": .., "item": ..,
# "section": ..}. $RUN/tv/timing: the last new scene's fetch (ms), images downloaded, their download time (ms).
# The page's source (the Emby tile, emby.conf): "tv on <lang> emby" polls EMBY= of emby.conf instead of server.conf's
# SERVER (OPPO Music: "tv on <lang>"); $RUN/tv/src keeps it for the poller and "tv key". A source other than the last
# one: the poller stopped, the last scene and its images deleted, then polling again. Its scenes get "src emby" as
# their first line (the page applies only its own source's). The reopen and now-playing pollers stay on SERVER.
TV=$RUN/tv
up(){ cut -d. -f1 /proc/uptime; }
ms(){ read u r < /proc/uptime; u=${u%.*}${u#*.}; while [ "${u#0}" != "$u" ]; do u=${u#0}; done; echo $(( ${u:-0} * 10 )); }
tv_server(){  # $1 the source: emby (emby.conf EMBY=), else OPPO Music (server.conf SERVER=)
  if [ "$1" = emby ]; then sed -n 's/^EMBY=//p' $D/emby.conf 2>/dev/null | sed -n '$p' | tr -d '\r '
  else sed -n 's/^SERVER=//p' $D/server.conf 2>/dev/null | sed -n '$p' | tr -d '\r '; fi; }
tv_src(){ [ "$(cat $TV/src 2>/dev/null)" = emby ] && echo emby || echo music; }
tv_alive(){ a=$(cat $TV/alive 2>/dev/null); case "$a" in ''|*[!0-9]*) return 1;; esac; [ $(( $(up) - a )) -lt 30 ]; }
tv_polling(){ [ -f $TV/poll.pid ] && kill -0 $(cat $TV/poll.pid) 2>/dev/null; }
tv_reopen(){  # $1 a "reopen" token (digits): once per token the reopen flag (flag cleared after 45 s): the patch's
              # reopen watch (page closed) or Setup's next resume (the server's SETUP) opens the page
  case "$1" in ''|*[!0-9]*) return 1;; esac
  l0=; [ -f $TV/reopen.last ] && read l0 < $TV/reopen.last; [ "$1" = "$l0" ] && return 1
  echo "$1" > $TV/reopen.last
  sh $D/omenu.sh reopen 1 >/dev/null 2>&1
  ( sleep ${DAC71_REOPEN_S:-45}; sh $D/omenu.sh reopen 0 >/dev/null 2>&1 ) </dev/null >/dev/null 2>&1 &
  return 0; }
tv_fetch(){   # one scene: 0 new (written), 1 unchanged or failed
  t0=$(ms)
  v=$(sed -n 's/^scene //p' $TV/scene.txt 2>/dev/null | sed -n 1p | tr -cd 'A-Za-z0-9._-')
  c=$(curl -s -m 4 -o $TV/scene.new -w '%{http_code}' "$S/api/tv/scene?lang=$l&scene=$v") || return 1
  [ "$c" = 200 ] && [ -s $TV/scene.new ] || return 1
  keep=" scene.txt scene.new scene.tmp alive lang poll.pid kick reopen.last timing src "; get=
  while read w f u rest; do
    [ "$w" = get ] || continue
    f=$(echo "$f" | tr -cd 'A-Za-z0-9._-'); [ -n "$f" ] || continue; keep="$keep$f "
    [ -f $TV/$f ] && continue
    case "$u" in http://*) ;; /*) u="$S$u";; *) continue;; esac
    get="$get$f $u
"
  done < $TV/scene.new
  for g in $TV/*; do n=${g##*/}; case "$keep" in *" $n "*) ;; *) rm -f "$g";; esac; done
  if [ "$src" = music ]; then mv -f $TV/scene.new $TV/scene.txt
  else { echo "src $src"; cat $TV/scene.new; } > $TV/scene.tmp && mv -f $TV/scene.tmp $TV/scene.txt; rm -f $TV/scene.new; fi
  t1=$(ms)
  # "reopen <token>": a playback the page started switched the player to its USB input, whose own screen closed the
  # page; the server sent the SETUP key: Setup opens the page instead of its menu (within 45 s), once per token
  tv_reopen "$(sed -n 's/^reopen //p' $TV/scene.txt | sed -n 1p | tr -cd '0-9')"
  n=0; pids=
  while read f u; do
    [ -n "$f" ] || continue
    ( curl -s -f -m 10 -o $TV/$f.tmp "$u" && mv -f $TV/$f.tmp $TV/$f; rm -f $TV/$f.tmp ) & pids="$pids $!"; n=$((n + 1))
    [ $((n % 8)) = 0 ] && { wait $pids; pids=; }
  done <<EOG
$get
EOG
  [ -n "$pids" ] && wait $pids
  echo "fetch $((t1 - t0)) get $n dl $(( $(ms) - t1 ))" > $TV/timing
  return 0; }
tv_poll(){
  src=$(tv_src); S=$(tv_server $src); [ -n "$S" ] || return 0
  while tv_alive; do
    l=$(cat $TV/lang 2>/dev/null); [ "$l" = fr ] || l=en
    tv_fetch
    n=0; while [ $n -lt 10 ] && [ ! -f $TV/kick ]; do sleep 0.1; n=$((n + 1)); done   # 1 s, or at once after a key
    rm -f $TV/kick
  done
  rm -f $TV/poll.pid; }
tv(){ case "$1" in
  on) mkdir -p $TV; [ "$3" = emby ] && n=emby || n=music
      if [ "$n" != "$(tv_src)" ]; then   # another source: its own scene and images only
        tv_polling && kill $(cat $TV/poll.pid); rm -f $TV/poll.pid
        for g in $TV/*; do case "${g##*/}" in alive|lang|reopen.last) ;; *) rm -f "$g";; esac; done
        echo $n > $TV/src
      fi
      up > $TV/alive; [ "$2" = fr ] && echo fr > $TV/lang || echo en > $TV/lang
      if tv_polling; then echo "tv: on"; else tv_poll </dev/null >/dev/null 2>&1 & echo $! > $TV/poll.pid; echo "tv: polling"; fi;;
  off) rm -f $TV/alive; tv_polling && kill $(cat $TV/poll.pid); rm -f $TV/poll.pid; echo "tv: off";;
  key) S=$(tv_server $(tv_src)); k=$(echo "$2" | tr -cd 'a-z'); i=$(echo "$3" | tr -cd 'A-Za-z0-9._-')
       sec=$(sed -n 's/^section //p' $TV/scene.txt 2>/dev/null | sed -n 1p | tr -cd 'A-Za-z0-9._-')
       [ -n "$S" ] && [ -n "$k" ] && ( curl -s -m 5 -X POST -H 'Content-Type: application/json' \
         -d "{\"key\":\"$k\",\"item\":\"$i\",\"section\":\"$sec\"}" "$S/api/tv/key" >/dev/null 2>&1; touch $TV/kick ) &
       echo "tv: key $k $i";;
  *) echo "tv: unknown request $*";;
  esac; }

# ---- the boot message -----------------------------------------------------------------------------------------------
# The loaded menu shows a short message in the middle of the Home menu (omenu.sh bootmsg; player/omenu/omcore.h).
# oppo-dv-mkv's own boot message (its bootmsg.sh show: from 25 s of uptime on, about 11 s) or big message (bigmsg.sh)
# comes first, and ours never over it: it is asked for once dvmkv.sh is past the step that starts that message (its
# last step, "sleep 90", is running; or dvmkv.sh no longer runs) and no such message runs, 3 checks in a row (the
# message's process starts in the background just before); at most until 240 s of uptime. (The menu also waits while
# the player's tip popup, where those messages show, is on screen.)
DV=${DAC71_DV:-/mnt/ubi_boot/oppo-dv-mkv}
PROC=${DAC71_PROC:-/proc}
# pids_of REGEX PATTERN: the processes whose command line (arguments joined by spaces, one after the last) matches the
# case PATTERN; REGEX (grep) picks the candidates first, with brackets so that grep's own command line does not match
pids_of(){ for f in $(grep -l "$1" $PROC/[0-9]*/cmdline 2>/dev/null); do
  c=$( { tr '\0' ' ' < $f; } 2>/dev/null); case "$c" in $2) p=${f#$PROC/}; echo ${p%/cmdline};; esac; done; }
dv_msg_on(){ [ -n "$(pids_of 'oppo-dv-mkv.*msg[.]sh' '*/oppo-dv-mkv/bootmsg.sh show *')$(pids_of 'bigmsg[.]sh' '*/bigmsg.sh show *')$(pids_of 'bigmsg[.]sh' '*/bigmsg.sh keep *')" ]; }
dv_past(){
  m=" $(pids_of 'oppo-dv-mkv/dvmkv[.]sh' '*/oppo-dv-mkv/dvmkv.sh*' | tr '\n' ' ')"
  [ "$m" = " " ] && return 0
  for p in $(pids_of '^[s]leep' 'sleep 90 '); do
    pp=$(sed -n 's/^PPid:[[:space:]]*//p' $PROC/$p/status 2>/dev/null)
    case "$m" in *" $pp "*) return 0;; esac
  done
  return 1; }
dv_msg_wait(){
  [ -f $DV/dvmkv.sh ] || return 0
  n=0; seen=
  while [ "$(up)" -lt ${DAC71_BM_LIMIT:-240} ]; do
    if dv_msg_on; then n=0; seen=1
    elif dv_past; then n=$((n + 1)); [ $n -ge 3 ] && { [ -n "$seen" ] && seen=over || seen=none; echo "oppo-dv-mkv's message $seen"; return 0; }
    else n=0; fi
    sleep ${DAC71_DVSTEP:-1}
  done
  echo "oppo-dv-mkv still busy at ${DAC71_BM_LIMIT:-240} s of uptime"; }
boot_msg(){
  [ -e $D/bootmsg.off ] && { echo "boot message: off (bootmsg.off)"; return 0; }
  w=$(dv_msg_wait)
  echo "boot message: ${w:+$w, }$(sh $D/omenu.sh bootmsg 2>&1)"; }
[ "$1" = dvwait ] && { dv_msg_wait; exit 0; }

# ---- stock now-playing (only with the flag file stock-nowplaying) -----------------------------------------------------
# The player's own music page over the USB DAC input (player/omenu, omcore.h "stock now-playing"). While the patch's
# playback side wants it ($RUN/np/want: the USB DAC input plays), a poller asks the server every second
# (GET $SERVER/api/tv/nowplaying; 200 = what plays, 204 = nothing of the server's) and writes the answer to np.txt
# (tmp + rename), then downloads its "cover <file> <url>" when not there yet (to <file>.tmp, renamed when complete) and
# deletes the other files; 204, or 3 failures in a row: np.txt removed (the page goes). It stops with want or the flag
# file gone. Keys: the playback side's np/req.NNNNNN "key <word>" -> POST $SERVER/api/tv/key {"key": .., "item": "",
# "section": "stock-nowplaying"}, then np.txt fetched at once.
NP=$RUN/np
np_on(){ [ -f $NP/want ] && [ -f $D/stock-nowplaying ]; }
# The page closed (OMUSIC, omusic-app.on): a playback started from elsewhere (the phone) while the TV shows the Home
# menu or any other screen; the server switches to the USB input and makes "reopen <token>" pending, but no page polls
# the scene (tv_poll runs only while the page is alive), so nothing would set the flag.
# The reopen poller (patch 1.5.7): one per start ($RUN/reopen.pid; the helper's loop starts it, rp_step, once the flag
# file is there; never stopped), GET $SERVER/api/tv/reopen every 0.5 s (patch 1.5.9; every second before) (200
# "reopen <digits>" while one is pending, at most 30 s; 204 none), the token handled as tv_fetch does (tv_reopen):
# the flag set, the patch's reopen watch (1.5.9) then resumes OMUSIC over the USB input's screen by itself, no key
# (before 1.5.9 the server's SETUP key did it through Setup). Skipped while the page is alive (its own poller reads the
# same line in the scene), while the flag file is gone, and with no server (server.conf read again every 5 s).
# curl -m 2 only (never the OPPO's IP control port); after 5 failures in a row every 5 s, every 0.5 s again after a
# success. Builtins otherwise (read, test): no cat/cut per round (busybox sleep takes fractions: sleep 0.1 above).
# Patch 1.5.14: the request says the patch's version as an integer (?v=1514 for 1.5.14: major * 1000 + minor * 100 +
# patch, from the version file; 0 when unreadable): from 1514 on the patch opens OMUSIC by itself on "reopen" in every
# idle case and eats a SETUP key that follows, so the server may stop sending SETUP to it.
RP_FAST=${DAC71_RP_FAST:-0.5}; RP_SLOW=${DAC71_RP_SLOW:-5}; RP=
rp_ver(){ v=; [ -f $D/version ] && read v < $D/version; v=${v%%-*}; set -- $(echo "$v" | tr . ' ')
  case "$1$2$3" in ''|*[!0-9]*) echo 0;; *) [ $# = 3 ] && echo $(( $1 * 1000 + $2 * 100 + $3 )) || echo 0;; esac; }
rp_alive(){ [ -f $TV/alive ] || return 1; a=; read a < $TV/alive; case "$a" in ''|*[!0-9]*) return 1;; esac
  read u r < /proc/uptime; [ $(( ${u%.*} - a )) -lt 30 ]; }   # tv_alive with builtins only
rp_poll(){
  mkdir -p $TV; S=$(tv_server); bad=0; PV=$(rp_ver)
  while :; do
    t=$RP_FAST
    if [ -z "$S" ]; then t=$RP_SLOW; S=$(tv_server)
    elif [ -f $D/omusic-app.on ] && ! rp_alive; then
      rm -f $RUN/reopen.new
      c=$(curl -s -m 2 -o $RUN/reopen.new -w '%{http_code}' "$S/api/tv/reopen?v=$PV" 2>/dev/null) || c=000
      case "$c" in
      200) bad=0; w=; r=; [ -f $RUN/reopen.new ] && read w r < $RUN/reopen.new; [ "$w" = reopen ] && tv_reopen "$r";;
      204) bad=0;;
      *) bad=$((bad + 1)); [ $bad -ge 5 ] && { t=$RP_SLOW; S=$(tv_server); };;
      esac
    fi
    sleep $t
  done; }
rp_step(){    # the helper's loop: the reopen poller started once the flag file is there, never twice
  [ -f $D/omusic-app.on ] || return 0
  [ -n "$RP" ] && kill -0 $RP 2>/dev/null && return 0
  p=; [ -f $RUN/reopen.pid ] && read p < $RUN/reopen.pid
  case "$p" in ''|*[!0-9]*) ;; *) kill -0 $p 2>/dev/null && { RP=$p; return 0; };; esac
  rp_poll </dev/null >/dev/null 2>&1 & RP=$!; echo $RP > $RUN/reopen.pid; echo "reopen: polling"; }

np_polling(){ [ -f $NP/poll.pid ] && kill -0 $(cat $NP/poll.pid) 2>/dev/null; }
np_fetch(){   # 0 np.txt written or removed as the server says, 1 failed
  c=$(curl -s -m 4 -o $NP/np.new -w '%{http_code}' "$S/api/tv/nowplaying") || c=000
  [ "$c" = 204 ] && { rm -f $NP/np.new $NP/np.txt; return 0; }
  [ "$c" = 200 ] && [ -s $NP/np.new ] && grep -q '^np ' $NP/np.new || { rm -f $NP/np.new; return 1; }
  set -- $(sed -n 's/^cover //p' $NP/np.new | sed -n 1p); f=$(echo "$1" | tr -cd 'A-Za-z0-9._-'); u=$2
  case "$f" in *..*) f=;; esac
  for g in $NP/*; do n=${g##*/}; case " np.txt np.new want poll.pid kick req.tmp $f " in *" $n "*) ;; *) case "$n" in req.[0-9]*) ;; *) rm -f "$g";; esac;; esac; done
  mv -f $NP/np.new $NP/np.txt
  if [ -n "$f" ] && [ ! -f $NP/$f ]; then
    case "$u" in http://*) ;; /*) u="$S$u";; *) u=;; esac
    [ -n "$u" ] && { curl -s -f -m 10 -o $NP/$f.tmp "$u" && mv -f $NP/$f.tmp $NP/$f; rm -f $NP/$f.tmp; }
  fi
  return 0; }
np_poll(){
  S=$(tv_server); [ -n "$S" ] || return 0
  bad=0
  while np_on; do
    if np_fetch; then bad=0; else bad=$((bad + 1)); [ $bad -ge 3 ] && rm -f $NP/np.txt; fi
    n=0; while [ $n -lt 10 ] && [ ! -f $NP/kick ]; do sleep 0.1; n=$((n + 1)); done   # 1 s, or at once after a key
    rm -f $NP/kick
  done
  rm -f $NP/np.txt $NP/poll.pid; }
np_step(){    # the helper's loop: the poller started while wanted, the keys sent
  [ -d $NP ] || return 0
  np_on && ! np_polling && { np_poll </dev/null >/dev/null 2>&1 & echo $! > $NP/poll.pid; echo "np: polling"; }
  for f in $NP/req.[0-9]*; do
    [ -f "$f" ] || continue
    set -- $(sed -n 1p "$f" | tr -cd 'a-z '); rm -f "$f"
    [ "$1" = key ] && [ -n "$2" ] && np_on || continue
    S=$(tv_server); [ -n "$S" ] || continue
    ( curl -s -m 5 -X POST -H 'Content-Type: application/json' \
        -d "{\"key\":\"$2\",\"item\":\"\",\"section\":\"stock-nowplaying\"}" "$S/api/tv/key" >/dev/null 2>&1; touch $NP/kick ) &
    echo "np: key $2"
  done; }

# ---- the menu's helper --------------------------------------------------------------------------------------------
SEQ=0; RESTART=
running_update(){ [ -f $RUN/update.pid ] && kill -0 $(cat $RUN/update.pid) 2>/dev/null; }
# the last update.log line as a code the menu translates: ok <version> | new <version> | unreached | failed
upd_code(){ l=$(sed -n '$p' $D/update.log 2>/dev/null | cut -c21-)
  case "$l" in
  '') ;;
  "up to date ("*")") v=${l#up to date (}; echo "ok ${v%)}";;
  *" not reached") echo unreached;;
  *" -> "*": INSTALLED"*) v=${l#* -> }; echo "new ${v%%:*}";;   # not "NOT INSTALLED"
  *) echo failed;;
  esac; }
status(){
  m=$( { mch_na || sh $D/mchfix.sh status 2>&1; } | sed -n 1p | clean)
  if running_update; then u=running; else u=$(upd_code | clean); fi
  { echo "seq=$SEQ"; echo "mch=$m"; echo "vidinfo=$(vidinfo_who)"; echo "update=$u"; echo "restart=$RESTART"; } \
    > $RUN/menu.status.tmp && mv -f $RUN/menu.status.tmp $RUN/menu.status; }
handle(){ case "$1" in
  status) ;;
  mch) echo "mch: $(mch_apply | sed -n 1p)";;
  vidinfo) if [ -e $D/vidinfo.off ]; then vidinfo_stop; echo "vidinfo: ours stopped"
           elif [ "$(vidinfo_who)" = stopped ]; then vidinfo_start; sleep 1; echo "vidinfo: started"
           else echo "vidinfo: $(vidinfo_who) runs"; fi;;
  update) if running_update; then echo "update: already running"
          else ( DAC71_UPDATE_TRIES=1 DAC71_UPDATE_NOW=1 sh $D/update.sh </dev/null >/dev/null 2>&1; rm -f $RUN/update.pid ) &
               echo $! > $RUN/update.pid; echo "update: asked"; fi;;
  tv\ *) set -- $1; shift; tv "$@";;
  restart) m=$(mch_apply | sed -n 1p); vidinfo_stop; sleep 1
           [ ! -e $D/vidinfo.off ] && [ "$(vidinfo_who)" = stopped ] && { vidinfo_start; sleep 1; }
           case "$m" in on*|off*|already*|n/a*) RESTART=ok;; *) RESTART=failed;; esac
           echo "restart: $RESTART (channels 3-8 $m, vidinfo $(vidinfo_who))";;
  *) echo "unknown request: $1";;
  esac; }
watch(){
  mkdir -p $RUN; status; upd=0
  while :; do
    n=0
    for f in $RUN/req.[0-9]*; do
      [ -f "$f" ] || continue
      v=$(sed -n 1p "$f" | tr -cd 'A-Za-z0-9 ._-'); rm -f "$f"; SEQ=$((1${f##*.} - 1000000))
      printf '%s #%s %s: ' "$(cut -d' ' -f1 /proc/uptime)" $SEQ "$v"
      handle "$v"; n=1                       # not in $(...): what it starts must not hold a pipe, RESTART must stay
    done
    if running_update; then upd=1; elif [ $upd = 1 ]; then upd=0; n=1; fi   # an update's end changes the page
    [ $n = 1 ] && status
    np_step; rp_step
    if [ -f $TV/alive ] || [ -f $NP/want ]; then sleep 0.1; else sleep 1; fi   # the TV page's / stock page's keys: quicker
  done; }
[ "$1" = watch ] && { mkdir -p $RUN; watch >> $RUN/helper.log 2>&1; exit 0; }

# ---- at start ---------------------------------------------------------------------------------------------------------
dlna(){
  c=$(cat $D/dlna.pending 2>/dev/null); case "$c" in ''|*[!0-9]*) c=0;; esac
  if [ $c -ge 2 ]; then
    rm -f $D/dlna.pending; sync
    echo "dlna: skipped for this start (fail-safe: the last 2 starts with the hook did not run 150 s after it)"; return
  fi
  mkdir -p $RUN
  sh $D/dlna.sh boot || { rm -f $D/dlna.pending; sync; return; }   # dlna.sh counts the start just before its writes
  [ -f $D/dlna.pending ] || return
  P=$(ps 2>/dev/null | awk '$4 ~ /(^|\/)bdpprog\.1$/{print $1; exit}')
  sleep 150
  [ -n "$P" ] && [ -d /proc/$P ] && { rm -f $D/dlna.pending; sync; echo "dlna: the player still runs 150 s later, fail-safe count cleared"; }
}
menu(){
  c=$(cat $D/menu.pending 2>/dev/null); case "$c" in ''|*[!0-9]*) c=0;; esac
  if [ $c -ge 2 ]; then
    rm -f $D/menu.pending; sync
    echo "menu: skipped for this start (fail-safe: the last 2 starts with it did not run 150 s after it loaded)"; return
  fi
  echo $((c + 1)) > $D/menu.pending; sync
  mkdir -p $RUN
  if ! sh $D/omenu.sh on; then rm -f $D/menu.pending; sync; echo "menu: not loaded"; return; fi
  sh $D/dac71.sh watch </dev/null >/dev/null 2>&1 &
  echo "menu: helper started"
  boot_msg &
  P=$(ps 2>/dev/null | awk '$4 ~ /(^|\/)bdpprog\.1$/{print $1; exit}')
  sleep 150
  [ -n "$P" ] && [ -d /proc/$P ] && { rm -f $D/menu.pending; sync; echo "menu: the player still runs 150 s later, fail-safe count cleared"; }
}
{
  echo "start $(date), uptime $(cut -d' ' -f1 /proc/uptime)s"
  mkdir -p $RUN; rm -f $RUN/model
  if [ -f $D/model.sh ]; then MS=$(sh $D/model.sh wait ${DAC71_MODEL_WAIT:-120} 2>&1 | sed -n 1p); else MS="unknown (no model.sh)"; fi
  MODEL=${MS%% *}; echo "model: $MS"
  case "$MODEL" in 203|205) echo $MODEL > $RUN/model;; *) MODEL=unknown;; esac
  if [ $MODEL = 205 ]; then
    n=0
    until sh $D/mchfix.sh check >/dev/null 2>&1; do
      n=$((n+1)); [ $n -gt 180 ] && { echo "player driver not ready after 180 s: $(sh $D/mchfix.sh check 2>&1)"; exit 1; }
      sleep 1
    done
    sleep 5
    if [ -e $D/mch.off ]; then echo "mchfix: off (mch.off)"; else echo "mchfix: $(sh $D/mchfix.sh on 2>&1)"; fi
  else echo "mchfix: not applied ($(mch_na))"; fi
  if [ ! -x $D/vidinfo ] || [ -e $D/vidinfo.off ]; then echo "vidinfo: off"
  elif [ "$(vidinfo_who)" != stopped ]; then echo "vidinfo: already running ($(vidinfo_who)), not started"
  else vidinfo_start; echo "vidinfo: started (port 8436)"
  fi
  if [ -f $D/update.sh ] && [ -f $D/server.conf ]; then
    sh $D/update.sh </dev/null >/dev/null 2>&1 &
    echo "updates: asked to $(sed -n 's/^SERVER=//p' $D/server.conf) (update.log)"
  fi
  if [ ! -f $D/dlna.sh ]; then :
  elif [ -e $D/dlna.off ]; then echo "dlna: off (dlna.off)"
  else dlna </dev/null > $D/dlna.log 2>&1 & echo "dlna: loading in the background (dlna.log)"
  fi
  if [ ! -f $D/omenu.sh ]; then :
  elif [ -e $D/menu.off ]; then echo "menu: off (menu.off)"
  else menu </dev/null > $D/menu.log 2>&1 & echo "menu: loading in the background (menu.log)"
  fi
} > $D/last.log 2>&1
