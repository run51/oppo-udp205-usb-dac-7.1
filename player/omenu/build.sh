#!/bin/sh
# Builds the OPPO Music menu of the player patch into ../AutoScript/oppo-dac71/: omload.bin (loader stub, 0x1b0ec00)
# and omenu.bin (the menu, 0x1b40000; .bss not included: the mapped region is zero); checks that tile.png (the Home
# tile's icon) is mkicon.py's rendering of tile.svg (python3 -I mkicon.py tile.svg ../AutoScript/oppo-dac71/tile.png
# makes it), and tile-emby.png (the Emby tile's) that of tile-emby.svg. Also builds and runs the host tests
# (test_host.c, tvtest.sh, nptest.sh, rptest.sh, dvtest.sh, cptest.sh, modeltest.sh, embytest.sh) unless NOTEST=1.
# Then builds the DLNA disc images part (../dlna/build.sh: omdlna.bin, dlnaiso, and its tests).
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
# the Home tile's icon, rendered from tile.svg (the owner's approved drawing) by mkicon.py: checked when python3 is there
if command -v python3 >/dev/null 2>&1; then
  python3 -I mkicon.py tile.svg build/tile.png
  cmp -s build/tile.png $OUT/tile.png || { echo "tile.png differs from mkicon.py's rendering of tile.svg"; exit 1; }
  # the Emby tile's icon (emby.conf: Favourites replaced), tile-emby.svg: a neutral drawing, not Emby's logo; stroke 5.5
  # (4.1 px in the 66 px icon) and 62 px wide (x 2-64) = the outer line and width of OPPO's Setup gear, measured on a TV
  # photo against the 5.1, 52 px one (x1.08 half-height width, x1.20 width); the foot at y 78.95 keeps the drawing's
  # bottom edge (81.7) where the owner approved it, above the text, so the height stops at the top margin (1.5 px):
  # 55 px against the gear's 63 (which sits 7 px lower in its PNG), the screen 1.41:1 instead of 1.28:1
  python3 -I mkicon.py tile-emby.svg build/tile-emby.png
  cmp -s build/tile-emby.png $OUT/tile-emby.png || { echo "tile-emby.png differs from mkicon.py's rendering of tile-emby.svg"; exit 1; }
fi
echo "tile.png: $(wc -c < $OUT/tile.png) bytes, md5 $(md5sum < $OUT/tile.png | cut -d' ' -f1)"
echo "tile-emby.png: $(wc -c < $OUT/tile-emby.png) bytes, md5 $(md5sum < $OUT/tile-emby.png | cut -d' ' -f1)"
if [ -z "$NOTEST" ]; then
  $Z cc -std=c11 -O1 -g -Wall -Wextra -Wno-unused-function -o build/test_host test_host.c
  ./build/test_host
  # the helper's TV page data (the requests as the page writes them in Setup, then in OMUSIC), stock now-playing
  # data and the reopen poller (OMUSIC's page closed) against a fake OPPO USB Music, when python3 and curl are there
  if command -v python3 >/dev/null 2>&1 && command -v curl >/dev/null 2>&1; then sh tvtest.sh | sed -n '$p'; sh tvtest.sh omusic | sed -n '$p'; sh nptest.sh | sed -n '$p'; sh rptest.sh | sed -n '$p'; fi
  # the helper's wait for oppo-dv-mkv's boot message before ours, against a fake /proc
  sh dvtest.sh | sed -n '$p'
  # session-check.sh's way to the playback app's thread argument copy (by pointers, and the pattern's count)
  sh cptest.sh | sed -n '$p'
  # the UDP-203 port: model.sh, and install.sh / dac71.sh / update.sh on a fake UDP-203, UDP-205 (as patch 1.6.0)
  sh modeltest.sh | sed -n '$p'
  # the Emby tile's option file (emby.conf) through install.sh, update.sh and UNINSTALL
  sh embytest.sh | sed -n '$p'
fi
# the DLNA disc images part (player/dlna: the hook omdlna.bin, the server dlnaiso; derived from oppo-dv-mkv, MIT)
ZIG=$Z sh ../dlna/build.sh
