#!/bin/sh
# Host test of dlna.sh (the DLNA disc images part of the player patch) against a fake player: a fake /proc/<pid>
# (exe, a sparse mem file holding the sites' stock bytes and the nanosleep GOT, maps), a fake player that runs the
# loader stub's mmap request (python3), a fake dlnaiso (serve / mount / add), a fake oppo-dv-mkv (its dmrhook.sh
# sites, cave, options, boot log). Checks: the sites' bytes and the region written on a stock player; off / on;
# oppo-dv-mkv's hook replaced site by site (its bytes as its own script lists them); nothing written when a site or its
# cave is unexpected, the program not supported, or our own older hook loaded; its boot step waited for; stop gives its
# hook back; publish; a stale lock taken over. The program's fingerprints: DLNA_PROG=<bdpprog.1> uses the real
# program file and dlna.sh's own list; otherwise a fake program and a list made for it (DLNA_FPS).
# sh dlnatest.sh (player/dlna); needs python3.
set -e
cd "$(dirname "$0")"
command -v python3 >/dev/null 2>&1 || { echo "dlnatest: skipped (no python3)"; exit 0; }
T=$(mktemp -d /tmp/omdlna-test-XXXXXX)
fail=0; n=0; ok(){ n=$((n + 1)); if eval "$1"; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi; }
SRC=$(cd ../AutoScript/oppo-dac71 && pwd)
D=$T/oppo-dac71; mkdir -p $D $T/proc/4242 $T/ubi/oppo-dv-mkv $T/run $T/mnt
cp $SRC/dlna.sh $SRC/omdlna.bin $SRC/omload.bin $D/
PROC=$T/proc/4242; M=$PROC/mem; DV=$T/ubi/oppo-dv-mkv
if [ -n "$DLNA_PROG" ]; then ln -s "$(cd "$(dirname "$DLNA_PROG")" && pwd)/$(basename "$DLNA_PROG")" $PROC/exe; FPSX=
else head -c 65536 /dev/urandom > $T/prog; ln -s $T/prog $PROC/exe; FPSX="0x0:4096:$(head -c 4096 $T/prog | md5sum | cut -d' ' -f1) 0x8000:64:$(dd if=$T/prog bs=1 skip=32768 count=64 2>/dev/null | md5sum | cut -d' ' -f1)"; fi
echo "sh $T/dvmkv-not-running" > $PROC/cmdline
# fake dlnaiso: serve stays (its command line names it), mount adds the NFS line, add writes the register entry
cat > $D/dlnaiso <<EOF
#!/bin/sh
case "\$1" in
serve) while :; do sleep 1; done;;
mount) echo "127.0.0.1:/ \$4 nfs ro 0 0" >> $T/mounts;;
add) printf '%s\n' "\$5" > "\$3/\$4.url";;
esac
EOF
chmod 755 $D/dlnaiso
export DAC71_RUN=$T/run DLNA_PROC=$T/proc DLNA_PID=4242 DLNA_UBI=$T/ubi DLNA_MNT=$T/mnt/iso DLNA_MOUNTS=$T/mounts DLNA_WAIT=1000000000
[ -n "$FPSX" ] && export DLNA_FPS="$FPSX"
# the fake memory and the fake player (the loader stub's requests: mmap gives the hint when free, munmap 0)
cat > $T/mem.py <<'EOF'
import os, struct, sys, time
M, maps, cmd = sys.argv[1], sys.argv[2], sys.argv[3]
def w(a, b):
    with open(M, "r+b") as f: f.seek(a); f.write(b)
def r(a, n):
    with open(M, "rb") as f: f.seek(a); return f.read(n)
SITES = {0x944484: "2de9f0430446c3b0", 0x946318: "2de9f0410026c0b0", 0xc04628: "915d1101", 0xc04630: "965d1101",
         0xc045cc: "2324", 0xc045d4: "2524", 0xc04fea: "72", 0xc05110: "965d1101", 0x1c004ac: "1300000a"}
