#!/bin/sh
# Host test of the Emby tile's option file (emby.conf: the Home menu's Favourites tile becomes "Emby") through the
# shell side: install.sh keeps an installed emby.conf (an OPPO Music stick has none), copies one a stick carries, puts
# tile-emby.png in; app=emby with emby.conf: no menu.off (the tile needs the menu), mch.off still; app=emby without it:
# vidinfo only as before; UNINSTALL removes it. update.sh hands the installed emby.conf to the new patch's installer and
# never adds one a bundle carries. Fakes as modeltest.sh (no player program, nothing started). sh embytest.sh
set -e
cd "$(dirname "$0")"
A=$(cd ../AutoScript && pwd)
T=$(mktemp -d /tmp/omenu-embytest-XXXXXX)
fail=0; ok(){ if eval "$1"; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi; }
E='EMBY=http://192.0.2.10:8096/emby/Oppo/Patch'
inst(){  # $1 tree, $2 the stick's app ('' none), $3 the stick's extra files (emby.conf, menu.off, UNINSTALL)
  S=$T/$1/stick/AutoScript; U=$T/$1/ubi; mkdir -p $S $U/oppo-dac71; rm -rf $S/oppo-dac71; cp -r $A/oppo-dac71 $S/
  cp $A/install.sh $S/install.sh; rm -f $T/$1/lock -r
  [ -n "$2" ] && echo "app=$2" > $S/oppo-dac71/menu.conf
  for f in $3; do case $f in emby.conf) echo "$E" > $S/oppo-dac71/emby.conf;; UNINSTALL) : > $S/UNINSTALL;; *) : > $S/oppo-dac71/$f;; esac; done
  : > $S/oppo-dac71/dlna.off; : > $U/oppo-dac71/vidinfo.off
  echo 'case "$1" in check) echo "compatible (off)";; on) echo "on (on)";; off) echo "already off";; *) echo off;; esac' > $T/$1/mchfix
  echo "echo '205 program g_model 1'" > $T/$1/model; echo "echo supported" > $T/$1/omchk; echo 'exit 1' > $T/$1/dlchk
  echo 'exec /mnt/ubi_boot/bdpprog' > $T/$1/launcher
  DAC71_SRC=$S DAC71_LOG=$T/$1/log DAC71_RESULT=$T/$1/result DAC71_UBI=$U DAC71_LAUNCHER=$T/$1/launcher \
  DAC71_MCHFIX="sh $T/$1/mchfix" DAC71_MODEL="sh $T/$1/model" DAC71_OMENUCHK="sh $T/$1/omchk" DAC71_DLNACHK="sh $T/$1/dlchk" \
  DAC71_LOCK=$T/$1/lock DAC71_RUN=$T/$1/run sh $S/install.sh || true; }
D(){ echo $T/$1/ubi/oppo-dac71; }
# OPPO Music's stick over a patch with emby.conf: kept as it is, tile-emby.png installed
mkdir -p $(D music); echo "$E" > $(D music)/emby.conf
inst music music ""
ok 'grep -q INSTALLED $T/music/result && [ "$(cat $(D music)/emby.conf)" = "$E" ] && cmp -s $(D music)/tile-emby.png $A/oppo-dac71/tile-emby.png' "app=music stick: the installed emby.conf kept, tile-emby.png in"
ok 'grep -q "^emby: http://192.0.2.10:8096/emby/Oppo/Patch$" $T/music/log && [ ! -f $(D music)/menu.off ]' "app=music stick: emby.conf logged, menu on"
# no emby.conf anywhere: none made
inst plain music ""
ok '[ ! -f $(D plain)/emby.conf ] && ! grep -q "^emby:" $T/plain/log' "no emby.conf: none installed (Favourites as OPPO made it)"
# a stick that carries one: copied
inst carry music "emby.conf"
ok '[ "$(cat $(D carry)/emby.conf)" = "$E" ]' "a stick's emby.conf: installed"
# app=emby (Emby.Oppo's stick carries menu.off and mch.off) with emby.conf: the menu for the tile, channels 3-8 off
inst eby emby "menu.off mch.off emby.conf"
ok '[ ! -f $(D eby)/menu.off ] && [ -f $(D eby)/mch.off ] && [ -f $(D eby)/emby.conf ]' "app=emby + emby.conf: no menu.off, mch.off set"
ok 'grep -q "INSTALLED.*Emby tile" $T/eby/result && grep -q "^patch now: not applied (app=emby with emby.conf" $T/eby/log' "app=emby + emby.conf: its result ($(cat $T/eby/result))"
# Emby.Oppo's stick again (an update: its menu.off) over an app=emby patch whose emby.conf is installed: still no menu.off
mkdir -p $(D eby2); echo app=emby > $(D eby2)/menu.conf; echo 1.6.0 > $(D eby2)/version; : > $(D eby2)/menu.off; echo "$E" > $(D eby2)/emby.conf
inst eby2 emby "menu.off mch.off"
ok '[ ! -f $(D eby2)/menu.off ] && grep -q "menu.off removed" $T/eby2/log && [ -f $(D eby2)/emby.conf ]' "app=emby, emby.conf installed: the menu.off app=emby set removed"
# app=emby without emby.conf: vidinfo only, as before
inst evid emby "menu.off mch.off"
ok '[ -f $(D evid)/menu.off ] && [ -f $(D evid)/mch.off ] && grep -q "INSTALLED.*vidinfo only, for Emby.Oppo" $T/evid/result' "app=emby without emby.conf: vidinfo only (menu.off) as before"
# UNINSTALL: emby.conf goes (with the folder)
inst music music "UNINSTALL"
ok 'grep -q REMOVED $T/music/result && [ ! -f $(D music)/emby.conf ]' "UNINSTALL: emby.conf removed"
# update.sh: the installed emby.conf handed to the new installer; a bundle's own never added
if command -v python3 >/dev/null 2>&1 && command -v curl >/dev/null 2>&1; then
  mkdir -p $T/b/AutoScript/oppo-dac71
  cat > $T/b/AutoScript/install.sh <<'EOF'
