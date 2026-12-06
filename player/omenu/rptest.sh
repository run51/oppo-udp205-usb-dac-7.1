#!/bin/sh
# Host test of the patch helper's reopen poller (dac71.sh watch, rp_*; patch 1.5.7): a fake OPPO USB Music (python3)
# answers GET /api/tv/reopen as the file "mode" says (204, 200 "reopen <digits>", or 500), omenu.sh is a stub that logs
# its arguments. Without omusic-app.on the helper must not poll; with it, poll about every DAC71_RP_FAST (0.5 s by
# default since patch 1.5.9), set the flag (omenu.sh reopen 1) once per new token and clear it DAC71_REOPEN_S later,
# not poll while the page is alive, slow down to DAC71_RP_SLOW after 5 failures in a row and come back after a
# success, and run one poller only when a second helper starts. Needs python3, curl. sh rptest.sh (player/omenu).
set -e
cd "$(dirname "$0")"
T=$(mktemp -d /tmp/omenu-rptest-XXXXXX)
mkdir -p $T/d $T/run
echo 204 > $T/mode
cat > $T/server.py <<'PY'
import http.server, sys, time
D = sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path.split('?')[0] != '/api/tv/reopen': self.send_response(404); self.end_headers(); return
        open(D + '/gets.log', 'a').write('%.2f\n' % time.monotonic())
        open(D + '/paths.log', 'a').write(self.path + '\n')
        m = open(D + '/mode').read().split()
        if m[0] == '200':
            b = ('reopen ' + m[1] + '\n').encode(); self.send_response(200)
            self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b); return
        self.send_response(int(m[0])); self.end_headers()
    def log_message(self, *a): pass
s = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H)
open(D + '/port', 'w').write(str(s.server_address[1])); s.serve_forever()
PY
python3 -I $T/server.py $T & SP=$!
n=0; while [ ! -s $T/port ] && [ $n -lt 50 ]; do sleep 0.1; n=$((n + 1)); done
echo "SERVER=http://127.0.0.1:$(cat $T/port)" > $T/d/server.conf
cp ../AutoScript/oppo-dac71/dac71.sh ../AutoScript/oppo-dac71/mchfix.sh $T/d/
echo 1.5.14 > $T/d/version
printf '#!/bin/sh\necho "$*" >> %s/omenu.log\n' $T > $T/d/omenu.sh
export DAC71_D=$T/d DAC71_RUN=$T/run DAC71_RP_FAST=0.2 DAC71_RP_SLOW=1 DAC71_REOPEN_S=2
sh $T/d/dac71.sh watch & WP=$!
fail=0; ok(){ if eval "$1"; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi; }
gets(){ if [ -f $T/gets.log ]; then wc -l < $T/gets.log; else echo 0; fi; }
in_win(){ g0=$(gets); sleep $1; echo $(( $(gets) - g0 )); }   # requests within $1 s
sleep 1.5
ok "[ \$(gets) = 0 ] && [ ! -f $T/run/reopen.pid ]" "no poller without omusic-app.on"
touch $T/d/omusic-app.on; sleep 1.5
c=$(in_win 2)
ok "[ $c -ge 6 ] && [ $c -le 12 ]" "polls about every DAC71_RP_FAST with the flag file ($c in 2 s)"
ok "[ ! -f $T/omenu.log ]" "204: nothing done"
echo "200 123" > $T/mode; sleep 1
ok "[ \"\$(sed -n 1p $T/paths.log)\" = '/api/tv/reopen?v=1514' ]" "the request carries the patch's version (?v=1514, patch 1.5.14)"
ok "[ \"\$(cat $T/omenu.log)\" = 'reopen 1' ] && [ \"\$(cat $T/run/tv/reopen.last)\" = 123 ]" "a new token sets the flag once (reopen.last 123)"
sleep 2
ok "[ \"\$(grep -c 'reopen 1' $T/omenu.log)\" = 1 ] && grep -q 'reopen 0' $T/omenu.log" "the same token again: nothing; the flag cleared after DAC71_REOPEN_S"
echo "200 124" > $T/mode; sleep 1
ok "[ \"\$(grep -c 'reopen 1' $T/omenu.log)\" = 2 ]" "the next token sets it again"
echo "200 12x4" > $T/mode; sleep 1
ok "[ \"\$(grep -c 'reopen 1' $T/omenu.log)\" = 2 ] && [ \"\$(cat $T/run/tv/reopen.last)\" = 124 ]" "a token that is not digits is ignored"
echo 204 > $T/mode
read u r < /proc/uptime; echo ${u%.*} > $T/run/tv/alive; sleep 0.5
c=$(in_win 2)
ok "[ $c = 0 ]" "no polling while the page is alive ($c in 2 s)"
echo 1 > $T/run/tv/alive; sleep 0.5
c=$(in_win 1)
ok "[ $c -ge 3 ]" "polling again once the page is no longer alive ($c in 1 s)"
echo 500 > $T/mode; sleep 2.5
c=$(in_win 3)
ok "[ $c -ge 2 ] && [ $c -le 4 ]" "after 5 failures in a row every DAC71_RP_SLOW ($c in 3 s)"
echo 204 > $T/mode; sleep 1.5
c=$(in_win 2)
ok "[ $c -ge 6 ]" "back to DAC71_RP_FAST after a success ($c in 2 s)"
P1=$(cat $T/run/reopen.pid)
sh $T/d/dac71.sh watch & WP2=$!; sleep 1.5
c=$(in_win 2)
ok "[ \"\$(cat $T/run/reopen.pid)\" = $P1 ] && [ $c -le 12 ] && [ \"\$(grep -c 'reopen: polling' $T/run/helper.log)\" = 1 ]" "a second helper starts no second poller ($c in 2 s)"
ok "grep -q '^RP_FAST=\${DAC71_RP_FAST:-0.5};' ../AutoScript/oppo-dac71/dac71.sh" "the poller's own period: 0.5 s (patch 1.5.9)"
kill $WP $WP2 $P1 $SP 2>/dev/null || true
echo "rptest: $( [ $fail = 0 ] && echo passed || echo FAILED) ($T)"
exit $fail
