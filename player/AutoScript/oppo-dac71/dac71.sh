#!/bin/sh
# OPPO UDP-205 USB DAC 7.1 player patch, run at every start by the boot wrapper: waits for the player's driver, then
# applies mchfix.sh (channels 3-8 of the 7.1 DAC for the USB DAC input, only with the multichannel XMOS firmware)
# unless mch.off is there; starts vidinfo (port 8436: what the USB receiver and the DAC are given, for apps like
# OPPO Music) unless one already runs (oppo-dv-mkv starts its own earlier at boot) or vidinfo.off is there; asks its
# server (server.conf) for updates; then loads the patch's own row in the player's Setup menu (omenu.sh; named
# OPPO Music or USB DAC 7.1 after menu.conf) unless menu.off is there, and runs the menu's helper.
# Logs of the last start: /mnt/ubi_boot/oppo-dac71/last.log, menu.log; the helper's: /tmp/oppo-dac71/helper.log
#   sh dac71.sh           at start (the boot wrapper)
#   sh dac71.sh watch     the menu's helper: runs what the menu asks (/tmp/oppo-dac71/req.NNNNNN, one word each:
#                         status, mch, vidinfo, update, restart) and writes what it shows (/tmp/oppo-dac71/menu.status)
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
mch_apply(){ if [ -e $D/mch.off ]; then sh $D/mchfix.sh off 2>&1; else sh $D/mchfix.sh on 2>&1; fi; }
clean(){ tr -cd '\40-\176' | cut -c1-46; }   # what the menu can show: printable ASCII, one value

# ---- the menu's helper --------------------------------------------------------------------------------------------
SEQ=0; RESTART=
running_update(){ [ -f $RUN/update.pid ] && kill -0 $(cat $RUN/update.pid) 2>/dev/null; }
# the last update.log line as a code the menu translates: ok <version> | new <version> | unreached | failed
upd_code(){ l=$(sed -n '$p' $D/update.log 2>/dev/null | cut -c21-)
  case "$l" in
  '') ;;
  "up to date ("*")") v=${l#up to date (}; echo "ok ${v%)}";;
  *" not reached") echo unreached;;
  *" -> "*INSTALLED*) v=${l#* -> }; echo "new ${v%%:*}";;
  *) echo failed;;
  esac; }
status(){
  m=$(sh $D/mchfix.sh status 2>&1 | sed -n 1p | clean)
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
  restart) m=$(mch_apply | sed -n 1p); vidinfo_stop; sleep 1
           [ ! -e $D/vidinfo.off ] && [ "$(vidinfo_who)" = stopped ] && { vidinfo_start; sleep 1; }
           case "$m" in on*|off*|already*) RESTART=ok;; *) RESTART=failed;; esac
           echo "restart: $RESTART (channels 3-8 $m, vidinfo $(vidinfo_who))";;
  *) echo "unknown request: $1";;
  esac; }
watch(){
  mkdir -p $RUN; status; upd=0
  while :; do
    n=0
    for f in $RUN/req.[0-9]*; do
      [ -f "$f" ] || continue
      v=$(sed -n 1p "$f" | tr -cd 'a-z'); rm -f "$f"; SEQ=$((1${f##*.} - 1000000))
      printf '%s #%s %s: ' "$(cut -d' ' -f1 /proc/uptime)" $SEQ "$v"
      handle "$v"; n=1                       # not in $(...): what it starts must not hold a pipe, RESTART must stay
    done
    if running_update; then upd=1; elif [ $upd = 1 ]; then upd=0; n=1; fi   # an update's end changes the page
    [ $n = 1 ] && status
    sleep 1
  done; }
[ "$1" = watch ] && { mkdir -p $RUN; watch >> $RUN/helper.log 2>&1; exit 0; }

# ---- at start ---------------------------------------------------------------------------------------------------------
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
  P=$(ps 2>/dev/null | awk '$4 ~ /(^|\/)bdpprog\.1$/{print $1; exit}')
  sleep 150
  [ -n "$P" ] && [ -d /proc/$P ] && { rm -f $D/menu.pending; sync; echo "menu: the player still runs 150 s later, fail-safe count cleared"; }
}
{
  echo "start $(date), uptime $(cut -d' ' -f1 /proc/uptime)s"
  n=0
  until sh $D/mchfix.sh check >/dev/null 2>&1; do
    n=$((n+1)); [ $n -gt 180 ] && { echo "player driver not ready after 180 s: $(sh $D/mchfix.sh check 2>&1)"; exit 1; }
    sleep 1
  done
  sleep 5
  if [ -e $D/mch.off ]; then echo "mchfix: off (mch.off)"; else echo "mchfix: $(sh $D/mchfix.sh on 2>&1)"; fi
  if [ ! -x $D/vidinfo ] || [ -e $D/vidinfo.off ]; then echo "vidinfo: off"
  elif [ "$(vidinfo_who)" != stopped ]; then echo "vidinfo: already running ($(vidinfo_who)), not started"
  else vidinfo_start; echo "vidinfo: started (port 8436)"
  fi
  if [ -f $D/update.sh ] && [ -f $D/server.conf ]; then
    sh $D/update.sh </dev/null >/dev/null 2>&1 &
    echo "updates: asked to $(sed -n 's/^SERVER=//p' $D/server.conf) (update.log)"
  fi
  if [ ! -f $D/omenu.sh ]; then :
  elif [ -e $D/menu.off ]; then echo "menu: off (menu.off)"
  else menu </dev/null > $D/menu.log 2>&1 & echo "menu: loading in the background (menu.log)"
  fi
} > $D/last.log 2>&1
