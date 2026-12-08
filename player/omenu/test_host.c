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
    struct bmwords en = { T_BM_ROW[0], T_BM_TILE[0], T_BM_ERR[0], T_BM_FAV[0] }, fr = { T_BM_ROW[2], T_BM_TILE[2], T_BM_ERR[2], T_BM_FAV[2] };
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
    CHECK(!bm_line2(d, 96, 2, 0, 2, 0, 0, 0, &en) && d[0] == 0);
    CHECK(!bm_line2(d, 96, 1, -5, 0, 0, 0, 0, &en) && d[0] == 0);           // waiting for Setup's thread, no tile: fine
    CHECK(bm_line2(d, 96, 2, -50, 3, -13, 0, 0, &en) && weq(d, "tile unavailable (error -13)"));   // a layout error: not shown
    CHECK(bm_line2(d, 96, 3, -7, 2, 0, 0, 0, &fr) && weq(d, "menu Setup indisponible (erreur -7)"));
    CHECK(bm_line2(d, 96, 3, -214, 3, -320, 0, 0, &fr) &&
          weq(d, "menu Setup indisponible (erreur -214) · tuile indisponible (erreur -320)"));
    CHECK(bm_line2(d, 96, 3, 7, 0, 0, 0, 0, &en) && weq(d, "Setup row unavailable (error 7)"));
    // the Emby tile (Favourites replaced): its failure on line 2, after the others; on or not wanted: nothing
    CHECK(!bm_line2(d, 96, 2, 0, 2, 0, 2, 0, &en) && !bm_line2(d, 96, 2, 0, 0, 0, 1, 0, &en));
    CHECK(bm_line2(d, 96, 2, 0, 0, 0, 3, -33, &en) && weq(d, "Emby tile unavailable (error -33)"));
    CHECK(bm_line2(d, 96, 2, 0, 3, -12, 3, -31, &fr) && weq(d, "tuile indisponible (erreur -12) · tuile Emby indisponible (erreur -31)"));
    { struct bmwords o = { T_BM_ROW[0], T_BM_TILE[0], T_BM_ERR[0], 0 };   // no word for it: as the tile's
      CHECK(bm_line2(d, 96, 2, 0, 0, 0, 3, -35, &o) && weq(d, "tile unavailable (error -35)")); }
    for (int l = 0; l < NLANG; l++) {
        CHECK(T_BM_PATCH[l] && T_BM_ROW[l] && T_BM_TILE[l] && T_BM_ERR[l]);
        struct bmwords w = { T_BM_ROW[l], T_BM_TILE[l], T_BM_ERR[l], T_BM_FAV[l] };
        bm_line2(d, 96, 3, -399, 3, -399, 0, 0, &w); CHECK(wlen(d) <= 76);   // both, 3-digit errors: one line of the box
        bm_line2(d, 96, 3, -2147483647 - 1, 3, -2147483647 - 1, 0, 0, &w); CHECK(wlen(d) <= 95);   // never over the buffer
        bm_line2(d, 96, 3, -2147483647 - 1, 3, -2147483647 - 1, 3, -2147483647 - 1, &w); CHECK(wlen(d) <= 95);   // all three
        CHECK(T_BM_FAV[l] != 0);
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
    CHECK(page_rows(1, 0, 1, map) == 8 && map[0] == R_MCH && map[1] == R_BOOT && map[2] == R_UPD && map[7] == R_SRV);
    CHECK(page_rows(1, 1, 1, map) == 9 && map[0] == R_TV && map[1] == R_MCH && map[2] == R_BOOT && map[8] == R_SRV);   // app=music
    CHECK(page_rows(0, 1, 1, map) == 6 && map[0] == R_TV && map[1] == R_MCH && map[2] == R_BOOT);
    u32 n = page_rows(0, 0, 1, map);
    CHECK(n == 5 && map[0] == R_MCH && map[1] == R_BOOT && map[2] == R_RESTART && map[3] == R_VER && map[4] == R_DAC);
    // a UDP-203 (g_model 0 / 2): neither "Channels 3-8" nor the XMOS firmware, the rest in the same order
    CHECK(page_rows(1, 1, 0, map) == 7 && map[0] == R_TV && map[1] == R_BOOT && map[2] == R_UPD && map[3] == R_UPDNOW
          && map[4] == R_RESTART && map[5] == R_VER && map[6] == R_SRV);
    CHECK(page_rows(1, 0, 0, map) == 6 && map[0] == R_BOOT && map[5] == R_SRV);
    CHECK(page_rows(0, 1, 0, map) == 4 && map[0] == R_TV && map[1] == R_BOOT && map[2] == R_RESTART && map[3] == R_VER);
    CHECK(page_rows(0, 0, 0, map) == 3 && map[0] == R_BOOT && map[1] == R_RESTART && map[2] == R_VER);
    for (int s = 0; s < 2; s++) for (int m = 0; m < 2; m++) for (int f = 0; f < 2; f++) {   // every row once at most,
        u8 seen[NOPT] = { 0 }; u32 k = page_rows(s, m, f, map);                            // vidinfo never, at most 9
        CHECK(k <= 9);
        for (u32 j = 0; j < k; j++) {
            CHECK(map[j] < NOPT && !seen[map[j]] && map[j] != R_VID); seen[map[j]] = 1;
            CHECK(f || (map[j] != R_MCH && map[j] != R_DAC));                                 // UDP-205 rows only on it
        }
        CHECK(k == page_rows(s, m, 1, map) - (f ? 0 : 2));                                  // the 203 has 2 rows less
    }
}
static void test_tile_route(void)   // the tile's OK on a UDP-205 and on a UDP-203 (g_model 0)
{
    CHECK(tile_route(0, 0, 1) == TR_NONE && tile_route(0, 1, 1) == TR_NONE && tile_route(0, 0, 0) == TR_NONE);
    CHECK(tile_route(1, 0, 1) == TR_SWITCH && tile_route(1, 1, 1) == TR_ON);            // UDP-205: as before 1.6
    CHECK(tile_route(1, 0, 0) == TR_NOUSB && TR_NOUSB == -2 && TR_ON == 3);            // UDP-203: never a switch
    CHECK(tile_route(1, 1, 0) == TR_ON);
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
    // the screen saver on top (1.5.12): the flag wakes it (OMUSIC resumed over it) at once, once per flag
    CHECK(rq_is(rq_step_ss(RQ_IDLE, 1, 1, 0, 0, 1, 0, 0, 0, 1), RQ_ASKED, RQM_WAKE, 0));      // input already USB
    CHECK(rq_is(rq_step_ss(RQ_IDLE, 1, 1, 0, 0, 0, 0, 0, 0, 1), RQ_ASKED, RQM_WAKE, 0));      // before the switch: no hide
    CHECK(rq_is(rq_step_ss(RQ_WATCH, 7, 1, 0, 0, 1, 0, 0, 0, 1), RQ_ASKED, RQM_WAKE, 0));     // the saver came while watching
    CHECK(rq_is(rq_step_ss(RQ_IDLE, 1, 1, 0, 1, 1, 1, 0, 0, 1), RQ_ASKED, RQM_ACT, 0));       // (the USB screen named first)
    CHECK(rq_is(rq_step_ss(RQ_ASKED, 2, 1, 0, 0, 1, 0, 0, 0, 1), RQ_ASKED, 0, 0));            // asked: nothing more
    CHECK(rq_is(rq_step_ss(RQ_DONE, 3, 1, 0, 0, 1, 0, 0, 0, 1), RQ_DONE, 0, 0));              // the same flag: never again
    CHECK(rq_is(rq_step_ss(RQ_DONE, 3, 0, 0, 0, 1, 0, 0, 0, 1), RQ_IDLE, 0, 0));              // cleared: a new one may
    CHECK(rq_is(rq_step_ss(RQ_IDLE, 1, 0, 0, 0, 1, 0, 0, 0, 1), RQ_IDLE, 0, 0));              // no flag (paused, stopped,
    CHECK(rq_is(rq_step_ss(RQ_IDLE, 1, 1, 1, 0, 1, 0, 0, 0, 1), RQ_DONE, 0, RQE_SKIPPED));    // nothing plays): the saver
    CHECK(rq_is(rq_step_ss(RQ_IDLE, 1, 1, 0, 0, 1, 0, 0, 0, 0), RQ_WATCH, 0, 0));             // stays; busy: skipped;
    // no saver: as before
    // the Home menu on top on the USB input (1.5.14): after RQ_HOME_TICKS of it, once per flag
    CHECK(rq_is(rq_step_hm(RQ_IDLE, 1, 1, 0, 0, 1, 0, 0, 0, 0, 1), RQ_WATCH, 0, 0));
    CHECK(rq_is(rq_step_hm(RQ_WATCH, 9, 1, 0, 0, 1, 0, 0, 0, 0, RQ_HOME_TICKS - 1), RQ_WATCH, 0, 0));
    CHECK(rq_is(rq_step_hm(RQ_WATCH, 10, 1, 0, 0, 1, 0, 0, 0, 0, RQ_HOME_TICKS), RQ_ASKED, RQM_WAKE, 0));
    CHECK(rq_is(rq_step_hm(RQ_WATCH, 5, 1, 0, 1, 1, 1, 0, 0, 0, 3), RQ_ASKED, RQM_ACT, 0));     // the screen came first
    CHECK(rq_is(rq_step_hm(RQ_WATCH, 50, 1, 0, 0, 0, 0, 0, 1, 0, 50), RQ_WATCH, 0, 0));         // another input: no
    CHECK(rq_is(rq_step_hm(RQ_DONE, 50, 1, 0, 0, 1, 0, 0, 0, 0, 50), RQ_DONE, 0, 0));           // once per flag
    CHECK(rq_is(rq_step_hm(RQ_IDLE, 1, 0, 0, 0, 1, 0, 0, 0, 0, 50), RQ_IDLE, 0, 0));            // no flag: nothing
    CHECK(rq_is(rq_step_hm(RQ_IDLE, 1, 1, 1, 0, 1, 0, 0, 0, 0, 50), RQ_DONE, 0, RQE_SKIPPED));  // OMUSIC on top: its own
    // the saver held off while a track plays in OMUSIC (1.5.15)
    CHECK(sh_step(1, 1, 1, 1, 0, 0) == SH_HOLD);                         // playing, OMUSIC on top, page open: hold
    CHECK(sh_step(1, 1, 1, 1, 1, SH_EVERY_S - 1) == SH_NONE && sh_step(1, 1, 1, 1, 1, SH_EVERY_S) == SH_HOLD);   // every 5 s
    CHECK(sh_step(1, 1, 1, 0, 1, 1) == SH_ALLOW && sh_step(1, 1, 1, 0, 0, 1) == SH_NONE);   // paused / stopped: allowed once
    CHECK(sh_step(1, 0, 1, 1, 1, 1) == SH_ALLOW && sh_step(1, 1, 0, 1, 1, 1) == SH_ALLOW);   // not on top, page closed
    CHECK(sh_step(0, 1, 1, 1, 0, 9) == SH_NONE && sh_step(0, 1, 1, 1, 1, 9) == SH_ALLOW);   // saver-hold.off
    CHECK(sh_step(1, 0, 1, 1, 0, 0) == SH_NONE);                         // never a hold while not on top
    CHECK(sh_playing(1, 10, 200) && !sh_playing(0, 10, 200) && !sh_playing(1, 200, 200) && sh_playing(1, 999, 0));
    // the wake checked 1 s after the saver's pause (1.5.17): OMUSIC on top, the fallback, the outcome
    struct wkact w = wk_step(WK_PAUSED, 1, 0, 0); CHECK(w.stage == WK_NONE && w.end == WKE_WOKE && !w.msg);
    w = wk_step(WK_PAUSED, 0, 1, 0); CHECK(w.stage == WK_FALLBACK && !w.end && w.msg == RQM_SSFB);   // still there: Roon's way
    w = wk_step(WK_PAUSED, 0, 0, 0); CHECK(w.stage == WK_NONE && w.end == WKE_OTHER && !w.msg);      // the USB screen, Home...
    w = wk_step(WK_FALLBACK, 1, 0, 0); CHECK(w.stage == WK_NONE && w.end == WKE_FB_WOKE && w.msg == RQM_SSOK);
    w = wk_step(WK_FALLBACK, 0, 1, 0); CHECK(w.stage == WK_NONE && w.end == WKE_STILL && !w.msg);    // given up, no loop
    w = wk_step(WK_FALLBACK, 0, 1, 1); CHECK(w.stage == WK_NONE && w.end == WKE_STILL && w.msg == RQM_SST3);   // not frozen
    w = wk_step(WK_FALLBACK, 1, 0, 1); CHECK(w.end == WKE_FB_WOKE && w.msg == RQM_SSOK);
    w = wk_step(WK_FALLBACK, 0, 0, 0); CHECK(w.end == WKE_OTHER && w.msg == RQM_SSOK);
    w = wk_step(WK_NONE, 1, 1, 0); CHECK(w.stage == WK_NONE && !w.end && !w.msg);
    {   // (1.5.18) the wake's snapshot from a fake application manager (t_g_am layout) and saver bytes
        static u32 amw[0x600 / 4]; u8 *am = (u8 *)amw; u8 sv[4] = { 1, 0, 0, 1 }; struct wsnap ws;
        const char *nm[] = { "mediac", "playback", "SETUP", "scrn_svr", "OMUSIC" };
        memset(amw, 0, sizeof amw);
        *(u32 *)(am + 0x118) = 5; *(u32 *)(am + 0x11c) = 0; *(u32 *)(am + 0x120) = 3; *(u32 *)(am + 0x54c) = 0;
        for (int i = 0; i < 5; i++) memcpy(am + 0x128 + 17 * i, nm[i], strlen(nm[i]) + 1);
        *(u16 *)(am + 0xc8 + 2 * 3) = 1; *(u16 *)(am + 0xc8 + 2 * 4) = 0;
        *(u32 *)(am + 0x5f8) = 2; *(u32 *)(am + 0x554) = 1; *(u32 *)(am + 0x558) = 4;   // OMUSIC on top of playback
        CHECK(am_id(am, "OMUSIC") == 4 && am_id(am, "scrn_svr") == 3 && am_id(am, "OMUSI") == -1 && am_id(am, "x") == -1);
        ws_fill(&ws, am, sv, 1000);
        CHECK(ws.ms == 1000 && ws.r[0] == WS_NONE && ws.r[1] == WS_NONE && ws.act == 3 && ws.root == 0 && ws.depth == 2);
        CHECK(ws.stk[0] == 4 && ws.stk[1] == 1 && ws.stk[2] == 0xff && ws.stk[3] == 0xff);
        CHECK(!strcmp(ws.nm[0], "scrn_svr") && !strcmp(ws.nm[1], "OMUSIC") && !strcmp(ws.nm[2], "playback") && !ws.nm[3][0] && !ws.nm[4][0]);
        CHECK(ws.res_ss == 1 && ws.res_om == 0 && ws.sv[0] == 1 && ws.sv[3] == 1 && sizeof ws == 108);
        *(u32 *)(am + 0x5f8) = 41; *(u32 *)(am + 0x120) = 0x50;   // garbage: bounded
        ws_fill(&ws, am, sv, 0);
        CHECK(ws.stk[0] == 0xff && !ws.nm[0][0] && !ws.nm[1][0]);
        *(u32 *)(am + 0x118) = 3; ws_fill(&ws, am, sv, 0);        // OMUSIC not registered
        CHECK(ws.res_om == 0xffff && ws.res_ss == 0xffff);
    }
    // SETUP keys after a resume of ours: eaten for RQ_EAT_MS
    CHECK(!om_eat_ours(0, 5000) && om_eat_ours(1001, 1001) && om_eat_ours(1001, 1000 + RQ_EAT_MS) && !om_eat_ours(1001, 1001 + RQ_EAT_MS));
    CHECK(om_eat_ours(0xfffff801u, 2000));                                                       // across the wrap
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
// the spectrum test (patch 1.5.10): its scene line, the bars' geometry, the levels' fall and peaks, the fake levels
static u32 tl_live;
static void tl_free(u32 t) { (void)t; tl_live--; }
static void test_spectrum(void)
{
    static struct scene sc;
    CHECK(parse_scene("scene a\nspectrum 720 600 1120 210 40 9ccaff\n", &sc) == 2 && sc.spec.on && sc.spec.x == 720 &&
          sc.spec.y == 600 && sc.spec.w == 1120 && sc.spec.h == 210 && sc.spec.n == 40 && sc.spec.col == 0xff9ccaffu);
    parse_scene("spectrum 0 0 192 100 48 809ccaff", &sc); CHECK(sc.spec.on && sc.spec.col == 0x809ccaffu);   // aarrggbb
    parse_scene("spectrum 0 0 192 100 48 9ccaf", &sc); CHECK(!sc.spec.on);           // 5 digits
    {   // (1.5.19) the owner's box: style 2, 20 bars, opaque; where bars / peaks go and the rows a frame repaints
        struct spgeom g; i32 lo, hi, a, b, y1;
        parse_scene("spectrum 720 600 1120 216 20 9ccaff 2", &sc);
        CHECK(sc.spec.on && sc.spec.style == 2 && sc.spec.n == 20 && sc.spec.col == 0xff9ccaffu);
        spec_geom(&sc.spec, &g); y1 = 816;
        CHECK(g.slot == 56 && g.bw == 48 && g.pitch == 15 && g.seg == 12 && g.sgap == 3 && g.rows == 14 && g.x0 >= 720 && g.x0 + 19 * g.slot + g.bw <= 1840);
        CHECK(sp_bar_top(&g, 2, y1, 0) == y1 && sp_bar_top(&g, 2, y1, -1) == y1 && sp_bar_top(&g, 2, y1, 3) == y1 - 42);
        CHECK(sp_bar_top(&g, 0, y1, 30) == y1 - 30);                                       // style 0: px
        sp_cap_rows(&g, 2, y1, 0, &a, &b); CHECK(a == y1 && b == y1);                      // none
        sp_cap_rows(&g, 2, y1, 3, &a, &b); CHECK(a == y1 - 57 + 4 && b == a + 4);          // row 3 (y1-57..-45): its middle 4 px
        sp_cap_rows(&g, 0, y1, 30, &a, &b); CHECK(a == y1 - 30 - SP_GAP - SP_PK && b == a + SP_PK);
        lo = y1; hi = 600; sp_acc(&lo, &hi, y1, y1); CHECK(lo == y1 && hi == 600);         // nothing
        sp_acc(&lo, &hi, y1 - 10, y1 - 6); CHECK(lo == y1 - 10 && hi == y1 - 6);           // a bar falling one row
        sp_acc(&lo, &hi, y1 - 2, y1 - 40); CHECK(lo == y1 - 40 && hi == y1 - 2);           // either order
        sp_cap_rows(&g, 2, y1, 13, &a, &b); CHECK(a == y1 - 207 + 4 && a >= 600);          // the top row inside the box
        CHECK(seg_rows(&g, g.top) == 13 && seg_peak_shown(5, 5) == 0 && seg_peak_shown(5, 6) == 6 && seg_peak_shown(0, 0) == 0);
        // (1.5.20) the owner's three looks: C (tall box), D (full-width band, 22 bars), G (D mirrored)
        parse_scene("spectrum 760 340 1080 460 24 ff9ccaff 2", &sc); CHECK(sc.spec.on); spec_geom(&sc.spec, &g);   // C
        CHECK(g.slot == 45 && g.bw == 39 && g.pitch == 20 && g.seg == 15 && g.rows == 23 && g.x0 + 23 * g.slot + g.bw <= 1840);
        parse_scene("spectrum 80 560 1760 260 22 9ccaff 2", &sc); CHECK(sc.spec.on); spec_geom(&sc.spec, &g);       // D
        CHECK(g.slot == 80 && g.bw == 68 && g.pitch == 18 && g.seg == 14 && g.rows == 14 && g.base == 820 && g.top == 234);
        parse_scene("spectrum 80 550 1760 270 24 9ccaff 2", &sc); CHECK(sc.spec.on);                                 // 24 bars
        parse_scene("spectrum 80 560 1760 260 22 9ccaff 3", &sc); CHECK(sc.spec.on && sc.spec.style == 3); spec_geom(&sc.spec, &g);   // G
        CHECK(g.pitch == 18 && g.sgap == 4 && g.hg == 6 && g.mid == 690 && g.base == 684 && g.rows == 7 && g.top == 108);
        CHECK(g.base - (g.rows * g.pitch - g.sgap) >= 560 && 2 * g.mid - g.base + g.rows * g.pitch - g.sgap <= 820);   // inside
        sp_mirror(g.mid, g.base - 32, g.base, &a, &b); CHECK(a == 696 && b == 728);       // the lower bar: from the gap down
        sp_cap_rows(&g, 3, g.base, 6, &a, &b); { i32 c2, d2; sp_mirror(g.mid, a, b, &c2, &d2); CHECK(d2 - c2 == 4 && c2 > 2 * g.mid - g.base && d2 <= 820); }
        parse_scene("spectrum 80 560 1760 63 22 9ccaff 3", &sc); CHECK(!sc.spec.on);      // style 3: 64 px high at least
        parse_scene("spectrum 80 560 1760 260 25 9ccaff 3", &sc); CHECK(sc.spec.on);      // (1.5.21) 4..48 bars
        parse_scene("spectrum 80 560 1760 260 49 9ccaff 3", &sc); CHECK(!sc.spec.on);
        // (1.5.21) thinner bars: D at 44 (slots 40 px, half of 22's), 48; 48 bars need 384 px (8 px slots)
        parse_scene("spectrum 80 560 1760 260 44 9ccaff 2", &sc); CHECK(sc.spec.on); spec_geom(&sc.spec, &g);
        CHECK(g.slot == 40 && g.bw == 34 && g.pitch == 18 && g.rows == 14 && g.x0 >= 80 && g.x0 + 43 * g.slot + g.bw <= 1840);
        parse_scene("spectrum 80 560 1760 260 48 9ccaff 3", &sc); CHECK(sc.spec.on); spec_geom(&sc.spec, &g);
        CHECK(g.slot == 36 && g.bw == 31 && g.rows == 7 && g.x0 >= 80 && g.x0 + 47 * g.slot + g.bw <= 1840);
        parse_scene("spectrum 720 600 1120 216 48 9ccaff 1", &sc); CHECK(sc.spec.on); spec_geom(&sc.spec, &g);
        CHECK(g.slot == 23 && g.bw == 20 && g.x0 >= 720 && g.x0 + 47 * g.slot + g.bw <= 1840);
        parse_scene("spectrum 0 0 384 64 48 9ccaff 2", &sc); CHECK(sc.spec.on); spec_geom(&sc.spec, &g);
        CHECK(g.slot == 8 && g.bw == 6);
        parse_scene("spectrum 0 0 383 64 48 9ccaff 2", &sc); CHECK(!sc.spec.on);          // slots under 8 px
        // the icon pool: upper bars / peaks on 0 / 1, the lower set on style 3's own (2 / 3), style 1's tracks (2; its
        // unused peak icons on 1), styles 0 / 2 the upper ones: never a template that is not made in the style
        {
            u32 ok = 1;
            for (u32 st = 0; st < SP_STYLES; st++)
                for (u32 i = 0; i < SP_ICONS; i++)
                    for (u32 pk = 0; pk < 2; pk++) ok &= sp_tpl_of(st, i, pk) < sp_need_tpls(st);
            CHECK(ok && sp_tpl_of(3, SP_MAX - 1, 0) == 0 && sp_tpl_of(3, SP_MAX, 0) == 2 && sp_tpl_of(3, SP_ICONS - 1, 1) == 3);
            CHECK(sp_tpl_of(1, SP_MAX + 5, 0) == 2 && sp_tpl_of(1, SP_MAX + 5, 1) == 1 && sp_tpl_of(2, SP_MAX + 5, 0) == 0);
            CHECK(sp_tpl_of(0, 3, 1) == 1 && SP_ICONS == 2 * SP_MAX1);   // style 3 at 48 bars: icons i and 48 + i
        }
        CHECK(sp_dim(0xff9ccaffu, 17) == 0x879ccaffu && sp_dim(0x809ccaffu, 32) == 0x809ccaffu && sp_need_tpls(3) == 4);
    }
    parse_scene("spectrum 0 0 192 100 3 9ccaff", &sc); CHECK(!sc.spec.on);           // too few bars
    parse_scene("spectrum 0 0 192 100 49 9ccaff", &sc); CHECK(!sc.spec.on);          // too many
    parse_scene("spectrum 0 0 143 100 48 9ccaff", &sc); CHECK(!sc.spec.on);          // bars under 3 px slots
    parse_scene("spectrum 1800 0 121 100 8 9ccaff", &sc); CHECK(!sc.spec.on);        // off the screen's right
    parse_scene("spectrum 0 1000 400 81 8 9ccaff", &sc); CHECK(!sc.spec.on);         // ... bottom
    parse_scene("spectrum -1 0 400 80 8 9ccaff", &sc); CHECK(!sc.spec.on);
    parse_scene("spectrum 0 0 400 14 8 9ccaff", &sc); CHECK(!sc.spec.on);            // too low for a bar and its cap
    parse_scene("spectrum 0 0 400 100 8", &sc); CHECK(!sc.spec.on);                  // no colour
    parse_scene("scene b\nbox 0 1 2 3 4 ffffffff\n", &sc); CHECK(!sc.spec.on);       // a scene without: off
    // geometry: 1120 / 40 = 28 px slots, gap 5, bars 23, centred (the leftover gap split)
    struct spgeom g;
    parse_scene("spectrum 720 600 1120 210 40 9ccaff", &sc); spec_geom(&sc.spec, &g);
    CHECK(g.slot == 28 && g.bw == 23 && g.x0 == 722 && g.top == 210 - SP_PK - SP_GAP);
    CHECK(g.x0 + 39 * g.slot + g.bw <= 720 + 1120 && g.x0 >= 720);
    parse_scene("spectrum 0 0 100 50 32 9ccaff", &sc); spec_geom(&sc.spec, &g);     // 3 px slots: 1 px gap, 2 px bars
    CHECK(g.slot == 3 && g.bw == 2 && g.x0 + 31 * 3 + 2 <= 100);
    // levels: up at once, down by h per 700 ms, clamped at the target; peaks held 500 ms then falling slower
    static struct spdyn d; i32 tg[SP_MAX] = { 0 };
    spec_reset(&d, 4, 200);
    tg[0] = 200; tg[1] = 100; tg[2] = 300; tg[3] = -5;
    spec_step(&d, tg, 40);
    CHECK(d.lvl[0] == 200 << 8 && d.lvl[1] == 100 << 8 && d.lvl[2] == 200 << 8 && d.lvl[3] == 0 && d.pk[0] == 200 << 8);
    tg[0] = 0; tg[1] = 90;
    spec_step(&d, tg, 70);                                     // 200 * 70 / 700 = 20 px down (+-1 of the fixed point)
    CHECK(d.lvl[0] >= (179 << 8) && d.lvl[0] <= (181 << 8) && d.lvl[1] == 90 << 8);   // bar 1 stops at its target
    CHECK(d.pk[0] == 200 << 8 && d.hold[0] == 430);           // the peak held
    for (int k = 0; k < 9; k++) spec_step(&d, tg, 70);        // 700 ms in all: the bar down, the peak's hold over
    CHECK(d.lvl[0] == 0 && d.hold[0] == 0 && d.pk[0] < 200 << 8 && d.pk[0] > 150 << 8);
    i32 p = d.pk[0]; spec_step(&d, tg, 1000);                 // a late tick counts as 200 ms: 200 * 200 / 1400 ~ 28 px
    CHECK(p - d.pk[0] >= 27 << 8 && p - d.pk[0] <= 29 << 8);
    for (int k = 0; k < 20; k++) spec_step(&d, tg, 200);
    CHECK(d.pk[0] == 0 && d.pk[1] == 90 << 8);                // never under the bar
    // the fake levels: within 0..h, louder low bars on average, moving
    i32 lo = 0, hi = 0, mn = 1 << 30, mx = -1, same = 0;
    for (u32 t = 0; t < 20000; t += 40) for (u32 i = 0; i < 40; i++) {
        i32 v = spec_fake(t, i, 40, 204);
        if (v < mn) mn = v;
        if (v > mx) mx = v;
        if (i < 10) lo += v; else if (i >= 30) hi += v;
        if (t && v == spec_fake(t - 40, i, 40, 204)) same++;
    }
    CHECK(mn >= 0 && mx <= 204 && mx > 150 && lo > hi * 2 && same < 3000);
    CHECK(spec_fake(12345, 7, 40, 204) == spec_fake(12345, 7, 40, 204));
    // (1.5.21) the fake pattern at 24..48 bars (styles 1..3 now take 48): within 0..h, every bar moving, the same
    // shape across the box whatever the count (bar i of 24 ~ bar 2i of 48 on average), smooth from bar to bar
    {
        u32 ok = 1; i32 a24[24] = { 0 }, a48[48] = { 0 };
        for (u32 n = 24; n <= 48; n++) {
            i32 avg[48] = { 0 };
            for (u32 t = 0; t < 10240; t += 40) for (u32 i = 0; i < n; i++) {
                i32 v = spec_fake(t, i, n, 234);
                ok &= v >= 0 && v <= 234;
                avg[i] += v;
                if (n == 24) a24[i] += v;
                if (n == 48) a48[i] += v;
            }
            for (u32 i = 0; i < n; i++) ok &= avg[i] / 256 > 10;          // no dead bar
            for (u32 i = 1; i < n; i++) { i32 dd = avg[i] / 256 - avg[i - 1] / 256; ok &= dd > -30 && dd < 30; }   // no jump
            ok &= avg[0] > avg[n - 1] * 2;                                // the tilt
        }
        CHECK(ok);
        for (u32 i = 0; i < 24; i++) { i32 dd = a24[i] / 256 - a48[2 * i] / 256; ok &= dd > -15 && dd < 15; }
        CHECK(ok);
    }
    u32 pm[8] = { 3, 0, 0, 0, 0, 0, 0, 0 }; CHECK(sp_bits(pm) == 1);           // nothing over 10 ms: the longest
    pm[6] = 9; CHECK(sp_bits(pm) == 1u << 6);
    pm[2] = 10; pm[6] = 120; CHECK(sp_bits(pm) == (1u << 2 | 1u << 6));
    int rc[4];
    CHECK(rect_clip(rc, 80, 836, 1760, 10) && rc[0] == 80 && rc[1] == 836 && rc[2] == 1840 && rc[3] == 846);
    CHECK(rect_clip(rc, -10, 1070, 2000, 40) && rc[0] == 0 && rc[2] == 1920 && rc[3] == 1080);
    CHECK(!rect_clip(rc, 1920, 0, 10, 10) && !rect_clip(rc, 0, 0, 0, 10) && !rect_clip(rc, 0, -20, 10, 10));
    // the styles (1.5.16): the 8th field, the segmented geometry, whole segments, the peak line, its slower fall
    parse_scene("spectrum 0 430 1920 650 16 60ffffff 1", &sc); CHECK(sc.spec.on && sc.spec.style == 1 && sc.spec.n == 16);
    parse_scene("spectrum 0 430 1920 650 16 60ffffff", &sc); CHECK(sc.spec.on && sc.spec.style == 0);   // absent: 0
    parse_scene("spectrum 0 430 1920 650 16 60ffffff 2", &sc); CHECK(sc.spec.on && sc.spec.style == 2);
    parse_scene("spectrum 0 430 1920 650 16 60ffffff 4", &sc); CHECK(!sc.spec.on);   // unknown style: not drawn
    parse_scene("spectrum 0 430 1920 650 16 60ffffff x", &sc); CHECK(!sc.spec.on);
    parse_scene("spectrum 0 430 1920 650 25 60ffffff 1", &sc); CHECK(sc.spec.on);    // style 1: bars 4..48 (1.5.21)
    parse_scene("spectrum 0 430 1920 650 49 60ffffff 1", &sc); CHECK(!sc.spec.on);
    parse_scene("spectrum 0 430 1920 650 40 60ffffff 0", &sc); CHECK(sc.spec.on);    // (style 0: up to 48)
    parse_scene("spectrum 0 430 100 650 16 60ffffff 1", &sc); CHECK(!sc.spec.on);    // slots under 8 px
    parse_scene("spectrum 0 430 1920 31 16 60ffffff 1", &sc); CHECK(!sc.spec.on);    // under 32 px high
    parse_scene("spectrum 0 430 1920 650 16 60ffffff 1", &sc); spec_geom(&sc.spec, &g);
    // (1.5.20: the mock-up's thick segments: pitch h / 14 in 8..20, gap pitch / 4 >= 2, slots' gap 3/20 in 2..12)
    CHECK(g.slot == 120 && g.bw == 108 && g.x0 == 6 && g.pitch == 20 && g.seg == 15 && g.sgap == 5 && g.rows == 32 && g.top == 620);
    CHECK(g.x0 + 15 * g.slot + g.bw <= 1920 && g.rows * g.pitch - g.sgap <= 650 && g.pkh == 4 && g.base == 1080);
    CHECK(seg_rows(&g, 0) == 0 && seg_rows(&g, 9) == 0 && seg_rows(&g, 10) == 1 && seg_rows(&g, 620) == 31 && seg_rows(&g, -3) == 0);
    CHECK(seg_bar_h(&g, 0) == 0 && seg_bar_h(&g, 1) == 15 && seg_bar_h(&g, 31) == 615);   // the last segment ends at the bottom
    CHECK(seg_peak_up(&g, 3) == 75 && seg_peak_up(&g, 31) == 635 && seg_peak_up(&g, 31) <= 650);   // row 3: 60..75 up
    CHECK(seg_peak_up(&g, 3) - g.seg == 3 * g.pitch);                                  // a segment's own row
    parse_scene("spectrum 0 0 400 32 4 ffffffff 2", &sc); spec_geom(&sc.spec, &g);    // the smallest: 8 px pitch
    CHECK(g.pitch == 8 && g.seg == 6 && g.sgap == 2 && g.rows == 4 && g.top == 24 && g.bw == 88);
    parse_scene("spectrum 0 0 1920 1080 4 ffffffff 1", &sc); spec_geom(&sc.spec, &g);  // wide: gap at most 12 px, pitch 20
    CHECK(g.slot == 480 && g.bw == 468 && g.pitch == 20 && g.seg == 15);
    spec_reset_style(&d, 2, 640, 1); tg[0] = 640; tg[1] = 0;
    spec_step(&d, tg, 40); tg[0] = 0;
    for (int k = 0; k < 19; k++) spec_step(&d, tg, 40);                                 // 760 ms: still held
    CHECK(d.pk[0] == 640 << 8);
    for (int k = 0; k < 2; k++) spec_step(&d, tg, 40);
    CHECK(d.pk[0] < 640 << 8 && d.pk[0] > 610 << 8);                                    // then slowly: 640 / 2.5 s
    spec_reset_style(&d, 2, 640, 0); CHECK(d.hold_ms == SP_HOLD_MS && d.pfall_ms == SP_PFALL_MS);
    // style cycles (0 1 2 1 0 ... as a key would cycle them): widgets made once (96, + 96 the lower set at the first
    // style 1 or 3; 1.5.21), templates freed before made
    {
        static const u32 cyc[] = { 0, 1, 2, 1, 0, 2, 3, 1, 1, 0, 3, 1, 2, 0 };
        u32 widgets = 2 * SP_MAX, made = 0, alive = 0, ok = 1;
        for (u32 c = 0; c < sizeof(cyc) / sizeof(cyc[0]); c++) {
            u32 nw = sp_need_widgets(cyc[c], made);
            widgets += nw; if (nw) made = 1;
            alive = 0; alive += sp_need_tpls(cyc[c]);                 // the old ones freed, then these made
            ok &= alive == (cyc[c] == 1 ? 3u : cyc[c] == 3 ? 4u : 2u);
        }
        CHECK(ok && widgets == 4 * SP_MAX && made && sp_need_widgets(1, 1) == 0 && sp_need_widgets(3, 1) == 0);
        CHECK(sp_need_widgets(2, 0) == 0 && sp_need_widgets(0, 0) == 0 && sp_need_widgets(3, 0) == SP_ICONS);
    }
    // (1.5.20) a new colour per track: 30 colours (and style changes between), templates swapped, none leaked, none
    // freed while in use; a failed set leaves the old one
    {
        static struct scene s2; struct sptpls cur = { { 0 } }, nt; u32 made = 0, ok = 1, next = 1;
        tl_live = 0;
        parse_scene("spectrum 80 560 1760 260 22 9ccaff 3", &s2); struct sc_spec o = s2.spec, n = o;
        CHECK(sp_change(&o, &n) == SPC_SAME); o.on = 0; CHECK(sp_change(&o, &n) == SPC_GEOM); o.on = 1;
        n.col = 0xff112233u; CHECK(sp_change(&o, &n) == SPC_COLOUR); n.style = 2; CHECK(sp_change(&o, &n) == SPC_GEOM);
        for (u32 c = 0; c < 30; c++) {
            u32 st = c == 10 ? 2 : c == 20 ? 0 : c < 10 ? 3 : c < 20 ? 2 : 0, need = sp_need_tpls(st);
            for (u32 k = 0; k < 4; k++) { nt.t[k] = k < need ? next++ : 0; if (nt.t[k]) { made++; tl_live++; } }
            u32 keep[4]; memcpy(keep, nt.t, sizeof keep);
            ok &= sp_swap(&cur, &nt, need, &made, tl_free) == 0;
            ok &= made == need && tl_live == need && !memcmp(cur.t, keep, sizeof keep);
        }
        CHECK(ok);
        nt.t[0] = next++; nt.t[1] = 0; made++; tl_live++;                    // a template not made: the old set kept
        struct sptpls was = cur;
        CHECK(sp_swap(&cur, &nt, 2, &made, tl_free) == -1 && !memcmp(&was, &cur, sizeof cur) && made == 2 && tl_live == 2);
    }
    // the real levels (1.5.13): the datagram, the sequence, idle, bands to bars
    static const u8 dg[] = { 'O', 'M', 'S', 'P', 0, 0, 1, 2, 4, 1, 255, 128, 0, 64 };
    struct spframe f;
    CHECK(sp_parse(dg, sizeof(dg), &f) == 0 && f.seq == 0x102 && f.n == 4 && f.flags == 1 && f.lv[0] == 255 && f.lv[3] == 64);
    CHECK(sp_parse(dg, sizeof(dg) - 1, &f) == -2);                 // a level missing
    u8 d2[64]; memcpy(d2, dg, sizeof(dg)); d2[sizeof(dg)] = 9;
    CHECK(sp_parse(d2, sizeof(dg) + 1, &f) == 0 && f.n == 4);      // a longer one: its tail ignored
    d2[3] = 'Q'; CHECK(sp_parse(d2, sizeof(dg), &f) == -1);       // magic
    CHECK(sp_parse(dg, 3, &f) == -1 && sp_parse(dg, 9, &f) == -2);
    memcpy(d2, dg, sizeof(dg)); d2[8] = 3; CHECK(sp_parse(d2, sizeof(dg), &f) == -2);   // bands 4..48
    d2[8] = 49; CHECK(sp_parse(d2, 64, &f) == -2);
    d2[8] = 48; memset(d2 + 10, 7, 48); CHECK(sp_parse(d2, 58, &f) == 0 && f.n == 48 && f.lv[47] == 7);
    static struct sprx r;
    CHECK(sp_idle(&r, 1, 0));                                      // nothing yet
    CHECK(sp_accept(&r, 100, 1000) && !sp_idle(&r, 1, 1000) && sp_idle(&r, 0, 1000));   // flags bit 0 clear: idle
    CHECK(sp_accept(&r, 101, 1040) && r.lost == 0);
    CHECK(sp_accept(&r, 105, 1080) && r.lost == 3);                // 102..104 lost
    CHECK(!sp_accept(&r, 103, 1090) && !sp_accept(&r, 105, 1090) && r.old == 2 && r.seq == 105);
    CHECK(!sp_idle(&r, 1, 1080 + SP_IDLE_MS) && sp_idle(&r, 1, 1081 + SP_IDLE_MS));     // 1 s without: idle
    CHECK(sp_accept(&r, 7, 1081 + SP_IDLE_MS) && r.seq == 7 && r.old == 2);             // then any seq (restart)
    r.seq = 0xfffffffeu; r.at = 5000; r.lost = 0;
    CHECK(sp_accept(&r, 0xffffffffu, 5040) && sp_accept(&r, 1, 5080) && r.lost == 1);   // the wrap (0 lost)
    CHECK(!sp_accept(&r, 0xfffffff0u, 5090));                      // before the wrap: old
    i32 tg2[SP_MAX];
    u8 lv[8] = { 255, 0, 10, 20, 0, 0, 128, 0 };
    sp_targets(lv, 8, 4, 200, tg2, 0); CHECK(tg2[0] == 200 && tg2[1] == 15 && tg2[2] == 0 && tg2[3] == 100);   // max of 2
    sp_targets(lv, 4, 8, 255, tg2, 0); CHECK(tg2[0] == 255 && tg2[1] == 255 && tg2[2] == 0 && tg2[7] == 20);  // spread
    sp_targets(lv, 8, 4, 200, tg2, 1); CHECK(tg2[0] == 0 && tg2[3] == 0);   // idle: all down
    CHECK(spec_sin(0) == 0 && spec_sin(256) == 256 && spec_sin(768) == -256 && spec_sin(1024) == 0);
}
// (1.5.22) the scene's segment pitch: 1.5.21's geometry (the reference, copied as it was) for an absent or 0 pitch
static void geom_1521(const struct sc_spec *x, struct spgeom *g)
{
    g->slot = (i32)udiv((u32)x->w, x->n);
    i32 gap = x->style ? (i32)udiv((u32)g->slot * 3, 20) : (i32)udiv((u32)g->slot, 5);
    if (gap < (x->style ? 2 : 1)) gap = x->style ? 2 : 1;
    if (x->style && gap > 12) gap = 12;
    g->bw = g->slot - gap;
    g->x0 = x->x + (x->w - g->slot * (i32)x->n + gap) / 2;
    g->top = x->h - SP_PK - SP_GAP;
    g->pitch = g->seg = g->sgap = g->rows = g->pkh = g->hg = 0;
    g->base = g->mid = x->y + x->h;
    if (!x->style) return;
    g->pitch = (i32)udiv((u32)x->h, 14);
    if (g->pitch < 8) g->pitch = 8;
    if (g->pitch > 20) g->pitch = 20;
    g->sgap = g->pitch / 4 < 2 ? 2 : g->pitch / 4;
    g->seg = g->pitch - g->sgap;
    g->pkh = g->seg < 4 ? g->seg : 4;
    i32 avail = x->h;
    if (x->style == 3) { g->hg = g->sgap + 2; g->mid = x->y + x->h / 2; g->base = g->mid - g->hg; avail = x->h / 2 - g->hg; }
    g->rows = (i32)udiv((u32)(avail + g->sgap), (u32)g->pitch);
    g->top = (g->rows - 1) * g->pitch;
}
// omenu.c sp_frame's placement without the widgets: the fake levels for ms milliseconds, every bar / peak / repainted
// rectangle (and style 3's mirror) checked inside the box, the icons never empty while shown; returns the widget calls
static u32 frames_sim(const struct sc_spec *x, u32 ms, u32 *bad)
{
    static struct spdyn d; struct spgeom g; i32 hs[SP_MAX], ps[SP_MAX], tg[SP_MAX];
    spec_geom(x, &g); spec_reset_style(&d, x->n, g.top, x->style);
    for (u32 i = 0; i < SP_MAX; i++) hs[i] = ps[i] = -1;
    i32 st = x->style, y1 = st ? g.base : x->y + x->h, mid = g.mid, mir = st == 3, ybot = x->y + x->h;
    u32 mv = 0;
    *bad |= g.top <= 0 || g.seg < 2 || g.sgap < 2 || (st && g.rows < 3);
    for (u32 t = 40; t <= ms; t += 40) {
        for (u32 i = 0; i < x->n; i++) tg[i] = spec_fake(t, i, x->n, g.top);
        spec_step(&d, tg, 40);
        i32 ry0 = y1, ry1 = x->y;
        for (u32 i = 0; i < x->n; i++) {
            i32 h = d.lvl[i] >> 8, p = d.pk[i] >> 8, a, b, c, e;
            if (st) { h = seg_rows(&g, h); p = seg_peak_shown(h, seg_rows(&g, p)); }
            if (h != hs[i]) {
                i32 bt = sp_bar_top(&g, st, y1, h);
                sp_acc(&ry0, &ry1, sp_bar_top(&g, st, y1, hs[i]), bt);
                if (h > 0) { *bad |= bt < x->y || y1 - bt <= 0 || y1 - bt > g.top + 8; if (mir) *bad |= 2 * mid - bt > ybot; }
                mv += (u32)(1 + mir); hs[i] = h;
            }
            if (p != ps[i]) {
                sp_cap_rows(&g, st, y1, ps[i], &a, &b); sp_cap_rows(&g, st, y1, p, &c, &e);
                sp_acc(&ry0, &ry1, a, b); sp_acc(&ry0, &ry1, c, e);
                if (p > 0) {
                    *bad |= c < x->y || e - c <= 0 || e > y1;
                    if (mir) { i32 f, k; sp_mirror(mid, c, e, &f, &k); *bad |= f < 2 * mid - y1 || k > ybot; }
                }
                mv += (u32)(1 + mir); ps[i] = p;
            }
        }
        if (ry0 < x->y) ry0 = x->y;
        if (ry1 > y1) ry1 = y1;
        if (ry1 > ry0 && mir) { i32 c, e; sp_mirror(mid, ry0, ry1, &c, &e); *bad |= c < mid || e > ybot; }
    }
    return mv;
}
static void test_spectrum_pitch(void)
{
    struct scene sc; struct spgeom g, r;
    char line[96];
    // an absent or 0 pitch: 1.5.21's geometry exactly, every style, height, bar count (the current server unchanged)
    {
        u32 ok = 1, n0 = 0;
        static const u32 ns[] = { 4, 7, 20, 22, 24, 40, 44, 48 };
        for (u32 st = 0; st < 4; st++) for (i32 h = 32; h <= 1080; h += 7) for (u32 k = 0; k < 8; k++) for (u32 z = 0; z < 2; z++) {
            snprintf(line, sizeof line, "spectrum 0 0 1760 %d %u 9ccaff %u%s", h, ns[k], st, z ? " 0" : "");
            parse_scene(line, &sc);
            if (!sc.spec.on) continue;
            n0++;
            memset(&g, 0x5a, sizeof g); memset(&r, 0x5a, sizeof r);
            spec_geom(&sc.spec, &g); geom_1521(&sc.spec, &r);
            ok &= sc.spec.pitch == 0 && !memcmp(&g, &r, sizeof g);
        }
        CHECK(ok && n0 > 4000);
    }
    // the clamps: 1..3 -> 4, over 20 -> 20, 0 auto, not digits / 4 digits: not drawn
    {
        static const char *pt[] = { "1", "3", "4", "8", "20", "21", "999", "0", "007" };
        static const u8 pv[] = { 4, 4, 4, 8, 20, 20, 20, 0, 7 };
        u32 ok = 1;
        for (u32 k = 0; k < 9; k++) {
            snprintf(line, sizeof line, "spectrum 80 560 1760 260 48 9ccaff 2 %s", pt[k]);
            parse_scene(line, &sc); ok &= sc.spec.on && sc.spec.pitch == pv[k] && sc.spec.style == 2;
        }
        CHECK(ok);
        parse_scene("spectrum 80 560 1760 260 48 9ccaff 2 1000", &sc); CHECK(!sc.spec.on);
        parse_scene("spectrum 80 560 1760 260 48 9ccaff 2 8x", &sc); CHECK(!sc.spec.on);
        parse_scene("spectrum 80 560 1760 260 48 9ccaff 2 -8", &sc); CHECK(!sc.spec.on);
        parse_scene("spectrum 80 560 1760 260 48 9ccaff 0 8", &sc); CHECK(sc.spec.on && sc.spec.pitch == 8);   // style 0: ignored
        spec_geom(&sc.spec, &g); CHECK(g.pitch == 0 && g.rows == 0 && g.top == 254);
        parse_scene("spectrum 80 560 1760 260 48 9ccaff 9 8", &sc); CHECK(!sc.spec.on);    // still a bad style
    }
    // the slices: the gap ~2/7 of the pitch (25..33 %), at least 2 px, the slice at least 2 px, every pitch
    {
        u32 ok = 1;
        for (u32 p = 4; p <= 20; p++) {
            snprintf(line, sizeof line, "spectrum 0 0 1920 1080 48 9ccaff 1 %u", p);
            parse_scene(line, &sc); spec_geom(&sc.spec, &g);
            ok &= g.pitch == (i32)p && g.sgap >= 2 && g.seg >= 2 && g.seg + g.sgap == g.pitch && g.pkh == (g.seg < 4 ? g.seg : 4);
            if (p >= 8) ok &= g.sgap * 4 >= g.pitch && g.sgap * 3 <= g.pitch;
        }
        CHECK(ok);
    }
    // the owner's slices on look D (1760 x 260, 48 bars): pitch 8 = 6 + 2 px, 32 rows; 9 = 6 + 3, 29; 10 = 7 + 3, 26
    parse_scene("spectrum 80 560 1760 260 48 9ccaff 2 8", &sc); spec_geom(&sc.spec, &g);
    CHECK(g.pitch == 8 && g.seg == 6 && g.sgap == 2 && g.rows == 32 && g.top == 248 && g.pkh == 4 && g.bw == 31);
    CHECK(seg_bar_h(&g, 31) == 246 && seg_peak_up(&g, 31) == 254 && seg_peak_up(&g, 31) <= 260);
    parse_scene("spectrum 80 560 1760 260 48 9ccaff 2 9", &sc); spec_geom(&sc.spec, &g); CHECK(g.seg == 6 && g.sgap == 3 && g.rows == 29);
    parse_scene("spectrum 80 560 1760 260 48 9ccaff 2 10", &sc); spec_geom(&sc.spec, &g); CHECK(g.seg == 7 && g.sgap == 3 && g.rows == 26);
    parse_scene("spectrum 80 560 1760 260 48 9ccaff 2 4", &sc); spec_geom(&sc.spec, &g); CHECK(g.seg == 2 && g.sgap == 2 && g.rows == 65 && g.pkh == 2);
    // G mirrored at pitch 8: 16 rows a half (7 at the auto 18), centre gap 2 x 4 px; C at 10: 46 rows
    parse_scene("spectrum 80 560 1760 260 48 9ccaff 3 8", &sc); spec_geom(&sc.spec, &g);
    CHECK(g.rows == 16 && g.hg == 4 && g.mid == 690 && g.base == 686 && g.top == 120);
    parse_scene("spectrum 760 340 1080 460 48 9ccaff 2 10", &sc); spec_geom(&sc.spec, &g); CHECK(g.rows == 46 && g.bw == 19);
    // a pitch too big for the box: one px less until 3 rows fit (style 1 at 32 px: 20 -> 11; style 3 at 64 px)
    parse_scene("spectrum 0 0 400 32 4 ffffffff 1 20", &sc); spec_geom(&sc.spec, &g); CHECK(g.pitch == 11 && g.rows == 3 && g.top == 22);
    parse_scene("spectrum 0 0 400 64 4 ffffffff 3 20", &sc); spec_geom(&sc.spec, &g); CHECK(g.rows == 3 && g.pitch < 20);
    // style 3, odd and even box heights and rows a half, every pitch: the upper top peak row inside the box's top, its
    // mirror inside the bottom, the centre gap kept; rows odd and even both met
    {
        u32 ok = 1, odd = 0, even = 0;
        for (i32 h = 64; h <= 420; h++) for (u32 p = 4; p <= 20; p++) {
            snprintf(line, sizeof line, "spectrum 100 101 400 %d 8 9ccaff 3 %u", h, p);
            parse_scene(line, &sc); spec_geom(&sc.spec, &g);
            i32 a, b, c, e, up = g.base - seg_peak_up(&g, g.rows - 1);
            sp_cap_rows(&g, 3, g.base, g.rows - 1, &a, &b); sp_mirror(g.mid, a, b, &c, &e);
            ok &= sc.spec.on && g.rows >= 3 && up >= 101 && 2 * g.mid - up <= 101 + h && a >= 101 && e <= 101 + h;
            ok &= g.base == g.mid - g.hg && g.hg >= g.sgap + 2 && g.top == (g.rows - 1) * g.pitch;
            ok &= sp_bar_top(&g, 3, g.base, seg_rows(&g, g.top)) >= 101;   // the highest bar
            if (g.rows & 1) odd++; else even++;
        }
        CHECK(ok && odd > 100 && even > 100);
    }
    // the frames at pitch 4 (and 8, 20) with 48 bars, styles 1..3, D / G and the smallest boxes: every bar, peak and
    // repainted row inside the box, no empty icon shown; finer rows: more widget calls (what the TV measures)
    {
        u32 bad = 0;
        static const char *bx[] = { "80 560 1760 260", "0 0 384 64", "0 1016 384 64", "760 340 1080 460" };
        u32 m4 = 0, m20 = 0;
        for (u32 b = 0; b < 4; b++) for (u32 st = 1; st < 4; st++) for (u32 p = 4; p <= 20; p += 4) {
            snprintf(line, sizeof line, "spectrum %s 48 9ccaff %u %u", bx[b], st, p);
            parse_scene(line, &sc); bad |= !sc.spec.on;
            u32 mv = frames_sim(&sc.spec, 6000, &bad);
            if (b == 0 && st == 3 && p == 4) m4 = mv;
            if (b == 0 && st == 3 && p == 20) m20 = mv;
        }
        CHECK(!bad && m4 > m20);
        parse_scene("spectrum 80 560 1760 260 48 9ccaff 3", &sc); frames_sim(&sc.spec, 6000, &bad); CHECK(!bad);
    }
    // a new pitch is a new geometry (the striped templates made again); the same: nothing
    {
        struct scene s2;
        parse_scene("spectrum 80 560 1760 260 48 9ccaff 2 8", &sc); parse_scene("spectrum 80 560 1760 260 48 9ccaff 2 10", &s2);
        CHECK(sp_change(&sc.spec, &s2.spec) == SPC_GEOM && sp_change(&sc.spec, &sc.spec) == SPC_SAME);
        parse_scene("spectrum 80 560 1760 260 48 9ccaff 2", &s2); CHECK(sp_change(&sc.spec, &s2.spec) == SPC_GEOM);
        parse_scene("spectrum 80 560 1760 260 48 112233 2 8", &s2); CHECK(sp_change(&sc.spec, &s2.spec) == SPC_COLOUR);
    }
}
// the Emby tile (emby.conf): the option, fav_wanted beside tile_wanted, the page's source (route, "tv on", scene.txt's
// source, Setup's resume), the icon file
static void test_emby(void)
{
    char u[96];
    CHECK(parse_embyconf("EMBY=http://nas:8096/emby/Oppo/Patch\n", u, sizeof(u)) && !strcmp(u, "http://nas:8096/emby/Oppo/Patch"));
    CHECK(parse_embyconf("# Emby.Oppo\r\nEMBY=http://192.0.2.7:8096/emby/Oppo/Patch  \r\n", u, sizeof(u)) && !strcmp(u, "http://192.0.2.7:8096/emby/Oppo/Patch"));
    CHECK(parse_embyconf("EMBY=http://[fd00::1]:8096\n", u, sizeof(u)));
    CHECK(!parse_embyconf("", u, sizeof(u)) && u[0] == 0);                     // an empty emby.conf: no URL
    CHECK(!parse_embyconf("EMBY=\n", u, sizeof(u)) && u[0] == 0);
    CHECK(!parse_embyconf("EMBY=nas:8096\n", u, sizeof(u)) && u[0] == 0);      // not http://
    CHECK(!parse_embyconf("EMBY=https://nas:8096\n", u, sizeof(u)));            // (the player's curl: http only)
    CHECK(!parse_embyconf("EMBY=http://\n", u, sizeof(u)) && !parse_embyconf("EMBY=http:///emby\n", u, sizeof(u)));
    CHECK(!parse_embyconf("EMBY=http://nas :8096\n", u, sizeof(u)) && u[0] == 0);   // a space inside
    CHECK(!parse_embyconf("SERVER=http://nas:8096\n", u, sizeof(u)));          // server.conf's key is not the option
    CHECK(parse_embyconf("EMBY=http://old\nEMBY=http://new:8096\n", u, sizeof(u)) && !strcmp(u, "http://new:8096"));   // the last line
    // fav_wanted: the file and a usable URL, whatever menu.conf and tile.off say; tile_wanted unchanged by it
    CHECK(fav_wanted(1, 1) && !fav_wanted(1, 0) && !fav_wanted(0, 0) && !fav_wanted(0, 1));
    struct mconf c;
    static const char *const apps[] = { "app=music\n", "app=dac\n", "app=emby\n", "" };
    for (int a = 0; a < 4; a++) for (int off = 0; off < 2; off++) for (int there = 0; there < 2; there++) {
        parse_menuconf(apps[a], &c);
        int ok = parse_embyconf(there ? "EMBY=http://nas:8096/emby/Oppo/Patch\n" : "", u, sizeof(u));
        CHECK(tile_wanted(&c, off) == (a == 0 && !off));                       // tile 8: app=music, no tile.off
        CHECK(fav_wanted(there, ok) == there);                                 // the Emby tile: emby.conf only
    }
    // the route: Emby never switches the input (UDP-205 or UDP-203, on the USB input or not); OPPO Music as before
    for (int m = 0; m < 2; m++) for (int usb = 0; usb < 2; usb++) for (int is205 = 0; is205 < 2; is205++) {
        CHECK(src_route(SRC_EMBY, m, usb, is205) == TR_NONE);
        CHECK(src_route(SRC_MUSIC, m, usb, is205) == tile_route(m, usb, is205));
    }
    // "tv on": OPPO Music's request as before 1.7 (the helper's tests unchanged), " emby" after the language for Emby
    char a[12];
    tv_on_arg(a, 1, SRC_MUSIC); CHECK(!strcmp(a, "fr"));
    tv_on_arg(a, 0, SRC_MUSIC); CHECK(!strcmp(a, "en"));
    tv_on_arg(a, 1, SRC_EMBY); CHECK(!strcmp(a, "fr emby"));
    tv_on_arg(a, 0, SRC_EMBY); CHECK(!strcmp(a, "en emby"));
    // scene.txt's source: no "src" line = OPPO Music (its scenes as they are); "src emby" only for the Emby page
    CHECK(scene_src_ok("scene s1-0001\ntxt 0 ...\n", SRC_MUSIC) && !scene_src_ok("scene s1-0001\n", SRC_EMBY));
    CHECK(scene_src_ok("src emby\nscene e-1\n", SRC_EMBY) && !scene_src_ok("src emby\nscene e-1\n", SRC_MUSIC));
    CHECK(scene_src_ok("src emby", SRC_EMBY) && scene_src_ok("src emby\r\n", SRC_EMBY));
    CHECK(!scene_src_ok("src embyx\n", SRC_EMBY) && scene_src_ok("src music\n", SRC_MUSIC) && !scene_src_ok("src other\n", SRC_EMBY));
    CHECK(scene_src_ok("", SRC_MUSIC) && !scene_src_ok("", SRC_EMBY));    // no file yet: nothing of Emby's
    struct scene *sc = malloc(sizeof(*sc));                                // the "src" line is not a scene line
    parse_scene("src emby\nscene e-7\nfocus x\n", sc); CHECK(!strcmp(sc->seq, "e-7") && !strcmp(sc->focus, "x"));
    free(sc);
    // Setup's resume: OPPO Music's paths only with app=music (as before); the Emby tile's OK whatever the app
    for (int m = 0; m < 2; m++) for (u32 w = 0; w < 2; w++) for (u32 r = 0; r < 2; r++) for (int usb = 0; usb < 2; usb++) {
        CHECK(page_due(m, SRC_MUSIC, w, r, usb) == (m && (w || r || usb)));
        CHECK(page_due(m, SRC_EMBY, w, r, usb) == ((m && (w || r || usb)) || w));
    }
    CHECK(!page_due(0, SRC_EMBY, 0, 1, 1));                                // Emby-only: no reopen, no USB input page
    // fav_install's checks: all pass -> 0 (then it writes); any one off -> its error, before any write (Favourites
    // left as OPPO made it)
    struct favw g = { 0x10458, 0x3c6, 0x7000, 0x10458, 0xa02a69, 0x10d3c, 0x7100, 0x6448f4, 0x7000,
                      0x10d5c, 0x7200, 0x64cab4, 0x7000, 0x9000, 0x9100, 0x1042c, 1 }, f;
    CHECK(fav_check(&g) == 0);
    f = g; f.num = 0; CHECK(fav_check(&f) == -31);
    f = g; f.type = 0x3c4; CHECK(fav_check(&f) == -31);
    f = g; f.on = 0; CHECK(fav_check(&f) == -31);
    f = g; f.col6 = 0x1045c; CHECK(fav_check(&f) == -32);                   // column 6 not Favourites' tile
    f = g; f.proc = 0x12345679; CHECK(fav_check(&f) == -32);                // its proc wrapped by someone else
    f = g; f.iproc = 0x64cab4; CHECK(fav_check(&f) == -33);
    f = g; f.ipar = 0x7001; CHECK(fav_check(&f) == -33);                    // the icon not under the tile
    f = g; f.oi = 0; CHECK(fav_check(&f) == -33);
    f = g; f.tproc = 0x6448f4; CHECK(fav_check(&f) == -34);
    f = g; f.tpar = 0; CHECK(fav_check(&f) == -34);
    f = g; f.slot = 0; CHECK(fav_check(&f) == -35);
    f = g; f.net = 0; CHECK(fav_check(&f) == -35);                          // no fallback icon
    f = g; f.frame = 0; CHECK(fav_check(&f) == -35);
    f = g; f.setup_ok = 0; CHECK(fav_check(&f) == -37);
    // tile-emby.png as mkicon.py writes it (the committed file): a 66 x 66 RGBA PNG as tile.png
    static u8 b[20480];
    i32 n = readbin("../AutoScript/oppo-dac71/tile-emby.png", b, sizeof(b));
    CHECK(n > 45 && png_ok(b, (u32)n, 66, 66) && (u32)n <= sizeof(b));
}

// Back to the Emby page after a film (fw_step): one tick at a time, as the timer sees the app on top
struct fwrun { u32 st, n, msgs, end; };
static void fw_tick(struct fwrun *r, u32 top, int sel, int busy)
{
    struct fwact a = fw_step(r->st, ++r->n, top, sel, busy);
    if (a.state != r->st) { r->st = a.state; r->n = 0; }
    if (a.msg) { CHECK(a.msg == FWM_ACT); r->msgs++; }
    if (a.end) r->end = a.end;
}
static void fw_ticks(struct fwrun *r, u32 k, u32 top, int sel, int busy) { while (k--) fw_tick(r, top, sel, busy); }
static void test_fw(void)
{
    struct fwrun r;
    // the 1st try on the UDP-205 (08/12): apps on top OMUSIC > mediac > playback (the input word 5 all along, no
    // longer looked at), ~25 s of film, STOP: the Home menu on the Emby tile -> one OK after FW_SETTLE ticks
    r = (struct fwrun){ FW_OPEN, 0, 0, 0 };
    fw_ticks(&r, 50, FWT_PAGE, 1, 0); CHECK(r.st == FW_OPEN && !r.msgs);      // browsing: no time limit
    fw_ticks(&r, 2, FWT_OTHER, 1, 0); CHECK(r.st == FW_LEFT);                 // OMUSIC paused, still on top a moment
    fw_ticks(&r, 8, FWT_HOME, 1, 0); CHECK(r.st == FW_LEFT && !r.end);        // the DLNA start's Home menu (2 s)
    fw_tick(&r, FWT_PB, 1, 0); CHECK(r.st == FW_PLAYING && !r.end);
    fw_ticks(&r, 100, FWT_PB, 1, 0); CHECK(r.st == FW_PLAYING && !r.end);     // 25 s, then more: was end 4 at 10 s
    fw_ticks(&r, 20000, FWT_PB, 1, 0); CHECK(r.st == FW_PLAYING && !r.msgs);  // a film's length: no limit
    fw_ticks(&r, 30, FWT_OTHER, 1, 0); CHECK(r.st == FW_PLAYING);            // Setup / the saver over the film
    fw_ticks(&r, 4, FWT_PB, 1, 0);
    fw_ticks(&r, FW_SETTLE, FWT_HOME, 1, 0); CHECK(r.st == FW_BACK && !r.msgs);   // the tick that saw it, + FW_SETTLE
    fw_tick(&r, FWT_HOME, 1, 0); CHECK(r.st == FW_IDLE && r.msgs == 1 && r.end == FWE_ASKED);
    fw_ticks(&r, 10, FWT_HOME, 1, 0); CHECK(r.msgs == 1);                     // once
    // Setup's page: "playback" straight after the page
    r = (struct fwrun){ FW_OPEN, 0, 0, 0 };
    fw_tick(&r, FWT_PB, 1, 0); CHECK(r.st == FW_PLAYING);
    fw_ticks(&r, FW_SETTLE + 1, FWT_HOME, 1, 0); CHECK(r.msgs == 1);
    // the plugin's start slower: "playback" up to FW_GRACE after the page left (Home on top meanwhile)
    r = (struct fwrun){ FW_OPEN, 0, 0, 0 };
    fw_ticks(&r, FW_GRACE - 1, FWT_HOME, 1, 0); CHECK(r.st == FW_LEFT);
    fw_tick(&r, FWT_PB, 1, 0); CHECK(r.st == FW_PLAYING && !r.end);
    // RETURN / HOME / the server's exit: the Home menu and no playback within FW_GRACE: over, nothing asked
    r = (struct fwrun){ FW_OPEN, 0, 0, 0 };
    fw_ticks(&r, FW_GRACE, FWT_HOME, 1, 0); CHECK(r.st == FW_LEFT);
    fw_tick(&r, FWT_HOME, 1, 0); CHECK(r.st == FW_IDLE && r.end == FWE_HOME);
    fw_ticks(&r, 100, FWT_PB, 1, 0); fw_ticks(&r, 10, FWT_HOME, 1, 0); CHECK(!r.msgs);   // a later playback: not ours
    // another app after the page (the saver over it): over; the page back before the end: open again
    r = (struct fwrun){ FW_OPEN, 0, 0, 0 };
    fw_ticks(&r, FW_GRACE + 1, FWT_OTHER, 1, 0); CHECK(r.st == FW_IDLE && r.end == FWE_OTHER);
    r = (struct fwrun){ FW_OPEN, 0, 0, 0 };
    fw_ticks(&r, 3, FWT_OTHER, 1, 0); fw_tick(&r, FWT_PAGE, 1, 0); CHECK(r.st == FW_OPEN);
    // the Home menu back, but the user already moved off the Emby tile: nothing
    r = (struct fwrun){ FW_PLAYING, 0, 0, 0 };
    fw_ticks(&r, FW_SETTLE + 1, FWT_HOME, 0, 0); CHECK(r.st == FW_IDLE && r.end == FWE_MOVED && !r.msgs);
    // Home's animation: waits, then the OK; never ending: given up after FW_BUSY
    r = (struct fwrun){ FW_PLAYING, 0, 0, 0 };
    fw_ticks(&r, FW_SETTLE + 5, FWT_HOME, 1, 1); CHECK(r.st == FW_BACK && !r.msgs);
    fw_tick(&r, FWT_HOME, 1, 0); CHECK(r.msgs == 1);
    r = (struct fwrun){ FW_PLAYING, 0, 0, 0 };
    fw_ticks(&r, FW_SETTLE + FW_BUSY + 1, FWT_HOME, 1, 1); CHECK(r.st == FW_IDLE && r.end == FWE_BUSY && !r.msgs);
    // the Home menu a moment, then another playback (the next file) or Setup: back to the film / over
    r = (struct fwrun){ FW_PLAYING, 0, 0, 0 };
    fw_tick(&r, FWT_HOME, 1, 0); fw_tick(&r, FWT_PB, 1, 0); CHECK(r.st == FW_PLAYING && !r.msgs);
    fw_tick(&r, FWT_HOME, 1, 0); fw_tick(&r, FWT_OTHER, 1, 0); CHECK(r.st == FW_IDLE && r.end == FWE_OTHER && !r.msgs);
    // FWT_PAGE during the film (Setup's tv_on before its resume closes it): still the film; on the Home menu back:
    // over (the page opened again by the user arms the watch anew through fw_req, not through fw_step)
    r = (struct fwrun){ FW_PLAYING, 0, 0, 0 };
    fw_tick(&r, FWT_PAGE, 1, 0); CHECK(r.st == FW_PLAYING);
    fw_tick(&r, FWT_HOME, 1, 0); fw_tick(&r, FWT_PAGE, 1, 0); CHECK(r.st == FW_IDLE && r.end == FWE_OTHER && !r.msgs);
    // idle stays idle, whatever is on top; an unknown state is reset
    r = (struct fwrun){ FW_IDLE, 0, 0, 0 };
    fw_ticks(&r, 5, FWT_PB, 1, 0); fw_ticks(&r, 5, FWT_HOME, 1, 0); CHECK(r.st == FW_IDLE && !r.msgs && !r.end);
    CHECK(fw_step(9, 1, FWT_HOME, 1, 0).state == FW_IDLE && !fw_step(9, 1, FWT_HOME, 1, 0).msg);
    // a transition's record: the AM's active id and stack (from its top), as the 1st try's end: playback over mediac
    // over OMUSIC
    static u8 am[0x600];
    memset(am, 0, sizeof(am));
    u32 v = 6; memcpy(am + 0x120, &v, 4);                      // playback on top
    v = 2; memcpy(am + 0x5f8, &v, 4);                          // depth 2: OMUSIC (19), then mediac (18) pushed
    v = 19; memcpy(am + 0x554, &v, 4); v = 18; memcpy(am + 0x558, &v, 4);
    struct fwrec t;
    fw_rec_fill(&t, am, 31000, FW_LEFT, FW_PLAYING, 0, 5);
    CHECK(t.ms == 31000 && t.ft == 0x23 && !t.end && t.top == 6 && t.src == 5);
    CHECK(t.stk[0] == 18 && t.stk[1] == 19 && t.stk[2] == 0xff && t.stk[3] == 0xff);
    v = 99; memcpy(am + 0x5f8, &v, 4); v = 0x40; memcpy(am + 0x120, &v, 4);   // garbage: none
    fw_rec_fill(&t, am, 0, FW_BACK, FW_IDLE, FWE_MOVED, 0x1234);
    CHECK(t.ft == 0x40 && t.end == FWE_MOVED && t.top == 0xff && t.src == 0xff && t.stk[0] == 0xff);
}

int main(void)
{
    test_strings(); test_status(); test_values(); test_files(); test_conf(); test_refresh(); test_tile_route(); test_mode(); test_tile(); test_input(); test_tv(); test_tvcache(); test_omapp(); test_omhost(); test_np(); test_bootmsg(); test_spectrum(); test_spectrum_pitch(); test_emby(); test_fw();
    printf("host tests: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
