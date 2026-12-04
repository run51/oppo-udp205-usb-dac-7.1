// OPPO Music menu: the parts that do not touch the player program (files, texts, the mode decision). Included by
// omenu.c (the player) and by test_host.c (built and run on the PC). The includer defines u8/u16/u32/i32 and
// sys_open / sys_read / sys_write / sys_close / sys_rename / sys_unlink / sys_access / sys_mkdir / sys_sync.

#define O_RD 0
#define O_WRCT 01101            /* O_WRONLY | O_CREAT | O_TRUNC (ARM and x86 Linux alike) */

// ---- the page's rows --------------------------------------------------------------------------------------------
#define NOPT 10
enum { R_MCH, R_VID, R_BOOT, R_UPD, R_UPDNOW, R_RESTART, R_VER, R_DAC, R_SRV, R_TV };
enum { K_TOGGLE, K_ACTION, K_INFO };
static const u8 KIND[NOPT] = { K_TOGGLE, K_TOGGLE, K_TOGGLE, K_TOGGLE, K_ACTION, K_ACTION, K_INFO, K_INFO, K_INFO,
                               K_ACTION };
// toggles: the flag file that switches the row off (0 = on / auto); actions and toggles: the request for the helper
// (R_TV, "Now Playing", opens the TV page instead). R_BOOT (patch 1.5.1): the boot message, from the next start on
static const char *const FLAG[NOPT] = { "mch.off", "vidinfo.off", "bootmsg.off", "update.off", 0, 0, 0, 0, 0, 0 };
static const char *const VERB[NOPT] = { "mch", "vidinfo", 0, 0, "update", "restart", 0, 0, 0, 0 };
static u32 nvals(int i) { return KIND[i] == K_TOGGLE ? 2 : 1; }   // entries in the row's option list
// the rows the page has: "Now Playing" first when OPPO USB Music installed the patch (app=music); the update rows
// and the server only when the patch has a server to update from (server.conf); map[k] = the row shown on line k of
// the page; returns the number of lines (at most 9: more than the page's 7 visible, hlt_row scrolls it)
static u32 page_rows(int has_server, int music, u8 *map)
{
    u32 n = 0;
    if (music) map[n++] = R_TV;
    for (int i = 0; i < R_TV; i++) {
        if (i == R_VID) continue;               // vidinfo is automatic (ours starts only when no other one serves the
                                                // port): nothing for the owner to set, so no row (vidinfo.off still works)
        if (!has_server && (i == R_UPD || i == R_UPDNOW || i == R_SRV)) continue;
        map[n++] = (u8)i;
    }
    return n;
}

