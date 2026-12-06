// OMUSIC: OPPO Music as an application of the player's own, opened by the Home tile's OK instead of the page inside
// Setup, and showing that same TV page (scenes, images, focus, keys, the server dialogue: omenu.c tv_*) under its own
// root frame, in its own thread (1.5.4 validated the app itself on the player with a grey page; 1.5.5 puts the page
// in). OFF unless the flag file omusic-app.on is in the patch's folder (sh omenu.sh app on): without it nothing here
// runs (no thread, no registration, the tile and the page in Setup as before). Included by omenu.c (one translation
// unit).
// What it does, after map 03 §2-§7 / §12 (application framework), 01 §4-§9 (WGL) and 02 §2 (screen, plane, canvas):
// - om_init (the loader's thread) only creates our registration thread: a_amb_register_app is synchronous (it waits
//   for the AM's thread) and the loader runs in whatever thread calls x_thread_delay, possibly the AM's own;
// - that thread waits for the Home tile, reads the AM's handle budget (read-only, INFERRED meaning: oma_budget in
//   omcore.h), then registers the static record oma_rec (oma_record in omcore.h). Nothing is started: the first
//   a_amb_resume_app("OMUSIC") (the tile's OK) makes the AM start our AEE thread (init), then resume us;
// - init / pause / resume / exit / process_msg run in that AEE thread; the WGL callback in iom_thread (it only posts
//   the key to our queue, as Setup's 0x823d40 and AUD_MENU's 0xa8d888 do); the +0xd0 hook in the AM's thread.
// The page (omenu.c "the TV page's host"): built in our thread at our first open (oma_open, posted by our resume so that
// the resume itself returns at once), over the grey page, which stays as the fallback when the page cannot be made.
// Keys: our WGL callback posts them, process_msg hands them to the page's own handling (tv_takekey: arrows move its
// focus, OK and the others go to the server, RETURN per the scene's "return"), held arrows' repeats older than WGL's
// tolerance dropped (omcore.h key_stale). The page's timer (oma_tick_*: a player timer whose callback only posts to our
// queue) runs while the page is open; our pause closes the page (the timer stops, the helper keeps polling its 30 s as
// when another screen came over Setup's page) and hides the root; our resume shows the root (the page as left) and
// opens it again: "tv on", the scene read and applied, its images. The server's "setup" resumes Setup over us (we stay
// under it: leaving Setup resumes us); its "exit" and RETURN pause us; HOME takes us off the stack (+0xd0).
// What Setup hosting needed and OMUSIC does not (kept only on Setup's path): Setup's key layers and the hook of its
// message handler for keys (om_key returns at once for OMUSIC's page), RETURN at Setup's top level after "setup"
// (tv_back: leaving Setup comes back to us by the AM's stack), Setup's frames hidden under the page (G+0x1c), the
// tile's switch to the USB audio input and its banner (the tile does not switch for OMUSIC), the page on the USB
// input's SETUP key (Setup's own menu now). Kept for OMUSIC: Setup's resume hook (the server's "reopen" comes as the
// SETUP key: oma_reopen), the input timer (the server's "exit" on the USB input gives that screen HOME).
// The switch to the USB audio input a playback from the page makes (1.5.6, oma_back): "playback"'s resume pauses us
// and its input screen came on top until the server's SETUP brought us back (1.5.5: ~2.5 s of it). Now that pause
// hides the screen's banner and asks our resume at once; the server's SETUP that follows is consumed (+0xd0); Setup's
// reopen path (oma_reopen) stays for when we could not come back by ourselves.
// The page closed, a playback from the phone (1.5.9, the reopen watch: omcore.h rq_step, omenu.c rq_*): the server's
// switch brings the USB input's screen, the helper sets the reopen flag; a timer of ours sees it and the media centre's
// thread resumes us over that screen, no SETUP key and no Setup (before: the server's SETUP, Setup's menu flashed, then
// oma_reopen_first). A flag set before the switch also hides that screen's banner in advance (the screen then comes
// without it until we are over it). Setup's paths above stay as they were for the server's SETUP when one comes.
// The screen saver (1.5.12, omcore.h RQM_WAKE): it pauses us on its idle timer, also while the USB DAC input
// plays (0x10240 {4, 8} first, counted in app_savers); a playback started then (the server's "reopen", the helper's
// flag) resumes us over it from the media centre's thread (omenu.c rq_wake: the reopen watch's timer sees the saver on
// top), as a key ends it; without a flag (paused, stopped) the saver stays.
// Never a failure towards the AM: a failed pause blocks every app switch while we are on top, a failed resume makes
// the AM auto-resume (and power the player off if that fails too), a failed init leaves an AEE thread ended with its
// AM handle possibly kept. So init, pause, resume, exit and process_msg return 0; whatever fails is in the header
// (app_init_err) and a resume without our widgets asks the AM at once to pause us again (the stack top comes back).
// Firmware addresses (RU 65-0131 player program and its jailbreak copies), every one fingerprinted in omenu.sh.
#define WGL_REGISTER ((int (*)(void *))0x007402f4)              /* c_wgl_register(cb): the calling thread becomes a WGL
                                                                   client (keys of the active app come to cb) */