if cmd == "fresh":
    with open(M, "wb") as f: f.truncate(0x1c08000)
    for a, h in SITES.items(): w(a, bytes.fromhex(h))
    w(0x11d8b44, struct.pack("<I", 0x40123455))   # nanosleep's GOT: libc
    open(maps, "w").write("00008000-01b0f000 r-xp 00000000 00:00 0\n01c00000-01c08000 rwxp 00000000 00:00 0\n")
elif cmd == "hex":   # address hex-bytes
    w(int(sys.argv[4], 0), bytes.fromhex(sys.argv[5]))
elif cmd == "file":  # address file
    w(int(sys.argv[4], 0), open(sys.argv[5], "rb").read())
elif cmd == "read":  # address length -> hex
    print(r(int(sys.argv[4], 0), int(sys.argv[5])).hex())
elif cmd == "player":
    lb = open(sys.argv[4], "rb").read(); mm, mu = struct.unpack_from("<II", lb, 44)
    XL = 0x1b0ec00
    while True:
        time.sleep(0.02)
        st, = struct.unpack("<I", r(XL + 4, 4))
        if st != 1: continue
        fn, a0, a1 = struct.unpack("<III", r(XL + 12, 12))
        got, = struct.unpack("<I", r(0x11d8b44, 4))
        if got != struct.unpack_from("<I", lb, 40)[0]: continue   # the GOT slot not on the stub yet
        w(XL + 4, struct.pack("<I", 2))
        if fn == mm:
            busy = any(int(l.split("-")[0], 16) < a0 + a1 and int(l.split()[0].split("-")[1], 16) > a0 for l in open(maps))
            ret = 0x40000000 if busy else a0
            open(maps, "a").write("%08x-%08x rwxp 00000000 00:00 0\n" % (ret, ret + a1))
        else: ret = 0
        w(XL + 32, struct.pack("<I", ret)); w(XL + 36, struct.pack("<I", 1)); w(XL + 4, struct.pack("<I", 3))
EOF
mem(){ python3 -I $T/mem.py $M $PROC/maps "$@"; }
mem fresh; : > $T/mounts
python3 -I $T/mem.py $M $PROC/maps player $D/omload.bin & PL=$!
trap 'kill $PL 2>/dev/null; for p in $(cat $T/run/dlnaiso.pid 2>/dev/null); do kill $p 2>/dev/null; done' EXIT
le(){ python3 -I -c "import struct,sys; print(struct.unpack_from('<I', open(sys.argv[1],'rb').read(), int(sys.argv[2]))[0])" $D/omdlna.bin $1; }
lehex(){ python3 -I -c "import struct,sys; print(struct.pack('<I', int(sys.argv[1]) & 0xffffffff).hex())" $1; }
# what the sites must hold with our hook, computed here from the header (independently of dlna.sh)
TD=$(( $(le 8) | 1 )); TC=$(( $(le 12) | 1 )); TJ=$(le 16); TI=$(le 20); TB=$(le 24)
E944=dff800f0$(lehex $TD); E946=dff800f0$(lehex $TC); EJB=$(lehex $(( 0x0a000000 | (((TJ - 0x1c004ac - 8) >> 2) & 0xffffff) )))
ours(){ [ "$(mem read 0x944484 8)" = $E944 ] && [ "$(mem read 0x946318 8)" = $E946 ] && [ "$(mem read 0xc04628 4)" = $(lehex $TI) ] \
  && [ "$(mem read 0xc04630 4)" = $(lehex $TB) ] && [ "$(mem read 0xc05110 4)" = $(lehex $TI) ] && [ "$(mem read 0xc045cc 2)" = 3b24 ] \
  && [ "$(mem read 0xc045d4 2)" = 3b24 ] && [ "$(mem read 0xc04fea 1)" = 49 ] && [ "$(mem read 0x1c004ac 4)" = $EJB ]; }
stock(){ [ "$(mem read 0x944484 8)" = 2de9f0430446c3b0 ] && [ "$(mem read 0x946318 8)" = 2de9f0410026c0b0 ] && [ "$(mem read 0xc04628 4)" = 915d1101 ] \
  && [ "$(mem read 0xc045cc 2)" = 2324 ] && [ "$(mem read 0xc04fea 1)" = 72 ] && [ "$(mem read 0x1c004ac 4)" = 1300000a ]; }
