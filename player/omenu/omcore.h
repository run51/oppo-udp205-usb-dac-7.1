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
// and the server only when the patch has a server to update from (server.conf); "Channels 3-8" (mchfix) and the XMOS
// firmware only on a UDP-205 (is205: g_model 0x1342db8 & ~2 == 1, OPPO's own test; a UDP-203 has neither the 7.1
// board's ES9038PRO nor the XMOS USB receiver); map[k] = the row shown on line k of the page; returns the number of
// lines (at most 9: more than the page's 7 visible, hlt_row scrolls it)
static u32 page_rows(int has_server, int music, int is205, u8 *map)
{
    u32 n = 0;
    if (music) map[n++] = R_TV;
    for (int i = 0; i < R_TV; i++) {
        if (i == R_VID) continue;               // vidinfo is automatic (ours starts only when no other one serves the
                                                // port): nothing for the owner to set, so no row (vidinfo.off still works)
        if (!has_server && (i == R_UPD || i == R_UPDNOW || i == R_SRV)) continue;
        if (!is205 && (i == R_MCH || i == R_DAC)) continue;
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
// run/req.NNNNNN holds one verb; written to a .tmp name, then renamed (the helper never sees half a file). Each
// writing thread has its own .tmp name and its own seq range (write_req: Setup's thread, and the TV page while Setup
// hosts it, "req.tmp", 1..; the TV page in OMUSIC's thread "req.otmp", OMA_SEQ0 + 1..: oma_seq_next): two threads
// never write the same file.
#define OMA_SEQ0 500000u
static int write_req_as(const char *run, u32 seq, const char *verb, const char *tmpname);
static int write_req(const char *run, u32 seq, const char *verb) { return write_req_as(run, seq, verb, "req.tmp"); }
static u32 oma_seq_next(u32 *n) { if (++*n >= OMA_SEQ0) *n = 1; return OMA_SEQ0 + *n; }
static int write_req_as(const char *run, u32 seq, const char *verb, const char *tmpname)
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
    if (pjoin(dst, sizeof(dst), run, name) || pjoin(tmp, sizeof(tmp), run, tmpname)) return -1;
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
// did not come (fail), and in any mode a banner still hidden is shown again (0x13). IN_BACK (OMUSIC paused by the
// switch, omapp.h oma_back): nothing but that guard, the timer stopping as soon as the banner is shown again (our
// resume or Setup's did it), and giving up after IN_BACK_TICKS (2 s: our resume comes within one AM switch, ~0.1 s).
#define IN_OPEN 1
#define IN_EXIT 2
#define IN_WATCH 3
#define IN_BACK 4
#define IN_TICKS 40
#define IN_BACK_TICKS 8
struct inact { u8 stop, msg, mode, fail; };      // stop the timer; OM_MSG | msg to the media centre (0: none); the mode
                                                 // from now on; fail: the input's screen did not come within 10 s
static struct inact in_step(u32 mode, u32 n, int pb, int setup, int hid)
{
    struct inact a = { 0, 0, (u8)mode, 0 };
    if (n > (mode == IN_BACK ? IN_BACK_TICKS : IN_TICKS) || (mode == IN_WATCH && setup) || (mode == IN_BACK && !hid)) {
        a.stop = 1; a.msg = hid ? 0x13 : 0; a.fail = n > IN_TICKS && mode == IN_OPEN;
        return a;
    }
    if (mode == IN_WATCH || mode == IN_BACK || !pb) return a;
    if (mode == IN_EXIT) { a.stop = 1; a.msg = 0x12; return a; }
    a.msg = 0x11; a.mode = IN_WATCH;             // on top: at once
    return a;
}

// ---- the Home tile's OK and the USB audio input --------------------------------------------------------------------
// What the tile's OK (omenu.c tile_ok) does about the input before Setup opens on our row; the value goes to the
// header's tv_input (+236) as it is, but TR_SWITCH (1 once the switch is under way): TR_NONE not app=music (no TV page:
// nothing), TR_ON already on the USB audio input (3), TR_SWITCH a UDP-205 on another input: switch to the USB one
// first (the page then over its screen), TR_NOUSB a UDP-203 (or g_model unknown: 0 as OPPO falls back to): no USB
// audio input there (IP control's #SIS refuses 3..5 unless (g_model & ~2) == 1, 0xa7557e), the page over whatever is
// on top, the music coming through the player's DLNA renderer
enum { TR_NONE = 0, TR_SWITCH = 1, TR_ON = 3, TR_NOUSB = -2 };
static int tile_route(int music, int on_usb, int is205)
{
    if (!music) return TR_NONE;
    if (on_usb) return TR_ON;
    return is205 ? TR_SWITCH : TR_NOUSB;
}

// ---- the Emby tile: Favourites (column 6) replaced (omenu.c fav_install) ---------------------------------------------
// emby.conf next to menu.conf: EMBY=http://host[:port][/path] (Emby.Oppo: http://host:8096/emby/Oppo/Patch, the route
// its /api/tv/... page would hang from). Its presence asks for the tile; a file without a usable URL (not http://, no
// host) is as no file: Favourites stays as OPPO made it, nothing written on column 6. Neither tile.off nor menu.conf's
// app= matters: OPPO Music keeps its own tile 8, an Emby-only player (app=emby with emby.conf, install.sh) has this one.
static int parse_embyconf(const char *buf, char *url, u32 n)   // 1: a usable URL in url (spaces at its end cut)
{
    if (!kv(buf, "EMBY", url, n)) return 0;
    u32 k = slen(url);
    while (k && url[k - 1] == ' ') url[--k] = 0;
    char c = spre(url, "http://") ? url[7] : 0;
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '[')) { url[0] = 0; return 0; }
    for (const char *p = url; *p; p++) if (*p == ' ') { url[0] = 0; return 0; }
    return 1;
}
static int fav_wanted(int conf_there, int url_ok) { return conf_there && url_ok; }
// fav_install's checks, all before its first write (one fails: nothing written, Favourites stays OPPO's), on what it
// read: the tile mc+0x458 (handle, type, object, COLS[6], its proc +0x74), its icon mc+0xd3c and text mc+0xd5c (handle,
// object, proc, parent +0x44), the slots mc+0x204c (Favourites' icon) and mc+0x2068 (Network's: the fallback), the
// bottom frame mc+0x42c, Setup's record +0xcc (OPPO's resume or ours already)
struct favw { u32 num, type, on, col6, proc, icon, oi, iproc, ipar, text, ot, tproc, tpar, slot, net, frame, setup_ok; };
#define FAV_TILE_PROC 0x00a02a69u
#define FAV_ICON_PROC 0x006448f4u
#define FAV_TEXT_PROC 0x0064cab4u
static i32 fav_check(const struct favw *f)
{
    if (!f->num || f->type != 0x3c6 || !f->on) return -31;
    if (f->col6 != f->num || f->proc != FAV_TILE_PROC) return -32;
    if (!f->icon || !f->oi || f->iproc != FAV_ICON_PROC || f->ipar != f->on) return -33;
    if (!f->text || !f->ot || f->tproc != FAV_TEXT_PROC || f->tpar != f->on) return -34;
    if (!f->slot || !f->net || !f->frame) return -35;
    if (!f->setup_ok) return -37;
    return 0;
}
// The page's source: which server the TV page shows. The tile 8, Setup's "Now Playing" row and every path of OPPO USB
// Music's own (its "reopen", the USB audio input's SETUP, OMUSIC's watch) take OPPO Music (server.conf SERVER=); only
// the Emby tile takes Emby (emby.conf EMBY=). One source per tile, no hub. The page asks the helper "tv on <lang>"
// for OPPO Music as before, "tv on <lang> emby" for Emby; the helper polls that source's server and writes "src emby"
// as scene.txt's first line for it; the page applies only a scene of its own source (none = OPPO Music), and starts
// blank (scene and image cache emptied) when its source changed since it was last shown.
enum { SRC_MUSIC = 0, SRC_EMBY = 1 };
static int src_route(u32 src, int music, int on_usb, int is205)   // the Emby tile never switches the input
{
    return src == SRC_EMBY ? TR_NONE : tile_route(music, on_usb, is205);
}
static void tv_on_arg(char *d, int fr, u32 src)  // "fr" / "en", " emby" after it for Emby
{
    const char *a = fr ? "fr" : "en", *b = src == SRC_EMBY ? " emby" : "";
    u32 k = 0;
    while (*a) d[k++] = *a++;
    while (*b) d[k++] = *b++;
    d[k] = 0;
}
static int scene_src_ok(const char *buf, u32 src)   // scene.txt is of that source (its "src" first line; none: music)
{
    if (!spre(buf, "src ")) return src == SRC_MUSIC;
    const char *v = buf + 4;
    int emby = spre(v, "emby") && (v[4] == '\n' || v[4] == '\r' || v[4] == 0 || v[4] == ' ');
    return emby ? src == SRC_EMBY : src == SRC_MUSIC;
}
// Setup's resume: does the page come (its menu hidden at once)? OPPO Music's paths as before (app=music: a tile's OK,
// the server's reopen, the USB audio input); the Emby tile's OK (want_row with the Emby source) whatever the app
static int page_due(int music, u32 src, u32 want_row, u32 reopen, int on_usb)
{
    return (music && (want_row || reopen || on_usb)) || (want_row && src == SRC_EMBY);
}
// Back to the Emby page after a film (omenu.c fw_*; header versions 29, 30). A film started from the page is a DLNA
// push: "playback" is resumed (_am_resume_app 0x7a8b78 pauses the page's host, Setup or OMUSIC, and pushes it on the
// AM's stack); at the stop the playback app resumes "mediac" itself (its a_amb_resume_app("mediac"), map 04 §4)
// instead of pausing itself (which would pop the host back), so the Home menu comes back on the Emby tile [seen on the
// UDP-205, 08/12; the reason inferred]. A player timer (FW_TICK_MS, memory reads only) follows the app on top once the
// page is open with the Emby source: the page -> "playback" on top -> the Home menu; then, the Home menu settled and
// still on the Emby tile, the media centre's thread does what the tile's OK does (tile_ok(SRC_EMBY)). Seen on the
// UDP-205 (08/12, 1st try): the apps on top OMUSIC > mediac > playback (the DLNA start shows the Home menu a moment
// first), and the input word still 5 (USB audio) during the film: the push only puts the input back to 0 when the
// playback app's current media is an input (0x94450a), not from the Home menu. The 1st version refused "playback" on
// the USB input (FW_USB, taken for OPPO Music's) and gave up after 10 s (end 4): the input is no longer looked at.
// "playback" is also left on the AM's stack under "mediac" after the stop, so only the app on top counts, not the stack.
// Anything else on the way ends the watch: the page left for the Home menu (RETURN, HOME, the server's exit) or
// another app with no playback on top within FW_GRACE, the user already moved off the tile, Home's animations not over
// within FW_BUSY, power-off. Setup or the screen saver over the film keep it (the film comes back under them). Every
// open of the page arms it again. top: FWT_PAGE the host on top with the Emby page on, FWT_PB "playback", FWT_HOME
// "mediac", FWT_OTHER anything else (also the host with the page closed: OMUSIC's pause closes it before the switch).
enum { FW_IDLE, FW_OPEN, FW_LEFT, FW_PLAYING, FW_BACK };
enum { FWT_PAGE, FWT_PB, FWT_HOME, FWT_OTHER };
enum { FWE_ASKED = 1, FWE_HOME, FWE_OTHER, FWE_USB_V29, FWE_MOVED, FWE_BUSY, FWE_OFF, FWE_SEND, FWE_REFUSED };
#define FW_TICK_MS 250u
#define FW_GRACE 120u                      /* ticks (30 s): the page left, "playback" may still come (the DLNA start's
                                              own steps: the Home menu a moment, the server's session controller) */