#define WGL_DELAYTOL ((int (*)(u32))0x007404bc)                 /* c_wgl_set_delay_tolerance(ms) -> 0x6bef9c (client +0x28) */
#define WGL_DISPATCH ((int (*)(u32, u32, u32))0x00740234)       /* c_wgl_dispatch_event(msg, key, tick) -> 0x6bf7cc: to the
                                                                   caller's client's focused widget */
#define WGL_CANVAS   ((int (*)(u32, u32 *))0x00740240)          /* c_wgl_get_canvas(plane, &canvas) -> 0x6ba9e4 (one canvas
                                                                   per plane, shared by every app) */
#define WGL_CMODE    ((int (*)(u32, u32, u32, u32, u32, u32))0x007404b0)   /* c_wgl_set_canvas_colormode(canvas, plane,
                                                                   0xc, 0, 1920, 1080) -> 0x6be718: as the media centre's
                                                                   resume does (0x95edfa): the screen saver changes it */
#define GL_SCREEN    ((int (*)(const char *, void *, u32, u32 *))0x006fcb68)   /* c_gl_screen_open(name, nfy, tag, &scr) */
#define GL_PLANE     ((int (*)(u32, u32, u32 *))0x006fcbf0)     /* c_gl_plane_open(scr, 2 the OSD, &plane) */
#define GL_REORDER   ((int (*)(u32, u32, u32))0x006fcc64)       /* c_gl_plane_reorder(plane, 0, 0) -> 0x4d14e8, which only
                                                                   returns 0: called as Setup, the media centre, AUD_MENU do */
#define AMB_REGISTER ((int (*)(void *))0x007aa451)              /* a_amb_register_app(record), Thumb: checks, then op 5 to
                                                                   the AM and waits for its answer (0, -2, -4, -1) */
#define AMB_REMOVE   ((int (*)(const char *))0x007aa641)        /* a_amb_remove_app_from_stack(name), Thumb, async (op 0x12) */
#define THREAD_NEW   ((int (*)(u32 *, const char *, u32, u32, void (*)(void *), u32, void *))0x0077ee9c)
                                                                /* x_thread_create(&h, name, stack, prio 1..254 (lower =
                                                                   higher, SCHED_RR), entry(arg), arg size, arg) */
#define TDELAY       ((void (*)(u32))0x0077f2a8)                /* x_thread_delay(ms) (passes through the loader stub, which
                                                                   acts only on a pending request) */
#define AM_H         (*(volatile u32 *)AM)                      /* t_g_am +0x00: app_mngr's own app handle */
#define AM_NAPPS     (*(volatile u32 *)(AM + 0x118))            /* t_g_am +0x118: apps registered (19 today) */
#define AMB_AM_H     (*(volatile u32 *)0x013418dc)              /* AMB's handle of app_mngr (0x7aa1e4 sends to it) */
#define AEE_OBJ_NAME 0xa0u                                      /* an AEE app object (0xb8 bytes, 0x6dd964): +0x72 handles
                                                                   left, +0x92 their low mark, +0xa0 its name (16) */
