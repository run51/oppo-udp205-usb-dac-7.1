#!/bin/sh
# Host test of the UDP-203 port's shell side: model.sh (the program's g_model in a fake /proc/<pid>/mem, the driver's
# model and DAC bytes in a fake kernel memory, the owner's model.force, the waits), then install.sh, dac71.sh (start
# and helper) and update.sh on a fake UDP-203 (g_model 0: no mchfix, the program's fingerprints as the gate,
# n/a in menu.status and in the update request) and on a fake UDP-205, whose results must be those of the installer
# and start script of patch 1.6.0 (git 57f1ed2), but for the added "model:" lines.
# Real files when there: the RU 65-0131 program (MODEL_PROG=<bdpprog.1>, default ~/projets/oppo-205/firmware/bdpprog)
# with model.sh's own list, the UDP-205's driver dump (MODEL_DUMP=<bdpdrv1-7e8d3000.bin>, default
# ~/projets/oppo-dv-mkv-tools/re/...): it must read as a UDP-205. Needs python3 and curl for update.sh's part.
# Nothing here touches /dev/mem: the kernel way reads MODEL_KMEM only, mchfix.sh is a fake. sh modeltest.sh (player/omenu)
set -e
cd "$(dirname "$0")"
A=$(cd ../AutoScript && pwd)
T=$(mktemp -d /tmp/omenu-modeltest-XXXXXX)
fail=0; ok(){ if eval "$1"; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi; }
MS=$A/oppo-dac71/model.sh
# ---- model.sh ------------------------------------------------------------------------------------------------------
# a fake program (random bytes) and the list made for it; its memory: g_model 0x1342db8, Setup's list word 0x126af08
mkdir -p $T/p/99; head -c 65536 /dev/urandom > $T/prog; ln -s $T/prog $T/p/99/exe
FX="0x0:4096:$(head -c 4096 $T/prog | md5sum | cut -d' ' -f1) 0x8000:64:$(dd if=$T/prog bs=1 skip=32768 count=64 2>/dev/null | md5sum | cut -d' ' -f1)"
truncate -s $((0x1400000)) $T/p/99/mem
w32(){ printf "\\$(printf %03o $(($3 & 255)))\\$(printf %03o $(($3 >> 8 & 255)))\\000\\000" | dd of=$1 bs=1 seek=$(($2)) conv=notrunc 2>/dev/null; }
hexbin(){ h=$1; o=; while [ -n "$h" ]; do b=${h%"${h#??}"}; h=${h#??}; o="$o\\$(printf %03o 0x$b)"; done; printf "$o"; }   # (dash: no \x)
# a fake driver: the two code places model.sh checks, its model byte and DAC half-word
kmem(){ rm -f $T/k; truncate -s $((0x5d6000)) $T/k
  put(){ hexbin $2 | dd of=$T/k bs=1 seek=$(($1 - 0x7e8d3000)) conv=notrunc 2>/dev/null; }
  put 0x7eb92d28 0710dde544209fe5050051e30130a0910030a083000055e31230c2e50250a0e1; put 0x7eb92d78 0c85ea7e
  put 0x7eb93300 13402de90030a0e3b4409fe5ba30c4e1770800eb000050e3ba30d41102308313ba30c41181fdffeb000050e3ba30d41108308313ba30c411ba30d4e1
  put 0x7eb933c4 0c85ea7e; put 0x7eea851e $(printf %02x $1); put 0x7eea8516 $(printf %02x%02x $(($2 & 255)) $(($2 >> 8))); }
printf '7eb92cc8 t vMCU_Get_Player_Style\t[bdpdrv1]\n7eb93300 t ADAC_Detect_DAC\t[bdpdrv1]\n7eea850c b fg_earhpone_plug_in\t[bdpdrv1]\n' > $T/ksyms
echo "bdpdrv1 6291456 0 - Live 0x7e8d3000 (P)" > $T/modules
md(){ MODEL_PROC=$T/p MODEL_PID=99 MODEL_FPS="$FX" MODEL_FORCE=$T/force MODEL_KSYMS=$T/ksyms MODEL_MODULES=$T/modules \
      MODEL_KMEM=$T/k MODEL_STEP=0.1 sh $MS "$@"; }
first(){ md "$@" | sed -n '1s/ .*//p'; }
kmem 0 0
ok '[ "$(first)" = unknown ] && md | grep -q "program not ready" && md | grep -q "DACs not probed"' "nothing ready: unknown ($(md))"
w32 $T/p/99/mem 0x126af08 1
ok '[ "$(first)" = 203 ] && md | grep -q "^203 program g_model 0"' "program: g_model 0 -> 203"
w32 $T/p/99/mem 0x1342db8 2; ok '[ "$(first)" = 203 ]' "program: g_model 2 (BO-203) -> 203"
w32 $T/p/99/mem 0x1342db8 1; ok '[ "$(first)" = 205 ] && md | grep -q "^205 program g_model 1"' "program: g_model 1 -> 205"
w32 $T/p/99/mem 0x1342db8 3; ok '[ "$(first)" = 205 ]' "program: g_model 3 (BO-205) -> 205"
w32 $T/p/99/mem 0x1342db8 5; ok '[ "$(first)" = unknown ] && md | grep -q "g_model 5"' "program: g_model 5 (Atlantis) -> unknown"
w32 $T/p/99/mem 0x1342db8 0; w32 $T/p/99/mem 0x126af08 0
ok '[ "$(first)" = unknown ]' "g_model 0 while Setup is not built: not taken (it is 0 before model_read_from_mcu too)"
# the kernel way: sure only when the model byte and the DACs agree
kmem 1 8; ok '[ "$(first)" = 205 ] && md | grep -q "^205 kernel model 1 dacs 8"' "kernel: model 1, ES9038 -> 205"
kmem 0 2; ok '[ "$(first)" = 203 ] && md | grep -q "^203 kernel model 0 dacs 2"' "kernel: model 0, AK4458 -> 203"
kmem 2 2; ok '[ "$(first)" = 203 ]' "kernel: model 2 (BO-203), AK4458 -> 203"
kmem 0 8; ok '[ "$(first)" = unknown ] && md | grep -q "disagree"' "kernel: model 0 with the ES9038 -> unknown"
kmem 1 2; ok '[ "$(first)" = unknown ]' "kernel: model 1 with the AK4458 only -> unknown"
kmem 0 128; ok '[ "$(first)" = unknown ]' "kernel: no DAC found (0x80) -> unknown"
kmem 0 10; ok '[ "$(first)" = unknown ]' "kernel: both DACs and model 0 -> unknown"
kmem 0 2; printf 'ff' | dd of=$T/k bs=1 seek=$((0x7eb92d40 - 0x7e8d3000)) conv=notrunc 2>/dev/null
ok '[ "$(first)" = unknown ] && md | grep -q "unexpected code at vMCU_Get_Player_Style"' "kernel: other driver code -> not read"
kmem 0 2; echo "bdpdrv1 6291456 0 - Live 0x7e8d4000 (P)" > $T/modules; ok '[ "$(first)" = unknown ]' "kernel: driver elsewhere -> not read"
echo "bdpdrv1 6291456 0 - Live 0x7e8d3000 (P)" > $T/modules; sed -i 's/^7eea850c/7eea8510/' $T/ksyms
ok '[ "$(first)" = unknown ] && md | grep -q "other symbols"' "kernel: other symbols -> not read"
sed -i 's/^7eea8510/7eea850c/' $T/ksyms
# the program first: g_model wins over the driver
w32 $T/p/99/mem 0x126af08 1; w32 $T/p/99/mem 0x1342db8 1; kmem 0 2
ok '[ "$(first)" = 205 ]' "program and kernel both there: the program's g_model"
# a program the fingerprints do not know: the kernel way only
ok 'MODEL_PROC=$T/p MODEL_PID=99 MODEL_FPS="0x0:16:00000000000000000000000000000000" MODEL_KSYMS=$T/ksyms MODEL_MODULES=$T/modules MODEL_KMEM=$T/k MODEL_FORCE=$T/force sh $MS | grep -q "^203 kernel"' \
   "unknown program: not read, the driver says 203"
# model.force
echo 205 > $T/force; ok '[ "$(first)" = 205 ] && md | grep -q forced' "model.force 205"
echo 203 > $T/force; ok '[ "$(first)" = 203 ]' "model.force 203"
echo 204 > $T/force; ok '[ "$(first)" = 205 ]' "model.force with another number: ignored"
rm -f $T/force
# wait: until sure (Setup built 0.5 s later), or the limit
w32 $T/p/99/mem 0x126af08 0; kmem 0 0
( sleep 0.5; w32 $T/p/99/mem 0x126af08 1 ) &
ok '[ "$(first wait 50)" = 205 ]' "wait: sure once Setup is built"
w32 $T/p/99/mem 0x126af08 0
ok '[ "$(first wait 3)" = unknown ]' "wait: unknown at its limit"
# the real program file with model.sh's own list (its memory faked), the real driver dump
P=${MODEL_PROG:-$HOME/projets/oppo-205/firmware/bdpprog}
if [ -f "$P" ]; then
  mkdir -p $T/r/98; ln -s "$(cd "$(dirname "$P")" && pwd)/$(basename "$P")" $T/r/98/exe; cp $T/p/99/mem $T/r/98/mem
  w32 $T/r/98/mem 0x126af08 1; w32 $T/r/98/mem 0x1342db8 0
  ok 'MODEL_PROC=$T/r MODEL_PID=98 MODEL_FORCE=$T/force MODEL_MODULES=$T/none sh $MS | grep -q "^203 program g_model 0"' "the RU 65-0131 program, model.sh's fingerprints: g_model 0 read"
else echo "skip the real program ($P not there)"; fi
K=${MODEL_DUMP:-$HOME/projets/oppo-dv-mkv-tools/re/bdpdrv1-7e8d3000.bin}
if [ -f "$K" ]; then
  ok 'MODEL_PROC=$T/none MODEL_PID=1 MODEL_FORCE=$T/force MODEL_KSYMS=$T/ksyms MODEL_MODULES=$T/modules MODEL_KMEM="$K" sh $MS | grep -q "^205 kernel model 1 dacs 8"' \
     "the UDP-205's driver dump: 205 (model 1, ES9038)"
else echo "skip the driver dump ($K not there)"; fi

# ---- install.sh: UDP-203 and UDP-205 (against 1.6.0's) --------------------------------------------------------------
# the stick: this AutoScript with vidinfo.off-like flags so that nothing is started on the host (dlna.off, menu checks
# fail: no player program), fakes for mchfix.sh and model.sh; the jailbreak's launcher
inst(){  # $1 tree name, $2 installer, $3 model.sh's answer, $4 omenu check rc, $5 the stick's app (menu.conf)
  S=$T/$1/stick/AutoScript; U=$T/$1/ubi; mkdir -p $S $U/oppo-dac71; cp -r $A/oppo-dac71 $S/; cp $2 $S/install.sh
  [ -n "$5" ] && echo "app=$5" > $S/oppo-dac71/menu.conf
  : > $S/oppo-dac71/dlna.off; : > $U/oppo-dac71/vidinfo.off
  echo 'case "$1" in check) echo "compatible (off)";; on) echo "on (on)";; off) echo "already off";; *) echo off;; esac' > $T/$1/mchfix
  echo "echo '$3'" > $T/$1/model; echo "echo supported; exit $4" > $T/$1/omchk; echo 'echo "DLNA not supported"; exit 1' > $T/$1/dlchk
  echo 'exec /mnt/ubi_boot/bdpprog' > $T/$1/launcher
  DAC71_SRC=$S DAC71_LOG=$T/$1/log DAC71_RESULT=$T/$1/result DAC71_UBI=$U DAC71_LAUNCHER=$T/$1/launcher \
  DAC71_MCHFIX="sh $T/$1/mchfix" DAC71_MODEL="sh $T/$1/model" DAC71_OMENUCHK="sh $T/$1/omchk" DAC71_DLNACHK="sh $T/$1/dlchk" \
  DAC71_LOCK=$T/$1/lock DAC71_RUN=$T/$1/run sh $S/install.sh || true; }
git -C .. show 57f1ed2:player/AutoScript/install.sh > $T/install-1.6.0.sh
git -C .. show 57f1ed2:player/AutoScript/oppo-dac71/dac71.sh > $T/dac71-1.6.0.sh
inst old $T/install-1.6.0.sh "205 program g_model 1" 0
inst new $A/install.sh "205 program g_model 1" 0
NV=$(sed -n 's/^VERSION=//p' $A/install.sh)   # the release's own version in the result and the version file
ok '[ "$(sed "s/ patch 1\.6\.0: / patch $NV: /" $T/old/result)" = "$(cat $T/new/result)" ]' "UDP-205: the same result as 1.6.0 but for the version ($(cat $T/new/result))"
ok '[ "$(grep -v "^model: " $T/new/log | grep -v "^===")" = "$(grep -v "^===" $T/old/log)" ]' "UDP-205: the same log as 1.6.0 but for the model line"
ok 'grep -q "^=== OPPO UDP-205 USB DAC 7.1 player patch" $T/new/log && grep -q "^patch now: bdpdrv1 not at 0x7e8d3000" $T/new/log' "UDP-205: its name, mchfix.sh on run (the real one: no driver on the host)"
ok '[ "$(cd $T/old/ubi && find . -type f ! -name model.sh ! -name tile-emby.png ! -name version | sort | xargs md5sum)" = "$(cd $T/new/ubi && find . -type f ! -name model.sh ! -name tile-emby.png ! -name version | sort | xargs md5sum)" ]' "UDP-205: the same files installed (from the same stick), model.sh and tile-emby.png more"
ok '[ "$(cat $T/old/ubi/oppo-dac71/version)" = 1.6.0 ] && [ "$(cat $T/new/ubi/oppo-dac71/version)" = "$NV" ]' "UDP-205: version file 1.6.0 -> $NV"
ok '[ -f $T/new/ubi/oppo-dac71/model.sh ]' "model.sh installed"
# UDP-205 whose driver check fails: refused as before
sed -i 's/echo "compatible (off)"/echo "bdpdrv1 not at 0x7e8d3000 (unsupported firmware)"/' $T/new/mchfix
rm -rf $T/new/lock $T/new/ubi; mkdir -p $T/new/ubi/oppo-dac71; : > $T/new/ubi/oppo-dac71/vidinfo.off
DAC71_SRC=$T/new/stick/AutoScript DAC71_LOG=$T/new/log2 DAC71_RESULT=$T/new/result2 DAC71_UBI=$T/new/ubi DAC71_LAUNCHER=$T/new/launcher \
  DAC71_MCHFIX="sh $T/new/mchfix" DAC71_MODEL="sh $T/new/model" DAC71_OMENUCHK="sh $T/new/omchk" DAC71_DLNACHK="sh $T/new/dlchk" \
  DAC71_LOCK=$T/new/lock DAC71_RUN=$T/new/run sh $T/new/stick/AutoScript/install.sh || true
ok 'grep -q "NOT INSTALLED - player firmware not supported (bdpdrv1 not at" $T/new/result2 && [ ! -f $T/new/ubi/bdpprog ]' "UDP-205: a driver mchfix.sh refuses is still refused"
# UDP-203: the program's fingerprints, no mchfix
inst u203 $A/install.sh "203 program g_model 0" 0
ok 'grep -q "^OPPO UDP-203 player patch [0-9.]*: INSTALLED" $T/u203/result && grep -q "nothing changes on the sound" $T/u203/result' "UDP-203: installed ($(cat $T/u203/result))"
ok 'grep -q "^player check: menu: supported" $T/u203/log && ! grep -q "compatible" $T/u203/log && grep -q "^patch now: not applied (UDP-203" $T/u203/log' "UDP-203: gate on the program, mchfix not applied"
ok '[ -f $T/u203/ubi/bdpprog ] && [ -f $T/u203/ubi/oppo-dac71/mchfix.sh ] && [ -f $T/u203/ubi/oppo-dac71/vidinfo ] && [ -f $T/u203/ubi/oppo-dac71/dlna.sh ]' "UDP-203: boot hook and the one package's files"
inst u203b $A/install.sh "203 program g_model 0" 1
ok 'grep -q "NOT INSTALLED - player firmware not supported (menu: supported; DLNA disc images: DLNA not supported)" $T/u203b/result && [ ! -f $T/u203b/ubi/bdpprog ]' "UDP-203: a program neither check knows is refused"
inst unk $A/install.sh "unknown (program not known; driver: other symbols)" 0
ok 'grep -q "^OPPO UDP-203/205 player patch [0-9.]*: INSTALLED" $T/unk/result && grep -q "^patch now: not applied (model not found" $T/unk/log' "unknown model: installed without mchfix"
# app=emby on a UDP-203: vidinfo only, as on a UDP-205
inst emby $A/install.sh "203 program g_model 0" 0 emby
ok 'grep -q "INSTALLED.*vidinfo only, for Emby.Oppo" $T/emby/result && [ -f $T/emby/ubi/oppo-dac71/menu.off ]' "UDP-203, app=emby: vidinfo only"

# ---- dac71.sh at start and its helper -------------------------------------------------------------------------------
# an installed patch (flags: nothing started on the host), fake mchfix.sh / model.sh in it
start(){  # $1 tree, $2 dac71.sh, $3 model.sh's answer
  D=$T/$1/d; mkdir -p $D; cp $2 $D/dac71.sh; cp $T/u203/mchfix $D/mchfix.sh; echo "echo '$3'" > $D/model.sh
  for f in vidinfo.off dlna.off menu.off; do : > $D/$f; done; touch $D/dlna.sh $D/omenu.sh
  DAC71_D=$D DAC71_RUN=$T/$1/run sh $D/dac71.sh; }
start s205old $T/dac71-1.6.0.sh "205 kernel model 1 dacs 8"
start s205new $A/oppo-dac71/dac71.sh "205 kernel model 1 dacs 8"
ok '[ "$(sed 1d $T/s205new/d/last.log | grep -v "^model: ")" = "$(sed 1d $T/s205old/d/last.log)" ] && grep -q "^mchfix: on (on)" $T/s205new/d/last.log' "UDP-205 start: as 1.6.0 but for the model line"
ok '[ "$(cat $T/s205new/run/model)" = 205 ]' "UDP-205 start: the model kept for the helper"
start s203 $A/oppo-dac71/dac71.sh "203 program g_model 0"
ok 'grep -q "^mchfix: not applied (n/a (UDP-203))" $T/s203/d/last.log && grep -q "^menu: off" $T/s203/d/last.log && [ "$(cat $T/s203/run/model)" = 203 ]' "UDP-203 start: no mchfix, no wait for its driver, the rest goes on"
start sunk $A/oppo-dac71/dac71.sh "unknown (program not ready; driver: DACs not probed yet)"
ok 'grep -q "^mchfix: not applied (n/a (model unknown))" $T/sunk/d/last.log && [ ! -f $T/sunk/run/model ]' "unknown model at start: no mchfix, nothing kept"
# the helper on the UDP-203: menu.status mch=n/a, "mch" and "restart" do not touch mchfix.sh
helper(){  # $1 tree; requests in order, then the helper is stopped
  t=$1; shift; mkdir -p $T/$t/run; k=0
  DAC71_D=$T/$t/d DAC71_RUN=$T/$t/run sh $T/$t/d/dac71.sh watch </dev/null >/dev/null 2>&1 & HP=$!
  for r in "$@"; do k=$((k + 1)); sleep 1.2; echo "$r" > $T/$t/run/req.$(printf %06d $k); done
  sleep 2.5; kill $HP 2>/dev/null; wait $HP 2>/dev/null || true; }
echo 'echo CALLED >> ${0%/*}/mchfix.calls; echo "on (on)"' > $T/s203/d/mchfix.sh
helper s203 status mch restart
ok 'grep -q "^mch=n/a (UDP-203)" $T/s203/run/menu.status && grep -q "^restart=ok" $T/s203/run/menu.status && [ ! -f $T/s203/d/mchfix.calls ]' "UDP-203 helper: mch=n/a, restart ok, mchfix.sh never run"
ok 'grep -q "mch: n/a (UDP-203)" $T/s203/run/helper.log' "UDP-203 helper: the mch request answered n/a"
helper s205new status mch
ok 'grep -q "^mch=off" $T/s205new/run/menu.status && grep -q "mch: on (on)" $T/s205new/run/helper.log' "UDP-205 helper: mchfix.sh as before"

# ---- update.sh: what it tells the server ----------------------------------------------------------------------------
if command -v python3 >/dev/null 2>&1 && command -v curl >/dev/null 2>&1; then
  cat > $T/srv.py <<'EOF'
import http.server, sys
D = sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        open(D + '/reqs', 'a').write(self.path + '\n')
        b = b'version=0.0.1\nmd5=0\n'; self.send_response(200); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def log_message(self, *a): pass
s = http.server.HTTPServer(('127.0.0.1', 0), H)
open(D + '/port', 'w').write(str(s.server_address[1])); s.serve_forever()
EOF
  python3 -I $T/srv.py $T & SP=$!
  n=0; while [ ! -s $T/port ] && [ $n -lt 50 ]; do sleep 0.1; n=$((n + 1)); done
  upd(){ t=$1; cp $A/oppo-dac71/update.sh $T/$t/d/; echo "SERVER=http://127.0.0.1:$(cat $T/port)" > $T/$t/d/server.conf; echo 1.6.0 > $T/$t/d/version
    sed "s|^D=/mnt/ubi_boot/oppo-dac71|D=$T/$t/d|" $T/$t/d/update.sh > $T/$t/d/u.sh; DAC71_RUN=$T/$t/run DAC71_UPDATE_TRIES=1 sh $T/$t/d/u.sh; }
  upd s203; ok 'grep -q "manifest?have=1.6.0&mchfix=n_a_UDP-203$" $T/reqs' "update.sh on a UDP-203: mchfix=n_a_UDP-203"
  : > $T/reqs; upd s205new; ok 'grep -q "manifest?have=1.6.0&mchfix=off$" $T/reqs' "update.sh on a UDP-205: mchfix.sh's status as before"
  : > $T/reqs; rm -f $T/sunk/run/model; upd sunk; ok 'grep -q "manifest?have=1.6.0&mchfix=n_a_unknown$" $T/reqs' "update.sh, model unknown: n_a_unknown"
  kill $SP 2>/dev/null || true
else echo "skip update.sh (python3 or curl missing)"; fi

[ $fail = 0 ] && echo "modeltest: passed" || echo "modeltest: FAILED ($T)"
[ $fail = 0 ] && rm -rf $T
exit $fail
