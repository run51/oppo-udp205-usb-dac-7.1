#!/bin/sh
# Builds vidinfo for the UDP-205 (static ARM program) into ../AutoScript/oppo-dac71/vidinfo. Needs zig
# (e.g. nix shell nixpkgs#zig). vidinfo comes from our contribution to oppo-dv-mkv (src/vidinfo, branch usb-mch,
# commit 5146854, version v2.2.0-beta+fr+usb); the binary in this repository was built from this file.
set -e
cd "$(dirname "$0")"
V=${VERSION:-v2.2.0-beta+fr+usb}
zig cc -target arm-linux-musleabihf -mcpu=cortex_a9 -O2 -static -s -Wall -DVERSION="\"$V\"" vidinfo.c \
  -o ../AutoScript/oppo-dac71/vidinfo
ls -l ../AutoScript/oppo-dac71/vidinfo; md5sum ../AutoScript/oppo-dac71/vidinfo
