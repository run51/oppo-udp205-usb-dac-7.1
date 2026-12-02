// OPPO Music menu: the parts that do not touch the player program (files, texts, the mode decision). Included by
// omenu.c (the player) and by test_host.c (built and run on the PC). The includer defines u8/u16/u32/i32 and
// sys_open / sys_read / sys_write / sys_close / sys_rename / sys_unlink / sys_access / sys_mkdir / sys_sync.

#define O_RD 0
#define O_WRCT 01101            /* O_WRONLY | O_CREAT | O_TRUNC (ARM and x86 Linux alike) */

// ---- the page's rows --------------------------------------------------------------------------------------------
#define NOPT 8
enum { R_MCH, R_VID, R_UPD, R_UPDNOW, R_RESTART, R_VER, R_DAC, R_SRV };
enum { K_TOGGLE, K_ACTION, K_INFO };
static const u8 KIND[NOPT] = { K_TOGGLE, K_TOGGLE, K_TOGGLE, K_ACTION, K_ACTION, K_INFO, K_INFO, K_INFO };
// toggles: the flag file that switches the row off (0 = on / auto); actions and toggles: the request for the helper
static const char *const FLAG[NOPT] = { "mch.off", "vidinfo.off", "update.off", 0, 0, 0, 0, 0 };
static const char *const VERB[NOPT] = { "mch", "vidinfo", 0, "update", "restart", 0, 0, 0 };
static u32 nvals(int i) { return KIND[i] == K_TOGGLE ? 2 : 1; }   // entries in the row's option list
// the rows the page has: the update rows and the server only when the patch has a server to update from
// (server.conf); map[k] = the row shown on line k of the page; returns the number of lines
static u32 page_rows(int has_server, u8 *map)
{
    u32 n = 0;
    for (int i = 0; i < NOPT; i++) {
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
               *uptodate, *updated, *noanswer, *failed, *done; };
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
    case R_UPD: wcat(d, n, o->cur[i] ? w->off : w->on); break;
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
    char name[16], tmp[96], dst[96], line[24];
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
