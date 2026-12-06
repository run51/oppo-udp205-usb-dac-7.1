// Host tests of the OPPO Music menu's pure parts (omcore.h, omtext.h): built and run on the PC by build.sh.
// The values of the mode tests are those read on a UDP-205 (RU 65-0131 / USA jailbreak program): stock Setup, and
// Setup with oppo-dv-mkv v2.2.0's Extras page on.
#define _DEFAULT_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
typedef unsigned u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef int i32;
static i32 sys_open(const char *p, int f, int m) { return open(p, f, m); }
static i32 sys_read(i32 fd, void *b, u32 n) { return (i32)read(fd, b, n); }
static i32 sys_write(i32 fd, const void *b, u32 n) { return (i32)write(fd, b, n); }
static i32 sys_close(i32 fd) { return close(fd); }
static i32 sys_rename(const char *a, const char *b) { return rename(a, b); }
static i32 sys_unlink(const char *p) { return unlink(p); }
static i32 sys_access(const char *p, int m) { return access(p, m); }
static i32 sys_mkdir(const char *p, int m) { return mkdir(p, (mode_t)m); }
static void sys_sync(void) { sync(); }
#include "omcore.h"
#include "omtext.h"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static int weq(const u16 *a, const char *utf8)   // compare UTF-16 with UTF-8 text (BMP only)
{
    const u8 *s = (const u8 *)utf8;
    while (*s) {
        u32 c = *s++;
        if (c >= 0xe0) { c = (c & 0x0f) << 12; c |= (u32)(*s++ & 0x3f) << 6; c |= *s++ & 0x3fu; }
        else if (c >= 0xc0) { c = (c & 0x1f) << 6; c |= *s++ & 0x3fu; }
        if (*a++ != c) return 0;
    }
    return *a == 0;
}
static void wfile(const char *p, const char *s) { FILE *f = fopen(p, "w"); fputs(s, f); fclose(f); }
static char *rfile(const char *p) { static char b[256]; FILE *f = fopen(p, "r"); size_t n = f ? fread(b, 1, 255, f) : 0; b[n] = 0; if (f) fclose(f); return b; }

static void test_strings(void)
{
    char b[16];
    CHECK(pjoin(b, sizeof(b), "/tmp/x", "menu.reqx") == -1);     // 17 bytes do not fit in 16
    CHECK(pjoin(b, sizeof(b), "/tmp/x", "req.tmp") == 0 && !strcmp(b, "/tmp/x/req.tmp"));
    u16 w[8] = { 0 };
    acat(w, 8, "ab\x01" "cdefghij");
    CHECK(weq(w, "ab?cdef"));                                       // control byte replaced, cut at 7
    w[0] = 0; wcat(w, 8, u"é"); acat(w, 8, "1");
    CHECK(weq(w, "é1"));
    CHECK(atou("123x") == 123 && atou("") == 0);
}
static void test_status(void)
{
    struct ostate o; memset(&o, 0, sizeof(o));
    o.pend[R_UPDNOW] = 5; o.pend[R_RESTART] = 7;
    parse_status(&o, "seq=6\nmch=on\nvidinfo=oppo-dv-mkv\nupdate=ok 1.2\nrestart=ok\n");
    CHECK(o.st_seq == 6 && !strcmp(o.mch, "on") && !strcmp(o.vid, "oppo-dv-mkv") && !strcmp(o.upd, "ok 1.2"));
    CHECK(o.pend[R_UPDNOW] == 0 && o.pend[R_RESTART] == 7);         // 5 handled, 7 not yet
    parse_status(&o, "mch=bdpdrv1 not at 0x7e8d3000 (unsupported firmware)\nmch=off\n");   // the last line counts
    CHECK(o.st_seq == 0 && !strcmp(o.mch, "off") && o.vid[0] == 0);
    char s[48];
    parse_server("# comment\nSERVER=http://192.168.2.208:8098\n", s, sizeof(s)); CHECK(!strcmp(s, "192.168.2.208:8098"));
    parse_server("SERVER=http://nas.local:8098/oppo\n", s, sizeof(s)); CHECK(!strcmp(s, "nas.local:8098"));
    parse_server("XSERVER=http://a:1\n", s, sizeof(s)); CHECK(s[0] == 0);
    first_line("1.2\n", s, sizeof(s)); CHECK(!strcmp(s, "1.2"));
}
static const struct words *W(int l)
{
    static struct words w;
    struct words t = { u"On", u"Off", T_REQ[l], T_RUNNING[l], T_ACTIVE[l], T_INACTIVE[l], T_UNSUP[l], T_PATCH[l],
                       T_STOPPED[l], T_OTHER[l], T_NONE[l], T_UPTODATE[l], T_UPDATED[l], T_NOANSWER[l], T_FAILED[l],
                       T_DONE[l], T_OPEN[l] };
    w = t;
    return &w;
}
static void test_values(void)
{
    struct ostate o; memset(&o, 0, sizeof(o));
    u16 v[64];
    value_text(&o, R_MCH, W(0), v, 64); CHECK(weq(v, "On"));          // nothing from the helper yet
    strcpy(o.mch, "on"); value_text(&o, R_MCH, W(0), v, 64); CHECK(weq(v, "On"));
    strcpy(o.mch, "off"); value_text(&o, R_MCH, W(0), v, 64); CHECK(weq(v, "On (inactive)"));
    o.cur[R_MCH] = 1; value_text(&o, R_MCH, W(2), v, 64); CHECK(weq(v, "Off"));
    strcpy(o.mch, "unexpected bytes"); value_text(&o, R_MCH, W(2), v, 64); CHECK(weq(v, "Off (non pris en charge)"));
    strcpy(o.vid, "patch"); value_text(&o, R_VID, W(0), v, 64); CHECK(weq(v, "On"));
    strcpy(o.vid, "oppo-dv-mkv"); o.cur[R_VID] = 1; value_text(&o, R_VID, W(2), v, 64); CHECK(weq(v, "oppo-dv-mkv"));
    CHECK(vid_dv(&o));
    for (int l = 0; l < NLANG; l++) CHECK(T_VIDDV[l] && wlen(T_VIDDV[l]) <= 64);
    strcpy(o.vid, "stopped"); value_text(&o, R_VID, W(2), v, 64); CHECK(weq(v, "Off"));
    o.cur[R_VID] = 0; value_text(&o, R_VID, W(2), v, 64); CHECK(weq(v, "Arrêté"));
    strcpy(o.upd, "ok 1.2"); value_text(&o, R_UPDNOW, W(2), v, 64); CHECK(weq(v, "À jour (1.2)"));
    strcpy(o.upd, "new 1.3"); value_text(&o, R_UPDNOW, W(0), v, 64); CHECK(weq(v, "Updated (1.3)"));
    strcpy(o.upd, "unreached"); value_text(&o, R_UPDNOW, W(2), v, 64); CHECK(weq(v, "Pas de réponse"));
    strcpy(o.upd, "failed"); value_text(&o, R_UPDNOW, W(2), v, 64); CHECK(weq(v, "Échec"));
    o.upd[0] = 0;
    strcpy(o.rst, "ok"); value_text(&o, R_RESTART, W(2), v, 64); CHECK(weq(v, "Fait"));
    o.rst[0] = 0;
    value_text(&o, R_UPDNOW, W(0), v, 64); CHECK(weq(v, "-"));
    strcpy(o.upd, "running"); value_text(&o, R_UPDNOW, W(2), v, 64); CHECK(weq(v, "en cours..."));
    o.pend[R_UPDNOW] = 3; value_text(&o, R_UPDNOW, W(2), v, 64); CHECK(weq(v, "demandé..."));
    strcpy(o.ver, "1.2"); value_text(&o, R_VER, W(0), v, 64); CHECK(weq(v, "1.2"));
    value_text(&o, R_DAC, W(0), v, 64); CHECK(weq(v, "?"));
    value_text(&o, R_SRV, W(2), v, 64); CHECK(weq(v, "aucun"));
    value_text(&o, R_TV, W(2), v, 64); CHECK(weq(v, "Ouvrir"));
    // every text of every language: set and not longer than the page / help line take
    for (int l = 0; l < NLANG; l++) {
        CHECK(T_CAT_MUSIC[l] && wlen(T_CAT_MUSIC[l]) <= 23 && T_CAT_DAC[l] && wlen(T_CAT_DAC[l]) <= 23);
        CHECK(T_SRV_MUSIC[l] && wlen(T_SRV_MUSIC[l]) <= 26 && T_CATHELP[l] && wlen(T_CATHELP[l]) <= 24);
        for (int i = 0; i < NOPT; i++) {
            CHECK(T_LABEL[i][l] && wlen(T_LABEL[i][l]) <= 26);
            CHECK(T_HELP[i][l] && wlen(T_HELP[i][l]) <= 64);          // the help line is cut at about 70 on the TV
        }
    }
    CHECK(weq(T_LABEL[R_MCH][2], "Multicanal USB DAC"));
    CHECK(weq(T_LABEL[R_BOOT][0], "Boot Message") && weq(T_LABEL[R_BOOT][2], "Message au démarrage"));
    CHECK(KIND[R_BOOT] == K_TOGGLE && !strcmp(FLAG[R_BOOT], "bootmsg.off") && VERB[R_BOOT] == 0);   // the next start
    o.cur[R_BOOT] = 0; value_text(&o, R_BOOT, W(0), v, 64); CHECK(weq(v, "On"));
    o.cur[R_BOOT] = 1; value_text(&o, R_BOOT, W(2), v, 64); CHECK(weq(v, "Off"));
}
static void test_bootmsg(void)
{
    u16 d[96];
    struct mconf c;
    struct bmwords en = { T_BM_ROW[0], T_BM_TILE[0], T_BM_ERR[0] }, fr = { T_BM_ROW[2], T_BM_TILE[2], T_BM_ERR[2] };
    // line 1: the installing app's name (menu.conf), " · patch " and the version file's
    parse_menuconf("app=music\n", &c);
    bm_line1(d, 48, &c, "1.5.1", T_CAT_MUSIC[0], T_CAT_DAC[0], T_BM_PATCH[0]); CHECK(weq(d, "OPPO Music · patch 1.5.1"));
    parse_menuconf("app=dac\n", &c);
    bm_line1(d, 48, &c, "1.5.1", T_CAT_MUSIC[2], T_CAT_DAC[2], T_BM_PATCH[2]); CHECK(weq(d, "USB DAC 7.1 · patch 1.5.1"));
    parse_menuconf("", &c);                                          // no menu.conf: the Windows app's name
    bm_line1(d, 48, &c, "1.5.1", T_CAT_MUSIC[0], T_CAT_DAC[0], T_BM_PATCH[0]); CHECK(weq(d, "USB DAC 7.1 · patch 1.5.1"));
    parse_menuconf("app=music\nlabel=My Player\n", &c);             // label= overrides, as the Setup category
    bm_line1(d, 48, &c, "1.5.1", T_CAT_MUSIC[0], T_CAT_DAC[0], T_BM_PATCH[0]); CHECK(weq(d, "My Player · patch 1.5.1"));
    bm_line1(d, 48, &c, "", T_CAT_MUSIC[0], T_CAT_DAC[0], T_BM_PATCH[0]); CHECK(weq(d, "My Player · patch"));   // no version
    parse_menuconf("label=ABCDEFGHIJKLMNOPQRSTUVW\n", &c);
    bm_line1(d, 48, &c, "123456789012345", T_CAT_MUSIC[0], T_CAT_DAC[0], T_BM_PATCH[0]);
    CHECK(wlen(d) == 47);                                            // the longest label and version: cut, never over
    // line 2: only what failed
    CHECK(!bm_line2(d, 96, 2, 0, 2, 0, &en) && d[0] == 0);
    CHECK(!bm_line2(d, 96, 1, -5, 0, 0, &en) && d[0] == 0);           // waiting for Setup's thread, no tile: fine
    CHECK(bm_line2(d, 96, 2, -50, 3, -13, &en) && weq(d, "tile unavailable (error -13)"));   // a layout error: not shown
    CHECK(bm_line2(d, 96, 3, -7, 2, 0, &fr) && weq(d, "menu Setup indisponible (erreur -7)"));
    CHECK(bm_line2(d, 96, 3, -214, 3, -320, &fr) &&
          weq(d, "menu Setup indisponible (erreur -214) · tuile indisponible (erreur -320)"));
    CHECK(bm_line2(d, 96, 3, 7, 0, 0, &en) && weq(d, "Setup row unavailable (error 7)"));
    for (int l = 0; l < NLANG; l++) {
        CHECK(T_BM_PATCH[l] && T_BM_ROW[l] && T_BM_TILE[l] && T_BM_ERR[l]);
        struct bmwords w = { T_BM_ROW[l], T_BM_TILE[l], T_BM_ERR[l] };
        bm_line2(d, 96, 3, -399, 3, -399, &w); CHECK(wlen(d) <= 76);   // both, 3-digit errors: one line of the box
        bm_line2(d, 96, 3, -2147483647 - 1, 3, -2147483647 - 1, &w); CHECK(wlen(d) <= 95);   // never over the buffer
    }
    // the ticks (media centre's thread)
    struct bmact a;
    a = bm_step(BM_ASKED, 0, 0, 0, 1, 0); CHECK(a.state == BM_ASKED && !a.show && !a.hide);   // no Home menu yet
    a = bm_step(BM_ASKED, 1, 1, 0, 5, 0); CHECK(a.state == BM_ASKED && !a.show);              // a tip on screen: after it
    a = bm_step(BM_ASKED, 1, 0, 0, 5, 0); CHECK(a.state == BM_SHOWN && a.show && !a.hide);
    a = bm_step(BM_ASKED, 0, 0, 0, BM_WAIT_TICKS, 0); CHECK(a.state == BM_DROPPED && a.end == BM_END_NOHOME && !a.show);
    a = bm_step(BM_ASKED, 1, 0, 0, BM_WAIT_TICKS + 9, 0); CHECK(a.state == BM_SHOWN && a.show);   // Home first: shown
    a = bm_step(BM_SHOWN, 1, 0, BM_MS - 1, 0, 0); CHECK(a.state == BM_SHOWN && !a.hide && !a.show);
    a = bm_step(BM_SHOWN, 1, 0, BM_MS, 0, 0); CHECK(a.state == BM_DONE && a.hide && a.end == BM_END_TIME);
    a = bm_step(BM_SHOWN, 0, 0, 100, 0, 0); CHECK(a.state == BM_DONE && a.hide && a.end == BM_END_HOME);   // Setup opened
    a = bm_step(BM_SHOWN, 1, 1, 100, 0, 0); CHECK(a.state == BM_ASKED && a.hide && a.brk && !a.end);    // a tip came over
    a = bm_step(BM_SHOWN, 1, 1, 100, 0, 1); CHECK(a.state == BM_DONE && a.hide && a.end == BM_END_TIPS);   // a second
    a = bm_step(BM_SHOWN, 0, 1, 100, 0, 0); CHECK(a.hide && a.state == BM_ASKED);                      // tip first
    for (u32 st = 0; st < 7; st++) if (st != BM_ASKED && st != BM_SHOWN) {   // other states: nothing
        a = bm_step(st, 1, 0, 99999, 999, 0); CHECK(a.state == st && !a.show && !a.hide && !a.end);
    }
}
static void test_files(void)
{
    char dir[] = "/tmp/omenu-test-XXXXXX", run[128], p[160];
    CHECK(mkdtemp(dir) != 0);
    snprintf(run, sizeof(run), "%s/run", dir);
    CHECK(write_req(run, 1, "mch") == 0);                            // makes the folder
    CHECK(write_req(run, 1234567, "status") == 0);                    // seq wraps at 6 digits
    snprintf(p, sizeof(p), "%s/req.000001", run); CHECK(!strcmp(rfile(p), "mch\n"));
    snprintf(p, sizeof(p), "%s/req.234567", run); CHECK(!strcmp(rfile(p), "status\n"));
    snprintf(p, sizeof(p), "%s/req.tmp", run); CHECK(access(p, 0) != 0);   // nothing half-written left
    CHECK(!flag_is(dir, "mch.off"));
    CHECK(flag_set(dir, "mch.off", 1) == 0 && flag_is(dir, "mch.off"));
    CHECK(flag_set(dir, "mch.off", 1) == 0 && flag_is(dir, "mch.off"));
    CHECK(flag_set(dir, "mch.off", 0) == 0 && !flag_is(dir, "mch.off"));
    CHECK(flag_set(dir, "mch.off", 0) == 0);                          // already gone: fine
    snprintf(p, sizeof(p), "%s/server.conf", dir); wfile(p, "SERVER=http://10.0.0.2:8098\n");
    char buf[256], s[48]; readfile(p, buf, sizeof(buf)); parse_server(buf, s, sizeof(s)); CHECK(!strcmp(s, "10.0.0.2:8098"));
    CHECK(readfile("/nonexistent/x", buf, sizeof(buf)) == 0 && buf[0] == 0);
    char cmd[200]; snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir); CHECK(system(cmd) == 0);
}
static void test_conf(void)
{
    struct mconf c; memset(&c, 0, sizeof(c));
    parse_menuconf("app=music\n", &c); CHECK(c.music == 1 && c.label[0] == 0);
    parse_menuconf("# by the Windows app\napp=dac\nlabel=USB DAC 7.1 (PC)\n", &c); CHECK(c.music == 0 && !strcmp(c.label, "USB DAC 7.1 (PC)"));
    parse_menuconf("", &c); CHECK(c.music == 0 && c.label[0] == 0);          // no menu.conf: the DAC app's
    parse_menuconf("app=Music\nlabel=A very long label that is cut\n", &c); CHECK(c.music == 0 && strlen(c.label) == 23);
    u8 map[NOPT];
    CHECK(page_rows(1, 0, map) == 8 && map[0] == R_MCH && map[1] == R_BOOT && map[2] == R_UPD && map[7] == R_SRV);
    CHECK(page_rows(1, 1, map) == 9 && map[0] == R_TV && map[1] == R_MCH && map[2] == R_BOOT && map[8] == R_SRV);   // app=music
    CHECK(page_rows(0, 1, map) == 6 && map[0] == R_TV && map[1] == R_MCH && map[2] == R_BOOT);
    u32 n = page_rows(0, 0, map);
    CHECK(n == 5 && map[0] == R_MCH && map[1] == R_BOOT && map[2] == R_RESTART && map[3] == R_VER && map[4] == R_DAC);
    for (int s = 0; s < 2; s++) for (int m = 0; m < 2; m++) {   // every row once at most, vidinfo never, at most 9 lines
        u8 seen[NOPT] = { 0 }; u32 k = page_rows(s, m, map);
        CHECK(k <= 9);
        for (u32 j = 0; j < k; j++) { CHECK(map[j] < NOPT && !seen[map[j]] && map[j] != R_VID); seen[map[j]] = 1; }
    }
}
static void test_refresh(void)
{
    struct ostate o; memset(&o, 0, sizeof(o));
    u32 quiet = 0, due = 0;
    CHECK(!any_pending(&o));
    for (int t = 0; t < 20; t++) due += (u32)tick_due(&quiet, 0);           // nothing waits: every 5th tick
    CHECK(due == 4);
    o.pend[R_RESTART] = 3; CHECK(any_pending(&o));
    due = 0; for (int t = 0; t < 7; t++) due += (u32)tick_due(&quiet, any_pending(&o));   // an action waits: every tick
    CHECK(due == 7 && quiet == 0);
    parse_status(&o, "seq=3\nrestart=ok\n"); CHECK(!any_pending(&o));    // the helper answered
    quiet = 3; CHECK(!tick_due(&quiet, 0) && tick_due(&quiet, 0) && quiet == 0);
    CHECK(wsame(u"demandé...", u"demandé...") && !wsame(u"demandé...", u"OK") && !wsame(u"OK", u"OK ") && wsame(u"", u""));
}
static void test_mode(void)
{
    struct env stock = { 7, { OPPO_SEL, OPPO_HLT, OPPO_FOC }, OPPO_MSG, 0x2905, 0x2206, 0xf44f, 0x7354, 0, 0, 0, 0 };
    // read on the player, 01/12/2026: oppo-dv-mkv v2.2.0-beta+fr, Extras on
    struct env xt = { 8, { 0x01b80ac5, 0x01b80b17, 0x01b80bf1 }, 0x01b8072d, 0x2906, 0x2207, 0xf240, 0x339e,
                      1, 0x4e4d5458, 2, 2 };
    struct env e;
    CHECK(decide_mode(&stock) == 1);
    CHECK(decide_mode(&xt) == 2);
    e = stock; e.cb[1] = 0x01b80b17; CHECK(decide_mode(&e) == -31);   // someone else's callbacks
    e = stock; e.msg = 0x01b8072d; CHECK(decide_mode(&e) == -32);
    e = stock; e.down = 0x2906; CHECK(decide_mode(&e) == -33);
    e = xt; e.xt_mapped = 0; CHECK(decide_mode(&e) == -41);           // 8 rows, but not Extras
    e = xt; e.xt_version = 3; CHECK(decide_mode(&e) == -41);          // an Extras we do not know
    e = xt; e.xt_status = 1; CHECK(decide_mode(&e) == -42);
    e = xt; e.cb[0] = OPPO_SEL; CHECK(decide_mode(&e) == -43);
    e = xt; e.msg = OPPO_MSG; CHECK(decide_mode(&e) == -44);
    e = xt; e.up = 0x2206; CHECK(decide_mode(&e) == -45);
    e = xt; e.count = 9; CHECK(decide_mode(&e) == -40);               // our row already in, or a third mod
}