#define WGL_KEY_DN   0x103u
#define WGL_KEY_RPT  0x105u
#define SYS_TICK     ((u32 (*)(void))0x00780af4)                /* x_os_get_sys_tick (ARM): CLOCK_MONOTONIC in periods */
#define SYS_TICKP    ((u32 (*)(void))0x00780b68)                /* x_os_get_sys_tick_period (ARM): ms (0x1309b24) */
#define OMA_TOL      100u                                       /* our WGL tolerance (c_wgl_set_delay_tolerance, init) */

static u8 oma_rec[OMA_REC] __attribute__((aligned(8)));         // linked into the AMB list for ever: never freed
static u32 oma_scr, oma_plane, oma_cv, oma_bg;                  // (oma_h, oma_root, oma_txt: omenu.c, the page's host)
static u32 oma_regh;                                            // our registration thread
static const u16 T_OMA[] = u"OPPO Music";

// ---- the AM's tables, memory only ----
static int am_index(const char *name)          // the AM's index of an app, or -1 (t_g_am +0x128 + 17 i, i < +0x118)
{
    u32 n = AM_NAPPS;
    if (n > AM_MAX_APPS) return -1;
    for (u32 i = 0; i < n; i++) {
        const volatile char *s = (const volatile char *)(AM + 0x128 + 17 * i);
        u32 k = 0;
        while (k < 16 && s[k] == name[k] && name[k]) k++;
        if (k < 17 && s[k] == name[k]) return (int)i;
    }
    return -1;
}
static int oma_started(void) { int i = am_index(OMA_NAME); return i >= 0 && *(volatile u32 *)(AM + 0x28 + 4 * i) != 0; }
// app_mngr's AEE app object: t_g_am's handle (type 0x5c0, the object's own: obj+4) and AMB's (type 0x5c1, the second
// one aee_app_thread_create allocates) are two handles of the same object (seen live: 0x1166fb and 0x366f8, both
// 0x51250f58), its name "app_mngr" (0x7a9ea4 registers it under that name), then the two counters. 0, or the step
// that refused (-4 handle / object, -5 not app_mngr's object).
static int am_budget_read(u32 *left, u32 *low)
{
    u32 h = AM_H, h2 = AMB_AM_H, obj = 0, obj2 = 0;
    if (!h || !h2 || HGET_OBJ(h, &obj) || !obj || HGET_OBJ(h2, &obj2) || obj2 != obj
        || *(volatile u32 *)(obj + 4) != h) return -4;
    const volatile char *nm = (const volatile char *)(obj + AEE_OBJ_NAME);
    for (u32 k = 0; k < 9; k++) if (nm[k] != "app_mngr"[k]) return -5;
    *left = *(volatile u16 *)(obj + 0x72);
    *low = *(volatile u16 *)(obj + 0x92);
    return 0;
}

