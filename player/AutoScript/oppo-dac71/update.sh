#!/bin/sh
# oppo-dac71 automatic update, run in the background by dac71.sh at every start. When the patch was installed from
# OPPO USB Music or Emby.Oppo (or with the USB stick they prepare), server.conf holds that server's address (for
# Emby.Oppo, a path of its plugin: $SERVER/api/oppo-patch/... are its routes): the patch tells it its
# version and whether channels 3-8 are on (shown in the app's settings; n_a_UDP-203 on a UDP-203), asks whether a newer version is there and, if
# so, installs it with its own installer (applied at once, the boot hook updated in place), then says how it went.
# It talks to that server only. Only the player's own tools: curl, md5sum, gunzip, tar, awk, sed.
# Log: /mnt/ubi_boot/oppo-dac71/update.log. To turn it off: create /mnt/ubi_boot/oppo-dac71/update.off.
D=/mnt/ubi_boot/oppo-dac71
T=/tmp/oppo-dac71-update
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
# update.off stops the check at start only: the Setup menu's "Check for updates" asks anyway (DAC71_UPDATE_NOW=1)
[ -f $D/server.conf ] || exit 0
[ -e $D/update.off ] && [ -z "$DAC71_UPDATE_NOW" ] && exit 0
SERVER=$(sed -n 's/^SERVER=//p' $D/server.conf | sed -n '1p')
case "$SERVER" in http://*) ;; *) exit 0 ;; esac
HAVE=$(cat $D/version 2>/dev/null || echo 0)
# channels 3-8 (mchfix.sh): only on a UDP-205; elsewhere n_a_UDP-203 (or n_a_unknown: the model not found), as
# dac71.sh's start found it ($RUN/model, written only when sure), else model.sh's look now
M=$(cat ${DAC71_RUN:-/tmp/oppo-dac71}/model 2>/dev/null); case "$M" in 203|205) ;; *) M=$(sh $D/model.sh 2>/dev/null | sed -n '1s/ .*//p');; esac
case "$M" in
205) CH=$(sh $D/mchfix.sh status 2>/dev/null | sed -n '1p' | sed 's/[^A-Za-z0-9._-]/_/g');;
203) CH=n_a_UDP-203;;
*) CH=n_a_unknown;;
esac
V=""
log() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >>$D/update.log; }
enc() { echo "$*" | sed 's/[^A-Za-z0-9._-]/+/g'; }
report() {  # $1: updated | failed, $2: what happened (shown in the app)
  curl -s -m 10 -o /dev/null "$SERVER/api/oppo-patch/report?have=$HAVE&mchfix=$CH&event=$1&to=$V&result=$(enc "$2")"
}
newer() {   # is $1 a higher dotted version than $2?
  awk -v a="$1" -v b="$2" 'BEGIN { n = split(a, x, "."); m = split(b, y, "."); k = n > m ? n : m
    for (i = 1; i <= k; i++) { if (x[i] + 0 > y[i] + 0) exit 0; if (x[i] + 0 < y[i] + 0) exit 1 } exit 1 }'
}
# the network and OPPO USB Music may come up after the player: try for about five minutes (once when the player's
# Setup menu asks: DAC71_UPDATE_TRIES=1)
TRIES=${DAC71_UPDATE_TRIES:-21}; case "$TRIES" in ''|*[!0-9]*) TRIES=21;; esac
i=0
until M=$(curl -s -m 10 "$SERVER/api/oppo-patch/manifest?have=$HAVE&mchfix=$CH") && echo "$M" | grep -q '^version='; do
  i=$((i + 1)); [ $i -ge $TRIES ] && { log "$SERVER not reached"; exit 0; }
  sleep 15
done
V=$(echo "$M" | sed -n 's/^version=//p'); SUM=$(echo "$M" | sed -n 's/^md5=//p')
newer "$V" "$HAVE" || { log "up to date ($HAVE)"; exit 0; }
rm -rf $T; mkdir -p $T
fail() { log "$V: $1"; report failed "$1"; rm -rf $T; exit 0; }
curl -s -m 180 -o $T/patch.tar.gz "$SERVER/api/oppo-patch/bundle.tar.gz" || fail "download failed"
[ "$(md5sum $T/patch.tar.gz | awk '{print $1}')" = "$SUM" ] || fail "download damaged"
(cd $T && gunzip -c patch.tar.gz | tar -xf -) && [ -f $T/AutoScript/install.sh ] || fail "not a player patch"
cp $D/server.conf $T/AutoScript/oppo-dac71/server.conf
[ -f $D/menu.conf ] && cp $D/menu.conf $T/AutoScript/oppo-dac71/menu.conf   # the app that installed the patch
# the Emby tile's option as installed: kept, never added nor removed by an update
if [ -f $D/emby.conf ]; then cp $D/emby.conf $T/AutoScript/oppo-dac71/emby.conf; else rm -f $T/AutoScript/oppo-dac71/emby.conf; fi
# (the flag files the menu or the app set, menu.off, mch.off…, stay in $D: the installer never removes them, except
# menu.off and mch.off when another app takes over from app=emby, which an update never is)
DAC71_SRC=$T/AutoScript DAC71_LOG=$D/update.log DAC71_RESULT=$T/result.txt DAC71_LOCK=$T/lock sh $T/AutoScript/install.sh
R=$(cat $T/result.txt 2>/dev/null)
log "$HAVE -> $V: $R"
case "$R" in *": INSTALLED"*) report updated "$R" ;; *) report failed "${R:-the installer said nothing}" ;; esac   # not "NOT INSTALLED"
rm -rf $T