// the Home tile: menu.conf / tile.off, the icon file, the image resource, LEFT / RIGHT over 8 columns, the window check
static void test_tile(void)
{
    struct mconf c;
    parse_menuconf("app=music\n", &c); CHECK(tile_wanted(&c, 0) && !tile_wanted(&c, 1));
    parse_menuconf("app=dac\n", &c); CHECK(!tile_wanted(&c, 0));
    parse_menuconf("", &c); CHECK(!tile_wanted(&c, 0));                // no menu.conf: the DAC app's patch

    // tile.png as mkicon.py writes it (the committed file), and broken ones
    static u8 b[20480];
    i32 n = readbin("../AutoScript/oppo-dac71/tile.png", b, sizeof(b));
    CHECK(n > 45 && png_ok(b, (u32)n, 66, 66));
    CHECK(!png_ok(b, (u32)n, 64, 64));
    u8 t[64]; memcpy(t, b, sizeof(t));
    t[25] = 2; CHECK(!png_ok(t, sizeof(t), 66, 66));                     // RGB, no alpha
    memcpy(t, b, sizeof(t)); t[1] = 'Q'; CHECK(!png_ok(t, sizeof(t), 66, 66));
    CHECK(!png_ok(b, 40, 66, 66));
    CHECK(readbin("/nonexistent/tile.png", b, sizeof(b)) == -1);
    wfile("/tmp/omenu-test-big", "0123456789");
    CHECK(readbin("/tmp/omenu-test-big", b, 10) == 10 && readbin("/tmp/omenu-test-big", b, 9) == -2);
    unlink("/tmp/omenu-test-big");
    struct pt_image r;
    png_res(&r, 66, 66, 1042, 0x01b46000);
    const u8 *q = (const u8 *)&r;                                       // as image_mediacenter.bin's entries:
    CHECK(q[0] == 66 && q[2] == 66 && q[4] == 0x20 && q[5] == 7 && q[6] == 0 && q[8] == 0);   // 0x00420042 0x720 0
    CHECK(r.size == 1042 && r.data == 0x01b46000);

    // RIGHT from column 0: steps to 6, scroll to 7 (window 1), wrap to 0 (window 0, column 7 lowered, strip moved)
    struct hnav h = { 0, 0, 0 };
    struct hact a;
    for (int i = 1; i <= 6; i++) { a = nav_right(&h); CHECK(a.code == 1 && a.col == i && h.sel == i && h.win == 0 && h.pos == i); }
    a = nav_right(&h); CHECK(a.code == 9 && a.col == 7 && !a.strip && a.lower < 0 && h.sel == 7 && h.win == 1 && h.pos == 7);
    a = nav_right(&h); CHECK(a.code == 6 && a.col == 0 && a.strip && a.lower == 7 && h.sel == 0 && h.win == 0 && h.pos == 0);
    // LEFT from 0: wrap to 7 (window 1, strip moved), steps down to 1 inside window 1, scroll to 0 (window 0)
    a = nav_left(&h); CHECK(a.code == 4 && a.col == 7 && a.strip && a.lower < 0 && h.sel == 7 && h.win == 1 && h.pos == 7);
    for (int i = 6; i >= 1; i--) { a = nav_left(&h); CHECK(a.code == 0 && a.col == i && h.sel == i && h.win == 1); }
    a = nav_left(&h); CHECK(a.code == 8 && a.col == 0 && h.sel == 0 && h.win == 0 && h.pos == 0);
    // window 1 then RIGHT again: steps up to 7, then wraps
    h.sel = h.pos = 3; h.win = 1;
    a = nav_right(&h); CHECK(a.code == 1 && h.sel == 4 && h.win == 1);
    h.sel = h.pos = 6; a = nav_right(&h); CHECK(a.code == 1 && h.sel == 7 && h.win == 1);
    a = nav_right(&h); CHECK(a.code == 6 && h.sel == 0 && h.win == 0);
    // Oppo's own states that are not the tile row (pos != sel): nothing, as Oppo's code
    h.sel = 2; h.pos = 0; h.win = 0; a = nav_left(&h); CHECK(a.code < 0 && h.sel == 2);
    h.sel = 7; h.pos = 3; h.win = 1; a = nav_right(&h); CHECK(a.code < 0 && h.sel == 7);
    // 8 columns at most, whatever happens: 100 random keys from column 0
    h.sel = h.pos = h.win = 0;
    u32 seed = 12345;
    for (int i = 0; i < 100; i++) {
        seed = seed * 1103515245u + 12345u;
        a = (seed >> 16) & 1 ? nav_right(&h) : nav_left(&h);
        CHECK(a.code >= 0 && h.sel == h.pos && h.sel >= 0 && h.sel <= 7 && (h.win == 0 ? h.sel <= 6 : h.win == 1 && h.sel >= 1));
    }

    // where things go, and the window check (window 1: the highlight on screen column sel - 1)
    int rc[4];
    hl_rect(rc, 0); CHECK(rc[0] == 7 && rc[2] == 317 && rc[3] == 340);   // the Home reset's {7, 0, 0x13d, 0x154}
    hl_rect(rc, 5); CHECK(rc[0] == 1337 && rc[2] == 1647);               // read on the player (column 5)
    strip_rect(rc, 0); CHECK(rc[0] == 0 && rc[2] == 2179);
    strip_rect(rc, 1); CHECK(rc[0] == -266 && rc[2] == 1913);            // Oppo's page table 0x1ab1088
    CHECK(win_ok(3, 0, 12345));
    CHECK(win_ok(7, 1, 1603) && win_ok(1, 1, 7));
    CHECK(!win_ok(0, 1, 7));                                            // the Home reset ran in window 1
    CHECK(!win_ok(3, 1, 805));                                          // Oppo put the highlight for window 0
    CHECK(!win_ok(3, 2, 539));
    CHECK(fix_win(0) == 0 && fix_win(6) == 0 && fix_win(7) == 1 && fix_win(8) == -1 && fix_win(-1) == -1);
    CHECK(!win_ok(7, 1, 1869) && fix_win(7) == 1);                     // column 7, highlight put for window 0
}