// ---- the application (our AEE thread, created by the AM at our first resume) ----
// WGL callback (iom_thread; wm_thread for sync timers, which we do not use): keys only, posted to our queue
static int oma_wglcb(u32 msg, u32 key, u32 tick)
{
    if (msg >= WGL_KEY_DN && msg <= WGL_KEY_RPT && oma_h) {
        u32 m[4] = { 0, msg, key, tick };
        APP_SEND(oma_h, 0, m, 16, 0, 0);
    }
    return 0;
}
static void oma_fail(i32 e) { if (!H.app_init_err) H.app_init_err = e; }
static int oma_init(const char *name, u32 h_app)
{
    static const int RFULL[4] = { 0, 0, 1920, 1080 }, RTXT[4] = { 0, 480, 1920, 600 };
    (void)name;
    oma_h = h_app;
    H.app_inits++;
    // a WGL client for this thread (keys), as every UI app's init (AUD_MENU 0xa8d2cc: register, tolerance 100 ms)
    if (WGL_REGISTER((void *)oma_wglcb)) { oma_fail(-1); return 0; }
    WGL_DELAYTOL(OMA_TOL);
    // own screen, plane 2 (the OSD), the shared canvas (Setup 0x839340, the media centre 0x978b34, AUD_MENU 0xa8e370);
    // the screen's notify may be 0 (a stock caller passes 0: 0xac8f50, the front-display simulation)
    if (GL_SCREEN("snk_MainDisp", 0, 0, &oma_scr) < 0) { oma_fail(-3); return 0; }
    if (GL_PLANE(oma_scr, 2, &oma_plane) < 0) { oma_fail(-4); return 0; }
    GL_REORDER(oma_plane, 0, 0);
    if (WGL_CANVAS(oma_plane, &oma_cv) < 0 || !oma_cv) { oma_fail(-5); return 0; }
    // the root frame, 1920 x 1080, hidden, as Setup's (0x82a160: canvas, 0x3c3, 1, 1, rect, 0, 0xff, 1, 0, &h)
    if (CREATE(oma_cv, 0x3c3, 1, 1, RFULL, 0, 0xff, 1, 0, &oma_root) || !oma_root) { oma_root = 0; oma_fail(-6); return 0; }
    SETVIS(oma_root, 2);
    // its children, top-most first (a new child goes under its earlier siblings, map 01 §6): the text, the background.
    // Text: the TV page's style (one line, 1 KiB buffer), fnt_DefaultBig size 2, white, centred.
    if (CREATE(oma_root, 0x3c5, 0x401, 1, RTXT, 0, 0xff, 0x880003, 0, &oma_txt) || !oma_txt) { oma_txt = 0; oma_fail(-8); }
    else {
        tv_font(oma_txt, 8);
        tv_colour(oma_txt, 0xffffffff);
        DO_CMD(oma_txt, CMD_ALIGN, 0x22, 0);
        DO_CMD(oma_txt, CMD_SETTEXT, (u32)T_OMA, wlen(T_OMA));
        SETVIS(oma_txt, 0);
    }
    // background: a frame of style 1 (its background is a colour), colour target 1 (map 01 §10), opaque dark grey
    if (CREATE(oma_root, 0x3c3, 1, 1, RFULL, 0, 0xff, 1, 0, &oma_bg) || !oma_bg) { oma_bg = 0; oma_fail(-7); }
    else {
        u32 c = gl_colour(0xff16181cu), v[4] = { 1, c, c, c };
        DO_CMD(oma_bg, CMD_COLOR, 1, (u32)v);
        SETVIS(oma_bg, 0);
    }
    return 0;
}
// ---- the page's timer (a player timer: its callback, in the timer thread, only reads memory and posts) ----
static u32 oma_timer;
static volatile u32 oma_tq;                     // a tick waits in our queue (never more than one)
static void oma_tick_cb(u32 timer, u32 arg)
{
    (void)arg;
    if (!tv_on || !tv_om() || !oma_h) { TM_STOP(timer); oma_ton = 0; return; }
    if (oma_tq) return;
    oma_tq = 1;
    if (APP_SEND(oma_h, OM_MSG | 2, 0, 0, 0, 0)) oma_tq = 0;
}
static void oma_tick_start(void)                // our thread (tvt_start): 4 times a second, every TV_FAST_MS while
{                                               // images wait (as Setup's tick for the page)
    if (oma_ton) return;
    if (!oma_timer) { u32 t = 0; if (TM_CREATE(&t) || !t) return; oma_timer = t; }
    if (TM_START(oma_timer, tv_fast ? TV_FAST_MS : 250, 2, oma_tick_cb, 0) == 0) oma_ton = 1;
}
static void oma_tick_stop(void) { if (oma_ton) { oma_ton = 0; TM_STOP(oma_timer); } }

