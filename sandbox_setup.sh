#!/bin/sh
# Recreates ./sandbox: the XMOS libraries at the versions of sw_usb_audio v9.2.0, then our lib_xua change.
# Needs the XTC tools environment (source SetEnv) and CMake: the first configure of the reference app fetches them.
set -e
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$here/sandbox"
for spec in lib_xua:v5.2.0 lib_i2c:v6.4.0 lib_xud lib_locks lib_logging lib_spdif lib_adat lib_sw_pll lib_xassert lib_mic_array lib_xcore_math; do
  name=${spec%%:*}
  [ -d "$here/sandbox/$name" ] && continue
  if [ -d "$HOME/xmos/src/$name" ]; then cp -a "$HOME/xmos/src/$name" "$here/sandbox/"; else echo "missing $name: build sw_usb_audio v9.2.0's app_usb_aud_xk_216_mc once in ~/xmos/src"; exit 1; fi
done
cd "$here/sandbox/lib_xua" && git apply --check "$here/patches/lib_xua-5.2.0-mclk-count-on-audio-tile.patch" 2>/dev/null && git apply "$here/patches/lib_xua-5.2.0-mclk-count-on-audio-tile.patch" || echo "patch already applied"
