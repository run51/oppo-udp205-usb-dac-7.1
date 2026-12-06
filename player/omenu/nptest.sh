#!/bin/sh
# Host test of the patch helper's stock now-playing part (dac71.sh watch, np_*; omcore.h "stock now-playing"): a fake
# OPPO USB Music (python3) serves GET /api/tv/nowplaying (200 with a cover, or 204) and the cover. With the flag file
# and $RUN/np/want, the helper must write np.txt, download its cover, post a key of the playback side with the section
# "stock-nowplaying" and fetch np.txt again at once, remove np.txt on 204, and stop when want goes; without the flag
# file it must not poll. Needs python3, curl. sh nptest.sh (player/omenu).
set -e
cd "$(dirname "$0")"
T=$(mktemp -d /tmp/omenu-nptest-XXXXXX)
mkdir -p $T/d $T/run/np
cp tvsample/c-1-220.jpg $T/cover.jpg
cat > $T/server.py <<'PY'
import http.server, os, sys
D = sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        open(D + '/gets.log', 'a').write(self.path + '\n')
        if self.path == '/api/tv/nowplaying':
            if os.path.exists(D + '/stopped'): self.send_response(204); self.end_headers(); return
            v = 'v2' if os.path.exists(D + '/keyed') else 'v1'
            b = ('np %s\ntime 12 245 1\ntitle Un titre\nartist Une artiste\nalbum Un album\ncover c-%s.jpg /api/tv/img/c.jpg\n' % (v, v)).encode()
        elif self.path == '/api/tv/img/c.jpg': b = open(D + '/cover.jpg', 'rb').read()
        else: self.send_response(404); self.end_headers(); return
        self.send_response(200); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_POST(self):
        n = int(self.headers.get('Content-Length', 0)); body = self.rfile.read(n).decode()
        open(D + '/posts.log', 'a').write(self.path + ' ' + body + '\n'); open(D + '/keyed', 'w').close()
        self.send_response(200); self.end_headers()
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
touch $T/run/np/want; sleep 2
ok "[ ! -f $T/gets.log ] && [ ! -f $T/run/np/np.txt ]" "no flag file: no polling"
touch $T/d/stock-nowplaying
n=0; while [ ! -f $T/run/np/c-v1.jpg ] && [ $n -lt 50 ]; do sleep 0.1; n=$((n + 1)); done
ok "grep -q '^np v1' $T/run/np/np.txt && grep -q '^title Un titre' $T/run/np/np.txt" "np.txt fetched"
ok "cmp -s $T/run/np/c-v1.jpg $T/cover.jpg" "its cover downloaded"
echo "key toggle" > $T/run/np/req.000001
n=0; while ! grep -q '^np v2' $T/run/np/np.txt 2>/dev/null && [ $n -lt 30 ]; do sleep 0.1; n=$((n + 1)); done
ok "grep -q '^/api/tv/key {\"key\":\"toggle\",\"item\":\"\",\"section\":\"stock-nowplaying\"}' $T/posts.log" "key posted with the section stock-nowplaying"
ok "grep -q '^np v2' $T/run/np/np.txt && [ $n -lt 15 ]" "np.txt fetched at once after the key (${n}00 ms)"
n=0; while [ ! -f $T/run/np/c-v2.jpg ] && [ $n -lt 30 ]; do sleep 0.1; n=$((n + 1)); done
ok "[ -f $T/run/np/c-v2.jpg ] && [ ! -f $T/run/np/c-v1.jpg ] && [ -f $T/run/np/want ]" "the old cover deleted, want kept"
touch $T/stopped
n=0; while [ -f $T/run/np/np.txt ] && [ $n -lt 30 ]; do sleep 0.1; n=$((n + 1)); done
ok "[ ! -f $T/run/np/np.txt ]" "204: np.txt removed"
rm -f $T/run/np/want; sleep 2
ok "[ ! -f $T/run/np/poll.pid ]" "want gone: the poller stops"
kill $WP $SP 2>/dev/null || true
echo "nptest: $( [ $fail = 0 ] && echo passed || echo FAILED) ($T)"
exit $fail