// ---- the page in our thread ----
static void oma_grey(void)                      // the grey page with its "OPPO Music": what shows without the page
{
    if (oma_txt) SETVIS(oma_txt, 0);
    if (oma_root) REPAINT(oma_root, 0, 0);
}
static void oma_open(void)                      // OM_MSG | 3, posted by our resume: the page (built the first time)
{
    if (H.tv_host == TVH_SETUP || H.tv == 3) { oma_grey(); return; }   // made in Setup before / failed: the grey page
    i32 r = tv_open(1, TVH_OMUSIC);
    if (r || !tv_on) { if (H.tv == 3) H.om_err = H.tv_err; oma_grey(); return; }
    H.om_opens++;
    if (!oma_ton) H.om_err = -11;
}
static int oma_exit(u32 h_app, u32 mode)        // nobody in the firmware knows our name to exit us; hidden, kept
{
    (void)h_app; (void)mode;
    if (oma_root) WSHOW(oma_root, 2);
    if (tv_om()) tv_close(0);
    return 0;
}
// The switch to the USB audio input under the page (omcore.h om_switch_pause, patch 1.5.6). oma_bst: 0, OMB_ASKED
// (our pause was the switch's: banner hidden, our resume asked), OMB_BACK (that resume came at oma_bt, now_ms); set
// and cleared in our AEE thread, read by the +0xd0 hook in the AM's thread (one word, a key at most misjudged).
static volatile u32 oma_bst, oma_bt;
static volatile u32 oma_swt;                    // now_ms (| 1) of our last switch pause, 0 none: the reopen watch leaves
                                                // a flag this recent to the 1.5.6 path (omcore.h rq_step's busy)