#define FW_SETTLE 3u                       /* ticks (750 ms) of the Home menu on top before the tile's OK */
#define FW_BUSY 20u                        /* ticks (5 s) more at most for Home's animations to end */
#define FWM_ACT 0x1du                      /* to the media centre: the Emby tile's OK (omenu.c fw_act) */
struct fwrec { u32 ms; u8 ft, end, top, src; u8 stk[4]; };   // a transition (header version 30): ms since the arm,
                                           // from << 4 | to, FWE_* (0 none), the app on top (AM +0x120 id), the input
                                           // word, the AM's stack from its top (+0x554, depth +0x5f8; 0xff none)
struct fwact { u8 state, msg, end; };      // the next state; OM_MSG | msg to the media centre (0 none); end FWE_*, 0
static struct fwact fw_step(u32 st, u32 n, u32 top, int sel_emby, int busy)   // n: ticks in st, this one too
{
    struct fwact a = { (u8)st, 0, 0 };
    switch (st) {
    case FW_OPEN:
        if (top != FWT_PAGE) a.state = top == FWT_PB ? FW_PLAYING : FW_LEFT;
        break;
    case FW_LEFT:
        if (top == FWT_PAGE) { a.state = FW_OPEN; break; }
        if (top == FWT_PB) { a.state = FW_PLAYING; break; }
        if (n >= FW_GRACE) { a.state = FW_IDLE; a.end = top == FWT_HOME ? FWE_HOME : FWE_OTHER; }
        break;
    case FW_PLAYING:                                 // Setup, the saver over the film: still playing under them; the
        if (top == FWT_HOME) a.state = FW_BACK;      // page opened again arms the watch anew (omenu.c fw_req), so
        break;                                       // FWT_PAGE is not looked at (Setup's tv_on lags its resume)
    case FW_BACK:
        if (top == FWT_PB) { a.state = FW_PLAYING; break; }   // another playback (the next file), or back to it
        if (top != FWT_HOME) { a.state = FW_IDLE; a.end = FWE_OTHER; break; }   // (Setup by the user's SETUP...)
        if (n < FW_SETTLE) break;
        if (!sel_emby) { a.state = FW_IDLE; a.end = FWE_MOVED; break; }
        if (busy) { if (n >= FW_SETTLE + FW_BUSY) { a.state = FW_IDLE; a.end = FWE_BUSY; } break; }
        a.state = FW_IDLE; a.msg = FWM_ACT; a.end = FWE_ASKED;
        break;
    default:
        a.state = FW_IDLE;
        break;
    }
    return a;
}
static void fw_rec_fill(struct fwrec *r, const volatile u8 *am, u32 ms, u32 from, u32 to, u32 end, u32 src)
{                                          // memory reads only (as ws_fill)
    u32 act = *(const volatile u32 *)(am + 0x120), dep = *(const volatile u32 *)(am + 0x5f8);
    r->ms = ms; r->ft = (u8)(from << 4 | (to & 15)); r->end = (u8)end;
    r->top = (u8)(act < 0x28 ? act : 0xff); r->src = (u8)(src < 0xff ? src : 0xff);
    for (u32 j = 0; j < 4; j++) {
        u32 id = j < dep && dep <= 40 ? *(const volatile u32 *)(am + 0x554 + 4 * (dep - 1 - j)) : 0xff;
        r->stk[j] = (u8)(id < 0x28 ? id : 0xff);
    }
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
// fav: H.fav (3 failed, H.fav_err: the Emby tile, "Emby tile unavailable (error <n>)"; Favourites stayed)
struct bmwords { const u16 *row, *tile, *err, *fav; };   // "Setup row unavailable", "tile unavailable", " (error ",
                                                        // "Emby tile unavailable" (0: as "tile unavailable")
static int bm_line2(u16 *d, u32 n, u32 row, i32 row_err, u32 tile, i32 tile_err, u32 fav, i32 fav_err,
                    const struct bmwords *w)
{
    d[0] = 0;
    if (row == 3) { wcat(d, n, w->row); wcat(d, n, w->err); ncat(d, n, row_err); acat(d, n, ")"); }
    if (tile == 3) {
        if (d[0]) wcat(d, n, u" · ");
        wcat(d, n, w->tile); wcat(d, n, w->err); ncat(d, n, tile_err); acat(d, n, ")");
    }
    if (fav == 3) {
        if (d[0]) wcat(d, n, u" · ");
        wcat(d, n, w->fav ? w->fav : w->tile); wcat(d, n, w->err); ncat(d, n, fav_err); acat(d, n, ")");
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
struct sc_spec { u8 on, style, pitch; i32 x, y, w, h; u32 n, col; };   // "spectrum" (patch 1.5.10): its box, bars,
                                     // colour, style (1.5.16: 0 thin bars, 1 / 2 segmented), (1.5.22) segment pitch (0 auto)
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
    struct sc_spec spec;          // drawn only with the flag file spectrum-test.on, in OMUSIC (omenu.c sp_*)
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
// "spectrum <x> <y> <w> <h> <bars> <colour>" (t: the line's tokens): colour rrggbb (opaque) or aarrggbb; bars 4..SP_MAX;
// the box inside the screen (it is repainted alone, 25 times a second) and wide enough for bars of at least 2 px
#define SP_MAX 48
#define SP_PK 4                    // the peak caps' height (px); the bars rise to h - SP_PK - SP_GAP at most
#define SP_GAP 2
// Patch 1.5.16: an optional 8th field, the style: 0 (absent) the thin bars above; 1 the segmented "LED meter"
// look (a few wide bars of stacked horizontal segments, a faint track of the unlit segments, a thin peak line falling
// slowly; drawn above the page's background image only: under the other images, boxes and texts), bars 4..SP_MAX1,
// at least 8 px a slot, 32 px high; 2 the same without the track (cheaper to paint). (1.5.21) SP_MAX1 24 -> 48, as
// many as style 0 and the datagram's bands: thinner bars (D at 44 bars: slots of 40 px, not 80)
#define SP_MAX1 48
// Patch 1.5.20: style 3, mirrored: the bars grow up AND down from the box's horizontal centre line (each half the
// box's height less the centre gap), the lower half dimmer, a peak line each side; bars 4..SP_MAX1, 64 px high at least.
// Styles 1..3 take the look of the owner's mock-up (thick segments: pitch h / 14 in 8..20 px, gap pitch / 4, a 4 px
// peak line in the middle of its row, shown only above the bar)
#define SP_STYLES 4
// Patch 1.5.22: an optional 9th field after the style, the segment pitch in px (styles 1..3: thinner slices, the
// Zidoo look; the owner found 14 rows of 20 px too thick): 1..3 taken as 4, over 20 as 20, 0 or absent the rule of
// 1.5.20 (h / 14 in 8..20); not digits: the line is not drawn; ignored by style 0. spec_geom scales the slice and gap
#define SP_PMIN 4
#define SP_PMAX 20
static void spec_parse(struct sc_spec *x, char t[][40])
{
    u32 k = 0;
    while (t[6][k]) k++;
    x->x = atoi_s(t[1]); x->y = atoi_s(t[2]); x->w = atoi_s(t[3]); x->h = atoi_s(t[4]); x->n = atou(t[5]);
    x->col = hex32(t[6]) | (k == 6 ? 0xff000000u : 0);
    x->style = (u8)(t[7][0] >= '0' && t[7][0] < '0' + SP_STYLES && !t[7][1] ? t[7][0] - '0' : t[7][0] ? 0xff : 0);
    u32 pd = 0, pv = 0;                          // (1.5.22) the pitch: digits only, at most 3
    while (t[8][pd] >= '0' && t[8][pd] <= '9' && pd < 4) pv = pv * 10 + (u32)(t[8][pd++] - '0');
    if (t[8][pd] || pd > 3) x->style = 0xff;     // not a number: not drawn
    x->pitch = (u8)(!pv ? 0 : pv < SP_PMIN ? SP_PMIN : pv > SP_PMAX ? SP_PMAX : pv);
    x->on = (k == 6 || k == 8) && x->n >= 4 && x->n <= SP_MAX && x->x >= 0 && x->y >= 0 && x->w > 0 && x->h > SP_PK + SP_GAP + 8
            && x->x + x->w <= 1920 && x->y + x->h <= 1080 && (u32)x->w >= x->n * 3;
    if (x->style == 0xff || (x->style && (x->n > SP_MAX1 || (u32)x->w < x->n * 8 || x->h < (x->style == 3 ? 64 : 32)))) x->on = 0;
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
            else if (!scmp(t[0], "spectrum") && t[6][0]) spec_parse(&s->spec, t);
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
// ---- the spectrum (patch 1.5.10, flag file spectrum-test.on, OMUSIC only; omenu.c sp_*) ---------------------------
// The scene's "spectrum" box holds n bars (one icon widget each, resized every tick) with a peak cap over each (one icon
// each). The levels here are FAKE (spec_fake: a sine / noise pattern, no data feed) to judge the look, the smoothness
// and the player's repaint rate; spectrum-study.md has the study and the data feed proposed. Geometry: n slots of
// w / n px, a bar slot * 4 / 5 wide (the rest the gap; at least 1 px), the leftover px split on both sides.
// Style 1 / 2 (1.5.16): slots of w / n px, a gap of slot / 16 (2..8 px) between the bars; segments every pitch =
// max(4, h / 64) px, seg = pitch * 3 / 5 px high (at least 2), the rest a gap; rows = (h + gap) / pitch of them, the
// top one kept for the peak line: a bar reaches top = (rows - 1) * pitch px of levels, shown in whole segments.
// first bar's x, slot, bar width, max bar height (px, the level's range); styles 1..3: segment pitch, segment, gap
// between segments, rows (per half in style 3), the peak line's height, the bars' base (y: style 1 / 2 the box's
// bottom, style 3 the upper half's bottom = mid - hg; the lower half is its mirror around mid), mid, half centre gap
struct spgeom { i32 x0, slot, bw, top, pitch, seg, sgap, rows, pkh, base, mid, hg; };
static void spec_geom(const struct sc_spec *x, struct spgeom *g)
{
    g->slot = (i32)udiv((u32)x->w, x->n);
    i32 gap = x->style ? (i32)udiv((u32)g->slot * 3, 20) : (i32)udiv((u32)g->slot, 5);   // (1.5.20) the mock-up's
    if (gap < (x->style ? 2 : 1)) gap = x->style ? 2 : 1;
    if (x->style && gap > 12) gap = 12;          // (1.5.21) kept for 48 bars: 3/20 of the slot scales with it (1760 px:
                                                 // 22 bars 12 px, 44 bars 6, 48 bars 5; 1120 px / 48: 3; 8 px slots: 2)
    g->bw = g->slot - gap;
    g->x0 = x->x + (x->w - g->slot * (i32)x->n + gap) / 2;
    g->top = x->h - SP_PK - SP_GAP;
    g->pitch = g->seg = g->sgap = g->rows = g->pkh = g->hg = 0;
    g->base = g->mid = x->y + x->h;
    if (!x->style) return;
    g->pitch = (i32)udiv((u32)x->h, 14);
    if (g->pitch < 8) g->pitch = 8;
    if (g->pitch > 20) g->pitch = 20;
    if (x->pitch) g->pitch = x->pitch;           // (1.5.22) the scene's, 4..20
    for (;;) {
        // the gap between segments: auto pitch / 4 (1.5.20, kept as it was); a scene's pitch 2/7 of it rounded (~28 %:
        // 4..7 px 2, 8 2, 9..12 3, 13..16 4..5, 20 6), never under 2 px; the slice the rest (at least 2 px at pitch 4)
        if (x->pitch) g->sgap = (g->pitch * 2 + 3) / 7 < 2 ? 2 : (g->pitch * 2 + 3) / 7;
        else g->sgap = g->pitch / 4 < 2 ? 2 : g->pitch / 4;
        g->seg = g->pitch - g->sgap;
        g->pkh = g->seg < 4 ? g->seg : 4;        // the peak line: 4 px (the slice's height under 4 px)
        i32 avail = x->h;
        if (x->style == 3) {                     // the centre gap: 2 hg (a 3 px line fits in it)
            g->hg = g->sgap + 2; g->mid = x->y + x->h / 2; g->base = g->mid - g->hg;
            avail = x->h / 2 - g->hg;
        }
        g->rows = (i32)udiv((u32)(avail + g->sgap), (u32)g->pitch);
        // (1.5.22) a scene's pitch too big for the box (fewer than 3 rows, as the auto rule's least: style 3 at
        // 64 px): one px less until 3 fit (at 4 px they always do: 32 px boxes 8 rows, style 3 at 64 px 7 a half)
        if (!x->pitch || g->rows >= 3 || g->pitch <= SP_PMIN) break;
        g->pitch--;
    }
    g->top = (g->rows - 1) * g->pitch;
}
// a level (px) in whole segments (rounded), and where a bar of k segments and its peak line of kp go (offsets up from
// the box's bottom): the bar k * pitch - sgap px high, its last segment ending at the bottom; the peak line (seg px)
// on row kp (0 = the lowest), never under the bar's top segment, none while kp is 0
static i32 seg_rows(const struct spgeom *g, i32 px) { return px <= 0 ? 0 : (i32)udiv((u32)(px + g->pitch / 2), (u32)g->pitch); }
static i32 seg_bar_h(const struct spgeom *g, i32 k) { return k > 0 ? k * g->pitch - g->sgap : 0; }
static i32 seg_peak_up(const struct spgeom *g, i32 kp) { return (kp + 1) * g->pitch - g->sgap; }   // its top, above the bottom
// (1.5.19) Where a bar / its peak line are on screen (y1: the box's bottom; h, p: px in style 0, segments in 1 / 2;
// <= 0: hidden, the -1 of a bar not placed yet too), and the rows a frame changed: each moved bar adds the band between
// its old and new tops, each moved peak its old and new lines. The frame's repaint is the moved bars' columns times
// those rows, not the box's height: the falling bars of a quiet passage cost a few rows, not 216 (or 650).
static i32 sp_bar_top(const struct spgeom *g, int st, i32 y1, i32 h) { return h <= 0 ? y1 : y1 - (st ? seg_bar_h(g, h) : h); }
static void sp_cap_rows(const struct spgeom *g, int st, i32 y1, i32 p, i32 *a, i32 *b)
{
    if (p <= 0) { *a = *b = y1; return; }
    if (st) { *a = y1 - seg_peak_up(g, p) + (g->seg - g->pkh) / 2; *b = *a + g->pkh; }   // (1.5.20) a line in its row
    else { *a = y1 - p - SP_GAP - SP_PK; *b = *a + SP_PK; }
}
static void sp_acc(i32 *lo, i32 *hi, i32 a, i32 b)   // [min, max) of a and b into lo / hi; nothing when a == b
{
    if (a > b) { i32 t = a; a = b; b = t; }
    if (a == b) return;
    if (a < *lo) *lo = a;
    if (b > *hi) *hi = b;
}
// (1.5.20) a peak shown only above its bar (styles 1..3, in rows): else none
static i32 seg_peak_shown(i32 h, i32 p) { return p > h ? p : 0; }
// the mirror of the rows [a, b) around mid (style 3's lower half)
static void sp_mirror(i32 mid, i32 a, i32 b, i32 *c, i32 *d) { *c = 2 * mid - b; *d = 2 * mid - a; }
// the lower half's colours (the mock-up: bars at 0.42 / 0.8 of the upper alpha, the peak 0.6 / 0.97)
static u32 sp_dim(u32 argb, u32 num) { return (argb & 0xffffff) | ((argb >> 24) * num >> 5) << 24; }
// What a new spectrum line changes (1.5.20): nothing, only the colour (a new track's: the templates made again in the
// new colour, swapped in, the old ones freed; no widget made, the bars keep their levels), or the box / bars / style
// (the bars hidden and placed again)
enum { SPC_SAME, SPC_COLOUR, SPC_GEOM };
static int sp_change(const struct sc_spec *o, const struct sc_spec *n)
{
    if (!o->on || o->x != n->x || o->y != n->y || o->w != n->w || o->h != n->h || o->n != n->n || o->style != n->style
        || o->pitch != n->pitch) return SPC_GEOM;     // (1.5.22) a new pitch: the striped templates made again
    return o->col != n->col ? SPC_COLOUR : SPC_SAME;
}
// The icon pool (1.5.21): bars [0, SP_MAX) and their peaks (one icon each, a striped template: never one per
// segment), made at the first spectrum; the lower set [SP_MAX, 2 SP_MAX) of both, made the first time style 1 or 3
// is drawn: style 3's lower half (icon SP_MAX + i mirrors icon i), style 1's tracks (bar icon SP_MAX + i, static;
// its peak icons unused, hidden). Widgets: 2 SP_MAX (96), 4 SP_MAX (192) once style 1 or 3 was drawn; never more.
#define SP_ICONS (2 * SP_MAX)
// the template (index into struct sptpls) icon i (0 .. SP_ICONS - 1; peak: its peak icon) shows in a style: upper
// bars 0, upper peaks 1; lower: style 3 its own two (2, 3), style 1 the track (2) and, for its unused peak icons, the
// peaks' (1); styles 0 / 2 the upper ones. Every icon made points to a live template (none to a freed one)
static u32 sp_tpl_of(u32 style, u32 i, u32 peak)
{
    if (i < SP_MAX || (style != 1 && style != 3)) return peak ? 1 : 0;
    return style == 3 ? (peak ? 3 : 2) : (peak ? 1 : 2);
}
// The templates in use (bars, peaks, style 1's track or style 3's lower bars, style 3's lower peaks) replaced by a new
// set: the new ones first (the icons point to them), then the old ones freed; any of the new set missing: all of it
// freed, the old set kept. Returns 0, or -1 (nothing changed). made: templates alive (+828).
struct sptpls { u32 t[4]; };
static int sp_swap(struct sptpls *cur, struct sptpls *nw, u32 need, u32 *made, void (*fr)(u32))
{
    u32 ok = 1;
    for (u32 k = 0; k < need; k++) if (!nw->t[k]) ok = 0;
    struct sptpls *gone = ok ? cur : nw;
    for (u32 k = 0; k < 4; k++) if (gone->t[k]) { fr(gone->t[k]); gone->t[k] = 0; (*made)--; }
    if (!ok) return -1;
    *cur = *nw;
    return 0;
}
// Levels in px << 8. A bar rises to its target at once and falls by h per SP_FALL_MS; its peak stays SP_HOLD_MS, then
// falls by h per SP_PFALL_MS, never under its bar. dt: ms since the last step (clamped: a late tick is not a jump).
#define SP_FALL_MS 700
#define SP_PFALL_MS 1400
#define SP_HOLD_MS 500
// What a style needs (1.5.16): templates alive (bars, peaks, style 1's track) and widgets still to make ((1.5.21) the
// lower set for style 1 or 3 the first time: lower_made 0). A style change frees the old templates first: their count
// stays this.
static u32 sp_need_tpls(u32 style) { return style == 1 ? 3 : style == 3 ? 4 : 2; }   // style 3: + the lower half's two
static u32 sp_need_widgets(u32 style, u32 lower_made) { return (style == 1 || style == 3) && !lower_made ? SP_ICONS : 0; }
// Style 1 / 2: the peak line held SP_HOLD1_MS, then falling by h per SP_PFALL1_MS (slower)
#define SP_HOLD1_MS 800
#define SP_PFALL1_MS 2500
struct spdyn { u32 n; i32 h; u32 hold_ms, pfall_ms; i32 lvl[SP_MAX], pk[SP_MAX]; u32 hold[SP_MAX]; };
static void spec_reset(struct spdyn *d, u32 n, i32 h)
{
    memset(d, 0, sizeof(*d)); d->n = n; d->h = h; d->hold_ms = SP_HOLD_MS; d->pfall_ms = SP_PFALL_MS;
}
static void spec_reset_style(struct spdyn *d, u32 n, i32 h, u32 style)
{
    spec_reset(d, n, h);
    if (style) { d->hold_ms = SP_HOLD1_MS; d->pfall_ms = SP_PFALL1_MS; }
}
static void spec_step(struct spdyn *d, const i32 *tgt, u32 dt)
{
    if (dt > 200) dt = 200;
    i32 fall = (i32)udiv((u32)d->h * dt << 8, SP_FALL_MS), pfall = (i32)udiv((u32)d->h * dt << 8, d->pfall_ms);
    for (u32 i = 0; i < d->n && i < SP_MAX; i++) {
        i32 t = tgt[i] < 0 ? 0 : tgt[i] > d->h ? d->h : tgt[i];
        t <<= 8;
        if (t >= d->lvl[i]) d->lvl[i] = t; else { d->lvl[i] -= fall; if (d->lvl[i] < t) d->lvl[i] = t; }
        if (d->lvl[i] >= d->pk[i]) { d->pk[i] = d->lvl[i]; d->hold[i] = d->hold_ms; }
        else if (d->hold[i] > dt) d->hold[i] -= dt;
        else { d->hold[i] = 0; d->pk[i] -= pfall; if (d->pk[i] < d->lvl[i]) d->pk[i] = d->lvl[i]; }
    }
}
// the phases a slow tick is put down to (1.5.11): every phase of pm[8] (ms) that took 10 ms or more, else the
// longest one
static u32 sp_bits(const u32 *pm)
{
    u32 bits = 0, top = 0;
    for (u32 k = 0; k < 8; k++) { if (pm[k] >= 10) bits |= 1u << k; if (pm[k] > pm[top]) top = k; }
    return bits ? bits : 1u << top;
}
// x, y, w, h as a rectangle {l, t, r, b} cut to the screen; 0 when nothing is left (c_wgl_repaint refuses it)
static int rect_clip(int *r, i32 x, i32 y, i32 w, i32 h)
{
    r[0] = x < 0 ? 0 : x; r[1] = y < 0 ? 0 : y; r[2] = x + w > 1920 ? 1920 : x + w; r[3] = y + h > 1080 ? 1080 : y + h;
    return r[2] > r[0] && r[3] > r[1];
}
// The real levels (patch 1.5.13): UDP datagrams from OPPO USB Music to the player's port SP_PORT, 25 a second
// while the scene has a spectrum box (scene.md): "OMSP", seq (u32 big-endian), n (u8, bands 4..48), flags (u8, bit 0
// audio flowing), n levels (u8 0..255); a longer datagram is taken (its tail ignored), a shorter one is bad. The page
// drains its non-blocking socket every tick and keeps the newest frame. Idle (targets 0: the bars fall and stay down)
// without a valid frame for SP_IDLE_MS or with flags bit 0 clear. Sequence: a frame older than or equal to the last
// one taken (signed 32-bit difference: wraps) is dropped as old; a jump forward counts the frames between as lost;
// after SP_IDLE_MS without any, any seq is taken (the server restarted).
#define SP_PORT 47281
#define SP_IDLE_MS 1000
#define SP_HDR 10
struct spframe { u32 seq; u32 n, flags; u8 lv[SP_MAX]; };
static int sp_parse(const u8 *b, i32 len, struct spframe *f)   // 0, -1 bad magic, -2 bad length / band count
{
    if (len < 4 || b[0] != 'O' || b[1] != 'M' || b[2] != 'S' || b[3] != 'P') return -1;
    if (len < SP_HDR) return -2;
    u32 n = b[8];
    if (n < 4 || n > SP_MAX || (u32)len < SP_HDR + n) return -2;
    f->seq = (u32)b[4] << 24 | (u32)b[5] << 16 | (u32)b[6] << 8 | b[7];
    f->n = n; f->flags = b[9];
    for (u32 i = 0; i < n; i++) f->lv[i] = b[SP_HDR + i];
    return 0;
}
struct sprx { u32 have, seq, at, lost, old; };  // a frame taken, its seq and time (ms); frames lost, dropped as old
static int sp_accept(struct sprx *r, u32 seq, u32 now)   // 1 take this frame, 0 drop it (old)
{
    if (r->have && now - r->at <= SP_IDLE_MS) {
        i32 d = (i32)(seq - r->seq);
        if (d <= 0) { r->old++; return 0; }
        r->lost += (u32)d - 1;
    }
    r->have = 1; r->seq = seq; r->at = now;
    return 1;
}
static int sp_idle(const struct sprx *r, u32 flags, u32 now) { return !r->have || now - r->at > SP_IDLE_MS || !(flags & 1); }
// the bars' targets (px, 0..top) from nb bands: bar i the loudest of its bands (bands i * nb / nbars .. (i + 1) * nb /
// nbars, at least one); all 0 when idle
static void sp_targets(const u8 *lv, u32 nb, u32 nbars, i32 top, i32 *tgt, int idle)
{
    for (u32 i = 0; i < nbars && i < SP_MAX; i++) {
        u32 a = udiv(i * nb, nbars), b = udiv((i + 1) * nb, nbars), m = 0;
        if (b <= a) b = a + 1;
        for (u32 k = a; k < b && k < nb; k++) if (lv[k] > m) m = lv[k];
        tgt[i] = idle || !nb ? 0 : (i32)udiv(m * (u32)top, 255);
    }
}
// a sine of the phase p (1024 a turn), -256..256 (two parabolas)
static i32 spec_sin(u32 p) { i32 x = (i32)(p & 511); i32 y = (x * (512 - x)) >> 8; return p & 512 ? -y : y; }
// the fake level of bar i of n at t ms, 0..h: louder low bars, a kick every 512 ms on the lowest quarter, two waves
// across the bars, noise changing every 32 ms
static i32 spec_fake(u32 t, u32 i, u32 n, i32 h)
{
    u32 r = udiv(i << 10, n);                                    // the bar's place, 0..1023
    i32 v = 560 - (i32)(r >> 1);                                 // the tilt: 560 .. 49
    u32 env = 255 - ((t & 511) >> 1); env = env * env >> 8;      // the kick's envelope, 0..254
    if (r < 256) v += (i32)(env * (256 - r) >> 7);               // up to +508 on the lowest bar
    v += spec_sin((t * 602 >> 10) + r * 2) * 3 >> 2;             // +-192, one turn in ~1.7 s, two across the bars
    v += spec_sin((t * 1500 >> 10) - r * 5) >> 2;                // +-64, faster, the other way
    u32 z = (t >> 5) * 2654435761u + i * 40503u; z ^= z >> 15; z *= 2246822519u; z ^= z >> 13;
    v += (i32)(z & 255) - 128;                                   // noise +-128
    if (v < 0) v = 0;
    if (v > 1023) v = 1023;
    return (v * h) >> 10;
}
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
    case 0x9f003: return "";                                 // RETURN (BTN_RETURN)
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
// A key message for the page (msg 0x103 down / 0x104 up / 0x105 repeat), whichever app hosts it: TK_NO not the page's
// (the page is off, or a key it does not take), TK_TAKEN taken with nothing to do (the up of a key it took down; a
// repeat or up of any of its keys), TK_KEY handle it (tv_key: a key going down, a held arrow repeating). down: the key
// the page last took down (its up is taken even after the page went: RETURN's up after RETURN closed it).
enum { TK_NO, TK_TAKEN, TK_KEY };
static int tv_keyact(u32 msg, u32 k, int on, u32 *down)
{
    if (msg == 0x104 && k == *down && k) { *down = 0; return TK_TAKEN; }
    if (!on || !tv_keyword(k)) return TK_NO;
    if (msg == 0x103) { *down = k; return TK_KEY; }
    if (msg == 0x105 && k >= 0x3f000 && k <= 0x3f003) return TK_KEY;
    return TK_TAKEN;
}
// Which app's widgets the TV page is made of, for this boot (its widgets belong to the WGL client of the thread that
// made them, map 01 §9: they cannot move): none yet, Setup (the published page), OMUSIC (omapp.h). The page is bound
// to the first host that builds it. om_hosts: the page is OMUSIC's, or will be (OMUSIC registered with its init not
// failed, nothing built yet): Setup's resume then leaves the page alone (no page on the USB input's SETUP key; the
// server's "reopen" brings OMUSIC back instead).
enum { TVH_NONE, TVH_SETUP, TVH_OMUSIC };
static int om_hosts(u32 host, u32 app, i32 init_err) { return host == TVH_OMUSIC || (host == TVH_NONE && app == 2 && !init_err); }
// x_wgl_dispatch_event's rule (0x6bf7cc: a 0x103 / 0x105 with a non-zero tick, the client's tolerance not -1, is dropped
// when (sys tick now - its tick) x the tick period > the tolerance; x_os_get_sys_tick 0x780af4 counts CLOCK_MONOTONIC in
// periods of x_os_get_sys_tick_period 0x780b68 ms; c_wgl_set_delay_tolerance(100) as every UI app), for the keys OMUSIC
// hands to the page itself instead of dispatching them. Applied to repeats only (mask): a key pressed while the
// thread decodes an image (a batch may take more than 100 ms) is kept, a held arrow's backlog is not.
#define KS_DOWN 1u
#define KS_RPT 2u
static int key_stale(u32 msg, u32 tick, u32 now, u32 period, u32 tol, u32 mask)
{
    if (!tick || tol == 0xffffffffu) return 0;
    if (!((msg == 0x103 && (mask & KS_DOWN)) || (msg == 0x105 && (mask & KS_RPT)))) return 0;
    return tol < period * now - tick * period;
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

// ---- the OMUSIC native application (omapp.h): its registration record and its decisions --------------------------
// An application of the player's own (the 20th: 19 are registered today), off unless the flag file OMA_FLAG is in the
// patch's folder. Record layout and limits: a_amb_register_app 0x7aa450 (checks), the AM's start 0x7a7798 (what it
// copies into the AEE descriptor), the AEE's queue / app object 0xb6b1cc / 0x6dd964 (message count and threads must be
// non-zero, max memory >= min memory) [all read in the code]. Values copied from the stock UI app AUD_MENU
// (aud_menu_app_register 0xa8dd3c) except: max message size 0x100 (AUD_MENU's 0x40 is below the screen saver's 0xf0-byte
// 0x10240 message, which then cannot be sent: the saver never starts over AUD_MENU; ours must let it), stack 0xa000,
// priority 0xaf (Setup's), handles 0x400 (room for the TV page's ~110 widgets and templates later), no system key.
#define OMA_NAME "OMUSIC"
#define SS_NAME "scrn_svr"                 /* the screen saver app (its AM name, 0xa5416e) */
#define OMA_FLAG "omusic-app.on"           /* in the patch's folder: the app is registered at the next start */
#define OMA_REC 0xd8
#define OMA_KEY_HOME 0x8f002u              /* BTN_MEDIACENTER (IP control's #HOM) */
#define OMA_KEY_SETUP 0x8f001u             /* BTN_HOMEMENU (#SET) */
#define OMA_KEY_RETURN 0x9f003u            /* BTN_RETURN (#RET) */
static void put16(u8 *r, u32 o, u32 v) { r[o] = (u8)v; r[o + 1] = (u8)(v >> 8); }
static void put32(u8 *r, u32 o, u32 v) { put16(r, o, v & 0xffff); put16(r, o + 2, v >> 16); }
static u32 get16(const u8 *r, u32 o) { return (u32)r[o] | (u32)r[o + 1] << 8; }
static u32 get32(const u8 *r, u32 o) { return get16(r, o) | get16(r, o + 2) << 16; }
// cb: init, exit, pause, resume, process_msg (Thumb addresses, bit 0 set); syskey: the +0xd0 system-key hook
static void oma_record(u8 *r, const u32 cb[5], u32 syskey)
{
    for (u32 i = 0; i < OMA_REC; i++) r[i] = 0;
    for (u32 i = 0; OMA_NAME[i]; i++) r[8 + i] = (u8)OMA_NAME[i];   // +0x08 name (+0x00 / +0x04: AMB list links)
    for (u32 i = 0; i < 5; i++) put32(r, 0x1c + 4 * i, cb[i]);       // +0x1c init exit pause resume process_msg
    put32(r, 0x30, 0xf);                   // +0x30 u64 flags (every app: 0xf, 0)
    put32(r, 0x38, 0xa000);                // +0x38 stack: Setup's (AUD_MENU 0x2000; at most 0x19000): the TV page decodes
                                           // JPEG / PNG in this thread as it does in Setup's (1.5.4's skeleton: 0x8000)
    r[0x3c] = 0xaf;                        // +0x3c thread priority (> 0x7c; Setup 0xaf, AUD_MENU 0xb4)
    put16(r, 0x3e, 0x14);                  // +0x3e (AUD_MENU, nf_stub: 0x14)
    put32(r, 0x48, 0xa000);                // +0x48 / +0x4c min / max memory (AUD_MENU; partitions are a no-op)
    put32(r, 0x4c, 0xa000);
    put16(r, 0x5a, 0x400);                 // +0x5a our AEE's handle quota (widgets, templates, screen, plane, client)
    put16(r, 0x5c, 1);                     // +0x5c threads (must be >= 1: the AEE's app object, 0x6dd9e0)
    put16(r, 0x5e, 4);                     // +0x5e semaphores, +0x60 queues, +0x62 / +0x64 (AUD_MENU)
    put16(r, 0x60, 1);
    put16(r, 0x62, 0x14);
    put16(r, 0x64, 0x40);
    put16(r, 0x68, 0x20);                  // +0x68 our queue: messages (must be >= 1, 0xb6b1cc)
    put16(r, 0x6a, 0x100);                 // +0x6a its max message size (>= 0xf0: the screen saver's 0x10240)
    put16(r, 0xc0, 0);                     // +0xc0 no system key of our own (HOME / SETUP stay mediac's / Setup's)
    put32(r, 0xd0, syskey);                // +0xd0 system-key hook (AM thread); +0xc8 / +0xcc / +0xd4 none
}
// What a_amb_register_app 0x7aa450 refuses (-2; a name already registered: -4, not checked here) and what would make
// the AM's start fail later (-3): our record passes these, the host tests check it.
static int amb_record_ok(const u8 *r)
{
    u32 n = 0;
    while (n < 17 && r[8 + n]) n++;
    if (n == 0 || n > 16) return -2;
    for (u32 i = 0; i < 5; i++) if (!get32(r, 0x1c + 4 * i)) return -2;
    if (get32(r, 0x38) > 0x19000 || r[0x3c] <= 0x7c || get16(r, 0x3e) > 0x400) return -2;
    if (get32(r, 0x48) > 0x100000 || get32(r, 0x4c) > 0x1e00000 || get32(r, 0x54) || get32(r, 0x50)) return -2;
    if (get16(r, 0x58) > 0x400 || get16(r, 0x5a) > 0xc00 || get16(r, 0x5c) > 0x10 || get16(r, 0x5e) > 0x10 ||
        get16(r, 0x60) > 0x10 || get16(r, 0x62) > 0x400 || get16(r, 0x64) > 0xc00 || get16(r, 0x68) > 0x400 ||
        get16(r, 0x6a) > 0xc00) return -2;
    if (!get16(r, 0x5c) || !get16(r, 0x68) || get32(r, 0x4c) < get32(r, 0x48) || get16(r, 0xc0) > 10) return -3;
    if (get16(r, 0x6a) < 0xf0) return -3;   // the screen saver's message would not fit (its send fails, no saver)
    return 0;
}
// The application manager's remaining AEE handles before we register (read-only; INFERRED that this is the right
// budget, see omapp.h): app_mngr has 32 (its record +0x5a = 0x20, 0x7a9ea4); every started app takes one from it
// (c_app_start 0xb6b650 grabs it in the AM's thread, which starts the apps). left = its AEE app object +0x72, low =
// +0x92 (the lowest it has been, aee_grab_handle_resource 0x6ddcc8); napps = t_g_am +0x118. Our start needs one; we
// want OMA_MIN_LEFT so that at least 3 stay for the firmware after it (map 03 estimates 6 left today: 26 of 32 used).
// 0 ok; -6 values that cannot be that object's (the inference would be wrong: refuse); -7 too few left; -8 apps table.
#define OMA_MIN_LEFT 4
#define AM_HANDLES 0x20
#define AM_MAX_APPS 40                     /* the AM refuses a registration when it has more than 0x27 (0x7a91a8 op 5) */
static int oma_budget(u32 left, u32 low, u32 napps)
{
    if (left > AM_HANDLES || low > left) return -6;
    if (left < OMA_MIN_LEFT) return -7;
    if (napps == 0 || napps + 1 >= AM_MAX_APPS) return -8;   // one slot kept free after ours
    return 0;
}
// A key our WGL callback posted ({0, msg, key, tick}, in our own thread): 0 to the focused widget
// (c_wgl_dispatch_event), 1 RETURN pressed: back (a_amb_pause_app: the AM resumes what was under us, Home when the
// tile opened us), 2 dropped (RETURN's release / repeat; anything while paused)
enum { OMA_DISPATCH, OMA_BACK, OMA_DROP };
static int oma_key(u32 msg, u32 key, int paused)
{
    if (paused || msg < 0x103 || msg > 0x105) return OMA_DROP;
    if (key == OMA_KEY_RETURN) return msg == 0x103 ? OMA_BACK : OMA_DROP;
    return OMA_DISPATCH;
}
// The +0xd0 hook (AM thread, only while we are the active app; 0 means "consumed": _am_system_key_event 0x7a7e20
// returns at once, nothing else of the key happens): 1, the AM goes on as for any app (SETUP: Setup over us, and back
// to us when it closes; HOME: the media centre). For HOME we first take ourselves off the AM's app stack (async, as
// Setup and AUD_MENU do for HOME), so that leaving Home later does not bring us back. Only the server's SETUP after a
// switch we already came back from (eat, om_eat_setup) is consumed.
static int oma_syskey(u32 key, int eat, int *remove)
{
    *remove = key == OMA_KEY_HOME;
    return !(eat && key == OMA_KEY_SETUP);
}
// The switch to the USB audio input under OMUSIC's page (patch 1.5.6). A playback the page started switches the input
// (the server's #SIS 5): avinput_set_source_idx (0xac6370) sets the input (0x19a93fc) before it posts the switch to
// the playback app, whose pb_start_media_in_playback (0x8e18c8) first asks the AM to resume "playback" (async), then
// draws the input's screen; the AM pauses the app on top (us) and resumes "playback" over it: its screen comes. So our
// pause is the switch's when the page was open, the input is the USB one now and was not at our last resume
// (om_switch_pause): we hide that screen's banner and ask for our own resume at once (omapp.h oma_back). The server
// still sends the SETUP key ~2.5 s after its "reopen" line (made for the page in Setup); once we are back on top it
// is consumed instead of bringing Setup's menu over us (om_eat_setup): only in state OMB_BACK (our resume after that
// pause came), the helper's "reopen" flag set (H.tv_reopen: the server's line is there), within OMB_EAT_MS of our
// return (the server sends it once the playback has started: after the input settled, the AV receiver, the stream).
#define OMB_ASKED 1                        /* our resume asked from the switch's pause */
#define OMB_BACK 2                         /* that resume came: the server's SETUP to come is consumed */
#define OMB_EAT_MS 30000u                  /* as long as the server shows its "reopen" line */
static int om_switch_pause(int page_on, int usb_now, int usb_at_resume) { return page_on && usb_now && !usb_at_resume; }
static int om_eat_setup(u32 state, u32 reopen, u32 age_ms) { return state == OMB_BACK && reopen && age_ms < OMB_EAT_MS; }
// The Home tile's OK: 1 resume OMUSIC, 0 the page in Setup as before. Only once registered and when our init did not
// fail, and not when this boot's page was already made in Setup (host TVH_SETUP: a fallback before); and before our
// first start (it takes the AM's handle) only while the budget still holds.
static int oma_route(u32 app, i32 init_err, int started, u32 left, u32 low, u32 host)
{
    if (app != 2 || init_err || host == TVH_SETUP) return 0;   // the page already made of Setup's widgets: stays there
    return started || oma_budget(left, low, 1) == 0;
}
// Setup's resume with the server's "reopen" while the page is, or will be, OMUSIC's (om_hosts; patch 1.5.8): the page
// made in OMUSIC this boot -> Setup paused and OMUSIC resumed over the screen on top (OMR_REOPEN); OMUSIC registered
// but never opened since boot (a playback from the phone with the TV on Home right after a reboot: the helper's
// poller sets the flag, the server's SETUP opens Setup) -> its first start, as the tile's OK (oma_route: before the
// first start only while the AM's budget holds; budget_err: the budget could not be read) then the same reopen
// (OMR_FIRST); refused -> Setup's menu stays, as before (OMR_REFUSED, counted in app_fallbacks).
enum { OMR_NONE, OMR_REOPEN, OMR_FIRST, OMR_REFUSED };
static int om_reopen_how(u32 host, u32 app, i32 init_err, int started, int budget_err, u32 left, u32 low)
{
    if (host == TVH_OMUSIC) return OMR_REOPEN;
    if (!om_hosts(host, app, init_err)) return OMR_NONE;
    if (!started && budget_err) return OMR_REFUSED;
    return oma_route(app, init_err, started, left, low, host) ? OMR_FIRST : OMR_REFUSED;
}
// The reopen watch (patch 1.5.9): the page closed, a playback from the phone. The server switches the player to its
// USB input (that input's screen comes) and makes "reopen" pending; the helper's poller sets H.tv_reopen. Before
// 1.5.9 only the server's SETUP key then acted (Setup's resume -> oma_reopen_first: Setup's menu flashed). Now a
// player timer (RQ_TICK_MS, its timer thread: memory reads, at most one message to the media centre; omenu.c rq_cb)
// sees the flag and asks the media centre's thread (OM_MSG | RQM_ACT) to resume OMUSIC over that screen, no key, no
// Setup (om_reopen_how decides as for Setup's path: the same budget / route checks). One flag, one decision. rq_step
// per tick: n its ticks in this state (1, 2...), flag H.tv_reopen, busy the flag is the page's own (OMUSIC on top,
// our page open, a switch pause of ours in progress or within RQ_SW_MS: the 1.5.6 path, whose server SETUP is then
// consumed by the +0xd0 hook, or Setup's path when our resume was refused), pb_usb "playback" on top with the USB
// input, usb_now the input is the USB one, pb_top "playback" on top, hid_ours its banner hidden by us, tried a hide
// already asked for this flag.
// IDLE -> (flag) WATCH, or DONE skipped when busy. WATCH: the USB input's screen on top -> ASKED (RQM_ACT); the flag
// there before the switch (the input not the USB one yet, "playback" not on top): its banner hidden once in advance
// (RQM_HIDE, as the tile's OK does before its switch: the screen then comes without it); "playback" on top with another
// input while our hide holds: shown again (RQM_SHOW); RQ_WATCH_TICKS without the screen: DONE expired. ASKED: the media
// centre's thread decides (DONE, or WATCH again when the screen went meanwhile). DONE: until the flag is cleared (by
// us when OMUSIC was asked, else by Setup's path or the helper's 45 s). A banner we hid is shown again (RQM_SHOW) when the
// flag goes without OMUSIC asked, or RQ_SHOW_TICKS after ASKED / DONE (our resume shows it, unseen, when it comes).
#define RQ_TICK_MS 100u
#define RQ_WATCH_TICKS 100u                /* 10 s for the USB input's screen to come after the flag */
#define RQ_SHOW_TICKS 20u                  /* 2 s for our resume to show a banner we hid */
#define RQ_SW_MS 10000u                    /* a switch pause of ours (1.5.6) this recent: the flag is the page's */
#define RQM_ACT 0x16u                      /* to the media centre: OMUSIC over the USB input's screen (omenu.c rq_act) */
#define RQM_HIDE 0x17u                     /* hide that input's banner before its screen comes (rq_hide) */
#define RQM_SHOW 0x18u                     /* the banner we hid shown again, painted (pb_show 3) */
#define RQM_WAKE 0x19u                     /* the screen saver on top: OMUSIC resumed over it (omenu.c rq_wake) */
// The screen saver (patch 1.5.12). The saver (scrn_svr, msg proc 0xa55288 case 0) starts over the active app on
// its idle timer, also over OMUSIC while the USB DAC input plays (its hold-offs are DLNA, Roon, gapless, HDMI-in, and
// "something plays without the audio-in bit 0x10": the USB DAC input has that bit), pausing us (0x10240 {4, 8} first).
// A key ends it: _scrn_svr_iom_nfy_fct 0xa54d90 posts 0x101c2, whose case pauses "scrn_svr" (a_amb_pause_app), and
// the AM's stack resumes what was under it. A playback started from the phone / the TV page then left the saver on
// screen. Now the same one flag (the helper's reopen flag: the server's "reopen" for that playback) with the saver on
// top (ss_top) asks the media centre's thread at once to resume OMUSIC over it (RQM_WAKE): the AM pauses the saver
// (scrn_svr_app_pause 0xa53c94 puts back the canvas mode and view, restarts its idle timer through 0xa54e84) as for a
// key, the firmware's own precedent being bd_exit_scrn_svr_app 0xaa7990 (a_amb_resume_app("mediac") over the saver).
// Once per flag (DONE until it is cleared); nothing without a flag, so a paused / stopped player keeps its saver.
// Patch 1.5.14: also the Home menu ("mediac") on top with the input already the USB one (the server's idle case:
// the player stopped on the USB input, nothing switches, no screen comes), once that has lasted RQ_HOME_TICKS (a
// switch's "playback" screen comes within it and goes the usual way); the same RQM_WAKE. Any other app on top
// (Setup, menus, an upgrade...) is left alone. And every SETUP key within RQ_EAT_MS of a resume of ours (rq_act,
// rq_wake, oma_back) or of a SETUP eaten is eaten (om_eat_ours): servers that still send SETUP after "reopen" (once
// per token: twice in the 1.5.13 saver test, the second one opened Setup's menu) cannot show Setup's menu.
// The saver held off while a track plays (patch 1.5.15): the saver also starts over OMUSIC while the USB DAC
// input plays (its hold-offs do not cover audio inputs). While OMUSIC is the app on top, its page open and the page's
// clock says playing (the scene's "time ... 1", counted on by the page, stopped at the track's end), the page's
// second sends the firmware's own hold-off every SH_EVERY_S s (dmr_active_scrn_svr(0) 0x8dc234: 0x101c1 to
// "scrn_svr", which stops its idle timer, as the playback app does for Roon and our stock now-playing does); once that
// no longer holds (paused, stopped, the track over, OMUSIC paused or not on top, the page closed) one allow (0x101c0:
// the idle timer started again), so the saver comes as before when nothing plays. Flag file saver-hold.off: never.
// sh_step: SH_NONE, SH_HOLD (send 0x101c1), SH_ALLOW (send 0x101c0); held: the last one sent was a hold; since: s since.
#define SH_EVERY_S 5u
enum { SH_NONE, SH_HOLD, SH_ALLOW };
static int sh_step(int enabled, int om_top, int page_on, int playing, int held, u32 since)
{
    if (enabled && om_top && page_on && playing) return !held || since >= SH_EVERY_S ? SH_HOLD : SH_NONE;
    return held ? SH_ALLOW : SH_NONE;
}
static int sh_playing(u32 play, u32 el, u32 du) { return play && (!du || el < du); }
#define RQ_HOME_TICKS 10u                  /* 1 s of the Home menu on top on the USB input with the flag */
// Patch 1.5.17, the saver woken the way a key does it. 1.5.12..1.5.16 resumed OMUSIC over the saver
// (a_amb_resume_app): on the TV the saver kept sweeping on screen while OMUSIC was resumed under it (its keys went to
// the page). A key makes the saver pause ITSELF: _scrn_svr_iom_nfy_fct 0xa54d90 posts 0x101c2, whose case in
// scrn_svr_msg_proc 0xa55288 (saver on screen, 0x166a669) calls a_amb_pause_app("scrn_svr"); its pause callback
// 0xa53c94 restores the canvas mode and view and restarts its idle timer (0xa54e84), and the AM's stack resumes the
// app under it. Now RQM_WAKE does that same a_amb_pause_app("scrn_svr") (from the media centre's thread), once per
// flag, keeping the flag: whatever then comes on top goes the usual way (OMUSIC under the saver: on top by the stack;
// the USB input's screen: RQM_ACT; Home on the USB input: after 1 s). wk_step, RQ_WK_MS after it: OMUSIC on top ->
// WKE_WOKE; the saver still on top -> the firmware's other way, dmr_active_scrn_svr(0) 0x8dc234 (0x101c1, whose case
// also pauses an active saver itself: Roon's position updates and our stock now-playing wake it so), then RQ_WK_MS
// later WKE_FB_WOKE / WKE_STILL and in every end but STILL dmr_active_scrn_svr(1) (0x101c0: its idle timer again, the
// 0x101c1 having stopped it); another app on top -> WKE_OTHER (the watch goes on with the flag).
#define RQ_WK_MS 1000u
// Patch 1.5.18. 1.5.17 on the TV (the input-switch case): "saver flags 1 wakes 1 last 5", the saver still the AM's
// app on top 1 s after a_amb_pause_app and after the 0x101c1 fallback. Every way in ends at the AM's _am_pause_app
// 0x7a8fc4 (a key: 0x101c2 -> the saver's own a_amb_pause_app; 0x101c1: the same; our call: the same; 1.5.12's resume
// of OMUSIC: the AM pauses the active saver first), and that pause is x_app_pause 0xb6b3d0 = x_msg_q_send of the
// pause op into the saver's queue (11 tries 10 ms apart, then the AM gives up: the saver stays the app on top) and
// the saver's pause callback 0xa53c94 (0x166a669 cleared first, then its views: -1 there and the AM re-activates it).
// The one thing a key does that none of ours did: _scrn_svr_iom_nfy_fct 0xa54d90 first stops timer 3 (0x166a65c,
// 0xa54ce8(3): the sweep's steps, x_timer_start every 0x12514b0 ms, each a message into that same queue, cb 0xa557ad
// arg 3 -> case 1 0xa547da) and sleeps 100 ms, and only then posts 0x101c2 (0xa5412c: c_app_send_msg to 0x166a64c).
// RQM_WAKE now does exactly that from the media centre's thread (ss_kick: timer 3 stopped when the saver is on screen,
// x_thread_delay(100), 0xa5412c(0x101c2)), and the fallback RQ_WK_MS later the same with 0x101c1 (paused whatever
// 0x166a66b says: 0x101c2 only pauses with the idle timer not running). The check RQ_WK2_MS after the fallback (3 s
// after the wake); the saver still on top then with timer 3 stopped by us: started again as 0xa54aac(3) does
// (RQM_SST3), not left frozen. Every stage records a snapshot (struct wsnap) for the status.
#define RQ_WK2_MS 2000u
#define RQM_SSFB 0x1au                     /* to the media centre: the key path again, then dmr_active_scrn_svr(0) */
#define RQM_SSOK 0x1bu                     /* dmr_active_scrn_svr(1) */
#define RQM_SST3 0x1cu                     /* (1.5.18) the saver's timer 3 started again (left on top) */
enum { WK_NONE, WK_PAUSED, WK_FALLBACK };
enum { WKE_WOKE = 4, WKE_STILL, WKE_OTHER, WKE_FB_WOKE };   // H.om_wake_last after 1 s (1..3: RQE_*)
struct wkact { u8 stage, end, msg; };
static struct wkact wk_step(u32 stage, int om_top, int ss_top, int t3)   // t3: we stopped the saver's timer 3
{
    struct wkact a = { WK_NONE, 0, 0 };
    if (stage == WK_PAUSED) {
        if (om_top) a.end = WKE_WOKE;
        else if (ss_top) { a.stage = WK_FALLBACK; a.msg = RQM_SSFB; }
        else a.end = WKE_OTHER;
    } else if (stage == WK_FALLBACK) {
        a.end = om_top ? WKE_FB_WOKE : ss_top ? WKE_STILL : WKE_OTHER;
        a.msg = !ss_top ? RQM_SSOK : t3 ? RQM_SST3 : 0;
    }
    return a;
}
// The wake's snapshots (header version 23, +840: [0] before our calls, [1] RQ_WK_MS after (before the fallback), [2]
// RQ_WK2_MS after the fallback). From the AM (t_g_am 0x13412c4; _am_pause_app 0x7a8fc4, auto-resume 0x7a8f00): +0x118
// apps, +0x11c the root app, +0x120 the app on top, +0x128 + 17 i names, +0xc8 + 2 i resumed counts (u16; 0: the
// pause is a no-op), +0x54c stack mode (0: the paused app removed from the stack first), +0x554 + 4 j the stack (the
// paused apps, j < +0x5f8 depth, the last one on top: auto-resumed by a pause). sv: the saver's bytes 0x166a669 (on
// screen), 66a (mode), 66b (idle timer 1 running), 66c (timer 2 running). r: what our calls returned at that stage.
#define WS_NONE 0x7fffffff
struct wsnap {                             // 108 bytes
    u32 ms;                                // ms since the wake
    i32 r[2];                              // [0] x_timer_stop of timer 3 (1: not on screen, 2: no timer), [1] the post
    u8 act, root, depth, mode;             // AM +0x120, +0x11c, +0x5f8, +0x54c (low bytes)
    u8 stk[4];                             // the stack from its top, 0xff none
    u16 res_ss, res_om;                    // resumed counts of scrn_svr / OMUSIC (0xffff: not registered)
    u8 sv[4];                              // 0x166a669 .. 0x166a66c
    char nm[5][16];                        // the app on top, then stk[0..3] ("" none)
};
static int am_id(const volatile u8 *am, const char *name)   // an app's id by its name, -1 none
{
    u32 n = *(const volatile u32 *)(am + 0x118);
    for (u32 i = 0; i < n && i < 0x28; i++) {
        const volatile char *s = (const volatile char *)(am + 0x128 + 17 * i);
        u32 k = 0;
        while (k < 16 && s[k] == name[k] && name[k]) k++;
        if (k < 16 && s[k] == name[k]) return (int)i;
    }
    return -1;
}
static void ws_name(char *d, const volatile u8 *am, u32 id)
{
    u32 k = 0;
    if (id < 0x28) for (; k < 15 && am[0x128 + 17 * id + k]; k++) d[k] = (char)am[0x128 + 17 * id + k];
    for (; k < 16; k++) d[k] = 0;
}
static void ws_fill(struct wsnap *s, const volatile u8 *am, const volatile u8 *sv, u32 ms)
{
    u32 act = *(const volatile u32 *)(am + 0x120), dep = *(const volatile u32 *)(am + 0x5f8);
    s->ms = ms; s->r[0] = s->r[1] = WS_NONE;
    s->act = (u8)act; s->root = (u8)*(const volatile u32 *)(am + 0x11c);
    s->depth = (u8)dep; s->mode = (u8)*(const volatile u32 *)(am + 0x54c);
    ws_name(s->nm[0], am, act);
    for (u32 j = 0; j < 4; j++) {
        u32 id = j < dep && dep <= 40 ? *(const volatile u32 *)(am + 0x554 + 4 * (dep - 1 - j)) : 0xff;
        s->stk[j] = (u8)(id < 0x28 ? id : 0xff);
        ws_name(s->nm[1 + j], am, id);
    }
    int a = am_id(am, SS_NAME), b = am_id(am, OMA_NAME);
    s->res_ss = a < 0 ? 0xffff : *(const volatile u16 *)(am + 0xc8 + 2 * a);
    s->res_om = b < 0 ? 0xffff : *(const volatile u16 *)(am + 0xc8 + 2 * b);
    for (u32 k = 0; k < 4; k++) s->sv[k] = sv[k];
}
#define RQ_EAT_MS 6000u
static int om_eat_ours(u32 at, u32 now) { return at && now - at < RQ_EAT_MS; }
enum { RQ_IDLE, RQ_WATCH, RQ_ASKED, RQ_DONE };
enum { RQE_NONE, RQE_RESUMED, RQE_REFUSED, RQE_RESUME_ERR, RQE_EXPIRED, RQE_SKIPPED, RQE_GONE };   // H.om_auto_last
struct rqact { u8 state, msg, end; };      // the state from now on; OM_MSG | msg to the media centre (0: none); how
                                           // the flag ended at this tick (RQE_*, 0: not yet)
static struct rqact rq_step_hm(u32 state, u32 n, u32 flag, int busy, int pb_usb, int usb_now, int pb_top, int hid_ours,
                               int tried, int ss_top, u32 home_n)
{
    struct rqact a = { (u8)state, 0, 0 };
    if (!flag) {
        if (hid_ours && (state == RQ_ASKED || state == RQ_DONE) && n < RQ_SHOW_TICKS) return a;
        if (hid_ours) a.msg = RQM_SHOW;
        if (state == RQ_WATCH) a.end = RQE_GONE;
        a.state = RQ_IDLE;
        return a;
    }
    if (state == RQ_IDLE || state == RQ_WATCH) {
        if (busy) { a.state = RQ_DONE; a.end = RQE_SKIPPED; if (hid_ours) a.msg = RQM_SHOW; return a; }
        a.state = RQ_WATCH;
        if (pb_usb) { a.state = RQ_ASKED; a.msg = RQM_ACT; return a; }
        if (ss_top) { a.state = RQ_ASKED; a.msg = RQM_WAKE; return a; }   // the screen saver over everything (1.5.12)
        if (usb_now && home_n >= RQ_HOME_TICKS) { a.state = RQ_ASKED; a.msg = RQM_WAKE; return a; }   // Home (1.5.14)
        if (state == RQ_WATCH && n > RQ_WATCH_TICKS) {
            a.state = RQ_DONE; a.end = RQE_EXPIRED; if (hid_ours) a.msg = RQM_SHOW;
            return a;
        }
        if (hid_ours && pb_top) a.msg = RQM_SHOW;                    // "playback" on top with another input: shown again
        else if (!usb_now && !pb_top && !hid_ours && !tried) a.msg = RQM_HIDE;
        return a;
    }
    if (state == RQ_ASKED) {                                     // the media centre's thread never answered: given up
        if (n > RQ_WATCH_TICKS) { a.state = RQ_DONE; a.end = RQE_EXPIRED; }
        return a;
    }
    if (hid_ours && n >= RQ_SHOW_TICKS) a.msg = RQM_SHOW;            // DONE, the flag still set
    return a;
}
static struct rqact rq_step_ss(u32 state, u32 n, u32 flag, int busy, int pb_usb, int usb_now, int pb_top, int hid_ours,
                               int tried, int ss_top)
{
    return rq_step_hm(state, n, flag, busy, pb_usb, usb_now, pb_top, hid_ours, tried, ss_top, 0);
}
static struct rqact rq_step(u32 state, u32 n, u32 flag, int busy, int pb_usb, int usb_now, int pb_top, int hid_ours,
                            int tried)
{
    return rq_step_ss(state, n, flag, busy, pb_usb, usb_now, pb_top, hid_ours, tried, 0);
}
// a switch pause of ours (oma_pause, 0 never) recent enough for the flag to be the page's own (see rq_step's busy)
static int rq_sw_recent(u32 sw_at, u32 now) { return sw_at && now - sw_at < RQ_SW_MS; }
// ---- stock now-playing: the playback app's own music page over the USB DAC input (flag file stock-nowplaying) -------
// Off unless the patch's folder holds the flag file "stock-nowplaying" (read once at start for the hook, and at every
// tick: removing it hides the page within a second). While the USB DAC input plays (current media type 25 AUDIO_IN,
// input 5), the playback app's ID3V2 view (the page DLNA pushes and Roon use: 636 x 636 cover, title / artist /
// album, times, progress bar, play state; firmware map 04 section 2.5) is shown over the input's screen and fed from
// OPPO USB Music: the helper (dac71.sh, np_*) polls GET $SERVER/api/tv/nowplaying while the playback side's
// $RUN/np/want exists and writes the answer to $RUN/np/np.txt and its cover to $RUN/np/<file>:
//   np <version>                      changes whenever title / artist / album / cover change
//   time <elapsed> <duration> <play>  seconds, seconds, 1 playing / 0 paused (counted on here between two reads)
//   title <text> | artist <text> | album <text>   UTF-8, the rest of the line
//   cover <file> <url>                a JPEG (baseline) or PNG, named by content; the helper downloads it
// No np.txt (the server answered 204, or cannot be reached) = nothing of ours plays: the page is not shown.
#define NP_TEXT 256                // bytes kept of a text line (UTF-8)
#define NP_WMAX 102                // UTF-16 units handed to the firmware: pb_normal_id3v2_set_text_roon (0x8f6900) caps
                                   // the length at 103 and copies into a 106-unit stack buffer of which it zeroes 103
                                   // (memset 0xce): 102 keeps a zero after the text whatever the copy does
#define NP_COVER_MAX (2u << 20)    // a cover file larger than this is not read
struct np {
    u8 ok, play, has_time;
    u32 el, du;
    char ver[40], cover[40];
    char title[NP_TEXT], artist[NP_TEXT], album[NP_TEXT];
};
static void np_rest(const char *q, const char *e, char *d)   // the rest of a line (printable), not cut in a sequence
{
    while (q < e && (*q == ' ' || *q == '\t')) q++;
    u32 k = 0;
    for (; q < e && k + 1 < NP_TEXT; q++) if ((u8)*q >= 0x20 && (u8)*q != 0x7f) d[k++] = *q;
    if (k && (u8)d[k - 1] >= 0x80) {                         // a sequence cut at the end: dropped whole
        u32 j = k - 1;
        while (j && ((u8)d[j] & 0xc0) == 0x80) j--;
        u32 need = (u8)d[j] >= 0xf0 ? 4 : (u8)d[j] >= 0xe0 ? 3 : (u8)d[j] >= 0xc0 ? 2 : 1;
        if (k - j < need) k = j;
    }
    d[k] = 0;
}
static int np_file_ok(const char *f)            // a cover file name: 1..39 of A-Za-z0-9._-, no ".."
{
    u32 n = 0;
    for (; f[n]; n++) {
        char c = f[n];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-')) return 0;
        if (c == '.' && f[n + 1] == '.') return 0;
    }
    return n > 0 && n < 40;
}
static int parse_np(const char *buf, struct np *n)
{
    char t[4][40];
    memset(n, 0, sizeof(*n));
    for (const char *p = buf; *p; ) {
        const char *e = p;
        while (*e && *e != '\n') e++;
        const char *q = tok(p, e, t[0], sizeof(t[0]));
        if (!scmp(t[0], "title")) np_rest(q, e, n->title);
        else if (!scmp(t[0], "artist")) np_rest(q, e, n->artist);
        else if (!scmp(t[0], "album")) np_rest(q, e, n->album);
        else {
            for (u32 k = 1; k < 4; k++) q = tok(q, e, t[k], sizeof(t[k]));
            if (!scmp(t[0], "np")) { for (u32 k = 0; k < sizeof(n->ver); k++) n->ver[k] = t[1][k]; }
            else if (!scmp(t[0], "time") && t[3][0]) { n->el = atou(t[1]); n->du = atou(t[2]); n->play = t[3][0] == '1'; n->has_time = 1; }
            else if (!scmp(t[0], "cover") && np_file_ok(t[1])) { for (u32 k = 0; k < sizeof(n->cover); k++) n->cover[k] = t[1][k]; }
        }
        p = *e ? e + 1 : e;
    }
    if (n->du && n->el > n->du) n->el = n->du;
    n->ok = n->ver[0] && n->has_time && (n->title[0] || n->artist[0] || n->album[0]);
    return n->ok;
}
// UTF-8 -> UTF-16 for the firmware's text setter (is_w2s = 1): BMP only (anything else, or a bad sequence, U+FFFD), at
// most NP_WMAX units, zero-terminated (d holds NP_WMAX + 1); returns the units
static u32 np_w16(u16 *d, const char *s)
{
    u32 k = 0;
    while (*s && k < NP_WMAX) {
        u32 c = (u8)*s++;
        if (c >= 0xf0) { c = 0xfffd; while (((u8)*s & 0xc0) == 0x80) s++; }
        else if (c >= 0xe0) { if (((u8)s[0] & 0xc0) == 0x80 && ((u8)s[1] & 0xc0) == 0x80) { c = (c & 0x0f) << 12 | ((u8)s[0] & 0x3fu) << 6 | ((u8)s[1] & 0x3fu); s += 2; } else c = 0xfffd; }
        else if (c >= 0xc0) { if (((u8)s[0] & 0xc0) == 0x80) { c = (c & 0x1f) << 6 | ((u8)s[0] & 0x3fu); s++; } else c = 0xfffd; }
        else if (c >= 0x80) c = 0xfffd;
        d[k++] = (u16)c;
    }
    d[k] = 0;
    return k;
}
// What one tick does (the playback app's thread): shown = our page is up; enabled = the flag file is there; input =
// the USB DAC input is the current media; roon = Roon's own now-playing flag (0x134e509) is set; data = np.txt is
// valid. NPA_DROP: Roon's stub took the same view over (it calls 0x949f0c from its own thread): forgotten without
// any call, the view and its cover are Roon's now.
enum { NPA_NONE, NPA_SHOW, NPA_UPDATE, NPA_HIDE, NPA_DROP };
static int np_step(int shown, int enabled, int input, int roon, int data)
{
    if (roon) return shown ? NPA_DROP : NPA_NONE;
    int want = enabled && input && data;
    if (!shown) return want ? NPA_SHOW : NPA_NONE;
    return want ? NPA_UPDATE : NPA_HIDE;
}
static int np_wanted(int enabled, int input, int roon) { return enabled && input && !roon; }   // the helper polls
// The page's clock: counted on here every second while playing; np.txt's time taken when it differs by more than 2 s,
// or when play / duration change (fresh: np.txt's time line differs from the one seen last)
struct npclk { u32 el, du, play; };
static void np_clock(struct npclk *c, const struct np *n, int fresh, u32 secs)
{
    if (c->play) { c->el += secs; if (c->du && c->el > c->du) c->el = c->du; }
    if (!fresh) return;
    i32 d = (i32)n->el - (i32)c->el;
    if (d > 2 || d < -2 || n->play != c->play || n->du != c->du) { c->el = n->el; c->du = n->du; c->play = n->play; }
}
// The cover: bytes the firmware decodes itself (pb_normal_id3v2_set_image 0x8f7ae8: JPEG, or PNG by its magic, from
// 0x19afa60 / length 0x19afa64; it reads the first 4 and the last 2 bytes first). The buffer comes from x_mem_alloc
// and is the firmware's once given: pb_aud_normal_free_id3v2_info (0xaf0b10) frees it with x_mem_free (at the next
// cover, on hide, or in the firmware's own file / DLNA playback); the patch keeps no pointer to it.
static int np_cover_ok(const u8 *b, u32 n)
{
    if (n < 16 || n > NP_COVER_MAX) return 0;
    if (b[0] == 0xff && b[1] == 0xd8 && b[2] == 0xff) return 1;
    return b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G' && b[4] == 0x0d && b[5] == 0x0a && b[6] == 0x1a && b[7] == 0x0a;
}
// the old one freed by the firmware's own function, then ours in its place (as Roon's 0x949e5c does)
static void np_cover_give(volatile u32 *pic, volatile u32 *len, u32 buf, u32 n, void (*free_info)(void))
{
    free_info();
    *pic = buf; *len = n;
}
// the picture now in 0x19afa60 is still the one the patch gave (an address compared, never used): only then does the
// patch have the firmware free it (on hide); a picture the firmware put there since is the firmware's
static int np_ours(u32 pic, u32 gave) { return gave && pic == gave; }
// The keys the page takes on the USB DAC input (the codes of map 04 section 2.8 that only show the "forbidden" icon
// there): the arrows, OK, play / pause, next / previous and the colour keys; the words of scene.md's key list. STOP,
// RETURN, DISPLAY, PAGE UP / DOWN and every other key stay the firmware's.
static const char *np_keyword(u32 k)
{
    static const char *const ar[4] = { "left", "right", "up", "down" };
    if (k >= 0x3f000 && k <= 0x3f003) return ar[k - 0x3f000];
    switch (k) {
    case 0x4f000: return "ok";
    case 0x9f000: case 0x9f001: case 0x9f00d: return "toggle";
    case 0x9f005: return "next";
    case 0x9f006: return "prev";
    case 0xbf000: return "red";
    case 0xbf001: return "green";
    case 0xbf002: return "yellow";
    case 0xbf003: return "blue";
    }
    return 0;
}
// The playback app's thread argument copy (the 0x34 bytes app_main_loop 0xb6aeb0 reads its callbacks from at every
// message: +0x00 init, +0x04 exit, +0x08 pause, +0x0c resume, +0x10 message handler) must hold the callbacks
// playback_app_register (0x8be484, its literals 0x8be534..0x8be544) gives the application manager, else nothing is
// written. The exit (+0x04) as read on the player (patch 1.5.3: the copy found by aee_copy_find below).
static int np_rec_ok(const volatile u32 *f, u32 ours)
{
    return f[0] == 0x008bdffdu && f[1] == 0x008be261u && f[2] == 0x008bd42du && f[3] == 0x008bd2edu &&
           (f[4] == 0x008bd715u || f[4] == ours);
}
// An AEE app's thread argument copy, by the pointers the firmware keeps (verified in its code; not heap adjacency:
// the playback app's copy is not at its object + 0xc0, read on the player, 1.5.2). handle -> the AEE app object
// (handle_get_type_obj, type 0x5c0 / 0x5c1, checked by the caller; aee_app_thread_create 0x6dd958: +0x04 the handle
// 0x6ddaa0, +0x10 the message queue 0x6de510 (c_app_send_msg's, 0x6de498), +0x14 the OSAI thread record, stored by
// x_thread_create at 0x77f0e8) -> the thread record (calloc(0x87 + 0x10) 0x77ef44, never freed while the thread runs:
// +0x74 the entry 0x6dd524, +0x7c the argument's size 0x10, +0x80 the argument, copied there 0x77f1e8 and passed to
// the entry 0x77ead8) = {object, handle, app_main_loop 0xb6aeb0, copy} -> the copy (malloc(0x34) 0x6ddac8, filled
// 0x6ddae0 from what x_app_start 0xb6b28c builds: the five callbacks, +0x14 the queue, +0x18 its buffer, +0x1c the
// size, +0x20 the name), app_main_loop's 2nd argument (0x6dd590), freed only when the thread ends (0x6dd59c).
// Each pointer is read only once the structure it is in has passed its checks. rd(a): a word of the player's memory.
// Returns the copy, or the step that refused (1 object, 2 record pointer, 3 record, 4 its argument, 5 copy pointer,
// 6 queue cross-check: always below 0x10000).
typedef u32 (*rd_fn)(u32);
static int aee_ptr(u32 p) { return p >= 0x10000 && !(p & 3); }
static u32 aee_copy_find(rd_fn rd, u32 h, u32 obj)
{
    if (!aee_ptr(obj) || rd(obj + 4) != h) return 1;
    u32 t = rd(obj + 0x14);
    if (!aee_ptr(t)) return 2;
    if (rd(t + 0x74) != 0x006dd524u || rd(t + 0x7c) != 0x10) return 3;
    if (rd(t + 0x80) != obj || rd(t + 0x84) != h || rd(t + 0x88) != 0x00b6aeb0u) return 4;
    u32 c = rd(t + 0x8c);
    if (!aee_ptr(c)) return 5;
    if (rd(c + 0x14) != rd(obj + 0x10)) return 6;
    return c;
}
