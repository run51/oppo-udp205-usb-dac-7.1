#!/bin/sh
# Host test of the patch helper's TV page part (dac71.sh watch, scene.md): a fake OPPO USB Music (python3) serves
# tvsample/scene.txt (200, or 204 when the helper already has that version) and its images (each 0.5 s late); the
# helper is asked "tv on fr", must write the scene before its images, fetch every image it names (in parallel: 8 in
# less than 1.5 s), say its timings, post a key with the scene's section, then fetch the next scene at once (new images
# in, old ones out), and stop on "tv off". Needs python3, curl. sh tvtest.sh [omusic] (player/omenu): the requests as
# the page writes them in Setup (req.000001.., through req.tmp), or in OMUSIC (patch 1.5.5: req.500001.., through
# req.otmp); the helper must take both, and never a .tmp name. The page's scenes, images and keys are the same.
# Then the Emby tile's source: "tv on fr emby" polls emby.conf's EMBY= (here the same fake under /emby), the last
# scene and images gone first, "src emby" as scene.txt's first line, keys to that server; a film from the page (the
# poller ends with no "tv off", "tv on fr emby" again at its end: the same source, its images kept); "tv on fr" back
# to SERVER.
set -e
cd "$(dirname "$0")"
HOST=${1:-setup}; case $HOST in omusic) B=500000 TMPN=req.otmp;; *) B=0 TMPN=req.tmp;; esac
req(){ printf '%s\n' "$2" > $T/run/$TMPN; mv $T/run/$TMPN $T/run/req.$(printf %06d $((B + $1))); }
T=$(mktemp -d /tmp/omenu-tvtest-XXXXXX)
mkdir -p $T/srv $T/d $T/run
cp tvsample/scene.txt tvsample/*.png $T/srv/
cat > $T/server.py <<'PY'
import http.server, os, sys, time, urllib.parse
D = sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        u = urllib.parse.urlparse(self.path); q = urllib.parse.parse_qs(u.query)
        if u.path.startswith('/emby/'): u = u._replace(path=u.path[5:])   # the Emby source's base (emby.conf)
        if u.path == '/api/tv/scene':
            b = open(D + '/srv/scene.txt', 'rb').read()
            open(D + '/gets.log', 'a').write(self.path + '\n')
            if q.get('scene', [''])[0] == b.split(b'\n')[0].split(b' ')[1].decode(): self.send_response(204); self.end_headers(); return
        elif u.path.startswith('/api/tv/img/') and os.path.isfile(D + '/srv/' + u.path[12:]): time.sleep(0.5); b = open(D + '/srv/' + u.path[12:], 'rb').read()
        else: self.send_response(404); self.end_headers(); return
        self.send_response(200); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_POST(self):
        n = int(self.headers.get('Content-Length', 0)); body = self.rfile.read(n).decode()
        open(D + '/posts.log', 'a').write(self.path + ' ' + body + '\n')
        s = open(D + '/srv/scene.txt').read().replace('scene s1-0001', 'scene s1-0002').replace('c-6-172.png', 'c-1-220.png')
        open(D + '/srv/scene.txt', 'w').write(s); self.send_response(200); self.end_headers()
    def log_message(self, *a): pass
s = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H)
open(D + '/port', 'w').write(str(s.server_address[1])); s.serve_forever()
PY
python3 -I $T/server.py $T & SP=$!
n=0; while [ ! -s $T/port ] && [ $n -lt 50 ]; do sleep 0.1; n=$((n + 1)); done
echo "SERVER=http://127.0.0.1:$(cat $T/port)" > $T/d/server.conf
cp ../AutoScript/oppo-dac71/dac71.sh ../AutoScript/oppo-dac71/mchfix.sh $T/d/
DAC71_D=$T/d DAC71_RUN=$T/run sh $T/d/dac71.sh watch & WP=$!
fail=0; ok(){ if eval "$1"; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi; }
req 1 "tv on fr"
n=0; while [ ! -f $T/run/tv/scene.txt ] && [ $n -lt 80 ]; do sleep 0.1; n=$((n + 1)); done
ok "cmp -s $T/run/tv/scene.txt tvsample/scene.txt" "scene.txt fetched ($HOST's requests)"
ok "[ ! -f $T/run/tv/bg-s1.png ]" "scene.txt written before its images"
n=0; while [ ! -f $T/run/tv/timing ] && [ $n -lt 50 ]; do sleep 0.1; n=$((n + 1)); done
ok "for f in bg-s1.png c-1-220.png c-1-172.png c-6-172.png; do cmp -s $T/run/tv/\$f tvsample/\$f || exit 1; done" "its images fetched"
ok "grep -q '^fetch [0-9]* get 8 dl [0-9]*\$' $T/run/tv/timing && [ \$(sed 's/.* dl //' $T/run/tv/timing) -lt 1500 ]" "images downloaded in parallel ($(cat $T/run/tv/timing 2>/dev/null))"
sleep 1.5
ok "grep -q 'scene=s1-0001' $T/gets.log && grep -q 'lang=fr' $T/gets.log" "asked again with its version (204)"
req 2 "tv key ok alb-3"
n=0; while ! grep -q 's1-0002' $T/run/tv/scene.txt 2>/dev/null && [ $n -lt 30 ]; do sleep 0.1; n=$((n + 1)); done
ok "grep -q '^/api/tv/key {\"key\":\"ok\",\"item\":\"alb-3\",\"section\":\"home\"}' $T/posts.log" "key posted with item and section"
ok "grep -q 's1-0002' $T/run/tv/scene.txt && [ $n -lt 15 ]" "next scene at once after the key (${n}00 ms)"
n=0; while [ ! -f $T/run/tv/c-1-220.png ] && [ $n -lt 30 ]; do sleep 0.1; n=$((n + 1)); done
ok "[ ! -f $T/run/tv/c-6-172.png ] && [ -f $T/run/tv/c-1-220.png ]" "images no longer named are deleted"
req 3 "tv off"; sleep 1.5
ok "[ ! -f $T/run/tv/poll.pid ] && [ ! -f $T/run/tv/alive ]" "tv off stops the poller"
echo "EMBY=http://127.0.0.1:$(cat $T/port)/emby" > $T/d/emby.conf
: > $T/gets.log; touch $T/run/tv/stale.png
req 4 "tv on fr emby"
n=0; while ! grep -q '^src emby' $T/run/tv/scene.txt 2>/dev/null && [ $n -lt 80 ]; do sleep 0.1; n=$((n + 1)); done
ok "[ \"\$(cat $T/run/tv/src)\" = emby ] && [ ! -f $T/run/tv/stale.png ]" "emby: the source kept, the last scene's files deleted"
ok "grep -q '^/emby/api/tv/scene?lang=fr' $T/gets.log && ! grep -q '^/api/tv/scene' $T/gets.log" "emby: the scene asked of emby.conf's server"
ok "[ \"\$(sed -n 1p $T/run/tv/scene.txt)\" = 'src emby' ] && sed 1d $T/run/tv/scene.txt | cmp -s - $T/srv/scene.txt" "emby: scene.txt = 'src emby' + the server's scene"
n=0; while [ ! -f $T/run/tv/c-1-220.png ] && [ $n -lt 50 ]; do sleep 0.1; n=$((n + 1)); done
ok "[ -f $T/run/tv/c-1-220.png ] && [ -f $T/run/tv/src ]" "emby: its images fetched, the source file kept"
req 5 "tv key ok alb-1"; sleep 1
ok "grep -q '^/emby/api/tv/key {\"key\":\"ok\",\"item\":\"alb-1\"' $T/posts.log" "emby: the key posted to emby.conf's server"
# a film from the page: "playback" closes the page with no "tv off", the poller ends 30 s later (alive aged here);
# at the film's end the patch opens the page again (omenu.c fw_act): "tv on fr emby", the same source kept
echo $(( $(cut -d. -f1 /proc/uptime) - 40 )) > $T/run/tv/alive
n=0; while [ -f $T/run/tv/poll.pid ] && [ $n -lt 40 ]; do sleep 0.1; n=$((n + 1)); done
ok "[ ! -f $T/run/tv/poll.pid ] && [ -f $T/run/tv/c-1-220.png ]" "emby, a film: the poller ended by itself, the page's files kept"
: > $T/gets.log; ino=$(ls -i $T/run/tv/c-1-220.png | cut -d' ' -f1)
req 6 "tv on fr emby"
n=0; while ! grep -q '^/emby/api/tv/scene' $T/gets.log && [ $n -lt 40 ]; do sleep 0.1; n=$((n + 1)); done
ok "[ -f $T/run/tv/poll.pid ] && [ \"\$(cat $T/run/tv/src)\" = emby ] && [ \"\$(ls -i $T/run/tv/c-1-220.png | cut -d' ' -f1)\" = $ino ]" "emby, back from the film: polling the Emby server again, its images not fetched again"
: > $T/gets.log
req 7 "tv on fr"
n=0; while { [ ! -f $T/run/tv/scene.txt ] || grep -q '^src ' $T/run/tv/scene.txt; } && [ $n -lt 80 ]; do sleep 0.1; n=$((n + 1)); done
ok "cmp -s $T/run/tv/scene.txt $T/srv/scene.txt && [ \"\$(cat $T/run/tv/src)\" = music ] && grep -q '^/api/tv/scene' $T/gets.log" "back to OPPO Music: server.conf's server, its scene as it is"
req 8 "tv off"; sleep 1.5
printf 'tv on fr\n' > $T/run/$TMPN; sleep 1.5
ok "[ -f $T/run/$TMPN ] && [ ! -f $T/run/tv/alive ]" "a $TMPN being written is never taken"
kill $WP $SP 2>/dev/null || true
echo "tvtest ($HOST): $( [ $fail = 0 ] && echo passed || echo FAILED) ($T)"
exit $fail