// ---- small string helpers ----------------------------------------------------------------------------------------
static u32 slen(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static u32 wlen(const u16 *s) { u32 n = 0; while (s[n]) n++; return n; }
static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (u8)*a - (u8)*b; }
static int spre(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
// dst = a + "/" + b (n bytes with the zero); 0, or -1 when it does not fit
static int pjoin(char *dst, u32 n, const char *a, const char *b)
{
    u32 la = slen(a), lb = slen(b);
    if (la + 1 + lb + 1 > n) return -1;
    for (u32 i = 0; i < la; i++) dst[i] = a[i];
    dst[la] = '/';
    for (u32 i = 0; i <= lb; i++) dst[la + 1 + i] = b[i];
    return 0;
}
// append a UTF-16 string / printable ASCII (anything else becomes '?') to a UTF-16 buffer of n units
static void wcat(u16 *d, u32 n, const u16 *s)
{
    u32 k = wlen(d);
    while (s && *s && k + 1 < n) d[k++] = *s++;
    d[k] = 0;
}
static void acat(u16 *d, u32 n, const char *s)
{
    u32 k = wlen(d);
    while (s && *s && k + 1 < n) { u8 c = (u8)*s++; d[k++] = c >= 0x20 && c < 0x7f ? c : '?'; }
    d[k] = 0;
}

// ---- files ----------------------------------------------------------------------------------------------------------
static u32 readfile(const char *path, char *buf, u32 n)   // whole file (up to n - 1 bytes), zero-terminated
{
    i32 fd = sys_open(path, O_RD, 0), r;
    u32 k = 0;
    if (fd >= 0) {
        while (k < n - 1 && (r = sys_read(fd, buf + k, n - 1 - k)) > 0) k += (u32)r;
        sys_close(fd);
    }
    buf[k] = 0;
    return k;
}
// the value of "key=..." on a line of its own (the last such line), printable ASCII, at most n - 1 characters
static int kv(const char *buf, const char *key, char *out, u32 n)
{
    int found = 0;
    u32 kl = slen(key);
    for (const char *s = buf; *s; ) {
        const char *e = s;
        while (*e && *e != '\n') e++;
        if ((u32)(e - s) > kl && spre(s, key) && s[kl] == '=') {
            u32 k = 0;
            for (const char *p = s + kl + 1; p < e && k + 1 < n; p++) if ((u8)*p >= 0x20 && (u8)*p < 0x7f) out[k++] = *p;
            out[k] = 0;
            found = 1;
        }
        s = *e ? e + 1 : e;
    }
    if (!found && n) out[0] = 0;
    return found;
}
static u32 atou(const char *s) { u32 v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (u32)(*s++ - '0'); return v; }

// ---- what the page shows ------------------------------------------------------------------------------------------
struct ostate {
    u8 cur[NOPT];                 // toggles: 0 on / auto, 1 off (its flag file is there)
    u32 seq;                      // last request written
    u32 pend[NOPT];               // a row's request not handled yet (its seq), 0 = none
    u32 st_seq;                   // from menu.status: the last request the helper handled
    char mch[40], vid[16], upd[48], rst[48];
    char ver[16], srv[48], dac[16];
};
// menu.status, written by the helper (dac71.sh watch): seq=, mch=, vidinfo=, update=, restart=
static void parse_status(struct ostate *o, const char *buf)
{
    char t[16];
    o->st_seq = kv(buf, "seq", t, sizeof(t)) ? atou(t) : 0;
    kv(buf, "mch", o->mch, sizeof(o->mch));
    kv(buf, "vidinfo", o->vid, sizeof(o->vid));
    kv(buf, "update", o->upd, sizeof(o->upd));
    kv(buf, "restart", o->rst, sizeof(o->rst));
    for (int i = 0; i < NOPT; i++) if (o->pend[i] && o->st_seq >= o->pend[i]) o->pend[i] = 0;
}
// menu.conf, written by the app that installed the patch: app=music (OPPO USB Music) or app=dac (the OPPO DAC 7.1
// Windows app; also when there is no menu.conf), label=... (the category's name, printable ASCII) to override
struct mconf { int music; char label[24]; };
static void parse_menuconf(const char *buf, struct mconf *c)
{
    char v[16];
    c->music = kv(buf, "app", v, sizeof(v)) && !scmp(v, "music");
    kv(buf, "label", c->label, sizeof(c->label));
}
// server.conf: SERVER=http://host:port[/...] -> "host:port"
static void parse_server(const char *buf, char *out, u32 n)
{
    char v[96];
    out[0] = 0;
    if (!kv(buf, "SERVER", v, sizeof(v))) return;
    const char *p = v;
    if (spre(p, "http://")) p += 7;
    u32 k = 0;
    while (*p && *p != '/' && k + 1 < n) out[k++] = *p++;
    out[k] = 0;
}
static void first_line(const char *buf, char *out, u32 n)
{
    u32 k = 0;
    while (buf[k] && buf[k] != '\n' && buf[k] != '\r' && k + 1 < n) { out[k] = buf[k]; k++; }
    out[k] = 0;
}

// the value a row shows (page column) in language l; on / off are Oppo's own strings for that language
struct words { const u16 *on, *off, *req, *running, *active, *inactive, *unsup, *patch, *stopped, *other, *none,
               *uptodate, *updated, *noanswer, *failed, *done, *open; };
static int vid_dv(const struct ostate *o) { return !scmp(o->vid, "oppo-dv-mkv"); }   // vidinfo row read-only
static void value_text(const struct ostate *o, int i, const struct words *w, u16 *d, u32 n)
{
    d[0] = 0;
    switch (i) {
    case R_MCH:
        // the setting; what mchfix reports only when it differs (e.g. On, but not supported on this player)
        wcat(d, n, o->cur[i] ? w->off : w->on);
        if (o->mch[0] && scmp(o->mch, o->cur[i] ? "off" : "on")) {
            wcat(d, n, u" (");
            wcat(d, n, !scmp(o->mch, "on") ? w->active : !scmp(o->mch, "off") ? w->inactive : w->unsup);
            wcat(d, n, u")");
        }
        break;
    case R_VID:
        // what runs, kept short for the value column: ours (On), oppo-dv-mkv's (the row is read-only then: ours never
        // starts while it serves the port), none (Off, or Stopped when it is on)
        if (!o->vid[0]) wcat(d, n, o->cur[i] ? w->off : w->on);
        else if (!scmp(o->vid, "patch")) wcat(d, n, w->on);
        else if (!scmp(o->vid, "oppo-dv-mkv")) acat(d, n, "oppo-dv-mkv");
        else if (!scmp(o->vid, "stopped")) wcat(d, n, o->cur[i] ? w->off : w->stopped);
        else { wcat(d, n, w->on); wcat(d, n, u" ("); wcat(d, n, w->other); wcat(d, n, u")"); }
        break;
    case R_BOOT: case R_UPD: wcat(d, n, o->cur[i] ? w->off : w->on); break;
    case R_UPDNOW:
        if (o->pend[i]) wcat(d, n, w->req);
        else if (!scmp(o->upd, "running")) wcat(d, n, w->running);
        else if (spre(o->upd, "ok ")) { wcat(d, n, w->uptodate); acat(d, n, " ("); acat(d, n, o->upd + 3); acat(d, n, ")"); }
        else if (spre(o->upd, "new ")) { wcat(d, n, w->updated); acat(d, n, " ("); acat(d, n, o->upd + 4); acat(d, n, ")"); }
        else if (!scmp(o->upd, "unreached")) wcat(d, n, w->noanswer);
        else if (!scmp(o->upd, "failed")) wcat(d, n, w->failed);
        else acat(d, n, o->upd[0] ? o->upd : "-");
        break;
    case R_RESTART:
        if (o->pend[i]) wcat(d, n, w->req);
        else if (!scmp(o->rst, "ok")) wcat(d, n, w->done);
        else if (!scmp(o->rst, "failed")) wcat(d, n, w->failed);
        else acat(d, n, o->rst[0] ? o->rst : "-");
        break;
    case R_VER: acat(d, n, o->ver[0] ? o->ver : "?"); break;
    case R_DAC: acat(d, n, o->dac[0] ? o->dac : "?"); break;
    case R_SRV: if (o->srv[0]) acat(d, n, o->srv); else wcat(d, n, w->none); break;
    case R_TV: wcat(d, n, w->open); break;
    }
}

// ---- refreshing the page by itself ----------------------------------------------------------------------------------
// A timer ticks once a second while the page (or its preview) is on screen: with an action waiting for the helper's
// answer, every tick reads menu.status again; otherwise every 5th tick (no divide: a countdown).
#define QUIET_TICKS 5
static int any_pending(const struct ostate *o)
{
    for (int i = 0; i < NOPT; i++) if (o->pend[i]) return 1;
    return 0;
}
static int tick_due(u32 *quiet, int pending)
{
    if (pending || ++*quiet >= QUIET_TICKS) { *quiet = 0; return 1; }
    return 0;
}
static int wsame(const u16 *a, const u16 *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

// ---- requests to the helper and settings ---------------------------------------------------------------------------
// run/req.NNNNNN holds one verb; written to a .tmp name, then renamed (the helper never sees half a file).
static int write_req(const char *run, u32 seq, const char *verb)
{
    char name[16], tmp[96], dst[96], line[72];
    u32 k = 0;
    const char *pre = "req.";
    while (*pre) name[k++] = *pre++;
    static const u32 pw[6] = { 100000, 10000, 1000, 100, 10, 1 };   // no divide instruction on the Cortex-A9
    u32 v = seq;
    while (v >= 1000000) v -= 1000000;
    for (int d = 0; d < 6; d++) { char c = '0'; while (v >= pw[d]) { v -= pw[d]; c++; } name[k++] = c; }
    name[k] = 0;
    if (pjoin(dst, sizeof(dst), run, name) || pjoin(tmp, sizeof(tmp), run, "req.tmp")) return -1;
    k = 0;
    for (const char *s = verb; *s && k < sizeof(line) - 2; ) line[k++] = *s++;
    line[k++] = '\n';
    sys_mkdir(run, 0755);                                   // fails harmlessly when it is there
    i32 fd = sys_open(tmp, O_WRCT, 0644);
    if (fd < 0) return -2;
    i32 r = sys_write(fd, line, k);
    sys_close(fd);
    if (r != (i32)k) return -3;
    return sys_rename(tmp, dst) ? -4 : 0;
}
static int flag_is(const char *dir, const char *name)
{
    char p[96];
    return !pjoin(p, sizeof(p), dir, name) && sys_access(p, 0) == 0;
}
static int flag_set(const char *dir, const char *name, int on)   // on: the file exists
{
    char p[96];
    if (pjoin(p, sizeof(p), dir, name)) return -1;
    if (on) {
        i32 fd = sys_open(p, O_WRCT, 0644);
        if (fd < 0) return -2;
        sys_close(fd);
    } else if (sys_unlink(p) && sys_access(p, 0) == 0) return -3;
    sys_sync();
    return 0;
}

// ---- where our row goes ----------------------------------------------------------------------------------------------
// 1: Setup as Oppo made it (7 rows): ours before Exit, as Extras does (the layout taken one row taller);
// 2: Extras in (8 rows, oppo-dv-mkv's Setup page v2): ours before Exit, which goes below the 8 visible rows (Oppo's
//    UP/DOWN layer wraps after row 7, so it is never reached); nothing else changes.
// Anything else: refused (negative).
#define OPPO_SEL 0x00840599u
#define OPPO_HLT 0x008405ddu
#define OPPO_FOC 0x00840989u
#define OPPO_MSG 0x00824121u
#define XT_LO 0x01b80000u
#define XT_HI 0x01b90000u
struct env {
    u32 count;                    // rows of the category list
    u32 cb[3];                    // the category list's select / highlight / focus callbacks now
    u32 msg;                      // Setup's message handler before ours
    u16 down, up, box0, box1;     // Oppo's key-layer limits and box reset (0x3f2b2, 0x3f8ea, 0x840516)
    u32 xt_mapped, xt_magic, xt_version, xt_status;   // oppo-dv-mkv's page (0x1b80000), when it is mapped
};
static int in_xt(u32 a) { return a >= XT_LO && a < XT_HI; }
static int decide_mode(const struct env *e)
{
    if (e->count == 7) {
        if (e->cb[0] != OPPO_SEL || e->cb[1] != OPPO_HLT || e->cb[2] != OPPO_FOC) return -31;
        if (e->msg != OPPO_MSG) return -32;
        if (e->down != 0x2905 || e->up != 0x2206 || e->box0 != 0xf44f || e->box1 != 0x7354) return -33;
        return 1;
    }
    if (e->count == 8) {
        if (!e->xt_mapped || e->xt_magic != 0x4e4d5458 || e->xt_version != 2) return -41;   // not Extras v2
        if (e->xt_status != 2) return -42;
        if (!in_xt(e->cb[0]) || !in_xt(e->cb[1]) || !in_xt(e->cb[2])) return -43;
        if (!in_xt(e->msg)) return -44;
        if (e->down != 0x2906 || e->up != 0x2207 || e->box0 != 0xf240 || e->box1 != 0x339e) return -45;
        return 2;
    }
    return -40;
}

// ---- the Home menu's 8th tile ("OPPO Music") -------------------------------------------------------------------------
// Only when OPPO USB Music installed the patch (menu.conf app=music) and tile.off is not there.
static int tile_wanted(const struct mconf *c, int tile_off) { return c->music && !tile_off; }
// a whole small file into buf (n bytes at most); its size, or -1 (no file), -2 (larger than buf)
static i32 readbin(const char *path, u8 *buf, u32 n)
{
    i32 fd = sys_open(path, O_RD, 0), r;
    u32 k = 0;
    if (fd < 0) return -1;
    while (k < n && (r = sys_read(fd, buf + k, n - k)) > 0) k += (u32)r;
    u8 extra;
    r = k == n ? sys_read(fd, &extra, 1) : 0;
    sys_close(fd);
    return r > 0 ? -2 : (i32)k;
}
// the icon: a PNG of w x h, 8-bit RGBA (colour type 6), as OPPO's own Home icons (image_mediacenter.bin)
static u32 be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static int png_ok(const u8 *b, u32 n, u32 w, u32 h)
{
    static const u8 sig[8] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 };
    if (n < 8 + 25 + 12) return 0;
    for (int i = 0; i < 8; i++) if (b[i] != sig[i]) return 0;
    if (be32(b + 8) != 13 || b[12] != 'I' || b[13] != 'H' || b[14] != 'D' || b[15] != 'R') return 0;
    return be32(b + 16) == w && be32(b + 20) == h && b[24] == 8 && b[25] == 6 && b[26] == 0 && b[27] == 0 && b[28] <= 1;
}
// what c_wgl_img_tpl_create (type 4) takes, as the image tables hold it (WGL's pt_image: w, h, d = 32, type 7 PNG,
// table_cols, table_data, size, data)
struct pt_image { u16 w, h; u8 depth, type; u16 cols; u32 table, size, data; };
_Static_assert(sizeof(struct pt_image) == 20, "pt_image");
static void png_res(struct pt_image *r, u32 w, u32 h, u32 size, u32 data)
{
    r->w = (u16)w; r->h = (u16)h; r->depth = 32; r->type = 7; r->cols = 0; r->table = 0; r->size = size; r->data = data;
}
// LEFT / RIGHT over 8 columns. Oppo's own (0x950878 / 0x950920) is written for a window of 7 visible columns over any
// number, but wraps whenever the window is at 0, so only columns 0..6 are reached. Here: the window is 0 (columns 0..6)
// or 1 (columns 1..7); RIGHT on 6 scrolls the strip one tile (Oppo's animation 9), RIGHT on 7 wraps to 0 and LEFT on
// 0 wraps to 7 (Oppo's wrap animations 6 / 4, with the strip moved to the new window and, for 7 -> 0, column 7
// lowered: Oppo's wrap lowers column 6). Everything else is Oppo's own logic, unchanged. sel, win, pos: 0x13f4718,
// 0x13f471c, 0x13f4720 (pos = sel on the tile row).
#define HM_COLS 8
struct hnav { i32 sel, win, pos; };
struct hact { i32 code, col, strip, lower; };   // code < 0: nothing; strip: move the strip to win; lower: column or -1
static struct hact hact(i32 code, i32 col, i32 strip, i32 lower) { struct hact a = { code, col, strip, lower }; return a; }
static struct hact nav_left(struct hnav *n)
{
    if (n->pos > n->win) {
        if (n->sel <= n->win) return hact(-1, 0, 0, -1);
        n->sel--; n->pos--;
        return hact(0, n->sel, 0, -1);                                  // step
    }
    if (n->pos != n->win || n->sel != n->pos) return hact(-1, 0, 0, -1);
    if (n->sel == 0) {                                                  // wrap to the last column
        n->win = HM_COLS - 7; n->sel = n->pos = HM_COLS - 1;
        return hact(4, n->sel, 1, -1);
    }
    n->sel--; n->win = n->pos = n->sel;                                 // scroll one tile back
    return hact(8, n->sel, 0, -1);
}
static struct hact nav_right(struct hnav *n)
{
    if (n->sel <= n->win + 5) { n->sel++; n->pos++; return hact(1, n->sel, 0, -1); }   // step
    if (n->pos != n->win + 6 || n->sel != n->pos) return hact(-1, 0, 0, -1);
    if (n->sel < HM_COLS - 1) { n->sel++; n->win++; n->pos = n->sel; return hact(9, n->sel, 0, -1); }   // scroll
    i32 last = n->sel;                                                  // wrap to the first column
    n->win = n->pos = n->sel = 0;
    return hact(6, 0, 1, last);
}
// where Oppo's Home puts things: the highlight at screen column c (parent: the bottom frame), the strip for window w
static void hl_rect(int *r, i32 c) { r[0] = 7 + 266 * c; r[1] = 0; r[2] = 317 + 266 * c; r[3] = 340; }
static void strip_rect(int *r, i32 w) { r[0] = -266 * w; r[1] = 0; r[2] = 2179 - 266 * w; r[3] = 340; }
// is the window consistent with the column and the highlight's x? Window 0 is Oppo's own layout; window 1 needs the
// column in 1..7 and the highlight on screen column sel - 1. Oppo's code that sets the column by itself (the Home
// reset 0x9515f8, ...) knows only window 0: it puts the column and the highlight where window 0 has them.
static int win_ok(i32 sel, i32 win, i32 hl_x)
{
    if (win == 0) return 1;
    return win == 1 && sel >= 1 && sel <= 7 && hl_x == 7 + 266 * (sel - 1);
}
// when it is not: the window to put back (0 for columns 0..6, as Oppo's code expects; 1 for column 7, the only one
// it can be seen in), or -1 (a column we do not know: left alone). The highlight then goes on screen column sel - win.
static i32 fix_win(i32 sel) { return sel == HM_COLS - 1 ? 1 : sel >= 0 && sel < HM_COLS - 1 ? 0 : -1; }
// The tile's OK and the USB audio input (app=music): a player timer (250 ms, its timer thread: memory reads and at
// most one message to the media centre) follows the input switch. One tick: in_step(mode, n, pb, setup, hid), n the
// tick's number (1, 2...), pb "playback" on top with the USB input selected, setup Setup on top, hid the input's
// banner still hidden by the tile (omenu.c, pb_hide). IN_OPEN: as soon as the input's screen is on top, Setup over it
// is asked for (0x11) and the timer goes on as IN_WATCH until Setup is on top (Setup's resume has shown the banner
// again by then; if not, 0x13 shows it). IN_EXIT (the server's exit): once that screen is on top again after Setup's
// pause, HOME or the input the tile came from (0x12). After IN_TICKS ticks (10 s) it gives up: in IN_OPEN the screen
// did not come (fail), and in any mode a banner still hidden is shown again (0x13).
#define IN_OPEN 1
#define IN_EXIT 2
#define IN_WATCH 3
#define IN_TICKS 40
struct inact { u8 stop, msg, mode, fail; };      // stop the timer; OM_MSG | msg to the media centre (0: none); the mode
                                                 // from now on; fail: the input's screen did not come within 10 s
static struct inact in_step(u32 mode, u32 n, int pb, int setup, int hid)
{
    struct inact a = { 0, 0, (u8)mode, 0 };
    if (n > IN_TICKS || (mode == IN_WATCH && setup)) {
        a.stop = 1; a.msg = hid ? 0x13 : 0; a.fail = n > IN_TICKS && mode == IN_OPEN;
        return a;
    }
    if (mode == IN_WATCH || !pb) return a;
    if (mode == IN_EXIT) { a.stop = 1; a.msg = 0x12; return a; }
    a.msg = 0x11; a.mode = IN_WATCH;             // on top: at once
    return a;
}

// ---- the boot message (patch 1.5.1) ---------------------------------------------------------------------------------
// At start-up, a short message in the middle of the Home menu for about 5 s: the patch is loaded. Line 1 the app that
// installed it (menu.conf: its label=, else OPPO Music for app=music, USB DAC 7.1 otherwise) and the patch's version
// ("OPPO Music · patch 1.5.1"); line 2, smaller, only when something of the patch is not there (the Setup row or the
// Home tile failed, with its error). Off with bootmsg.off (Setup row "Boot Message"); never with menu.off (app=emby),
// which loads nothing. The helper asks for it (omenu.sh bootmsg) once oppo-dv-mkv's own boot message is over.
static void ncat(u16 *d, u32 n, i32 v)           // a decimal number (negative too) appended
{
    char b[12];
    u32 u = v < 0 ? 0u - (u32)v : (u32)v, k = 11;
    b[k] = 0;
    do { u32 q = u / 10; b[--k] = (char)('0' + u - q * 10); u = q; } while (u && k > 1);
    if (v < 0) b[--k] = '-';
    acat(d, n, b + k);
}
static void bm_line1(u16 *d, u32 n, const struct mconf *c, const char *ver, const u16 *music, const u16 *dac,
                     const u16 *patch)
{
    d[0] = 0;
    if (c->label[0]) acat(d, n, c->label);
    else wcat(d, n, c->music ? music : dac);
    wcat(d, n, patch);
    if (ver[0]) { acat(d, n, " "); acat(d, n, ver); }
}
// line 2: what failed, "<what> (error <n>)", two joined by " · "; returns 0 (and d empty) when nothing did.
// row: H.status (3 failed, H.err), tile: H.tile (3 failed, H.tile_err)
struct bmwords { const u16 *row, *tile, *err; };     // "Setup row unavailable", "tile unavailable", " (error "
static int bm_line2(u16 *d, u32 n, u32 row, i32 row_err, u32 tile, i32 tile_err, const struct bmwords *w)
{
    d[0] = 0;
    if (row == 3) { wcat(d, n, w->row); wcat(d, n, w->err); ncat(d, n, row_err); acat(d, n, ")"); }
    if (tile == 3) {
        if (d[0]) wcat(d, n, u" · ");
        wcat(d, n, w->tile); wcat(d, n, w->err); ncat(d, n, tile_err); acat(d, n, ")");
    }
    return d[0] != 0;
}
// H.bm: 0 off (bootmsg.off, or the media centre's handler could not be hooked), 1 armed (waiting for the helper's
// request, H.bm_req), 2 asked (waiting for the Home menu with nothing over it), 3 on screen, 4 over, 5 dropped (no
// request within BM_ARM_TICKS, or no Home menu within BM_WAIT_TICKS of it), 6 failed (its widgets: H.bm_err).
// A player timer (500 ms, its timer thread: memory only) turns 1 into 2 when the request comes and then posts a tick
// to the media centre's thread, which decides (bm_step) and shows / hides the message there (its widgets are the
// media centre's).
enum { BM_OFF, BM_ARMED, BM_ASKED, BM_SHOWN, BM_DONE, BM_DROPPED, BM_FAILED };
#define BM_TICK_MS 500
#define BM_MS 5000              /* on screen */
#define BM_ARM_TICKS 600        /* 5 min after the menu loaded without the helper's request: dropped */
#define BM_WAIT_TICKS 240       /* 2 min after the request without the Home menu: dropped */
#define BM_BREAKS 2             /* on screen at most twice: a tip over it (oppo-dv-mkv's message, Oppo's own) once */
// H.bm_end: how it ended
enum { BM_END_TIME = 1, BM_END_HOME, BM_END_TIPS, BM_END_NOHOME, BM_END_NOREQ };
struct bmact { u8 state, show, hide, brk, end; };
// one tick in the media centre's thread: state (2 or 3); home: the Home menu is up (the media centre on top, its
// tile row and full-screen frame shown); tip: the player's tip popup is on screen (where oppo-dv-mkv's boot message
// shows); ms: how long ours has been on screen; waited: ticks since the request; breaks: tips that came over it so far
static struct bmact bm_step(u32 state, int home, int tip, u32 ms, u32 waited, u32 breaks)
{
    struct bmact a = { (u8)state, 0, 0, 0, 0 };
    if (state == BM_ASKED) {
        if (home && !tip) { a.state = BM_SHOWN; a.show = 1; }
        else if (waited >= BM_WAIT_TICKS) { a.state = BM_DROPPED; a.end = BM_END_NOHOME; }
    } else if (state == BM_SHOWN) {
        if (tip) {                               // over ours: ours again after it (its 5 s again)
            a.hide = 1; a.brk = 1;
            if (breaks + 1 < BM_BREAKS) a.state = BM_ASKED;
            else { a.state = BM_DONE; a.end = BM_END_TIPS; }
        } else if (!home) { a.hide = 1; a.state = BM_DONE; a.end = BM_END_HOME; }   // Setup, a disc...: not again
        else if (ms >= BM_MS) { a.hide = 1; a.state = BM_DONE; a.end = BM_END_TIME; }
    }
    return a;
}

// ---- the TV page: a scene drawn by the player's own widgets -----------------------------------------------------------
// The page does not know any layout: it shows the scene OPPO USB Music renders and the patch's helper writes
// (/tmp/oppo-dac71/tv/scene.txt). The format, its limits and the transport: scene.md (next to this file).
#define TV_IMG 24
#define TV_BOX 16
#define TV_TXT 64
#define TV_ITEM 64
#define TV_TEXT 200
#define TV_PROBE 8
struct sc_img { u8 on; i32 x, y, w, h, sx, sy, sw, sh; char file[40]; };
struct sc_box { u8 on, bar; i32 x, y, w, h; u32 col; u32 r; };   // r: corner radius (optional 8th field, patch 1.5)
struct sc_txt { u8 on, font, align, timed; i32 x, y, w, h; u32 col; char text[TV_TEXT]; };
struct sc_item { i32 x, y, w, h; char name[24]; u8 style; };   // style: 0 the frame, 'f' a fill behind its texts, 'n' none, 'o' a capsule frame
struct scene {
    char seq[40], focus[24];      // seq: the "scene" line (the version)
    u32 el, du, play, hlcol, hlw, nitems, lines, ret_server;
    u32 hlfill;                   // "hlfill": the colour of the fill under a focused item of style f (default 40ffffff)
    u32 pngopt;                   // "pngopt": the PNG decoder's option (info[8]), 1 by default
    u8 pngmap[4];                 // "pngorder": byte i of a decoded PNG pixel goes to byte pngmap[i]; pngmap[0] 0xff: as is
    u32 hlround;                  // "hlround": the corner radius of style f's fill (min(h / 2, hlround)), 0 square
    i32 hlring;                   // "hlring": the outer corner radius of the frame around an item without style; -1: hlround
    u32 nprobe;                   // "probe <slot> <x> <y>": pixels read back after decoding (probe.txt in the run folder)
    struct { u32 slot, x, y; } probe[TV_PROBE];
    char exit[24], setup[24];     // "exit <token>": leave the page and the USB input (as HOME); "setup <token>": Setup's
                                  // own menu instead of the page. Each acts once per new token while the page is open
    struct sc_img img[TV_IMG];
    struct sc_box box[TV_BOX];
    struct sc_txt txt[TV_TXT];
    struct sc_item item[TV_ITEM];
};
// one token of a line: copied (printable, no space) into out; returns the position after it
static const char *tok(const char *p, const char *e, char *out, u32 n)
{
    u32 k = 0;
    while (p < e && (*p == ' ' || *p == '\t')) p++;
    while (p < e && *p != ' ' && *p != '\t') { if (k + 1 < n && (u8)*p > 0x20 && (u8)*p != 0x7f) out[k++] = *p; p++; }
    if (n) out[k] = 0;
    return p;
}
static i32 atoi_s(const char *s) { i32 g = 1; if (*s == '-') { g = -1; s++; } return g * (i32)atou(s); }
static u32 hex32(const char *s)
{
    u32 v = 0;
    for (; *s; s++) {
        u32 c = (u8)*s;
        if (c >= '0' && c <= '9') c -= '0'; else if (c >= 'a' && c <= 'f') c -= 'a' - 10; else if (c >= 'A' && c <= 'F') c -= 'A' - 10;
        else break;
        v = v << 4 | c;
    }
    return v;
}
// aarrggbb -> OPPO's GL colour word (bytes a, r, g, b)
static u32 gl_colour(u32 argb) { return (argb >> 24) | ((argb >> 16) & 0xff) << 8 | ((argb >> 8) & 0xff) << 16 | (argb & 0xff) << 24; }
// font token: face s / d / b, size 0..2 -> 0..8 (face * 3 + size); bad -> d1
static u8 font_of(const char *t)
{
    u32 f = t[0] == 's' ? 0 : t[0] == 'b' ? 2 : 1, z = t[1] >= '0' && t[1] <= '2' ? (u32)(t[1] - '0') : 1;
    if (t[0] != 's' && t[0] != 'd' && t[0] != 'b') z = 1;
    return (u8)(f * 3 + z);
}
static int has_clock(const char *s)
{
    for (; *s; s++) if (s[0] == '{' && (s[1] == 'e' || s[1] == 'r' || s[1] == 'd') && s[2] == '}') return 1;
    return 0;
}
// "pngorder <order>": the byte order, from the lowest address, of the pixels the PNG decoder wrote (four of a r g b),
// to be put in the surface's own (ARGB8888: b g r a); m[i] = where byte i goes. 0, or -1 (bad, or already b g r a).
static int png_order(const char *o, u8 m[4])
{
    static const char out[4] = { 'b', 'g', 'r', 'a' };
    u32 seen = 0, same = 1;
    for (u32 i = 0; i < 4; i++) {
        u32 k = 0;
        while (k < 4 && out[k] != o[i]) k++;
        if (k == 4 || (seen >> k & 1)) return -1;
        seen |= 1u << k; m[i] = (u8)k; same &= k == i;
    }
    return o[4] || same ? -1 : 0;
}
static u32 png_pixel(u32 v, const u8 m[4])      // one pixel (a little-endian word) put in the surface's byte order
{
    u32 r = 0;
    for (u32 i = 0; i < 4; i++) r |= (v >> (8 * i) & 0xff) << (8 * m[i]);
    return r;
}
static int is_png(const char *f)                 // the file name ends in .png (any case)
{
    u32 n = 0;
    while (f[n]) n++;
    return n > 4 && f[n - 4] == '.' && (f[n - 3] | 0x20) == 'p' && (f[n - 2] | 0x20) == 'n' && (f[n - 1] | 0x20) == 'g';
}
static void scene_clear(struct scene *s)
{
    memset(s, 0, sizeof(*s)); s->hlcol = 0xffffffff; s->hlw = 4; s->hlfill = 0x40ffffff; s->pngopt = 1; s->pngmap[0] = 0xff;
    s->hlring = -1;
}
static int parse_scene(const char *buf, struct scene *s)
{
    char t[13][40];
    scene_clear(s);
    for (const char *p = buf; *p; ) {
        const char *e = p;
        while (*e && *e != '\n') e++;
        const char *q = p;
        u32 nt = 0;
        q = tok(q, e, t[0], sizeof(t[0]));
        if (t[0][0]) s->lines++;
        if (!scmp(t[0], "txt")) {
            for (nt = 1; nt < 9; nt++) q = tok(q, e, t[nt], sizeof(t[nt]));
            u32 n = atou(t[1]);
            if (n < TV_TXT && t[8][0]) {
                struct sc_txt *x = &s->txt[n];
                x->on = 1; x->x = atoi_s(t[2]); x->y = atoi_s(t[3]); x->w = atoi_s(t[4]); x->h = atoi_s(t[5]);
                x->font = font_of(t[6]); x->col = hex32(t[7]); x->align = t[8][0] == 'c' ? 1 : t[8][0] == 'r' ? 2 : 0;
                while (q < e && (*q == ' ' || *q == '\t')) q++;
                u32 k = 0;
                for (; q < e && k + 1 < TV_TEXT; q++) if ((u8)*q >= 0x20 && (u8)*q != 0x7f) x->text[k++] = *q;
                while (k && (u8)x->text[k - 1] >= 0x80 && ((u8)x->text[k - 1] & 0xc0) == 0xc0) k--;   // a cut sequence
                x->text[k] = 0;
                x->timed = (u8)has_clock(x->text);
            }
        } else {
            for (nt = 1; nt < 13; nt++) q = tok(q, e, t[nt], sizeof(t[nt]));
            u32 n = atou(t[1]);
            if (!scmp(t[0], "scene")) { for (u32 k = 0; k < sizeof(s->seq); k++) s->seq[k] = t[1][k]; }
            else if (!scmp(t[0], "return")) s->ret_server = !scmp(t[1], "server");
            else if (!scmp(t[0], "img") && n < TV_IMG && t[6][0]) {
                struct sc_img *x = &s->img[n];
                x->on = 1; x->x = atoi_s(t[2]); x->y = atoi_s(t[3]); x->w = atoi_s(t[4]); x->h = atoi_s(t[5]);
                for (u32 k = 0; k < sizeof(x->file); k++) x->file[k] = t[6][k];
                x->sx = atoi_s(t[7]); x->sy = atoi_s(t[8]); x->sw = atoi_s(t[9]); x->sh = atoi_s(t[10]);
                for (const char *c = x->file; *c; c++) if (*c == '/' || (c[0] == '.' && c[1] == '.')) x->on = 0;   // the tv folder only
                if (x->w <= 0 || x->h <= 0 || x->w > 1920 || x->h > 1080) x->on = 0;
            } else if ((!scmp(t[0], "box") || !scmp(t[0], "bar")) && n < TV_BOX && t[6][0]) {
                struct sc_box *x = &s->box[n];
                x->on = 1; x->bar = t[0][1] == 'a'; x->x = atoi_s(t[2]); x->y = atoi_s(t[3]); x->w = atoi_s(t[4]); x->h = atoi_s(t[5]);
                x->col = hex32(t[6]); x->r = t[7][0] ? atou(t[7]) : 0;
                if (x->r > 540) x->r = 540;
                if (x->w <= 0 || x->h <= 0 || x->w > 1920 || x->h > 1080) x->on = 0;
            } else if (!scmp(t[0], "time")) { s->el = atou(t[1]); s->du = atou(t[2]); s->play = t[3][0] == '1'; }
            else if (!scmp(t[0], "item") && s->nitems < TV_ITEM && t[5][0]) {
                struct sc_item *x = &s->item[s->nitems++];
                x->x = atoi_s(t[1]); x->y = atoi_s(t[2]); x->w = atoi_s(t[3]); x->h = atoi_s(t[4]);
                for (u32 k = 0; k < sizeof(x->name); k++) x->name[k] = t[5][k];
                x->name[sizeof(x->name) - 1] = 0;
                x->style = (u8)(t[6][0] == 'f' || t[6][0] == 'n' || t[6][0] == 'o' ? t[6][0] : 0);   // optional 6th field
            } else if (!scmp(t[0], "focus")) { for (u32 k = 0; k < sizeof(s->focus); k++) s->focus[k] = t[1][k]; s->focus[sizeof(s->focus) - 1] = 0; }
            else if (!scmp(t[0], "hlfill") && t[1][0]) s->hlfill = hex32(t[1]);
            else if (!scmp(t[0], "hl")) { s->hlcol = hex32(t[1]); s->hlw = atou(t[2]); if (s->hlw < 1 || s->hlw > 16) s->hlw = 4; }
            else if (!scmp(t[0], "pngopt") && t[1][0] >= '0' && t[1][0] <= '2' && !t[1][1]) s->pngopt = (u32)(t[1][0] - '0');
            else if (!scmp(t[0], "pngorder") && png_order(t[1], s->pngmap)) s->pngmap[0] = 0xff;
            else if (!scmp(t[0], "exit")) { for (u32 k = 0; k < sizeof(s->exit); k++) s->exit[k] = t[1][k]; s->exit[sizeof(s->exit) - 1] = 0; }
            else if (!scmp(t[0], "setup")) { for (u32 k = 0; k < sizeof(s->setup); k++) s->setup[k] = t[1][k]; s->setup[sizeof(s->setup) - 1] = 0; }
            else if (!scmp(t[0], "hlround") && t[1][0]) { s->hlround = atou(t[1]); if (s->hlround > 540) s->hlround = 540; }
            else if (!scmp(t[0], "hlring") && t[1][0]) { s->hlring = (i32)atou(t[1]); if (s->hlring > 540) s->hlring = 540; }
            else if (!scmp(t[0], "probe") && t[3][0] && s->nprobe < TV_PROBE && n < TV_IMG) {
                s->probe[s->nprobe].slot = n; s->probe[s->nprobe].x = atou(t[2]); s->probe[s->nprobe].y = atou(t[3]); s->nprobe++;
            }
        }
        p = *e ? e + 1 : e;
    }
    return (int)s->lines;
}
// no divide instruction on the Cortex-A9
static u32 udiv(u32 a, u32 b)
{
    u32 q = 0, bit = 1;
    if (!b) return 0;
    while (b < a && !(b & 0x80000000)) { b <<= 1; bit <<= 1; }
    while (bit) { if (a >= b) { a -= b; q |= bit; } b >>= 1; bit >>= 1; }
    return q;
}
// "m:ss" or "h:mm:ss" (neg: with a minus sign, U+2212) appended to an UTF-16 buffer
static void wtime(u16 *d, u32 n, u32 sec, int neg)
{
    u16 b[16]; u32 k = 0, h = udiv(sec, 3600), m = udiv(sec - h * 3600, 60), s = sec - h * 3600 - m * 60;
    u32 h10 = udiv(h, 10), m10 = udiv(m, 10), s10 = udiv(s, 10);
    if (neg) b[k++] = 0x2212;
    if (h) {
        if (h10) b[k++] = (u16)('0' + h10 - udiv(h10, 10) * 10);
        b[k++] = (u16)('0' + h - h10 * 10); b[k++] = ':'; b[k++] = (u16)('0' + m10);
    } else if (m10) b[k++] = (u16)('0' + m10);
    b[k++] = (u16)('0' + m - m10 * 10); b[k++] = ':'; b[k++] = (u16)('0' + s10); b[k++] = (u16)('0' + s - s10 * 10); b[k] = 0;
    wcat(d, n, b);
}
// UTF-8 -> UTF-16 (BMP; anything else U+FFFD), with {e} {r} {d} replaced by the clock
static void tv_text(u16 *d, u32 n, const char *s, u32 el, u32 du)
{
    u32 k = 0;
    d[0] = 0;
    while (*s && k + 1 < n) {
        u32 c = (u8)*s;
        if (c == '{' && (s[1] == 'e' || s[1] == 'r' || s[1] == 'd') && s[2] == '}') {
            d[k] = 0;
            if (s[1] == 'e') wtime(d, n, el, 0); else if (s[1] == 'd') wtime(d, n, du, 0); else wtime(d, n, du > el ? du - el : 0, 1);
            k = wlen(d); s += 3; continue;
        }
        s++;
        if (c >= 0xf0) { c = 0xfffd; while (((u8)*s & 0xc0) == 0x80) s++; }
        else if (c >= 0xe0) { if (((u8)s[0] & 0xc0) == 0x80 && ((u8)s[1] & 0xc0) == 0x80) { c = (c & 0x0f) << 12 | ((u8)s[0] & 0x3fu) << 6 | ((u8)s[1] & 0x3fu); s += 2; } else c = 0xfffd; }
        else if (c >= 0xc0) { if (((u8)s[0] & 0xc0) == 0x80) { c = (c & 0x1f) << 6 | ((u8)s[0] & 0x3fu); s++; } else c = 0xfffd; }
        else if (c >= 0x80) c = 0xfffd;
        d[k++] = (u16)c;
    }
    d[k] = 0;
}
// the bar's filled width
static i32 bar_w(i32 w, u32 el, u32 du) { if (!du) return 0; if (el > du) el = du; return (i32)udiv((u32)w * el, du); }
// the item the highlight goes to from item cur with an arrow (0 left, 1 right, 2 up, 3 down): the nearest one whose
// centre lies in that direction (distance along it, plus twice the distance across it); -1 if none
static int item_next(const struct scene *s, int cur, int dir)
{
    if (cur < 0 || (u32)cur >= s->nitems) return s->nitems ? 0 : -1;
    const struct sc_item *a = &s->item[cur];
    i32 ax = a->x + a->w / 2, ay = a->y + a->h / 2, best = -1, bd = 0x7fffffff;
    for (u32 i = 0; i < s->nitems; i++) {
        if ((int)i == cur) continue;
        const struct sc_item *b = &s->item[i];
        i32 dx = b->x + b->w / 2 - ax, dy = b->y + b->h / 2 - ay, along, across;
        if (dir == 0) { along = -dx; across = dy; } else if (dir == 1) { along = dx; across = dy; }
        else if (dir == 2) { along = -dy; across = dx; } else { along = dy; across = dx; }
        if (along <= 0) continue;
        if (across < 0) across = -across;
        i32 d = along + 2 * across;
        if (d < bd) { bd = d; best = (i32)i; }
    }
    return best;
}
static int item_find(const struct scene *s, const char *name)
{
    for (u32 i = 0; i < s->nitems; i++) if (name[0] && !scmp(s->item[i].name, name)) return (int)i;
    return s->nitems ? 0 : -1;
}
// The keys the page takes (Setup's key codes): the arrows, OK, RETURN, the transport keys and the colour keys; their
// down / repeat / up messages never reach Setup while the page is on. Every other key (HOME, SETUP...) goes on to
// Setup as before. Returns the request's key word ("ok", "toggle", ...), "" for the arrows and RETURN (the page
// handles them), or 0 for a key the page does not take.
static const char *tv_keyword(u32 k)
{
    if (k >= 0x3f000 && k <= 0x3f003) return "";            // left right up down
    switch (k) {
    case 0x4f000: return "ok";
    case 0x9f003: return "";                                 // RETURN (BTN_RETURN: the key-name table at 0x6b5d88)
    case 0x9f000: case 0x9f001: case 0x9f00d: return "toggle";
    case 0x9f005: return "next";
    case 0x9f006: return "prev";
    case 0x9f002: return "stop";
    case 0xbf000: return "red";
    case 0xbf001: return "green";
    case 0xbf002: return "yellow";
    case 0xbf003: return "blue";
    }
    return 0;
}
// Setup entered through the page's "OPPO settings" button (the server's "setup": armed): RETURN going down (0x103)
// at Setup's top level brings the page back instead of closing Setup. Top level = the category list itself focused:
// Setup's RETURN (0x8244e2) turns into its LEFT layer (0x4026c, up one level) only when the focus is the first- or
// second-level list open under the category list (0x7abe08 / 0x7abe44: MC_GET_SUB once / twice), and hands it to the
// focused widget otherwise; the category list's then closes Setup (a_amb_pause_app "SETUP"). Any other focus (a page,
// an option list, a dialog) keeps Setup's own RETURN.
static int setup_back(u32 armed, u32 type, u32 key, u32 focus, u32 list)
{
    return armed && type == 0x103 && key == 0x9f003 && focus && focus == list;
}
// an image error for H.tv_img_err: -(slot * 1000 + step * 100 + the image library's own code, 0..99)
static i32 tv_img_code(u32 slot, u32 step, i32 r) { u32 c = r < 0 && r > -100 ? (u32)-r : r ? 99 : 0; return -(i32)(slot * 1000 + step * 100 + c); }

// ---- the rounded focus shapes (style f's pill, the ring around a cover) ---------------------------------------------
// Drawn into a template filled with the colour, by scaling each pixel's alpha with the shape's coverage (0..255);
// edges antialiased over one pixel (the distance to the corner circle, in 1/16 pixel).
static u32 isqrt(u32 v) { u32 r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
// coverage of pixel (x, y) by a w x h rectangle with corners of radius r (at most half its sides), 0..255
static u32 rr_cov(i32 x, i32 y, i32 w, i32 h, i32 r)
{
    if (x < 0 || y < 0 || x >= w || y >= h) return 0;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r <= 0) return 255;
    i32 cx = x < r ? r : x >= w - r ? w - r : -1, cy = y < r ? r : y >= h - r ? h - r : -1;
    if (cx < 0 || cy < 0) return 255;                 // not in a corner square
    i32 dx = cx * 16 - (x * 16 + 8), dy = cy * 16 - (y * 16 + 8);
    i32 d = (i32)isqrt((u32)(dx * dx + dy * dy)), c = r * 16 + 8 - d;
    return c <= 0 ? 0 : c >= 16 ? 255 : (u32)(c * 255) >> 4;
}
// style f's pill: the item's w x h, radius min(h / 2, round); the ring: (w + 2t) x (h + 2t), outer radius ro, inner
// (the item's rectangle) radius ro - t, transparent inside
static u32 pill_cov(i32 x, i32 y, i32 w, i32 h, i32 round) { return rr_cov(x, y, w, h, round); }
static u32 ring_cov(i32 x, i32 y, i32 w, i32 h, i32 t, i32 ro)
{
    u32 o = rr_cov(x, y, w + 2 * t, h + 2 * t, ro), i = rr_cov(x - t, y - t, w, h, ro - t > 0 ? ro - t : 0);
    return (o * (255 - i) + 127) / 255;
}
// the outer corner radius of the ring (width t) around a focused item: style o a capsule around the item's own pill
// (h / 2 + t, whatever hlring says: the focus moves before the scene that would change hlring arrives), else hlring,
// or hlround when hlring is not given (-1); 0 the square frame
static i32 hl_ring_r(const struct sc_item *it, i32 t, i32 hlring, u32 hlround)
{
    return it->style == 'o' ? it->h / 2 + t : hlring >= 0 ? hlring : (i32)hlround;
}
// the surface's pixel layout, from a probe: a surface filled with a = 0x12 r = 0x34 g = 0x56 b = 0x78 and read back as
// a little-endian word. Returns the alpha byte's index (0..3, -1 if not one byte), *premul 1 when the colour bytes are
// the colour times alpha (all three under 0x12) rather than the colour itself (0x34 0x56 0x78)
static int gl_layout(u32 word, int *premul)
{
    int a = -1, n = 0, small = 0, plain = 0;
    for (int i = 0; i < 4; i++) {
        u32 b = word >> (8 * i) & 0xff;
        if (b == 0x12) { a = i; n++; }
        else if (b < 0x12) small++;
        else if (b == 0x34 || b == 0x56 || b == 0x78) plain++;
    }
    if (n != 1 || (small != 3 && plain != 3)) return -1;
    *premul = small == 3;
    return a;
}
// a pixel with its alpha (byte ab) scaled by cov (0..255); premultiplied: the colour bytes too
static u32 px_scale(u32 v, int ab, int premul, u32 cov)
{
    if (cov >= 255) return v;
    u32 r = 0;
    for (int i = 0; i < 4; i++) {
        u32 b = v >> (8 * i) & 0xff;
        if (i == ab || premul) b = (b * cov + 127) / 255;
        r |= b << (8 * i);
    }
    return r;
}
// the shape put on a w x h template's pixels (pitch in words): kind 0 the pill of radius r, 1 the ring of width t and
// outer radius r; only the corners (and a ring's inside) are touched, every other pixel is whole
static void shape_apply(u32 *px0, u32 pitch, i32 w, i32 h, int kind, i32 r, i32 t, int ab, int premul)
{
    i32 iw = w - 2 * t, ih = h - 2 * t, rr = r;
    if (rr > w / 2) rr = w / 2;
    if (rr > h / 2) rr = h / 2;
    for (i32 y = 0; y < h; y++) {
        u32 *px = px0 + (u32)y * pitch;
        i32 corner = y < rr + 1 || y >= h - rr - 1;
        if (!corner && (!kind || y < t || y >= h - t)) continue;      // a whole row (a ring's top and bottom bands)
        for (i32 x = 0; x < w; x++) {
            u32 cov;
            if (!kind) { if (x > rr && x < w - rr - 1) continue; cov = pill_cov(x, y, w, h, rr); }
            else if (!corner) { if (x < t || x >= w - t) continue; cov = 0; }   // a ring's sides, and its inside
            else cov = ring_cov(x, y, iw, ih, t, rr);
            px[x] = px_scale(px[x], ab, premul, cov);
        }
    }
}
static void hex8(char *d, u32 v) { for (int i = 0; i < 8; i++) { u32 c = v >> (28 - 4 * i) & 15; d[i] = (char)(c < 10 ? '0' + c : 'a' + c - 10); } }

// "exit" / "setup" tokens: 1 when the scene's token is set and differs from the last one seen (which it becomes)
static int token_new(const char *tok, char *last, u32 n)
{
    if (!tok[0] || !scmp(tok, last)) return 0;
    for (u32 k = 0; k < n; k++) last[k] = tok[k];
    last[n - 1] = 0;
    return 1;
}

// ---- the TV page's images: decoded ones kept by name, new ones decoded after the scene is shown --------------------
// A new scene is put on screen at once (texts, boxes, items, focus, and the images already decoded); the images it
// brings are then decoded a few at a time from the page's tick (TV_FAST_MS while some wait), each batch within
// TV_BATCH_MS (at least one image), the page repainted after each batch, Setup's thread free for keys in between.
// Decoded images are image templates of the slot's size, kept in a cache keyed by what was decoded (file, slot size,
// source rectangle; not the position): a section seen before comes back without decoding. The cache holds at most
// IC_N templates and IC_BUDGET bytes (w x h x 4 each; scene.md's "about 32 MB" of slots), the images on screen
// included: the least recently used template no slot widget holds goes first; one a widget holds (shown, or the
// background kept while its successor is decoded) is never freed, so the scene on screen may exceed the budget alone.
// Slot states: PS_NONE hidden, PS_SHOWN its template on screen, PS_PEND to decode, PS_WAIT its file not there yet
// (the helper writes scene.txt first, then downloads the images: looked for again at every scene read), PS_FAIL
// failed (not tried again until the slot names something else).
#define IC_N 64
#define IC_BUDGET (32u << 20)
#define TV_FAST_MS 40              // the tick while images wait to be decoded (250 ms otherwise)
#define TV_BATCH_MS 80             // decoding time per tick: no new image started after it
#define TV_READ_MS 200             // scene.txt read at most this often while the tick is fast
enum { PS_NONE, PS_SHOWN, PS_PEND, PS_WAIT, PS_FAIL };
struct ic_key { i32 w, h, sx, sy, sw, sh; char file[40]; };
struct ic_ent { u32 tpl, bytes, used; struct ic_key k; };   // tpl 0: a free entry; used: the last scene stamp
struct icache { struct ic_ent e[IC_N]; u32 bytes, n; };
static void ic_keyof(struct ic_key *k, const struct sc_img *x)
{
    k->w = x->w; k->h = x->h; k->sx = x->sx; k->sy = x->sy; k->sw = x->sw; k->sh = x->sh;
    for (u32 i = 0; i < sizeof(k->file); i++) k->file[i] = x->file[i];
}
static int ic_same(const struct ic_key *a, const struct ic_key *b)
{
    return a->w == b->w && a->h == b->h && a->sx == b->sx && a->sy == b->sy && a->sw == b->sw && a->sh == b->sh &&
           !scmp(a->file, b->file);
}
static int ic_find(const struct icache *c, const struct ic_key *k)     // its entry, or -1
{
    for (int i = 0; i < IC_N; i++) if (c->e[i].tpl && ic_same(&c->e[i].k, k)) return i;
    return -1;
}
static int ic_held(int e, const i32 *we)        // a slot widget has the entry's template (we: slot -> entry + 1, 0 none)
{
    for (int n = 0; n < TV_IMG; n++) if (we[n] == e + 1) return 1;
    return 0;
}
// the entry to free before a template of need bytes goes in (the cache full or over its budget): the least recently
// used one no widget holds; -1 when nothing needs to go, or nothing may
static int ic_victim(const struct icache *c, const i32 *we, u32 need)
{
    if (c->n < IC_N && c->bytes + need <= IC_BUDGET) return -1;
    int v = -1;
    for (int i = 0; i < IC_N; i++)
        if (c->e[i].tpl && !ic_held(i, we) && (v < 0 || (i32)(c->e[i].used - c->e[v].used) < 0)) v = i;
    return v;
}
static int ic_put(struct icache *c, const struct ic_key *k, u32 tpl, u32 bytes, u32 stamp)   // its entry, or -1
{
    for (int i = 0; i < IC_N; i++) if (!c->e[i].tpl) {
        c->e[i].tpl = tpl; c->e[i].bytes = bytes; c->e[i].used = stamp; c->e[i].k = *k;
        c->bytes += bytes; c->n++;
        return i;
    }
    return -1;
}
static u32 ic_drop(struct icache *c, int e)     // the entry emptied; returns its template (for the caller to free)
{
    u32 t = c->e[e].tpl;
    if (!t) return 0;
    c->bytes -= c->e[e].bytes; c->n--;
    c->e[e].tpl = 0; c->e[e].bytes = 0; c->e[e].k.file[0] = 0;
    return t;
}
// A slot whose picture changes keeps the previous one on screen while the new one is decoded only when it is a large
// one at the same place and size (the background: no black flash between two backgrounds); a smaller one (a cover)
// is hidden meanwhile (its old picture would sit on another album)
static int img_keep(const struct sc_img *now, const struct sc_img *before, int held)
{
    return held && now->x == before->x && now->y == before->y && now->w == before->w && now->h == before->h &&
           (u32)now->w * (u32)now->h >= 1920u * 1080u / 2;
}
// the next slot to decode: the hidden ones first (slot order), the kept backgrounds last (an old picture is showing
// there); tried: slots done in this batch; -1 none
static int pend_next(const u8 *ps, const u8 *keep, const u8 *tried)
{
    for (int pass = 0; pass < 2; pass++)
        for (int n = 0; n < TV_IMG; n++) if (ps[n] == PS_PEND && !tried[n] && (keep[n] != 0) == pass) return n;
    return -1;
}
static int pend_any(const u8 *ps, int st) { for (int n = 0; n < TV_IMG; n++) if (ps[n] == st) return 1; return 0; }
// one more image in this batch: always the first, then while the batch is within its time
static int batch_more(int done, u32 elapsed) { return !done || elapsed < TV_BATCH_MS; }
