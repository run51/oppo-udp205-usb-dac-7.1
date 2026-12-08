#!/bin/sh
# OPPO UDP-203 / UDP-205 player patch: which player this is. The two models run the same player program and kernel
# driver (one "UDP20X" firmware, one jailbreak); the model is chosen at run time from a byte of the front panel's
# microcontroller (MCU). The patch's audio parts (mchfix.sh: the 7.1 board's ES9038PRO and the XMOS USB receiver) are
# for the UDP-205 only; everything else (Setup row, TV page, vidinfo, updates, DLNA disc images) is common.
# usage: sh model.sh [wait [SECONDS]]   prints one line: 203 | 205 | unknown, then how it was found
#   (no argument: one look; wait: looks again every second until a sure answer, at most SECONDS, default 120)
# Ways, the first sure one wins:
#   force    the file model.force next to this script (or $MODEL_FORCE) holding 203 or 205: the owner's override
#   program  g_model 0x1342db8 of the running player program (/proc/<pid>/mem): 0 UDP-203, 1 UDP-205, 2 BO-203, 3
#            BO-205, 5 Atlantis (string table 0x7b6be4); OPPO's own "UDP-205 family" test is (g_model & ~2) == 1
#            (#SIS 0xa7557e, setup_menu_06_select 0x85f5e0). Written once by model_read_from_mcu 0x7de424 (ioctl
#            0x40047312 on /dev/i2c, MCU command {0x0e, 3}, byte 3 of the answer; 0 when /dev/i2c fails), called by
#            am_register_all_apps 0x7a66d8 before it registers the apps: read only once Setup's category list exists
#            (0x126af08 != 0, as omenu.sh waits for it), and only in the program these fingerprints know (the RU
#            65-0131 jailbreak program and its copies; player/omenu/fp.py MODEL_PLACES)
#   kernel   the bdpdrv1 driver at 0x7e8d3000 (/proc/modules, /proc/kallsyms; /dev/mem through the kernel page
#            tables, read only, as mchfix.sh reads): vMCU_Get_Player_Style 0x7eb92cc8 reads the MCU (I2C 0x13,
#            register 0x50) into fg_earhpone_plug_in+0x12 (0x7eea851e; > 5 -> 0, a failed read -> 0), and
#            ADAC_Detect_DAC 0x7eb93300 sets the DACs it found in the half-word +0x0a (0x7eea8516): 0x2 AK4458,
#            0x8 ES9038, 0x80 none, 0 not probed yet. Sure only when both agree: 205 = model 1 or 3 with the ES9038,
#            203 = model 0 or 2 with the AK4458 and no ES9038 (the UDP-205's dump: model 1, DACs 0x0008). The code
#            that writes them is checked by its bytes first (any other driver build: not used)
# unknown: neither way is sure. The callers then do nothing that is the UDP-205's own (no kernel patch, no XMOS
# request): the same as on a UDP-203.
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/usr/local/bin
case "$0" in */*) MD=${0%/*} ;; *) MD=. ;; esac
PROC=${MODEL_PROC:-/proc}; KSYMS=${MODEL_KSYMS:-/proc/kallsyms}; MODS=${MODEL_MODULES:-/proc/modules}
FORCE=${MODEL_FORCE:-$MD/model.force}
GM=$((0x1342db8)); SETUPW=$((0x126af08))
# fingerprints (file offset:length:md5 of the running program; player/omenu/fp.py make-model): the ELF and program
# headers, model_read_from_mcu 0x7de424 (g_model written), IP control's #SIS 0xa7557e (OPPO's own test of it), Setup's
# category list descriptor and items 0x126aed4 (the readiness word 0x126af08)
FPS="0x0:308:25dfb6e6070502fd48422003cf5ea5f3 0x7d6424:138:5e7f26f32c198a448b133821fc7e3c28
0xa6d57e:204:e272a603938918837841e6578f334add 0x1262ed4:252:c585b258db75a62ed2c9c0e6c9ba344e"
FPS=${MODEL_FPS:-$FPS}   # (host tests only: player/omenu/modeltest.sh's fake program)

name(){ case "$1" in 0|2) echo 203;; 1|3) echo 205;; *) echo unknown;; esac; }

# ---- program -------------------------------------------------------------------------------------------------------
ppid(){ [ -n "$MODEL_PID" ] && { echo $MODEL_PID; return; }
  ps 2>/dev/null | awk '$4 ~ /(^|\/)bdpprog\.1$/{print $1; exit}'; }
by_program(){   # prints "<model> program g_model <v>" when sure; returns 1 otherwise (why on stdout)
  P=$(ppid); [ -n "$P" ] || { echo "program not running"; return 1; }
  X=$PROC/$P/exe; M=$PROC/$P/mem
  for f in $FPS; do o=${f%%:*}; r=${f#*:}
    [ "$(dd if=$X bs=1 skip=$((o)) count=${r%%:*} 2>/dev/null | md5sum | cut -d' ' -f1)" = ${r#*:} ] || { echo "program not known (${f%:*})"; return 1; }
  done
  rd(){ dd if=$M bs=4 skip=$(($1 / 4)) count=1 2>/dev/null | hexdump -v -e '1/4 "%u"'; }
  s=$(rd $SETUPW); case "$s" in ''|0) echo "program not ready (Setup not built)"; return 1;; esac
  v=$(rd $GM); case "$v" in ''|*[!0-9]*) echo "program: g_model unreadable"; return 1;; esac
  [ "$(name $v)" = unknown ] && { echo "program: g_model $v (not a UDP-203 / 205)"; return 1; }
  echo "$(name $v) program g_model $v"; }

# ---- kernel --------------------------------------------------------------------------------------------------------
KBASE=0x7e8d3000; KMODEL=0x7eea851e; KDACS=0x7eea8516
# host tests: MODEL_KMEM, a flat file of the driver's memory from 0x7e8d3000 (no page tables)
u32(){ dd if=/dev/mem bs=4 skip=$(( $1 / 4 )) count=1 2>/dev/null | hexdump -v -e '1/4 "%u"'; }
pa(){ l1=$(u32 $((0x4000 + ($1 >> 20) * 4))); [ $((l1 & 3)) = 2 ] && { echo $(( (l1 & 0xfff00000) | ($1 & 0xfffff) )); return; }
      pte=$(u32 $(( (l1 & 0xfffffc00) + (($1 >> 12) & 0xff) * 4 ))); echo $(( (pte & 0xfffff000) | ($1 & 0xfff) )); }
rdk(){ if [ -n "$MODEL_KMEM" ]; then dd if=$MODEL_KMEM bs=1 skip=$(($1 - KBASE)) count=$2 2>/dev/null | hexdump -v -e "$2/1 \"%02x\""
       else dd if=/dev/mem bs=1 skip=$(pa $1) count=$2 2>/dev/null | hexdump -v -e "$2/1 \"%02x\""; fi; }   # within one page
ksym(){ grep -q "^$1 [tTbBdD] $2[[:space:]]*\[bdpdrv1\]" $KSYMS 2>/dev/null; }
by_kernel(){
  grep -q "^bdpdrv1 .* 0x7e8d3000 " $MODS 2>/dev/null || { echo "driver not at 0x7e8d3000"; return 1; }
  ksym 7eb92cc8 vMCU_Get_Player_Style && ksym 7eb93300 ADAC_Detect_DAC && ksym 7eea850c fg_earhpone_plug_in \
    || { echo "driver: other symbols"; return 1; }
  # vMCU_Get_Player_Style: ldrb r1, [sp, #7]; ldr r2, =fg_earhpone_plug_in; cmp r1, #5; movls / movhi; strb r3, [r2, #0x12]
  [ "$(rdk 0x7eb92d28 32)$(rdk 0x7eb92d78 4)" = 0710dde544209fe5050051e30130a0910030a083000055e31230c2e50250a0e10c85ea7e ] \
    || { echo "driver: unexpected code at vMCU_Get_Player_Style 0x7eb92d28"; return 1; }
  # ADAC_Detect_DAC: the half-word +0x0a cleared, | 2 if AK4458_Detect, | 8 if ES9038_Detect
  [ "$(rdk 0x7eb93300 60)$(rdk 0x7eb933c4 4)" = 13402de90030a0e3b4409fe5ba30c4e1770800eb000050e3ba30d41102308313ba30c41181fdffeb000050e3ba30d41108308313ba30c411ba30d4e10c85ea7e ] \
    || { echo "driver: unexpected code at ADAC_Detect_DAC 0x7eb93300"; return 1; }
  m=$(rdk $KMODEL 1); k=$(rdk $KDACS 2); case "$m$k" in *[!0-9a-f]*|'') echo "driver: unreadable"; return 1;; esac
  m=$((0x$m)); k=$((0x${k#??} * 256 + 0x${k%??}))   # little-endian half-word
  [ $k = 0 ] && { echo "driver: DACs not probed yet"; return 1; }
  case "$m" in
  1|3) [ $((k & 8)) != 0 ] && { echo "205 kernel model $m dacs $k"; return 0; };;
  0|2) [ $((k & 8)) = 0 ] && [ $((k & 2)) != 0 ] && { echo "203 kernel model $m dacs $k"; return 0; };;
  esac
  echo "driver: model $m and DACs $k disagree"; return 1; }

look(){
  f=$(sed -n 1p $FORCE 2>/dev/null | tr -cd '0-9'); case "$f" in 203|205) echo "$f forced ($FORCE)"; return 0;; esac
  a=$(by_program) && { echo "$a"; return 0; }
  b=$(by_kernel) && { echo "$b"; return 0; }
  echo "unknown ($a; $b)"; return 1; }
if [ "$1" = wait ]; then
  t=${2:-120}; case "$t" in ''|*[!0-9]*) t=120;; esac; n=0
  until r=$(look); do n=$((n + 1)); [ $n -ge $t ] && break; sleep ${MODEL_STEP:-1}; done
  echo "$r"
else look; fi
exit 0