region(){ [ "$(mem read 0x1b7c000 $(wc -c < $D/omdlna.bin))" = "$(python3 -I -c "import sys; print(open(sys.argv[1],'rb').read().hex())" $D/omdlna.bin)" ]; }
dl(){ sh $D/dlna.sh "$@" 2>&1; }
set +e   # the checks below: a refusal is an exit code 1
ok '[ $((TJ % 4)) = 0 ] && [ $TD -gt $((0x1b7c000)) ] && [ $TB -lt $((0x1b80000)) ]' "the header's targets: in the region, jb_isofix ARM-aligned"

# ---- a stock player -----------------------------------------------------------------------------------------------
o=$(dl check); ok 'case "$o" in "supported (now: nobody)") true;; *) false;; esac' "check on a stock player: $o"
o=$(dl boot); ok 'ours && region' "boot: the 9 sites and the region written ($(echo "$o" | sed -n '$p' | cut -c1-60))"
ok '[ "$(cat $D/dlna.pending)" = 1 ] && [ -x $T/run/dlnaiso.sh ] && grep -q "dlna.sh publish" $T/run/dlnaiso.sh' "boot: the fail-safe mark, the hook's publish wrapper"
ok 'grep -q " $T/mnt/iso nfs" $T/mounts && [ -n "$(cat $T/run/dlnaiso.pid)" ] && kill -0 $(cat $T/run/dlnaiso.pid)' "boot: the server runs, mounted"
ok 'grep -q "^01b7c000-01b80000 rwxp" $PROC/maps && [ ! -d $T/run/omload.lock ] && [ "$(mem read 0x11d8b44 4)" = 55341240 ]' "the region mapped by the stub, the lock released, nanosleep's GOT given back"
o=$(dl status); ok 'case "$o" in "DLNA disc images: patch;"*"pushes 0 started 0"*) true;; *) false;; esac' "status: $(echo $o | cut -c1-60)"
o=$(dl start); ok 'case "$o" in *"already on"*) true;; *) false;; esac && ours' "start again: already on"
o=$(dl off); ok 'stock && [ -e $D/dlna.off ] && region' "off: the sites stock, dlna.off, the region stays ($(echo $o | cut -c1-40))"
o=$(dl boot); ok 'case "$o" in "off (dlna.off)"*) true;; *) false;; esac && stock' "boot with dlna.off: nothing"
cnt=$(grep -c . $PROC/maps); o=$(dl on); ok 'ours && [ ! -e $D/dlna.off ] && [ $(grep -c . $PROC/maps) = $cnt ]' "on: the sites back, no second mmap"
# publish (the hook's ipcd_exec line through the wrapper)
sh $T/run/dlnaiso.sh dmr1.iso 'http://h:8099/disc/x/a.iso'; sh $T/run/dlnaiso.sh dmr2.iso 'http://h:8099/disc/x/BDMV/index.bdmv'
ok '[ ! -f $T/run/iso/dmr1.iso.url ] && [ "$(cat $T/run/iso/dmr2.iso.url)" = "http://h:8099/disc/x/BDMV/index.bdmv" ]' "publish: the new URL, the older one dropped"
ok '! sh $D/dlna.sh publish "../x" "http://h/a.iso" && ! sh $D/dlna.sh publish dmr3.iso ""' "publish: a bad name or no URL refused"
dl off >/dev/null; rm -f $D/dlna.off

# ---- refusals: nothing written -------------------------------------------------------------------------------------
mem hex 0xc04fea 4a; o=$(dl start); ok 'case "$o" in *"unexpected bytes"*) true;; *) false;; esac && [ "$(mem read 0x944484 8)" = 2de9f0430446c3b0 ]' "a site not stock: refused, nothing written"
mem hex 0xc04fea 72
if [ -z "$DLNA_PROG" ]; then
  o=$(DLNA_FPS="0x0:16:00000000000000000000000000000000" sh $D/dlna.sh start 2>&1)
  ok 'case "$o" in *"is not supported"*) true;; *) false;; esac && stock' "a program the hook does not know: refused"
