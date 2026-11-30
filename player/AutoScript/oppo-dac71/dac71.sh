#!/bin/sh
# OPPO UDP-205 USB DAC 7.1 player patch, run at every start by the boot wrapper: waits for the player's driver, then
# applies mchfix.sh (channels 3-8 of the 7.1 DAC for the USB DAC input, only with the multichannel XMOS firmware);
# then starts vidinfo (port 8436: what the USB receiver and the DAC are given, for apps like OPPO Music) unless one
# already runs (oppo-dv-mkv starts its own earlier at boot) or the file vidinfo.off is there.
# Log of the last start: /mnt/ubi_boot/oppo-dac71/last.log
D=/mnt/ubi_boot/oppo-dac71
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
{
  echo "start $(date), uptime $(cut -d' ' -f1 /proc/uptime)s"
  n=0
  until sh $D/mchfix.sh check >/dev/null 2>&1; do
    n=$((n+1)); [ $n -gt 180 ] && { echo "player driver not ready after 180 s: $(sh $D/mchfix.sh check 2>&1)"; exit 1; }
    sleep 1
  done
  sleep 5
  echo "mchfix: $(sh $D/mchfix.sh on 2>&1)"
  if [ ! -x $D/vidinfo ] || [ -e $D/vidinfo.off ]; then echo "vidinfo: off"
  elif ps | grep -q "[v]idinfo serve"; then echo "vidinfo: already running (oppo-dv-mkv's), not started"
  else $D/vidinfo serve -p 8436 </dev/null >/tmp/vidinfo-dac71.log 2>&1 &
    echo "vidinfo: started (port 8436)"
  fi
  if [ -f $D/update.sh ] && [ -f $D/server.conf ]; then
    sh $D/update.sh </dev/null >/dev/null 2>&1 &
    echo "updates: asked to $(sed -n 's/^SERVER=//p' $D/server.conf) (update.log)"
  fi
} > $D/last.log 2>&1