// the tile's input timer, one tick at a time (in_step): open the page, the watch for Setup, the server's exit
static void test_input(void)
{
    struct inact a;
    a = in_step(IN_OPEN, 1, 0, 0, 1); CHECK(!a.stop && !a.msg && a.mode == IN_OPEN && !a.fail);   // switching
    a = in_step(IN_OPEN, 3, 1, 0, 1); CHECK(!a.stop && a.msg == 0x11 && a.mode == IN_WATCH && !a.fail);   // the screen
    a = in_step(IN_WATCH, 4, 1, 0, 0); CHECK(!a.stop && !a.msg && a.mode == IN_WATCH);   // Setup not on top yet
    a = in_step(IN_WATCH, 4, 0, 0, 1); CHECK(!a.stop && !a.msg);                         // nor the screen: still nothing
    a = in_step(IN_WATCH, 5, 0, 1, 0); CHECK(a.stop && !a.msg && !a.fail);               // Setup on top, banner back
    a = in_step(IN_WATCH, 5, 0, 1, 1); CHECK(a.stop && a.msg == 0x13 && !a.fail);        // ... without our resume hook
    a = in_step(IN_WATCH, 41, 1, 0, 1); CHECK(a.stop && a.msg == 0x13 && !a.fail);       // Setup never came
    a = in_step(IN_WATCH, 41, 1, 0, 0); CHECK(a.stop && !a.msg && !a.fail);
    a = in_step(IN_OPEN, 40, 0, 0, 1); CHECK(!a.stop && !a.msg);                         // 40 ticks: still waiting
    a = in_step(IN_OPEN, 41, 0, 0, 1); CHECK(a.stop && a.fail && a.msg == 0x13);         // 10 s: gives up, banner back
    a = in_step(IN_OPEN, 41, 1, 0, 0); CHECK(a.stop && a.fail && !a.msg);                // the 10 s first, as before
    a = in_step(IN_OPEN, 2, 0, 1, 1); CHECK(!a.stop && !a.msg && a.mode == IN_OPEN);     // Setup (its SETUP key): waits on
    a = in_step(IN_EXIT, 2, 0, 1, 0); CHECK(!a.stop && !a.msg && a.mode == IN_EXIT);     // Setup still on top
    a = in_step(IN_EXIT, 3, 1, 0, 0); CHECK(a.stop && a.msg == 0x12 && !a.fail);         // the screen again: HOME / back
    a = in_step(IN_EXIT, 41, 0, 0, 0); CHECK(a.stop && !a.msg && !a.fail);               // quietly
    a = in_step(IN_EXIT, 41, 0, 0, 1); CHECK(a.stop && a.msg == 0x13 && !a.fail);        // a banner still hidden: back
    // IN_BACK (OMUSIC's pause for the page's switch): a guard only, never Setup, never HOME
    a = in_step(IN_BACK, 1, 0, 0, 1); CHECK(!a.stop && !a.msg && a.mode == IN_BACK);     // our resume not come yet
    a = in_step(IN_BACK, 2, 1, 0, 1); CHECK(!a.stop && !a.msg && a.mode == IN_BACK);     // the screen on top: no 0x11
    a = in_step(IN_BACK, 2, 1, 1, 1); CHECK(!a.stop && !a.msg && a.mode == IN_BACK);     // Setup on top: still waits
    a = in_step(IN_BACK, 3, 1, 0, 0); CHECK(a.stop && !a.msg && !a.fail);                // banner shown by our resume
    a = in_step(IN_BACK, 1, 0, 1, 0); CHECK(a.stop && !a.msg && !a.fail);                // ... or by Setup's
    a = in_step(IN_BACK, 8, 1, 0, 1); CHECK(!a.stop && !a.msg);                          // 2 s: still waiting
    a = in_step(IN_BACK, 9, 1, 0, 1); CHECK(a.stop && a.msg == 0x13 && !a.fail);         // then the banner back, painted
    a = in_step(IN_BACK, 9, 0, 0, 0); CHECK(a.stop && !a.msg && !a.fail);
}

