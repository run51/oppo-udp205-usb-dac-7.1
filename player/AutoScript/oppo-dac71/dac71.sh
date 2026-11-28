#!/bin/sh
# OPPO UDP-205 USB DAC 7.1 player patch, run at every start by the boot wrapper: waits for the player's driver, then
# applies mchfix.sh (channels 3-8 of the 7.1 DAC for the USB DAC input, only with the multichannel XMOS firmware).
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
} > $D/last.log 2>&1
