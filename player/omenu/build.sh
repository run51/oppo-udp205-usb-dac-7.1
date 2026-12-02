#!/bin/sh
# Builds the OPPO Music menu of the player patch into ../AutoScript/oppo-dac71/: omload.bin (loader stub, 0x1b0ec00)
# and omenu.bin (the menu, 0x1b40000; .bss not included: the mapped region is zero). Also builds and runs the host
# tests (test_host.c) unless NOTEST=1.
# Toolchain: Zig 0.14.1 (clang 19 + LLD 19.1.7, its bundled ld.lld and objcopy), e.g. from
# https://ziglang.org/download/0.14.1/zig-x86_64-linux-0.14.1.tar.xz (SHA-256 24aeeec8af16c381934a6cd7d95c807a
# 8cb2cf7df9fa40d359aa884195c4716c, minisign key RWSGOq2NVecA2UPNdBUZykf1CCb147pkmdtYxgb3Ti+JO/wCYvhbAb/U).
# ZIG=/path/to/zig sh build.sh. The build is reproducible: the md5s printed are those of the committed files.
set -e
cd "$(dirname "$0")"
Z=${ZIG:-zig}
V=$($Z version)
[ "$V" = 0.14.1 ] || { echo "zig $V: this build is pinned to zig 0.14.1"; exit 1; }
mkdir -p build
OUT=../AutoScript/oppo-dac71
F="-target thumb-freestanding-eabi -mcpu=cortex_a9 -mthumb -Os -ffreestanding -fno-builtin -fno-pic -fomit-frame-pointer
   -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wextra -Wno-unused-function -Wno-unused-parameter"
for m in omload omenu; do
  $Z cc $F -c $m.c -o build/$m.o
  # undefined symbols are link errors; the scripts place the code and check that it fits
  $Z ld.lld -static -e 0 -T $m.ld build/$m.o -o build/$m.elf
  $Z objcopy -O binary -j .text build/$m.elf $OUT/$m.bin
  echo "$m.bin: $(wc -c < $OUT/$m.bin) bytes, md5 $(md5sum < $OUT/$m.bin | cut -d' ' -f1)"
done
if [ -z "$NOTEST" ]; then
  $Z cc -std=c11 -O1 -g -Wall -Wextra -Wno-unused-function -o build/test_host test_host.c
  ./build/test_host
fi