cat $DAC71_SRC/oppo-dac71/emby.conf > $DAC71_SRC/../../seen 2>/dev/null || echo none > $DAC71_SRC/../../seen
echo "patch 9.9.9: INSTALLED (test)" > $DAC71_RESULT
EOF
  echo 'EMBY=http://bundle.invalid' > $T/b/AutoScript/oppo-dac71/emby.conf
  (cd $T/b && tar -cf - AutoScript | gzip -c > $T/bundle.tar.gz)
  cat > $T/srv.py <<'EOF'
import hashlib, http.server, sys
D = sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        z = open(D + '/bundle.tar.gz', 'rb').read()
        if self.path.startswith('/api/oppo-patch/manifest'): b = ('version=9.9.9\nmd5=%s\n' % hashlib.md5(z).hexdigest()).encode()
        elif self.path.startswith('/api/oppo-patch/bundle.tar.gz'): b = z
        else: b = b''
        self.send_response(200); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def log_message(self, *a): pass
s = http.server.HTTPServer(('127.0.0.1', 0), H)
open(D + '/port', 'w').write(str(s.server_address[1])); s.serve_forever()
EOF
  python3 -I $T/srv.py $T & SP=$!
  n=0; while [ ! -s $T/port ] && [ $n -lt 50 ]; do sleep 0.1; n=$((n + 1)); done
  upd(){ d=$T/$1/d; mkdir -p $d; echo "SERVER=http://127.0.0.1:$(cat $T/port)" > $d/server.conf; echo 1.6.0 > $d/version
    echo "echo '205 program g_model 1'" > $d/model.sh; echo 'echo off' > $d/mchfix.sh
    sed -e "s|^D=/mnt/ubi_boot/oppo-dac71|D=$d|" -e "s|^T=/tmp/oppo-dac71-update|T=$T/$1/t|" $A/oppo-dac71/update.sh > $d/u.sh
    DAC71_RUN=$T/$1/run DAC71_UPDATE_TRIES=1 sh $d/u.sh; }
  mkdir -p $T/u1/d; echo "$E" > $T/u1/d/emby.conf; upd u1
  ok '[ "$(cat $T/u1/seen)" = "$E" ] && [ "$(cat $T/u1/d/emby.conf)" = "$E" ]' "update.sh: the installed emby.conf given to the new installer"
  upd u2
  ok '[ "$(cat $T/u2/seen)" = none ] && [ ! -f $T/u2/d/emby.conf ]' "update.sh: a bundle's emby.conf never added"
  kill $SP 2>/dev/null || true
else echo "skip update.sh (python3 or curl missing)"; fi
[ $fail = 0 ] && echo "embytest: passed" || echo "embytest: FAILED ($T)"
[ $fail = 0 ] && rm -rf $T
exit $fail