static u32 oma_usbres;                          // the input was the USB one at our last resume
static void oma_back(void)                      // our pause, the switch's: the input's banner hidden, then our resume
{                                               // asked (async, queued behind the AM's resume of "playback")
    // the bars' visibility only (pb_hide, as the tile's OK): "playback"'s resume, being processed by the AM, then shows
    // its root without them; the input timer (IN_BACK) shows them again if our resume does not come (omcore.h in_step)
    if (!in_start(IN_BACK)) return;             // no guard timer (the timer busy): no hide, no early resume (1.5.5)
    pb_hide();
    if (AMB_RESUME(OMA_NAME) < 0) { H.om_err = -22; pb_show(2); return; }   // refused: the banner at once (painted)
    oma_bst = OMB_ASKED;
    rq_ask_at = now_ms() | 1;                   // (1.5.14) the server's SETUP keys after it eaten (om_eat_ours)
    H.om_switches++;
}
static int oma_pause(u32 h_app)                 // the AM has already cut our keys; hidden at once (playback's pause:
{                                               // c_wgl_show(root, 2), 0x8c0494), then the page closed (no "tv off")
    (void)h_app;
    H.app_pauses++;
    int sw = om_switch_pause(tv_om() && tv_on, AV_SOURCE == IN_USB, oma_usbres);
    oma_bst = 0;
    if (sw) oma_swt = now_ms() | 1;
    if (oma_root) WSHOW(oma_root, 2);
    if (tv_om()) tv_close(0);
    if (sw && oma_root) oma_back();
    return 0;
}
static int oma_resume(u32 h_app)
{
    (void)h_app;
    H.app_resumes++;
    oma_usbres = AV_SOURCE == IN_USB;
    if (oma_bst == OMB_ASKED) {                 // back from the switch: "playback" paused under us (its root hidden:
        oma_bst = OMB_BACK; oma_bt = now_ms();  // the AM waits for that pause before our resume, 0x7a74a0), so its
        H.om_backs++;                           // banner is shown again unseen; the guard timer stops at its tick
        pb_show(1);
    } else {
        oma_bst = 0;
        if (rq_hid) pb_show(1);                 // the reopen watch hid the banner before the switch (omenu.c rq_hide):
    }                                           // "playback" paused under us now, shown again unseen
    if (!oma_root) { AMB_PAUSE(OMA_NAME); return 0; }   // init failed: back at once (queued behind this resume)
    WGL_CMODE(oma_cv, oma_plane, 0xc, 0, 1920, 1080);
    SETFOCUS(oma_root, 0);
    // the page opened in our thread right after this resume (its first time builds ~110 widgets); meanwhile the root
    // shows what it held: the grey page, or the page as it was left
    if (APP_SEND(oma_h, OM_MSG | 3, 0, 0, 0, 0)) { H.om_err = -10; if (oma_txt) SETVIS(oma_txt, 0); }
    WSHOW(oma_root, 0);                                  // shown, painted now (this thread)
    return 0;
}
static int oma_msg(u32 h_app, u32 type, const u32 *data, u32 len, u32 paused)
{
    (void)h_app;
    H.app_msgs++;
    if (type == (OM_MSG | 2)) {                                      // the page's tick
        oma_tq = 0;
        if (paused || !tv_on || !tv_om()) { oma_tick_stop(); return 0; }
        H.om_ticks++;
        tv_tick();
        return 0;
    }
    if (type == (OM_MSG | 3)) { if (!paused) oma_open(); return 0; }
    if (type == 0 && data && len >= 16 && data[0] == 0) {           // a key from oma_wglcb
        u32 m = data[1], k = data[2];
        if (!paused && tv_om()) {                                    // the page's keys (and the up of one it took)
            if (tv_on && key_stale(m, data[3], SYS_TICK(), SYS_TICKP(), OMA_TOL, KS_RPT)) { H.om_stale++; return 0; }
            if (tv_takekey(m, k)) return 0;
        }
        int a = oma_key(m, k, paused != 0);                         // no page (the grey one), or not one of its keys
        if (a == OMA_BACK) { H.app_backs++; AMB_PAUSE(OMA_NAME); }
        else if (a == OMA_DISPATCH) { H.app_keys++; WGL_DISPATCH(m, k, data[3]); }
        return 0;
    }
    // 0x10240 APPMSG_T (0xf0 bytes), word 0 the command: {4, 8} the screen saver about to pause us (scrn_svr_msg_proc
    // 0xa55288 sends it to the active app, then resumes itself; a key brings us back through the stack): our pause
    // closes the page, our resume opens it again. Counted.
    if (type == 0x10240 && data && len >= 4 && data[0] == 4) H.app_savers++;
    // 0x10002 / 0x10004 (pre-power-off / power-off, broadcast synchronously: the AM waits for each app): at once; the
    // page closed (its timer stopped, no file written) so that no "tv on" keeps the helper polling in standby
    if ((type == 0x10002 || type == 0x10004) && tv_om()) tv_close(0);
    return 0;
}
// +0xd0 (AM thread, active app only, before the AM's own key handling): never blocks, no synchronous AMB call
static int oma_syskey_cb(u32 key)
{
    u32 now = now_ms();
    int ours = om_eat_ours(rq_ask_at, now);     // (1.5.14) within RQ_EAT_MS of a resume of ours or of a SETUP eaten
    int remove = 0, eat = om_eat_setup(oma_bst, H.tv_reopen, now - oma_bt) || ours, r = oma_syskey(key, eat, &remove);
    H.app_syskeys++;
    if (remove) { H.app_homes++; AMB_REMOVE(OMA_NAME); }
    if (!r) {                                   // the server's SETUP: consumed, its "reopen" done; another one within
        H.om_eats++; H.tv_reopen = 0; oma_bst = 0;   // RQ_EAT_MS of this one eaten too (a server sends one per token)
        if (ours) H.om_eats_ours++;
        rq_ask_at = now | 1;
    }
    return r;
}