fi
cp $D/omdlna.bin $T/old.bin; printf '\001' | dd of=$T/old.bin bs=1 seek=200 conv=notrunc 2>/dev/null
mem file 0x1b7c000 $T/old.bin; o=$(dl start)
ok 'case "$o" in *"another version"*) true;; *) false;; esac && stock' "our older hook loaded (an update): nothing written, from the next start"
mem file 0x1b7c000 $D/omdlna.bin

# ---- oppo-dv-mkv's own DLNA Disc Images on: its sites as its installed dmrhook.sh lists them -------------------------
# DLNA_DVHOOK=<dir>: oppo-dv-mkv's own built dmrhook.sh and dmrhook.bin (its release or its src/dlnaiso/build)
if [ -n "$DLNA_DVHOOK" ]; then cp "$DLNA_DVHOOK/dmrhook.sh" "$DLNA_DVHOOK/dmrhook.bin" $DV/
else
head -c 2949 /dev/urandom > $DV/dmrhook.bin
VD=dff800f0$(lehex $((0x1c06055))); VC=dff800f0$(lehex $((0x1c06079))); VJ=$(lehex $((0x0a000000 | (((0x1c0609c - 0x1c004b4) >> 2) & 0xffffff))))
cat > $DV/dmrhook.sh <<EOF
#!/bin/sh
# (fake, in the format of oppo-dv-mkv's built dmrhook.sh)
FPS="0x286f8:8808:9b3337a8cdb76f046fc7376875e9b4c5 0x132920:64:968614b9c53106e6d15362c91408bdcf"
JUMP="0x944484:2de9f0430446c3b0:$VD"
JUMP2="0x946318:2de9f0410026c0b0:$VC"
LITS="0xc04628:915d1101:40601c01 0xc04630:965d1101:48601c01 0xc045cc:2324:3b24 0xc045d4:2524:3b24
0xc04fea:72:49 0xc05110:965d1101:40601c01 0x1c004ac:1300000a:$VJ"
P=\${OPPODV_PID:-}
EOF
fi
# its sites as its script lists them (read here independently of dlna.sh)
DVSITES=$(python3 -I -c "
import re,sys
s=open(sys.argv[1]).read(); s=s[s.index('\\nJUMP='):s.index('\\nP=')]
print(' '.join(re.findall(r'0x[0-9a-f]+:[0-9a-f]+:[0-9a-f]+', s)))" $DV/dmrhook.sh)
dvsite(){ for x in $DVSITES; do [ "${x%%:*}" = $1 ] && { echo ${x##*:}; return; }; done; }
VD=$(dvsite 0x944484); VC=$(dvsite 0x946318); VJ=$(dvsite 0x1c004ac)
cat > $DV/dlnaiso.sh <<EOF
#!/bin/sh
echo "\$*" >> $T/dv-calls; echo "server and /mnt/dlnaiso ready"; echo on
EOF
printf 'dlna_iso = on\n' > $DV/options.txt
printf '[12.3] player ready\n[40.1] dlnaiso: server and /mnt/dlnaiso ready\n[40.2] dlnaiso: on\n' > $DV/dvmkv.log
dv_on(){ for x in $DVSITES; do mem hex ${x%%:*} ${x##*:}; done; mem file 0x1c06000 $DV/dmrhook.bin; }
dv_on; o=$(dl status); ok 'case "$o" in "DLNA disc images: oppo-dv-mkv;"*) true;; *) false;; esac' "status with oppo-dv-mkv's hook on: oppo-dv-mkv"
o=$(dl off); ok 'case "$o" in *"left as it is"*) true;; *) false;; esac && [ "$(mem read 0x944484 8)" = $VD ]' "off while its hook is on: its sites left as they are"
rm -f $D/dlna.off
# its cave not what its files describe: nothing written
printf 'X' | dd of=$M bs=1 seek=$((0x1c06010)) conv=notrunc 2>/dev/null
o=$(dl start); ok 'case "$o" in *"not the one its files describe"*) true;; *) false;; esac && [ "$(mem read 0x944484 8)" = $VD ] && [ "$(mem read 0x1c004ac 4)" = $VJ ]' "its cave unexpected: nothing written, its hook goes on"
mem file 0x1c06000 $DV/dmrhook.bin
# one of its sites not as its script says: nothing written
mem hex 0xc04630 $(dvsite 0xc04630 | cut -c1-6)ff; o=$(dl start); ok 'case "$o" in *"unexpected bytes"*) true;; *) false;; esac && [ "$(mem read 0x946318 8)" = $VC ]' "one of its sites unexpected: nothing written"
mem hex 0xc04630 $(dvsite 0xc04630)
# a disc playing: waits (then goes on once it ends)
echo "/dev/loop1 /mnt/iso udf ro 0 0" >> $T/mounts
( sh $D/dlna.sh start > $T/disc.out 2>&1 ) & W=$!
sleep 3; ok 'kill -0 $W 2>/dev/null && [ "$(mem read 0x944484 8)" = $VD ]' "a disc playing: the replacement waits"
grep -v ' /mnt/iso ' $T/mounts > $T/mounts.new; mv $T/mounts.new $T/mounts; wait $W || true
ok 'ours && grep -q "a disc plays" $T/disc.out && grep -q "oppo-dv-mkv.s hook replaced" $T/disc.out' "the disc over: its hook replaced by ours, all 9 sites"
ok '[ "$(mem read 0x1c06000 32)" = "$(head -c 32 $DV/dmrhook.bin | python3 -I -c "import sys; print(sys.stdin.buffer.read().hex())")" ] && ! grep -q dlna_iso.*off $DV/options.txt' "its cave and its options untouched"
o=$(dl status); ok 'case "$o" in "DLNA disc images: patch;"*) true;; *) false;; esac' "status: patch"
# stop (the uninstaller): the sites stock, its hook asked back by its own script
o=$(dl stop); ok 'stock && grep -q -- "--boot" $T/dv-calls && [ ! -e $D/dlna.off ]' "stop: the sites stock, oppo-dv-mkv's own --boot run to take them back"
ok '[ -z "$(cat $T/run/dlnaiso.pid 2>/dev/null)" ]' "stop: our server stopped (no disc playing)"
# its boot step not over yet (dvmkv.sh running, no "dlnaiso:" line but its bootdebug "start"): ours waits for it
dv_on; printf '[12.3] player ready\n[40.0] dlnaiso: start\n' > $DV/dvmkv.log
echo "sh /mnt/ubi_boot/oppo-dv-mkv/dvmkv.sh" | tr ' ' '\0' > $T/proc/4243-cmdline; mkdir -p $T/proc/4243; mv $T/proc/4243-cmdline $T/proc/4243/cmdline
( sh $D/dlna.sh boot > $T/wait.out 2>&1 ) & W=$!
sleep 4; ok 'kill -0 $W 2>/dev/null && [ "$(mem read 0x944484 8)" = $VD ]' "its boot step not over: ours waits"
echo "[41.0] dlnaiso: on" >> $DV/dvmkv.log; wait $W || true
ok 'ours && grep -q "oppo-dv-mkv: \[41.0\] dlnaiso: on" $T/wait.out' "its step over: replaced"
dl stop >/dev/null; rm -rf $T/proc/4243
# oppo-dv-mkv installed, dlna_iso = off: no wait, no handback
printf 'dlna_iso = off\n' > $DV/options.txt; : > $T/dv-calls
o=$(dl start); ok 'ours' "oppo-dv-mkv with dlna_iso = off: ours on a stock player"
o=$(dl stop); ok 'stock && [ ! -s $T/dv-calls ]' "stop: its hook not asked back (off in its options)"
# a stale lock (its holder gone) is taken over
mkdir $T/run/omload.lock; echo 999999 > $T/run/omload.lock/pid
mem fresh; o=$(dl start); ok 'ours && region' "a stale loader stub lock taken over"
echo "dlnatest: $n checks, $([ $fail = 0 ] && echo passed || echo FAILED) ($T)"
exit $fail