// the TV page: the sample scene (tvsample/scene.txt, the one OPPO USB Music's tests use too), and the edge cases
static void test_tv(void)
{
    static struct scene sc;
    static char b[16384];
    readfile("tvsample/scene.txt", b, sizeof(b));
    CHECK(parse_scene(b, &sc) > 50 && !strcmp(sc.seq, "s1-0001") && !sc.ret_server);
    CHECK(sc.img[0].on && sc.img[0].w == 1920 && sc.img[0].h == 1080 && !strcmp(sc.img[0].file, "bg-s1.png") && sc.img[0].sw == 0);
    CHECK(sc.img[1].on && sc.img[1].x == 1500 && sc.img[1].w == 220 && !strcmp(sc.img[1].file, "c-1-220.png"));
    CHECK(sc.img[7].on && sc.img[7].x == 80 + 205 * 5 && !sc.img[8].on);
    CHECK(sc.txt[0].on && !strcmp(sc.txt[0].text, "OPPO Music") && sc.txt[0].font == 7 && sc.txt[0].col == 0xffffffff);
    CHECK(sc.txt[2].align == 2 && sc.txt[0].align == 0 && !strcmp(sc.txt[3].text, "Écoutés récemment"));
    CHECK(sc.txt[15].timed && sc.txt[16].timed && !sc.txt[14].timed);
    CHECK(sc.box[0].on && !sc.box[0].bar && sc.box[1].on && sc.box[1].bar && sc.box[1].w == 480 && sc.box[0].col == 0x40ffffff);
    CHECK(sc.el == 134 && sc.du == 562 && sc.play == 1 && sc.nitems == 6 && item_find(&sc, sc.focus) == 0);
    CHECK(sc.hlcol == 0xffffffff && sc.hlw == 6);
    CHECK(item_next(&sc, 0, 1) == 1 && item_next(&sc, 0, 0) == -1 && item_next(&sc, 5, 1) == -1 && item_next(&sc, 3, 3) == -1);
    u16 w[256];
    tv_text(w, 256, sc.txt[3].text, 0, 0); CHECK(weq(w, "Écoutés récemment"));
    tv_text(w, 256, sc.txt[15].text, 134, 562); CHECK(weq(w, "2:14"));
    tv_text(w, 256, sc.txt[16].text, 134, 562); CHECK(w[0] == 0x2212 && weq(w + 1, "7:08"));
    tv_text(w, 256, "{e}/{d}", 3725, 7322); CHECK(weq(w, "1:02:05/2:02:02"));
    tv_text(w, 256, "{r}", 400, 300); CHECK(w[0] == 0x2212 && weq(w + 1, "0:00"));
    tv_text(w, 256, "a\xf0\x9f\x8e\xb5" "b\xc3" "c", 0, 0); CHECK(w[0] == 'a' && w[1] == 0xfffd && w[2] == 'b' && w[3] == 0xfffd && w[4] == 'c');
    tv_text(w, 8, "0123456789", 0, 0); CHECK(wlen(w) == 7);
    CHECK(bar_w(480, 134, 562) == 114 && bar_w(660, 999, 336) == 660 && bar_w(660, 5, 0) == 0);
    CHECK(udiv(100, 7) == 14 && udiv(7, 100) == 0 && udiv(0xffffffffu, 3) == 0x55555555u && udiv(5, 0) == 0);
    CHECK(gl_colour(0x40ffffff) == 0xffffff40u && gl_colour(0xff102030) == 0x302010ffu);   // bytes a, r, g, b
    CHECK(font_of("s0") == 0 && font_of("d1") == 4 && font_of("b2") == 8 && font_of("x9") == 4);
    // the calibration scene: a source rectangle, every font
    readfile("tvsample/calibration.txt", b, sizeof(b));
    CHECK(parse_scene(b, &sc) > 30 && sc.img[2].on && sc.img[2].sw == 86 && sc.img[2].sh == 86 && sc.txt[8].font == 8);
    // its JPEG / PNG variant: 12 images (crops, scales down and up, alpha), a 160-character text, items
    readfile("tvsample/calibration-jpeg.txt", b, sizeof(b));
    CHECK(parse_scene(b, &sc) > 40 && sc.nitems == 11 && item_find(&sc, sc.focus) == 0 && sc.box[2].bar);
    for (int i = 0; i < 12; i++) CHECK(sc.img[i].on);
    CHECK(sc.img[7].w == 172 && sc.img[7].sw == 86 && !strcmp(sc.img[11].file, "bg-small.jpg"));
    { u16 t[TV_TEXT + 32]; tv_text(t, TV_TEXT + 32, sc.txt[13].text, 0, 0); CHECK(wlen(t) == 160 && t[159] == '|'); }
    // the keys the page takes, and its image errors
    CHECK(tv_keyword(0x3f002) && !tv_keyword(0x3f002)[0] && !strcmp(tv_keyword(0x4f000), "ok") && !tv_keyword(0x9f003)[0] && !tv_keyword(0x4f001));
    CHECK(!strcmp(tv_keyword(0x9f00d), "toggle") && !strcmp(tv_keyword(0xbf003), "blue") && !tv_keyword(0x3f004));
    CHECK(setup_back(1, 0x103, 0x9f003, 0x5000, 0x5000));                                  // top level: the page back
    CHECK(!setup_back(0, 0x103, 0x9f003, 0x5000, 0x5000));                                 // a normal Setup session
    CHECK(!setup_back(1, 0x103, 0x9f003, 0x6000, 0x5000));                                 // a page or list focused
    CHECK(!setup_back(1, 0x105, 0x9f003, 0x5000, 0x5000) && !setup_back(1, 0x104, 0x9f003, 0x5000, 0x5000));
    CHECK(!setup_back(1, 0x103, 0x3f000, 0x5000, 0x5000) && !setup_back(1, 0x103, 0x9f003, 0, 0));
    CHECK(!tv_keyword(0x4f002) && !tv_keyword(0) && !tv_keyword(0x9f004));
    CHECK(tv_img_code(2, 4, -13) == -2413 && tv_img_code(0, 1, 0) == -100 && tv_img_code(23, 3, -300) == -23399);
    // the one-image TV test scenes (tvsample/t*.txt): each parses, has its two items and the image(s) it names
    static const char *const T1[] = { "t01-text", "t02-png", "t03-png-rgbw", "t04-png-rgbw-opt0", "t05-jpg",
        "t06-jpg-rgbw", "t07-jpg-down", "t08-jpg-crop", "t09-png-crop", "t10-png-alpha", "t11-jpg-up", "t12-jpg-bg",
        "t13-png-bg" };
    for (u32 i = 0; i < sizeof(T1) / sizeof(T1[0]); i++) {
        char f[64];
        snprintf(f, sizeof(f), "tvsample/%s.txt", T1[i]);
        b[0] = 0; readfile(f, b, sizeof(b));
        CHECK(parse_scene(b, &sc) >= 9 && sc.nitems == 2 && (i == 0) == !sc.img[0].on && sc.pngopt == (i == 3 ? 0u : 1u));
    }
    // PNG: the decoder's option and the pixels' byte order (pngopt, pngorder), the .png names
    CHECK(sc.pngopt == 1 && sc.pngmap[0] == 0xff);
    parse_scene("pngopt 0\npngorder argb\n", &sc);
    CHECK(sc.pngopt == 0 && sc.pngmap[0] == 3 && sc.pngmap[1] == 2 && sc.pngmap[2] == 1 && sc.pngmap[3] == 0);
    CHECK(png_pixel(0x302010ffu, sc.pngmap) == 0xff102030u);   // bytes a r g b (ff 10 20 30) -> b g r a (30 20 10 ff)
    parse_scene("pngopt 3\npngorder bgra\n", &sc); CHECK(sc.pngopt == 1 && sc.pngmap[0] == 0xff);   // bad, already so
    parse_scene("pngorder rgba\n", &sc); CHECK(png_pixel(0x40302010u, sc.pngmap) == 0x40102030u);
    // item styles (optional 6th field) and the fill colour
    parse_scene("item 1 2 3 4 a\nitem 1 2 3 4 b f\nitem 1 2 3 4 c n\nitem 1 2 3 4 d x\n", &sc);
    CHECK(sc.nitems == 4 && sc.item[0].style == 0 && sc.item[1].style == 'f' && sc.item[2].style == 'n' && sc.item[3].style == 0);
    CHECK(sc.hlfill == 0x40ffffffu);
    // style o: the ring as a capsule (h / 2 + width) whatever hlring / hlround say; the others keep hlring, else hlround
    parse_scene("item 10 20 200 56 tab o\nitem 1 2 300 300 cov\nitem 1 2 3 4 e of\n", &sc);
    CHECK(sc.nitems == 3 && sc.item[0].style == 'o' && sc.item[1].style == 0 && sc.item[2].style == 'o');
    CHECK(hl_ring_r(&sc.item[0], 4, 14, 0) == 32 && hl_ring_r(&sc.item[0], 6, -1, 40) == 34 && hl_ring_r(&sc.item[0], 4, 0, 0) == 32);
    CHECK(hl_ring_r(&sc.item[1], 4, 14, 40) == 14 && hl_ring_r(&sc.item[1], 4, -1, 40) == 40 && hl_ring_r(&sc.item[1], 4, 0, 40) == 0);
    { i32 r = hl_ring_r(&sc.item[0], 4, 14, 0);                 // its ring: the item's pill left transparent inside
      CHECK(ring_cov(4 + 100, 4 + 28, 200, 56, 4, r) == 0 && ring_cov(2, 4 + 28, 200, 56, 4, r) == 255 && ring_cov(0, 0, 200, 56, 4, r) == 0);
      CHECK(ring_cov(104, 1, 200, 56, 4, r) == 255 && ring_cov(6, 6, 200, 56, 4, r) == 0); }   // above it; out at the corner
    parse_scene("hlfill 30ffffff\n", &sc); CHECK(sc.hlfill == 0x30ffffffu);
    parse_scene("bar 2 10 20 300 8 ffffffff 4\nbox 3 1 2 3 4 ff000000\nbox 4 1 2 3 4 ff000000 9999\n", &sc);
    CHECK(sc.box[2].on && sc.box[2].bar && sc.box[2].r == 4 && sc.box[3].on && sc.box[3].r == 0 && sc.box[4].r == 540);
    parse_scene("pngorder rgbb\n", &sc); CHECK(sc.pngmap[0] == 0xff);
    parse_scene("pngorder abgrx\n", &sc); CHECK(sc.pngmap[0] == 0xff);
    CHECK(is_png("a.png") && is_png("B.PNG") && !is_png(".png") && !is_png("a.jpg") && !is_png("apng"));
    // the rounded focus: scene lines, coverage, the surface layout probe, the shapes on a pixel buffer
    parse_scene("hlround 40\nprobe 0 10 20\nprobe 3 1919 5\nprobe 30 1 1\n", &sc);
    CHECK(sc.hlround == 40 && sc.hlring == -1 && sc.nprobe == 2 && sc.probe[1].slot == 3 && sc.probe[1].x == 1919);
    parse_scene("hlround 900\nhlring 12\n", &sc); CHECK(sc.hlround == 540 && sc.hlring == 12 && sc.nprobe == 0);
    parse_scene("", &sc); CHECK(sc.hlround == 0 && sc.hlring == -1);
    CHECK(isqrt(0) == 0 && isqrt(15) == 3 && isqrt(16) == 4 && isqrt(1000000) == 1000 && isqrt(0xffffffffu) == 65535);
    CHECK(rr_cov(0, 0, 100, 40, 0) == 255 && rr_cov(-1, 0, 100, 40, 0) == 0 && rr_cov(100, 0, 100, 40, 8) == 0);
    CHECK(rr_cov(0, 0, 100, 40, 20) == 0 && rr_cov(50, 0, 100, 40, 20) == 255 && rr_cov(20, 20, 100, 40, 20) == 255);
    CHECK(rr_cov(0, 20, 100, 40, 20) == 255 && rr_cov(99, 39, 100, 40, 20) == 0 && rr_cov(5, 5, 100, 40, 20) == 0);
    { u32 c = rr_cov(6, 5, 100, 40, 20); CHECK(c > 0 && c < 255); }             // on the curve: partly covered
    CHECK(rr_cov(0, 0, 100, 40, 500) == 0 && rr_cov(0, 20, 100, 40, 500) == 255);   // radius clamped to h / 2
    // symmetric corners
    for (int y = 0; y < 40; y++) for (int x = 0; x < 100; x++)
        if (rr_cov(x, y, 100, 40, 17) != rr_cov(99 - x, 39 - y, 100, 40, 17)) { CHECK(0); y = 40; break; }
    // the ring: outside the item only (transparent over it), whole on its sides
    CHECK(ring_cov(50, 50, 100, 100, 4, 12) == 0 && ring_cov(1, 50, 100, 100, 4, 12) == 255 && ring_cov(50, 1, 100, 100, 4, 12) == 255);
    CHECK(ring_cov(0, 0, 100, 100, 4, 12) == 0 && ring_cov(105, 50, 100, 100, 4, 12) == 255 && ring_cov(103, 50, 100, 100, 4, 12) == 0);
    { int pm = 9; CHECK(gl_layout(0x12345678u, &pm) == 3 && pm == 0); }        // ARGB8888, colour as is
    { int pm = 9; CHECK(gl_layout(0x78563412u, &pm) == 0 && pm == 0); }        // alpha first
    { int pm = 9; CHECK(gl_layout(0x12040608u, &pm) == 3 && pm == 1); }        // premultiplied
    { int pm = 9; CHECK(gl_layout(0x34345678u, &pm) == -1 && gl_layout(0u, &pm) == -1 && gl_layout(0x12121212u, &pm) == -1); }
    CHECK(px_scale(0x80ffffffu, 3, 0, 255) == 0x80ffffffu && px_scale(0x80ffffffu, 3, 0, 0) == 0x00ffffffu);
    CHECK(px_scale(0x80ffffffu, 3, 0, 128) == 0x40ffffffu && px_scale(0x80804020u, 3, 1, 128) == 0x40402010u);
    {   // shape_apply touches exactly what the coverage says (pill and ring, odd sizes, radius above half a side)
        static u32 buf[60 * 64];
        const int K[3][5] = { { 0, 57, 23, 30, 0 }, { 1, 60, 41, 9, 4 }, { 1, 33, 64, 2, 5 } };
        for (int c = 0; c < 3; c++) {
            int kind = K[c][0], w = K[c][1], h = K[c][2], r = K[c][3], t = K[c][4], bad = 0;
            for (int i = 0; i < 60 * 64; i++) buf[i] = 0xc0102030u;
            shape_apply(buf, 60, w, h, kind, r, t, 3, 0);
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
                u32 cov = kind ? ring_cov(x, y, w - 2 * t, h - 2 * t, t, r) : pill_cov(x, y, w, h, r);
                if (buf[y * 60 + x] != px_scale(0xc0102030u, 3, 0, cov)) bad++;
            }
            CHECK(bad == 0);
        }
    }
    { char b8[9] = { 0 }; hex8(b8, 0x0a1b2c3du); CHECK(!strcmp(b8, "0a1b2c3d")); }
    // the server's exit / setup tokens: parsed, acted on once per new token
    parse_scene("exit 17\nsetup 4a\n", &sc); CHECK(!strcmp(sc.exit, "17") && !strcmp(sc.setup, "4a"));
    parse_scene("exit 123456789012345678901234567890\n", &sc); CHECK(strlen(sc.exit) == 23);
    parse_scene("", &sc); CHECK(!sc.exit[0] && !sc.setup[0]);
    { char last[24] = { 0 };
      CHECK(!token_new("", last, sizeof(last)) && token_new("17", last, sizeof(last)) && !token_new("17", last, sizeof(last)));
      CHECK(token_new("18", last, sizeof(last)) && !strcmp(last, "18") && !token_new("", last, sizeof(last)) && !strcmp(last, "18")); }
    // the banding and rounded-focus TV scenes
    readfile("tvsample/t14-levels.txt", b, sizeof(b));
    CHECK(parse_scene(b, &sc) > 16 && sc.box[15].on && sc.box[15].col == 0xff2f2f2fu && !sc.img[0].on);
    readfile("tvsample/t15-ramp-png.txt", b, sizeof(b));
    CHECK(parse_scene(b, &sc) > 9 && sc.nprobe == 8 && sc.probe[7].x == 1919 && sc.probe[7].y == 800 && sc.img[0].w == 1920);
    readfile("tvsample/t16-ramp-jpg.txt", b, sizeof(b)); CHECK(parse_scene(b, &sc) > 9 && sc.nprobe == 8);
    readfile("tvsample/t17-round.txt", b, sizeof(b));
    CHECK(parse_scene(b, &sc) > 9 && sc.hlround == 40 && sc.hlring == 12 && sc.nitems == 5 && sc.item[0].style == 'f' && !sc.item[3].style);
    // items, focus, the arrows; slots out of range, paths out of the folder, a cut UTF-8 sequence, return server
    parse_scene("scene 2\nreturn server\nitem 100 100 200 200 a1\nitem 400 100 200 200 a2\nitem 700 100 200 200 a3\n"
                "item 100 400 200 200 b1\nitem 400 400 200 200 b2\nfocus a2\nhl ff00ff00 6\n"
                "img 30 0 0 10 10 x.jpg\nimg 2 0 0 10 10 ../etc/x\nimg 3 0 0 0 10 x.jpg\nbox 99 0 0 5 5 ffffffff\n"
                "txt 64 0 0 5 5 d1 ffffffff l x\ntxt 5 0 0 5 5 d1 ffffffff l caf\xc3\nnewkind 1 2 3\n", &sc);
    CHECK(sc.ret_server && sc.nitems == 5 && item_find(&sc, sc.focus) == 1 && sc.hlcol == 0xff00ff00 && sc.hlw == 6);
    CHECK(item_next(&sc, 1, 1) == 2 && item_next(&sc, 1, 0) == 0 && item_next(&sc, 1, 3) == 4 && item_next(&sc, 1, 2) == -1);
    CHECK(item_next(&sc, 2, 1) == -1 && item_next(&sc, 3, 1) == 4 && item_next(&sc, 4, 2) == 1 && item_next(&sc, -1, 0) == 0);
    CHECK(item_find(&sc, "zz") == 0);
    CHECK(!sc.img[2].on && !sc.img[3].on && !sc.box[15].on && !strcmp(sc.txt[5].text, "caf"));
    for (int i = 0; i < TV_IMG; i++) CHECK(!sc.img[i].on);
    parse_scene("", &sc); CHECK(sc.lines == 0 && sc.seq[0] == 0 && item_find(&sc, "a") == -1 && item_next(&sc, 0, 1) == -1);
}
static struct sc_img mkimg(const char *f, i32 x, i32 y, i32 w, i32 h)
{
    struct sc_img m; memset(&m, 0, sizeof(m)); m.on = 1; m.x = x; m.y = y; m.w = w; m.h = h; snprintf(m.file, sizeof(m.file), "%s", f);
    return m;
}
static void test_tvcache(void)
{
    static struct icache c;
    i32 we[TV_IMG] = { 0 };
    struct ic_key k, k2;
    struct sc_img a = mkimg("c-1-172.jpg", 10, 20, 172, 172), b = a;
    ic_keyof(&k, &a);
    b.x = 500; b.y = 600; ic_keyof(&k2, &b); CHECK(ic_same(&k, &k2));          // the place is not part of the key
    b.sx = 1; ic_keyof(&k2, &b); CHECK(!ic_same(&k, &k2));                     // the source rectangle is
    b = a; b.w = 171; ic_keyof(&k2, &b); CHECK(!ic_same(&k, &k2));
    b = a; b.file[2] = '2'; ic_keyof(&k2, &b); CHECK(!ic_same(&k, &k2));
    CHECK(ic_find(&c, &k) == -1 && ic_victim(&c, we, 1000) == -1);
    int e0 = ic_put(&c, &k, 0x100, 172 * 172 * 4, 1);
    CHECK(e0 >= 0 && c.n == 1 && c.bytes == 172 * 172 * 4 && ic_find(&c, &k) == e0);
    // the budget: a cover and four backgrounds of 8.3 MB fit, a fifth does not; the least recently used template no
    // widget holds goes
    struct ic_key bg[5];
    for (int i = 0; i < 5; i++) { char f[24]; snprintf(f, sizeof(f), "bg-%d.jpg", i); struct sc_img m = mkimg(f, 0, 0, 1920, 1080); ic_keyof(&bg[i], &m); }
    int eb0 = ic_put(&c, &bg[0], 0x200, 1920 * 1080 * 4, 2), eb1 = ic_put(&c, &bg[1], 0x201, 1920 * 1080 * 4, 3);
    int eb2 = ic_put(&c, &bg[2], 0x202, 1920 * 1080 * 4, 4);
    CHECK(eb0 >= 0 && eb1 >= 0 && eb2 >= 0 && c.n == 4);
    CHECK(ic_victim(&c, we, 1920 * 1080 * 4) == -1);   // a cover and 4 backgrounds: 33295936 bytes, within 32 MiB
    int eb3 = ic_put(&c, &bg[3], 0x203, 1920 * 1080 * 4, 5);
    CHECK(eb3 >= 0 && ic_victim(&c, we, 1920 * 1080 * 4) == e0);              // the cover is the oldest
    we[0] = e0 + 1;                                                            // held by slot 0's widget: kept
    CHECK(ic_victim(&c, we, 1920 * 1080 * 4) == eb0);
    we[1] = eb0 + 1; we[2] = eb1 + 1; we[3] = eb2 + 1; we[4] = eb3 + 1;
    CHECK(ic_victim(&c, we, 1920 * 1080 * 4) == -1);                           // all held: nothing may go (over budget)
    we[2] = 0; c.e[eb1].used = 9;                                              // used again by a later scene
    we[3] = 0;
    CHECK(ic_victim(&c, we, 1920 * 1080 * 4) == eb2);
    CHECK(ic_drop(&c, eb2) == 0x202 && c.n == 4 && ic_find(&c, &bg[2]) == -1 && ic_drop(&c, eb2) == 0);
    CHECK(c.bytes == 172 * 172 * 4 + 3u * 1920 * 1080 * 4);
    CHECK(ic_victim(&c, we, 1000) == -1);                                     // a cover fits again
    // stamps wrap: compared by difference
    c.e[eb1].used = 0xfffffff0u; we[2] = 0; we[4] = 0; c.e[eb3].used = 3;
    CHECK(ic_victim(&c, we, 9000000) == eb1);
    // full by count (IC_N small templates): the oldest free one goes even under budget
    for (int i = 0; i < IC_N; i++) if (c.e[i].tpl) ic_drop(&c, i);
    CHECK(c.n == 0 && c.bytes == 0);
    memset(we, 0, sizeof(we));
    for (int i = 0; i < IC_N; i++) { char f[24]; snprintf(f, sizeof(f), "c-%d.jpg", i); struct sc_img m = mkimg(f, 0, 0, 100, 100); ic_keyof(&k2, &m); CHECK(ic_put(&c, &k2, 0x1000u + (u32)i, 40000, 100u + (u32)i) == i); }
    CHECK(c.n == IC_N && ic_put(&c, &k, 0x5, 4, 1) == -1);
    we[0] = 1;                                                                 // entry 0 (the oldest) held
    CHECK(ic_victim(&c, we, 40000) == 1);
    // keeping a picture while its successor decodes: only a large slot at the same place and size
    struct sc_img bga = mkimg("bg-a.jpg", 0, 0, 1920, 1080), bgb = mkimg("bg-b.jpg", 0, 0, 1920, 1080);
    CHECK(img_keep(&bgb, &bga, 1) && !img_keep(&bgb, &bga, 0));
    bgb.x = 1; CHECK(!img_keep(&bgb, &bga, 1));
    { struct sc_img c1 = mkimg("c-1.jpg", 0, 0, 172, 172), c2 = mkimg("c-2.jpg", 0, 0, 172, 172); CHECK(!img_keep(&c2, &c1, 1)); }
    { struct sc_img h1 = mkimg("h-1.jpg", 0, 0, 1920, 540), h2 = mkimg("h-2.jpg", 0, 0, 1920, 540); CHECK(img_keep(&h2, &h1, 1)); }
    // the decoding order: hidden slots first in slot order, kept ones last, each once per batch
    u8 ps[TV_IMG] = { 0 }, keep[TV_IMG] = { 0 }, tried[TV_IMG] = { 0 };
    CHECK(pend_next(ps, keep, tried) == -1 && !pend_any(ps, PS_PEND));
    ps[0] = PS_PEND; keep[0] = 1; ps[5] = PS_PEND; ps[3] = PS_WAIT; ps[9] = PS_PEND; ps[7] = PS_FAIL; ps[8] = PS_SHOWN;
    CHECK(pend_any(ps, PS_PEND) && pend_any(ps, PS_WAIT) && !pend_any(ps, PS_NONE + 5));
    CHECK(pend_next(ps, keep, tried) == 5); tried[5] = 1;
    CHECK(pend_next(ps, keep, tried) == 9); tried[9] = 1;
    CHECK(pend_next(ps, keep, tried) == 0); tried[0] = 1;
    CHECK(pend_next(ps, keep, tried) == -1);
    // the batch: always one image, then more only within TV_BATCH_MS
    CHECK(batch_more(0, 5000) && batch_more(1, 0) && batch_more(1, TV_BATCH_MS - 1) && !batch_more(1, TV_BATCH_MS));
    CHECK(TV_FAST_MS < 250 && TV_READ_MS >= TV_FAST_MS && IC_N > TV_IMG);
}
// The reopen watch (patch 1.5.9): rq_step(state, n, flag, busy, pb_usb, usb_now, pb_top, hid_ours, tried)
static int rq_is(struct rqact a, u32 st, u32 msg, u32 end) { return a.state == st && a.msg == msg && a.end == end; }
static void test_rq(void)
{
    // no flag: nothing (the timer's usual tick)
    CHECK(rq_is(rq_step(RQ_IDLE, 1, 0, 0, 1, 1, 1, 0, 0), RQ_IDLE, 0, 0));
    CHECK(rq_is(rq_step(RQ_IDLE, 1, 0, 0, 0, 0, 0, 1, 1), RQ_IDLE, RQM_SHOW, 0));   // a show of ours not posted: again
    // the phone's case: the flag with the USB input's screen on top -> OMUSIC asked at the same tick
    CHECK(rq_is(rq_step(RQ_IDLE, 1, 1, 0, 1, 1, 1, 0, 0), RQ_ASKED, RQM_ACT, 0));
    // the flag first, the screen not yet (input switched, "playback" still to come): watch, no hide (input USB)
    CHECK(rq_is(rq_step(RQ_IDLE, 1, 1, 0, 0, 1, 0, 0, 0), RQ_WATCH, 0, 0));
    CHECK(rq_is(rq_step(RQ_WATCH, 3, 1, 0, 1, 1, 1, 0, 0), RQ_ASKED, RQM_ACT, 0));
    // the flag before the switch (another input, "playback" not on top): its banner hidden once in advance
    CHECK(rq_is(rq_step(RQ_IDLE, 1, 1, 0, 0, 0, 0, 0, 0), RQ_WATCH, RQM_HIDE, 0));
    CHECK(rq_is(rq_step(RQ_WATCH, 2, 1, 0, 0, 0, 0, 0, 1), RQ_WATCH, 0, 0));   // asked once (bars not shown: no retry)
    CHECK(rq_is(rq_step(RQ_WATCH, 2, 1, 0, 0, 0, 0, 1, 1), RQ_WATCH, 0, 0));   // hidden: waits for the screen
    CHECK(rq_is(rq_step(RQ_WATCH, 5, 1, 0, 1, 1, 1, 1, 1), RQ_ASKED, RQM_ACT, 0));   // the screen came without banner
    // ... "playback" on top with another input while our hide holds: shown again at once, still watching
    CHECK(rq_is(rq_step(RQ_WATCH, 5, 1, 0, 0, 0, 1, 1, 1), RQ_WATCH, RQM_SHOW, 0));
    CHECK(rq_is(rq_step(RQ_WATCH, 5, 1, 0, 0, 0, 1, 0, 1), RQ_WATCH, 0, 0));   // (not hidden by us: no hide over it)
    // the page's own flag (OMUSIC on top, its page open, our switch pause): skipped, left to Setup's / +0xd0's path
    CHECK(rq_is(rq_step(RQ_IDLE, 1, 1, 1, 1, 1, 1, 0, 0), RQ_DONE, 0, RQE_SKIPPED));
    CHECK(rq_is(rq_step(RQ_WATCH, 4, 1, 1, 0, 0, 0, 1, 1), RQ_DONE, RQM_SHOW, RQE_SKIPPED));   // OMUSIC came meanwhile
    // no screen within 10 s: expired (a hide of ours shown again)
    CHECK(rq_is(rq_step(RQ_WATCH, RQ_WATCH_TICKS, 1, 0, 0, 1, 0, 0, 0), RQ_WATCH, 0, 0));
    CHECK(rq_is(rq_step(RQ_WATCH, RQ_WATCH_TICKS + 1, 1, 0, 0, 1, 0, 0, 0), RQ_DONE, 0, RQE_EXPIRED));
    CHECK(rq_is(rq_step(RQ_WATCH, RQ_WATCH_TICKS + 1, 1, 0, 0, 0, 0, 1, 1), RQ_DONE, RQM_SHOW, RQE_EXPIRED));
    CHECK(rq_is(rq_step(RQ_WATCH, RQ_WATCH_TICKS + 1, 1, 0, 1, 1, 1, 0, 0), RQ_ASKED, RQM_ACT, 0));   // the screen wins
    // ASKED: the media centre's thread decides; nothing more posted; given up after 10 s without its answer
    CHECK(rq_is(rq_step(RQ_ASKED, 2, 1, 1, 1, 1, 1, 0, 0), RQ_ASKED, 0, 0));
    CHECK(rq_is(rq_step(RQ_ASKED, RQ_WATCH_TICKS + 1, 1, 0, 1, 1, 1, 0, 0), RQ_DONE, 0, RQE_EXPIRED));
    // DONE with the flag (refused, skipped, expired): nothing again for that flag; our hide shown after 2 s
    CHECK(rq_is(rq_step(RQ_DONE, 50, 1, 0, 1, 1, 1, 0, 0), RQ_DONE, 0, 0));
    CHECK(rq_is(rq_step(RQ_DONE, RQ_SHOW_TICKS - 1, 1, 0, 1, 1, 1, 1, 1), RQ_DONE, 0, 0));
    CHECK(rq_is(rq_step(RQ_DONE, RQ_SHOW_TICKS, 1, 0, 1, 1, 1, 1, 1), RQ_DONE, RQM_SHOW, 0));
    // the flag cleared: back to IDLE; after OMUSIC asked (by us), our resume shows a hidden banner: 2 s for it
    CHECK(rq_is(rq_step(RQ_DONE, 1, 0, 0, 1, 1, 1, 0, 0), RQ_IDLE, 0, 0));
    CHECK(rq_is(rq_step(RQ_DONE, 1, 0, 0, 1, 1, 1, 1, 1), RQ_DONE, 0, 0));
    CHECK(rq_is(rq_step(RQ_ASKED, 1, 0, 0, 1, 1, 1, 1, 1), RQ_ASKED, 0, 0));   // (its flag clear seen before its state)
    CHECK(rq_is(rq_step(RQ_DONE, RQ_SHOW_TICKS, 0, 0, 1, 1, 1, 1, 1), RQ_IDLE, RQM_SHOW, 0));
    // cleared while watching (Setup's path took it, or the helper's 45 s): IDLE, a hide of ours shown at once
    CHECK(rq_is(rq_step(RQ_WATCH, 3, 0, 0, 0, 0, 0, 0, 0), RQ_IDLE, 0, RQE_GONE));
    CHECK(rq_is(rq_step(RQ_WATCH, 3, 0, 0, 0, 0, 0, 1, 1), RQ_IDLE, RQM_SHOW, RQE_GONE));
    // a switch pause of ours this recent: the flag is the page's (0: none since boot; the clock's wrap)
    CHECK(rq_sw_recent(1001, 1001) && rq_sw_recent(1001, 1001 + RQ_SW_MS - 1));
    CHECK(!rq_sw_recent(1001, 1001 + RQ_SW_MS) && !rq_sw_recent(0, 5) && !rq_sw_recent(0, 0));
    CHECK(rq_sw_recent(0xffffff01u, 100));                             // across the u32 wrap: 355 ms
}
// the OMUSIC application: its record passes a_amb_register_app's checks (and the AM's start), the stock records
// they were copied from pass too, the budget, the keys and the tile's route
static void test_omapp(void)
{
    u8 r[OMA_REC];
    const u32 cb[5] = { 0x1b40001, 0x1b40101, 0x1b40201, 0x1b40301, 0x1b40401 };
    oma_record(r, cb, 0x1b40501);
    CHECK(amb_record_ok(r) == 0);
    CHECK(!memcmp(r + 8, "OMUSIC", 7) && get32(r, 0x1c) == cb[0] && get32(r, 0x2c) == cb[4] && get32(r, 0xd0) == 0x1b40501);
    CHECK(get32(r, 0) == 0 && get32(r, 4) == 0 && get32(r, 0xc8) == 0 && get32(r, 0xcc) == 0 && get32(r, 0xd4) == 0);
    CHECK(get32(r, 0x30) == 0xf && get32(r, 0x34) == 0 && get32(r, 0x38) == 0xa000 && r[0x3c] == 0xaf);
    CHECK(get16(r, 0x6a) >= 0xf0 && get16(r, 0x68) >= 1 && get16(r, 0x5c) == 1 && get16(r, 0xc0) == 0 && get16(r, 0x5a) == 0x400);
    // each limit of 0x7aa450 (-2) and of the AM's start (-3)
    u8 b[OMA_REC];
    memcpy(b, r, OMA_REC); put32(b, 0x38, 0x19001); CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); put32(b, 0x38, 0x19000); CHECK(amb_record_ok(b) == 0);
    memcpy(b, r, OMA_REC); b[0x3c] = 0x7c; CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); put32(b, 0x24, 0); CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); b[8] = 0; CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); memset(b + 8, 'A', 17); CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); put16(b, 0x5a, 0xc01); CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); put16(b, 0x6a, 0xc01); CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); put16(b, 0x5c, 0x11); CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); put32(b, 0x4c, 0x1e00001); CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); put32(b, 0x54, 1); CHECK(amb_record_ok(b) == -2);
    memcpy(b, r, OMA_REC); put16(b, 0x5c, 0); CHECK(amb_record_ok(b) == -3);
    memcpy(b, r, OMA_REC); put16(b, 0x68, 0); CHECK(amb_record_ok(b) == -3);
    memcpy(b, r, OMA_REC); put32(b, 0x48, 0xa001); CHECK(amb_record_ok(b) == -3);
    memcpy(b, r, OMA_REC); put16(b, 0x6a, 0x40); CHECK(amb_record_ok(b) == -3);   // AUD_MENU's: no screen saver
    // AUD_MENU's own record (0xa8dd3c) passes 0x7aa450's checks; only its message size is below the saver's
    memset(b, 0, OMA_REC); memcpy(b + 8, "AUD_MENU", 9);
    for (int i = 0; i < 5; i++) put32(b, 0x1c + 4 * i, 0xa8d000u + (u32)i);
    put32(b, 0x30, 0xf); put32(b, 0x38, 0x2000); b[0x3c] = 0xb4; put32(b, 0x48, 0xa000); put32(b, 0x4c, 0xa000);
    put16(b, 0x3e, 0x14); put16(b, 0x5a, 0x80); put16(b, 0x5c, 1); put16(b, 0x5e, 4); put16(b, 0x60, 1);
    put16(b, 0x62, 0x14); put16(b, 0x64, 0x40); put16(b, 0x68, 0x14); put16(b, 0x6a, 0x40); put16(b, 0xc0, 1);
    put32(b, 0x70, 0x8f00a); put16(b, 0x74, 2);
    CHECK(amb_record_ok(b) == -3);
    put16(b, 0x6a, 0x100); CHECK(amb_record_ok(b) == 0);
    // the AM's handle budget (32 in all; map 03's estimate today: 6 left, 19 apps)
    CHECK(oma_budget(6, 6, 19) == 0 && oma_budget(4, 3, 19) == 0);
    CHECK(oma_budget(3, 3, 19) == -7 && oma_budget(0, 0, 19) == -7);
    CHECK(oma_budget(33, 0, 19) == -6 && oma_budget(6, 7, 19) == -6 && oma_budget(0xffff, 0xffff, 19) == -6);
    CHECK(oma_budget(6, 6, 38) == 0 && oma_budget(6, 6, 39) == -8 && oma_budget(6, 6, 40) == -8 && oma_budget(6, 6, 0) == -8);
    // keys: RETURN down leaves, its up / repeat are dropped, the rest go to the widgets; nothing while paused
    CHECK(oma_key(0x103, OMA_KEY_RETURN, 0) == OMA_BACK && oma_key(0x104, OMA_KEY_RETURN, 0) == OMA_DROP);
    CHECK(oma_key(0x105, OMA_KEY_RETURN, 0) == OMA_DROP && oma_key(0x103, OMA_KEY_RETURN, 1) == OMA_DROP);
    CHECK(oma_key(0x103, 0x4f000, 0) == OMA_DISPATCH && oma_key(0x105, 0x3f003, 0) == OMA_DISPATCH);
    CHECK(oma_key(0x104, 0x3f000, 0) == OMA_DISPATCH && oma_key(0x111, 0x3f000, 0) == OMA_DROP && oma_key(0x103, 0x3f000, 1) == OMA_DROP);
    // system keys: not consumed; HOME takes us off the AM's stack
    int rm = 7;
    CHECK(oma_syskey(OMA_KEY_HOME, 0, &rm) == 1 && rm == 1);
    CHECK(oma_syskey(OMA_KEY_SETUP, 0, &rm) == 1 && rm == 0);
    CHECK(oma_syskey(0x8f000, 0, &rm) == 1 && rm == 0);
    // ... but the server's SETUP after the switch we came back from (eat): consumed; HOME and POWER never
    rm = 7; CHECK(oma_syskey(OMA_KEY_SETUP, 1, &rm) == 0 && rm == 0);
    rm = 7; CHECK(oma_syskey(OMA_KEY_HOME, 1, &rm) == 1 && rm == 1);
    rm = 7; CHECK(oma_syskey(0x8f000, 1, &rm) == 1 && rm == 0);
    // the switch to the USB input: our pause with the page open, on the USB input now, not at our last resume
    CHECK(om_switch_pause(1, 1, 0) == 1);
    CHECK(!om_switch_pause(0, 1, 0) && !om_switch_pause(1, 0, 0));      // the grey page / another input: as before
    CHECK(!om_switch_pause(1, 1, 1));                                   // already on it: RETURN, saver, Setup, HOME...
    // the server's SETUP to consume: only back from that switch, its "reopen" there, within 30 s of our return
    CHECK(om_eat_setup(OMB_BACK, 1, 0) && om_eat_setup(OMB_BACK, 1, 2500) && om_eat_setup(OMB_BACK, 1, OMB_EAT_MS - 1));
    CHECK(!om_eat_setup(OMB_BACK, 1, OMB_EAT_MS) && !om_eat_setup(OMB_BACK, 1, 0xfffffff0u));   // late (or clock back)
    CHECK(!om_eat_setup(OMB_BACK, 0, 100));                             // no "reopen": the user's SETUP
    CHECK(!om_eat_setup(OMB_ASKED, 1, 100) && !om_eat_setup(0, 1, 100));   // not back yet / no switch
    // the tile's OK: only registered (2), init not failed; before the first start only with the budget
    CHECK(oma_route(2, 0, 1, 0, 0, TVH_NONE) == 1 && oma_route(2, 0, 0, 6, 6, TVH_NONE) == 1 && oma_route(2, 0, 0, 3, 3, TVH_NONE) == 0);
    CHECK(oma_route(0, 0, 1, 6, 6, TVH_NONE) == 0 && oma_route(1, 0, 1, 6, 6, TVH_NONE) == 0 && oma_route(3, 0, 1, 6, 6, TVH_NONE) == 0);
    CHECK(oma_route(2, -6, 1, 6, 6, TVH_NONE) == 0 && oma_route(2, 0, 0, 40, 6, TVH_NONE) == 0);
    // ... and not once this boot's page is made of Setup's widgets (a fallback before); OMUSIC's own page: as before
    CHECK(oma_route(2, 0, 1, 6, 6, TVH_SETUP) == 0 && oma_route(2, 0, 0, 6, 6, TVH_SETUP) == 0);
    CHECK(oma_route(2, 0, 1, 0, 0, TVH_OMUSIC) == 1 && oma_route(2, -1, 1, 6, 6, TVH_OMUSIC) == 0);
    // Setup's resume with the server's "reopen" (1.5.8): OMUSIC's page -> reopen; never opened -> first start + reopen
    CHECK(om_reopen_how(TVH_OMUSIC, 2, 0, 1, 0, 0, 0) == OMR_REOPEN && om_reopen_how(TVH_OMUSIC, 2, 0, 0, 1, 0, 0) == OMR_REOPEN);
    CHECK(om_reopen_how(TVH_NONE, 2, 0, 0, 0, 6, 6) == OMR_FIRST);      // the 1.5.7 case: registered, not started, budget ok
    CHECK(om_reopen_how(TVH_NONE, 2, 0, 1, 1, 0, 0) == OMR_FIRST);      // started already (no page yet): no budget needed
    CHECK(om_reopen_how(TVH_NONE, 2, 0, 0, 1, 6, 6) == OMR_REFUSED);    // budget unreadable: Setup's menu stays
    CHECK(om_reopen_how(TVH_NONE, 2, 0, 0, 0, 3, 3) == OMR_REFUSED && om_reopen_how(TVH_NONE, 2, 0, 0, 0, 40, 6) == OMR_REFUSED);
    CHECK(om_reopen_how(TVH_SETUP, 2, 0, 1, 0, 6, 6) == OMR_NONE);      // the page in Setup: its own path
    CHECK(om_reopen_how(TVH_NONE, 1, 0, 0, 0, 6, 6) == OMR_NONE && om_reopen_how(TVH_NONE, 0, 0, 0, 0, 6, 6) == OMR_NONE);
    CHECK(om_reopen_how(TVH_NONE, 2, -6, 1, 0, 6, 6) == OMR_NONE);      // init failed: not OMUSIC's
    test_rq();
    // off by default: the flag file decides
    mkdir("/tmp/omenu-test-app", 0755);
    unlink("/tmp/omenu-test-app/" OMA_FLAG);
    CHECK(!flag_is("/tmp/omenu-test-app", OMA_FLAG));
    wfile("/tmp/omenu-test-app/" OMA_FLAG, "");
    CHECK(flag_is("/tmp/omenu-test-app", OMA_FLAG));
    unlink("/tmp/omenu-test-app/" OMA_FLAG); rmdir("/tmp/omenu-test-app");
}
// the TV page whichever app hosts it: its keys (tv_keyact, the same for Setup's om_key and OMUSIC's process_msg), the
// host decision Setup's resume follows (om_hosts), the stale repeats OMUSIC drops (key_stale), its requests' names
static void test_omhost(void)
{
    u32 d = 0;
    // page off: nothing taken (Setup's keys as before), but the up of the key it took down
    CHECK(tv_keyact(0x103, 0x4f000, 0, &d) == TK_NO && d == 0);
    CHECK(tv_keyact(0x103, 0x8f001, 1, &d) == TK_NO && d == 0);                 // SETUP (system key): never the page's
    CHECK(tv_keyact(0x103, 0x10031, 1, &d) == TK_NO);                            // a digit: not the page's
    CHECK(tv_keyact(0x103, 0x4f000, 1, &d) == TK_KEY && d == 0x4f000);           // OK down: handled, remembered
    CHECK(tv_keyact(0x105, 0x4f000, 1, &d) == TK_TAKEN && d == 0x4f000);         // OK held: taken, nothing more
    CHECK(tv_keyact(0x104, 0x4f000, 1, &d) == TK_TAKEN && d == 0);               // its up: taken, forgotten
    CHECK(tv_keyact(0x103, 0x3f003, 1, &d) == TK_KEY && tv_keyact(0x105, 0x3f003, 1, &d) == TK_KEY);   // DOWN held: moves on
    CHECK(tv_keyact(0x104, 0x3f003, 1, &d) == TK_TAKEN && d == 0);
    CHECK(tv_keyact(0x103, 0x9f003, 1, &d) == TK_KEY && d == 0x9f003);           // RETURN closes the page (tv_key)...
    CHECK(tv_keyact(0x104, 0x9f003, 0, &d) == TK_TAKEN && d == 0);               // ... its up still taken, page off
    CHECK(tv_keyact(0x104, 0x9f003, 0, &d) == TK_NO);                            // a second up: not ours
    CHECK(tv_keyact(0x104, 0x3f000, 1, &d) == TK_TAKEN);                         // an up the page did not see down
    CHECK(tv_keyact(0x105, 0x9f005, 1, &d) == TK_TAKEN && tv_keyact(0x103, 0xbf000, 1, &d) == TK_KEY);   // next held, red
    // om_hosts: Setup's resume is Setup's own when the page is OMUSIC's, or will be (registered, init not failed, none
    // made yet); the published behaviour without the flag (app 0) or with the page in Setup
    CHECK(om_hosts(TVH_OMUSIC, 2, 0) && om_hosts(TVH_NONE, 2, 0));
    CHECK(!om_hosts(TVH_NONE, 0, 0) && !om_hosts(TVH_SETUP, 0, 0) && !om_hosts(TVH_SETUP, 2, 0));
    CHECK(!om_hosts(TVH_NONE, 1, 0) && !om_hosts(TVH_NONE, 3, 0) && !om_hosts(TVH_NONE, 2, -6));
    CHECK(om_hosts(TVH_OMUSIC, 2, -6));                                          // (cannot be: the page needs the init)
    // key_stale: the firmware's rule, period 1 ms and 10 ms, tolerance 100; repeats only for OMUSIC (KS_RPT)
    CHECK(!key_stale(0x105, 1000, 1100, 1, 100, KS_RPT) && key_stale(0x105, 1000, 1101, 1, 100, KS_RPT));
    CHECK(!key_stale(0x105, 100, 110, 10, 100, KS_RPT) && key_stale(0x105, 100, 111, 10, 100, KS_RPT));
    CHECK(!key_stale(0x103, 1000, 5000, 1, 100, KS_RPT) && key_stale(0x103, 1000, 5000, 1, 100, KS_DOWN | KS_RPT));
    CHECK(!key_stale(0x104, 1000, 5000, 1, 100, KS_DOWN | KS_RPT));             // ups never (as the firmware)
    CHECK(!key_stale(0x105, 0, 5000, 1, 100, KS_RPT));                           // tick 0: re-injected, never
    CHECK(!key_stale(0x105, 1000, 5000, 1, 0xffffffffu, KS_RPT));                // tolerance -1: none
    CHECK(key_stale(0x105, 0xfffffff0u, 0x54, 1, 100, KS_RPT) == 0 && key_stale(0x105, 0xfffffff0u, 0x55, 1, 100, KS_RPT) == 1);   // wraps
    // requests: OMUSIC's own seq range and .tmp name, next to Setup's
    u32 n = 0;
    CHECK(oma_seq_next(&n) == OMA_SEQ0 + 1 && oma_seq_next(&n) == OMA_SEQ0 + 2);
    n = OMA_SEQ0 - 1; CHECK(oma_seq_next(&n) == OMA_SEQ0 + 1 && n == 1);         // wraps inside its range
    const char *run = "/tmp/omenu-test-omreq";
    mkdir(run, 0755);
    CHECK(write_req_as(run, OMA_SEQ0 + 7, "tv key ok h0-1", "req.otmp") == 0);
    CHECK(write_req(run, 7, "status") == 0);
    char b[64] = { 0 };
    int fd = open("/tmp/omenu-test-omreq/req.500007", O_RDONLY);
    CHECK(fd >= 0 && read(fd, b, sizeof(b) - 1) > 0 && !strcmp(b, "tv key ok h0-1\n"));
    if (fd >= 0) close(fd);
    CHECK(access("/tmp/omenu-test-omreq/req.000007", F_OK) == 0);
    CHECK(access("/tmp/omenu-test-omreq/req.otmp", F_OK) != 0 && access("/tmp/omenu-test-omreq/req.tmp", F_OK) != 0);
    unlink("/tmp/omenu-test-omreq/req.500007"); unlink("/tmp/omenu-test-omreq/req.000007"); rmdir(run);
}
// aee_copy_find against a fake player memory (the values of the playback app read on the player, 1.5.2: object
// 0x4b866620, handle 0xb65c9, queue 0x4b85d850, copy 0x4b85d6d0; the thread record put at object + 0xc0 as inferred):
// every read outside the fake memory counted, so a refused step must not have read through the pointer it refused
#define FK_BASE 0x4b85d000u
#define FK_WORDS 0x3000u
static u32 fk_mem[FK_WORDS], fk_bad;
static u32 fk_rd(u32 a)
{
    if (a < FK_BASE || a >= FK_BASE + 4 * FK_WORDS || (a & 3)) { fk_bad++; return 0xdeadbeef; }
    return fk_mem[(a - FK_BASE) / 4];
}
static void fk_set(u32 a, u32 v) { fk_mem[(a - FK_BASE) / 4] = v; }
enum { FK_OBJ = 0x4b866620u, FK_H = 0xb65c9u, FK_T = 0x4b8666e0u, FK_C = 0x4b85d6d0u, FK_Q = 0x4b85d850u };
static void fk_aee(void)
{
    memset(fk_mem, 0, sizeof(fk_mem)); fk_bad = 0;
    static const u32 cb[5] = { 0x008bdffd, 0x008be261, 0x008bd42d, 0x008bd2ed, 0x008bd715 };
    fk_set(FK_OBJ + 4, FK_H); fk_set(FK_OBJ + 0x10, FK_Q); fk_set(FK_OBJ + 0x14, FK_T);
    fk_set(FK_T + 0x74, 0x006dd524); fk_set(FK_T + 0x7c, 0x10);
    fk_set(FK_T + 0x80, FK_OBJ); fk_set(FK_T + 0x84, FK_H); fk_set(FK_T + 0x88, 0x00b6aeb0); fk_set(FK_T + 0x8c, FK_C);
    fk_set(FK_C - 4, 0x3d);
    for (int i = 0; i < 5; i++) fk_set(FK_C + 4 * i, cb[i]);
    fk_set(FK_C + 0x14, FK_Q); fk_set(FK_C + 0x18, 0x4b85d738); fk_set(FK_C + 0x1c, 0x114);
}
static void test_aee_copy(void)
{
    fk_aee(); u32 c = aee_copy_find(fk_rd, FK_H, FK_OBJ);
    CHECK(c == FK_C && !fk_bad && np_rec_ok((const u32 *)&fk_mem[(c - FK_BASE) / 4], 0x1b41235));
    CHECK(aee_copy_find(fk_rd, FK_H, 0) == 1 && aee_copy_find(fk_rd, FK_H, FK_OBJ + 2) == 1 && !fk_bad);
    CHECK(aee_copy_find(fk_rd, FK_H + 1, FK_OBJ) == 1 && !fk_bad);                 // not that handle's object
    fk_set(FK_OBJ + 0x14, 0); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 2 && !fk_bad);   // no thread yet
    fk_set(FK_OBJ + 0x14, 0x8000); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 2 && !fk_bad);
    fk_set(FK_OBJ + 0x14, FK_T + 1); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 2 && !fk_bad);
    fk_aee(); fk_set(FK_T + 0x74, 0x006dd525); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 3 && !fk_bad);
    fk_aee(); fk_set(FK_T + 0x7c, 0x14); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 3 && !fk_bad);
    fk_aee(); fk_set(FK_T + 0x80, FK_OBJ + 0xc0); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 4 && !fk_bad);
    fk_aee(); fk_set(FK_T + 0x84, 0xb65c8); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 4 && !fk_bad);
    fk_aee(); fk_set(FK_T + 0x88, 0x006dd524); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 4 && !fk_bad);
    fk_aee(); fk_set(FK_T + 0x8c, 0); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 5 && !fk_bad);
    fk_aee(); fk_set(FK_T + 0x8c, FK_C + 2); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 5 && !fk_bad);
    fk_aee(); fk_set(FK_C + 0x14, FK_Q + 0x10); CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == 6 && !fk_bad);   // another app's
    fk_aee(); fk_set(FK_C + 4, 0); c = aee_copy_find(fk_rd, FK_H, FK_OBJ);       // found; the callbacks are np_rec_ok's
    CHECK(c == FK_C && !np_rec_ok((const u32 *)&fk_mem[(c - FK_BASE) / 4], 0x1b41235));
    // the copy at object + 0xc0 (as Setup's and the media centre's): found the same way
    fk_aee(); fk_set(FK_T + 0x8c, FK_OBJ + 0xc0); fk_set(FK_OBJ + 0xc0 + 0x14, FK_Q); fk_set(FK_OBJ + 0x14, FK_OBJ + 0x200);
    for (u32 k = 0x74; k <= 0x8c; k += 4) fk_set(FK_OBJ + 0x200 + k, fk_rd(FK_T + k));
    CHECK(aee_copy_find(fk_rd, FK_H, FK_OBJ) == FK_OBJ + 0xc0 && !fk_bad);
}
// stock now-playing (omcore.h np_*): np.txt, the texts for the firmware, the show / hide decisions, the clock, the
// cover's ownership (a fake of the firmware's 0x19afa60 / 0x19afa64 and of pb_aud_normal_free_id3v2_info), the keys
static u32 fk_pic, fk_len, fk_freed[8], fk_nfree;
static void fk_free(void) { if (fk_pic) { if (fk_nfree < 8) fk_freed[fk_nfree] = fk_pic; fk_nfree++; fk_pic = 0; fk_len = 0; } }
static void test_np(void)
{
    struct np n;
    static char b[4096];
    // np.txt
    CHECK(parse_np("np v1\ntime 30 200 1\ntitle Ma chanson\nartist L'artiste\nalbum Été\ncover c-12ab.jpg /api/tv/img/c-12ab.jpg\n", &n));
    CHECK(n.ok && n.play && n.el == 30 && n.du == 200 && !strcmp(n.ver, "v1") && !strcmp(n.title, "Ma chanson"));
    CHECK(!strcmp(n.artist, "L'artiste") && !strcmp(n.album, "Été") && !strcmp(n.cover, "c-12ab.jpg"));
    CHECK(!parse_np("np v1\ntitle A\n", &n));                                   // no time line
    CHECK(!parse_np("time 1 2 1\ntitle A\n", &n));                              // no version
    CHECK(!parse_np("np v1\ntime 1 2 0\ncover c.jpg /x\n", &n) && !strcmp(n.cover, "c.jpg"));   // no text
    CHECK(parse_np("np v2\ntime 500 200 0\nalbum X\n", &n) && n.el == 200 && !n.play && !n.cover[0]);   // elapsed <= duration
    CHECK(parse_np("np v\ntime 1 0 1\ntitle T\ncover ../etc/x /a\n", &n) && !n.cover[0]);
    CHECK(parse_np("np v\ntime 1 0 1\ntitle T\ncover a/b.jpg /a\n", &n) && !n.cover[0]);
    CHECK(parse_np("np v\ntime 1 0 1\ntitle T\ncover a..b.jpg /a\n", &n) && !n.cover[0]);
    CHECK(parse_np("np v\ntime 1 0 1\ntitle   spaced  \n", &n) && !strcmp(n.title, "spaced  "));
    {   // a title longer than NP_TEXT: cut, never inside a UTF-8 sequence
        u32 k = 0;
        k += (u32)sprintf(b, "np v\ntime 0 0 1\ntitle ");
        for (int i = 0; i < 200; i++) { b[k++] = (char)0xc3; b[k++] = (char)0xa9; }   // 400 bytes of "é"
        strcpy(b + k, "\n");
        CHECK(parse_np(b, &n) && strlen(n.title) == NP_TEXT - 2 && ((u8)n.title[NP_TEXT - 3] == 0xa9));
        k = (u32)sprintf(b, "np v\ntime 0 0 1\ntitle a");
        for (int i = 0; i < 100; i++) { b[k++] = (char)0xe2; b[k++] = (char)0x82; b[k++] = (char)0xac; }   // "€" x 100
        strcpy(b + k, "\n");
        CHECK(parse_np(b, &n) && strlen(n.title) == 253 && (u8)n.title[252] == 0xac);   // 1 + 84 x 3, the 85th cut off
    }
    // the texts handed to the firmware (is_w2s = 1): at most NP_WMAX units, under its cap of 103, zero after them
    u16 w[NP_WMAX + 1];
    CHECK(NP_WMAX < 103);
    memset(b, 'x', 150); b[150] = 0;
    CHECK(np_w16(w, b) == NP_WMAX && w[NP_WMAX] == 0 && w[NP_WMAX - 1] == 'x');
    CHECK(np_w16(w, "Été") == 3 && w[0] == 0xc9 && w[1] == 't' && w[2] == 0xe9 && w[3] == 0);
    CHECK(np_w16(w, "a\xf0\x9f\x8e\xb5" "b") == 3 && w[1] == 0xfffd && w[2] == 'b');   // outside the BMP
    CHECK(np_w16(w, "a\xc3") == 2 && w[1] == 0xfffd);                            // a cut sequence
    CHECK(np_w16(w, "\x80z") == 2 && w[0] == 0xfffd && w[1] == 'z');
    CHECK(np_w16(w, "") == 0 && w[0] == 0);
    { u32 k = 0; for (int i = 0; i < 120; i++) { b[k++] = (char)0xc3; b[k++] = (char)0xa9; } b[k] = 0; CHECK(np_w16(w, b) == NP_WMAX && w[NP_WMAX - 1] == 0xe9); }
    // show / hide: shown, enabled, input, roon, data
    CHECK(np_step(0, 1, 1, 0, 1) == NPA_SHOW);
    CHECK(np_step(0, 0, 1, 0, 1) == NPA_NONE && np_step(0, 1, 0, 0, 1) == NPA_NONE && np_step(0, 1, 1, 0, 0) == NPA_NONE);
    CHECK(np_step(0, 1, 1, 1, 1) == NPA_NONE);                                  // Roon's page: never over it
    CHECK(np_step(1, 1, 1, 0, 1) == NPA_UPDATE);
    CHECK(np_step(1, 0, 1, 0, 1) == NPA_HIDE);                                  // flag file removed
    CHECK(np_step(1, 1, 0, 0, 1) == NPA_HIDE);                                  // input left or stopped
    CHECK(np_step(1, 1, 1, 0, 0) == NPA_HIDE);                                  // nothing of ours plays
    CHECK(np_step(1, 1, 1, 1, 1) == NPA_DROP && np_step(1, 0, 0, 1, 0) == NPA_DROP);   // Roon took the view over
    CHECK(np_wanted(1, 1, 0) && !np_wanted(0, 1, 0) && !np_wanted(1, 0, 0) && !np_wanted(1, 1, 1));
    // the clock
    struct npclk c = { 10, 100, 1 };
    parse_np("np v\ntime 10 100 1\ntitle T\n", &n);
    np_clock(&c, &n, 0, 3); CHECK(c.el == 13);                                  // counted on
    np_clock(&c, &n, 1, 0); CHECK(c.el == 10);                                  // 3 s off: taken from np.txt
    parse_np("np v\ntime 12 100 1\ntitle T\n", &n);
    np_clock(&c, &n, 1, 1); CHECK(c.el == 11);                                  // 1 s off: kept (no jumps)
    parse_np("np v\ntime 12 100 0\ntitle T\n", &n);
    np_clock(&c, &n, 1, 1); CHECK(c.el == 12 && !c.play);                       // paused: taken
    np_clock(&c, &n, 0, 5); CHECK(c.el == 12);                                  // paused: not counted
    c.el = 98; c.play = 1; np_clock(&c, &n, 0, 5); CHECK(c.el == 100);          // never past the duration
    parse_np("np v\ntime 99 300 1\ntitle T\n", &n);
    np_clock(&c, &n, 1, 0); CHECK(c.el == 99 && c.du == 300);                   // a new duration: taken
    // the cover: what the firmware decodes, and who frees it
    u8 jp[32] = { 0xff, 0xd8, 0xff, 0xe0 }, pn[32] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a }, bad[32] = { 'G', 'I', 'F' };
    CHECK(np_cover_ok(jp, 32) && np_cover_ok(pn, 32) && !np_cover_ok(bad, 32) && !np_cover_ok(jp, 15));
    CHECK(!np_cover_ok(jp, NP_COVER_MAX + 1) && np_cover_ok(jp, NP_COVER_MAX));
    fk_pic = 0x7000; fk_len = 99; fk_nfree = 0;                                 // a picture of the firmware's (DLNA) there
    np_cover_give(&fk_pic, &fk_len, 0x1000, 500, fk_free);                       // ours: the old one freed by the firmware
    CHECK(fk_nfree == 1 && fk_freed[0] == 0x7000 && fk_pic == 0x1000 && fk_len == 500);
    np_cover_give(&fk_pic, &fk_len, 0x2000, 600, fk_free);                       // the next: ours freed, once
    CHECK(fk_nfree == 2 && fk_freed[1] == 0x1000 && fk_pic == 0x2000 && fk_len == 600);
    CHECK(np_ours(fk_pic, 0x2000) && !np_ours(fk_pic, 0x1000) && !np_ours(fk_pic, 0) && !np_ours(0, 0));
    if (np_ours(fk_pic, 0x2000)) fk_free();                                      // hide: ours freed
    CHECK(fk_nfree == 3 && fk_freed[2] == 0x2000 && !fk_pic && !fk_len);
    fk_pic = 0x9000;                                                             // the firmware's own picture since
    if (np_ours(fk_pic, 0x2000)) fk_free();
    CHECK(fk_nfree == 3 && fk_pic == 0x9000);                                    // left alone
    // the keys: the free ones only
    CHECK(!strcmp(np_keyword(0x3f000), "left") && !strcmp(np_keyword(0x3f003), "down") && !strcmp(np_keyword(0x4f000), "ok"));
    CHECK(!strcmp(np_keyword(0x9f000), "toggle") && !strcmp(np_keyword(0x9f001), "toggle") && !strcmp(np_keyword(0x9f00d), "toggle"));
    CHECK(!strcmp(np_keyword(0x9f005), "next") && !strcmp(np_keyword(0x9f006), "prev") && !strcmp(np_keyword(0xbf003), "blue"));
    CHECK(!np_keyword(0x9f002) && !np_keyword(0x9f003) && !np_keyword(0xaf00f) && !np_keyword(0xaf021) && !np_keyword(0x8f002));
    // the playback app's record: its five callbacks, or ours in the handler's place
    u32 rec[5] = { 0x008bdffd, 0x008be261, 0x008bd42d, 0x008bd2ed, 0x008bd715 };
    CHECK(np_rec_ok(rec, 0x1b41235));
    rec[4] = 0x1b41235; CHECK(np_rec_ok(rec, 0x1b41235));
    rec[4] = 0x00962f85; CHECK(!np_rec_ok(rec, 0x1b41235));
    rec[4] = 0x008bd715; rec[2] = 0; CHECK(!np_rec_ok(rec, 0x1b41235));
    rec[2] = 0x008bd42d; rec[0] = 0x0094ab49; CHECK(!np_rec_ok(rec, 0x1b41235));   // the media centre's init
    rec[0] = 0x008bdffd; rec[1] = 0; CHECK(!np_rec_ok(rec, 0x1b41235));          // the exit checked too (1.5.3)
    test_aee_copy();
}
int main(void)
{
    test_strings(); test_status(); test_values(); test_files(); test_conf(); test_refresh(); test_mode(); test_tile(); test_input(); test_tv(); test_tvcache(); test_omapp(); test_omhost(); test_np(); test_bootmsg();
    printf("host tests: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
