#!/bin/sh
# Host test of dlnaiso (the DLNA disc images server): built for the host (x86_64, static musl) from the same
# dlnaiso.c, then srvtest.py (a fake HTTP / WebDAV server, an NFSv3 client, a UDF reader). sh srvtest.sh (player/dlna);
# ZIG=/path/to/zig; needs python3.
set -e
cd "$(dirname "$0")"
Z=${ZIG:-zig}
mkdir -p build
$Z cc -target x86_64-linux-musl -O2 -static dlnaiso.c -o build/dlnaiso-host -lpthread
timeout 300 python3 -I srvtest.py build/dlnaiso-host
