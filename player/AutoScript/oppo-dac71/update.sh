#!/bin/sh
# oppo-dac71 automatic update, run in the background by dac71.sh at every start. When the patch was installed from
# OPPO USB Music (or with the USB stick it prepares), server.conf holds that server's address: the patch asks it
# whether a newer version is there and, if so, installs it with its own installer (applied at once, the boot hook
# updated in place). Only the player's own tools: curl, md5sum, gunzip, tar, awk, sed.
# Log: /mnt/ubi_boot/oppo-dac71/update.log. To turn it off: create /mnt/ubi_boot/oppo-dac71/update.off.
D=/mnt/ubi_boot/oppo-dac71
T=/tmp/oppo-dac71-update
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
[ -f $D/server.conf ] && [ ! -e $D/update.off ] || exit 0
SERVER=$(sed -n 's/^SERVER=//p' $D/server.conf | sed -n '1p')
case "$SERVER" in http://*) ;; *) exit 0 ;; esac
HAVE=$(cat $D/version 2>/dev/null || echo 0)
log() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >>$D/update.log; }
newer() {   # is $1 a higher dotted version than $2?
  awk -v a="$1" -v b="$2" 'BEGIN { n = split(a, x, "."); m = split(b, y, "."); k = n > m ? n : m
    for (i = 1; i <= k; i++) { if (x[i] + 0 > y[i] + 0) exit 0; if (x[i] + 0 < y[i] + 0) exit 1 } exit 1 }'
}
# the network and OPPO USB Music may come up after the player: try for about five minutes
i=0
until M=$(curl -s -m 10 "$SERVER/api/oppo-patch/manifest") && echo "$M" | grep -q '^version='; do
  i=$((i + 1)); [ $i -gt 20 ] && { log "$SERVER not reached"; exit 0; }
  sleep 15
done
V=$(echo "$M" | sed -n 's/^version=//p'); SUM=$(echo "$M" | sed -n 's/^md5=//p')
newer "$V" "$HAVE" || { log "up to date ($HAVE)"; exit 0; }
rm -rf $T; mkdir -p $T
curl -s -m 180 -o $T/patch.tar.gz "$SERVER/api/oppo-patch/bundle.tar.gz" || { log "$V: download failed"; rm -rf $T; exit 0; }
[ "$(md5sum $T/patch.tar.gz | awk '{print $1}')" = "$SUM" ] || { log "$V: download damaged"; rm -rf $T; exit 0; }
(cd $T && gunzip -c patch.tar.gz | tar -xf -) && [ -f $T/AutoScript/install.sh ] || { log "$V: not a player patch"; rm -rf $T; exit 0; }
cp $D/server.conf $T/AutoScript/oppo-dac71/server.conf
DAC71_SRC=$T/AutoScript DAC71_LOG=$D/update.log DAC71_RESULT=$T/result.txt DAC71_LOCK=$T/lock sh $T/AutoScript/install.sh
log "$HAVE -> $V: $(cat $T/result.txt 2>/dev/null)"
rm -rf $T
