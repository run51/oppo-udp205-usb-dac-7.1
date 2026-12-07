#!/bin/sh
# Builds the player patch's DLNA disc images part into ../AutoScript/oppo-dac71/: omdlna.bin (the player hook, loaded
# at 0x1b7c000 by dlna.sh; .bss not included: the mapped region is zero) and dlnaiso (the local NFS -> HTTP server,
# static ARM program). Both derived from oppo-dv-mkv src/dlnaiso (MIT, see LICENSE-oppo-dv-mkv). Also builds and runs
# the host tests (test_dlna.c: the hook's URL classification; dlnatest.sh: dlna.sh against a fake player; srvtest.sh:
# dlnaiso built for the host against a fake HTTP / WebDAV server, its NFS answers read by an RPC client) unless
# NOTEST=1. Run by ../omenu/build.sh; the same pinned Zig 0.14.1 (ZIG=/path/to/zig); reproducible.
set -e
cd "$(dirname "$0")"
Z=${ZIG:-zig}
V=$($Z version)
[ "$V" = 0.14.1 ] || { echo "zig $V: this build is pinned to zig 0.14.1"; exit 1; }
mkdir -p build
OUT=../AutoScript/oppo-dac71
F="-target thumb-freestanding-eabi -mcpu=cortex_a9 -mthumb -Os -ffreestanding -fno-builtin -fno-pic -fomit-frame-pointer
   -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wextra -Wno-unused-function -Wno-unused-parameter"
$Z cc $F -c omdlna.c -o build/omdlna.o
$Z cc $F -c entry.S -o build/entry.o
$Z cc -target arm-freestanding-eabi -mcpu=cortex_a9 -marm -c jbfix.S -o build/jbfix.o
# undefined symbols are link errors; dlna.sh checks that the region is free and takes the sites' targets from the header
$Z ld.lld -static -e 0 -T omdlna.ld build/omdlna.o build/entry.o build/jbfix.o -o build/omdlna.elf
$Z objcopy -O binary -j .text build/omdlna.elf $OUT/omdlna.bin
echo "omdlna.bin: $(wc -c < $OUT/omdlna.bin) bytes, md5 $(md5sum < $OUT/omdlna.bin | cut -d' ' -f1)"
$Z cc -target arm-linux-musleabihf -mcpu=cortex_a9 -O2 -static -s dlnaiso.c -o $OUT/dlnaiso -lpthread
echo "dlnaiso: $(wc -c < $OUT/dlnaiso) bytes, md5 $(md5sum < $OUT/dlnaiso | cut -d' ' -f1)"
cmp -s LICENSE-oppo-dv-mkv $OUT/LICENSE-oppo-dv-mkv || { echo "$OUT/LICENSE-oppo-dv-mkv differs from LICENSE-oppo-dv-mkv"; exit 1; }
if [ -z "$NOTEST" ]; then
  $Z cc -std=c11 -O1 -g -Wall -Wextra -Wno-unused-function -o build/test_dlna test_dlna.c
  ./build/test_dlna
  sh dlnatest.sh | sed -n '$p'
  if command -v python3 >/dev/null 2>&1; then ZIG=$Z sh srvtest.sh | sed -n '$p'; fi
fi