// ---- registration (our own thread, once per boot) ----
static void oma_refuse(i32 e) { H.app_err = e; H.app = 3; }
static void oma_reg_thread(void *arg)
{
    (void)arg;
    // the Home tile is the only way in: wait for the media centre's thread to have put it (H.tile 1 -> 2 or 3), 180 s
    for (u32 n = 0; H.tile == 1 && n < 360; n++) TDELAY(500);
    if (H.tile == 1) { oma_refuse(-3); return; }
    if (H.tile != 2) { oma_refuse(-2); return; }
    u32 left = 0, low = 0;
    i32 r = am_budget_read(&left, &low);
    H.app_napps = AM_NAPPS;
    if (r) { oma_refuse(r); return; }
    H.app_left = left; H.app_low = low;
    if ((r = oma_budget(left, low, H.app_napps)) != 0) { oma_refuse(r); return; }
    if (am_index(OMA_NAME) >= 0) { oma_refuse(-9); return; }
    const u32 cb[5] = { (u32)oma_init, (u32)oma_exit, (u32)oma_pause, (u32)oma_resume, (u32)oma_msg };
    oma_record(oma_rec, cb, (u32)oma_syskey_cb);
    if (amb_record_ok(oma_rec)) { oma_refuse(-10); return; }
    r = AMB_REGISTER(oma_rec);
    H.app_ret = r;
    if (r) { oma_refuse(-200 + r); return; }
    H.app = 2;
    // the reopen watch (omenu.c rq_start, patch 1.5.9): its timer made in the media centre's thread, whose message
    // handler is ours since the tile is (H.tile 2)
    H.om_auto = 1;
    if (APP_SEND(H_MC, OM_MSG | 0x15, 0, 0, 0, 0)) { H.om_auto_err = -1; H.om_auto = 3; }
}
// From om_init (the loader's thread): the flag file, then our thread; nothing else
static void oma_start(void)
{
    if (!flag_is(H.dir, OMA_FLAG)) return;               // H.app stays 0: nothing of the app exists
    H.app = 1;
    i32 r = THREAD_NEW(&oma_regh, "omusic_reg", 0x4000, 0xc8, oma_reg_thread, 0, 0);
    if (r) oma_refuse(-100 + r);
}
// Resume OMUSIC (the tile's OK in the media centre's thread, Setup's "Now Playing" in Setup's): 1 if asked (async)
static int oma_go(void)
{
    u32 left = 0, low = 0;
    if (H.app != 2) return 0;                            // no flag, refused, or not registered yet: as before
    int st = oma_started();
    if (!st && am_budget_read(&left, &low)) { H.app_fallbacks++; return 0; }
    if (!oma_route(H.app, H.app_init_err, st, left, low, H.tv_host)) { H.app_fallbacks++; return 0; }
    if (AMB_RESUME(OMA_NAME) < 0) { H.app_fallbacks++; return 0; }
    H.app_opens++;
    return 1;
}
// The Home tile's OK (the media centre's thread), after Oppo's own first step: 1 if OMUSIC was asked to come
static int oma_tile_ok(void) { return oma_go(); }
// Setup's resume (its thread) with the server's "reopen" while the page is OMUSIC's: a playback the page started put the
// player on its USB input, whose screen came over us; the server then sent SETUP. Setup paused (the AM resumes the stack
// top: that screen, or us when it did not come over us), then OMUSIC resumed over it (refused harmlessly, -5, when we
// are on top already). Both async (amb_send_app_request 0x7aa268, no wait): queued behind this resume. Our pause
// later takes the older entry of ours off the AM's stack (_am_pause_app 0x7a8fc4 removes the first one, 0x7a722c).
static void oma_reopen(void)
{
    H.om_reopens++;
    AMB_PAUSE("SETUP");
    if (AMB_RESUME(OMA_NAME) < 0) H.om_err = -21;
}
// Setup's resume with the server's "reopen" (its thread; om_reopen_how): the reopen above when the page is OMUSIC's
// already; OMUSIC never opened since boot: its first start the way the tile's OK does it (oma_go: the AM's budget read
// before the first start, oma_route), then the same reopen (AMB_RESUME starts it: oma_init builds the page); refused
// (budget unreadable or short, init failed): nothing, Setup's menu stays, app_fallbacks counts it.
static void oma_reopen_first(void)
{
    u32 left = 0, low = 0;
    int st = oma_started(), be = st ? 0 : am_budget_read(&left, &low);
    switch (om_reopen_how(H.tv_host, H.app, H.app_init_err, st, be, left, low)) {
    case OMR_FIRST: H.app_opens++; oma_reopen(); break;
    case OMR_REOPEN: oma_reopen(); break;
    case OMR_REFUSED: H.app_fallbacks++; break;
    default: break;
    }
}
