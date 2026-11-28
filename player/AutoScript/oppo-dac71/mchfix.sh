#!/bin/sh
# OPPO UDP-205 USB DAC 7.1 player patch: 8-channel USB audio through the XMOS USB DAC (bdpdrv1 kernel RAM patch). usage: on|off|status|check
# The UDP-205's XMOS XU216 is wired to all four data lines of the 7.1 board's ES9038PRO, but OPPO's XMOS firmware
# only sends two channels, so ES9038_Set_Volume_MCH mutes channels 3-8 (regs 0x12..0x17 = 0xff) for every source
# other than the player. It also mutes 3-8 / 7-8 after the channel count of what the player itself last decoded.
# The call to ui1GetAudSrcChNum goes to a stub (source: mch.S) that, for the USB DAC source only and only when the
# XMOS firmware reports version 0x03xx (register 3 of I2C 0x3C, read at each call: our multichannel firmware; OPPO's
# are 0x01xx, our stereo diagnostic firmware 0x0200), gives channels 3-8 the volume like channels 1-2. Everything
# else (player, optical, coaxial, OPPO's XMOS firmware) goes through the driver's own code, unchanged.
# The stub lives over _Cmd_ImgResz_WtBurn, a burn-in test only the driver CLI table reaches (its entry now returns 0).
# Checked on the RU 65-0131 driver (the code is checked by its bytes: any other build that differs is refused).
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
grep -q "^bdpdrv1 .* 0x7e8d3000 " /proc/modules || { echo "bdpdrv1 not at 0x7e8d3000 (unsupported firmware)"; exit 1; }
# virtual -> physical through the kernel page tables (swapper pgd at PA 0x4000), then /dev/mem
u32(){ dd if=/dev/mem bs=4 skip=$(( $1 / 4 )) count=1 2>/dev/null | hexdump -v -e '1/4 "%u"'; }
pa(){ l1=$(u32 $((0x4000 + ($1 >> 20) * 4))); [ $((l1 & 3)) = 2 ] && { echo $(( (l1 & 0xfff00000) | ($1 & 0xfffff) )); return; }
      pte=$(u32 $(( (l1 & 0xfffffc00) + (($1 >> 12) & 0xff) * 4 ))); echo $(( (pte & 0xfffff000) | ($1 & 0xfff) )); }
rdm(){ dd if=/dev/mem bs=1 skip=$(pa $1) count=$2 2>/dev/null | hexdump -v -e "$2/1 \"%02x\""; }   # within one page
wrm(){ printf "$(echo $2 | sed 's/../\\x&/g')" | dd of=/dev/mem bs=1 seek=$(pa $1) conv=notrunc 2>/dev/null; }   # hex string
wr4(){ printf "$(echo $2 | sed 's/../\\x&/g')" | dd of=/dev/mem bs=4 seek=$(( $(pa $1) / 4 )) count=1 conv=notrunc 2>/dev/null; }   # one aligned word, one write
S1=0x7eb9213c; S1ORIG=ed7c00eb; S1PAT=8dedf6ea            # ES9038_Set_Volume_MCH: bl ui1GetAudSrcChNum -> b mch
CAVE=0x7e94d770; CLEN=108                                 # 27 words
STUB=0000a0e31eff2fe1043095e5010053e31300001a08d04de20030a0e300308de53c00a0e30310a0e30d20a0e18c1d09eb0030dde508d08de2030053e30800001a1260a0e34800a0e30610a0e10420a0e1721d09eb016086e2180056e3f8ffff3a811209ea478f09eb581209ea
CORIG=10402de90030a0e328d04de21e108de218008de214308de560309fe5002093e51e208de5042093e5b830d3e122208de5022ba0e3b632cde144309fe500308de50430a0e304308de514308de208308de57f30a0e3c7acfbeb0040a0e124009fe5e3cafaeb000054e3010000aa
# fingerprints: the code the stub joins (after the call, and the function's tail), the source test earlier in the
# function, and the start of the three functions the stub calls
state(){
  [ "$(rdm 0x7eb92140 48)" = 020050e30300001a0c30d5e5010053e3ff40a0030200000a043095e5000053e3ff40a0131210a0e30420a0e14800a0e3 ] || { echo "unexpected code at ES9038_Set_Volume_MCH 0x7eb92140"; return 1; }
  [ "$(rdm 0x7eb921d8 32)" = ec0a00eb0520dde54800a0e30f10a0e3012082e3e70a00eb08d08de27080bde8 ] || { echo "unexpected code at ES9038_Set_Volume_MCH 0x7eb921d8"; return 1; }
  [ "$(rdm 0x7eb92080 28)" = 0c30d5e5010053e32b00001a64319fe5043093e5000053e32700001a ] || { echo "unexpected code at ES9038_Set_Volume_MCH 0x7eb92080"; return 1; }
  [ "$(rdm 0x7eb94dd4 16)" = 30402de914d04de200e0a0e310c08de2 ] || { echo "unexpected code at ADAC_Read1 0x7eb94dd4"; return 1; }
  [ "$(rdm 0x7eb94d90 16)" = 7f402de90030a0e314308de500e0a0e1 ] || { echo "unexpected code at ADAC_Write1 0x7eb94d90"; return 1; }
  [ "$(rdm 0x7ebb14f8 16)" = 14309fe507402de906108de2000093e5 ] || { echo "unexpected code at ui1GetAudSrcChNum 0x7ebb14f8"; return 1; }
  s1=$(rdm $S1 4); c=$(rdm $CAVE $CLEN)
  case "$s1" in $S1ORIG|$S1PAT) ;; *) echo "unexpected $s1 at $S1"; return 1;; esac
  if [ "$c" = $STUB ]; then [ $s1 = $S1PAT ] && echo on || echo off
  elif [ "$c" = $CORIG ] && [ $s1 = $S1ORIG ]; then echo off
  else echo "unexpected bytes in the cave at $CAVE"; return 1; fi; }
s=$(state) || { echo "$s, nothing written"; exit 1; }
case "$1" in
check) echo "compatible ($s)";;
on)  [ $s = on ] && { echo "already on"; exit 0; }
     wrm $CAVE $STUB; [ "$(rdm $CAVE $CLEN)" = $STUB ] || { echo "cave write failed"; exit 1; }
     wr4 $S1 $S1PAT; s=$(state); echo "on ($s)"; [ "$s" = on ] || exit 1;;
off) [ $s = off ] && [ "$(rdm $CAVE $CLEN)" = $CORIG ] && { echo "already off"; exit 0; }
     wr4 $S1 $S1ORIG; wrm $CAVE $CORIG; s=$(state); echo "off ($s)"; [ "$s" = off ] || exit 1;;
*)   echo $s;;
esac
