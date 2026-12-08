// The player patch's own category in the player's Setup menu (RAM only): "OPPO Music" when OPPO USB Music installed the
// patch, "USB DAC 7.1" when the OPPO DAC 7.1 app did (menu.conf, written by the installing app). Loaded by omenu.sh
// into a 192 KiB RWX region (0x1b40000..0x1b70000) and started once through the loader stub (omload.c). It adds one
// row to Setup's category list and builds the page behind it with the Setup menu's own widget library (wgl_menu):
// the same descriptors, columns, option lists and callbacks as Oppo's pages.
//
// Derived from oppo-dv-mkv's Setup > Extras page (src/setupmenu/xtmenu.c v2.4.3, MIT, see LICENSE-oppo-dv-mkv), made
// a second, independent component that lives next to it:
// - its own places (loader in the .bss page's tail, the nanosleep import, region 0x1b40000), menu ids (0x300...) and
//   message type ("OM");
// - everything that touches widgets or the callback registry runs in Setup's own thread;
// - with Extras in (8 rows), ours goes before Exit and Exit below the 8 visible rows; Extras's callbacks and message
//   handler are chained, nothing of its patches changes. Without Extras, ours goes before Exit as Extras does.
// Settings are flag files of the patch (mch.off, vidinfo.off, update.off); what takes effect at once is handed to the
// patch's helper (dac71.sh watch) as small request files, and its menu.status is shown.
// With app=music (and no tile.off), also an 8th tile on the Home menu, "OPPO Music" after Favourites: OPPO's hidden
// 8th local tile, with our icon (tile.png) and label, LEFT / RIGHT over 8 columns (the strip scrolls one tile), and OK
// opening Setup on our category. All of it is done in the media centre's own thread (its message handler, AMB record
// + 0xd0, gets our message first and checks the Home window after each of its messages).
// With emby.conf (EMBY=<Emby.Oppo's URL>, unpublished), the Favourites tile (column 6) becomes "Emby": OPPO's own tile
// with our icon (tile-emby.png) and label, OK opening the TV page with the Emby server as its source (no input switch);
// the same RAM-only way as tile 8, in the same thread; Favourites' highlight, background and navigation stay OPPO's.
// A film started from that page: at its stop (the Home menu back on the Emby tile) the page opens again by itself
// (fw_*: a timer follows the app on top, the media centre's thread then does what the tile's OK does).
// At start-up (patch 1.5.1, unless bootmsg.off), a short message in the middle of the Home menu for 5 s, "OPPO Music ·
// patch 1.5.1" (or "USB DAC 7.1 · ..."), made in the media centre's thread too, once the helper asks for it (after
// oppo-dv-mkv's own boot message).
// With the flag file omusic-app.on (off by default): OMUSIC, OPPO Music as an application of the player's own (omapp.h),
// registered with the application manager from a thread of ours; the tile's OK resumes it instead, and the TV page is
// then OMUSIC's, made and run in OMUSIC's own thread (patch 1.5.5; "the TV page's host" below).
// With the flag file stock-nowplaying (absent by default): the playback app's own music page over the USB DAC input,
// fed with what OPPO USB Music plays (see "stock now-playing" below and in omcore.h).
// Addresses: RU 65-0131 player program and its jailbreak copies (RU, USA); omenu.sh checks every place it uses.
typedef unsigned u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef int i32;

// ---- player program -------------------------------------------------------------------------------------------
#define DO_CMD    ((int (*)(u32, u32, u32, u32))0x00740230)     /* c_wgl_do_cmd, ARM */
#define SETVIS    ((int (*)(u32, u32))0x007404cc)               /* c_wgl_set_visibility: 0 shown, 2 hidden */
#define WMOVE     ((int (*)(u32, const void *, u32))0x007402f0)  /* c_wgl_move */
#define REPAINT   ((int (*)(u32, u32, u32))0x007403c8)          /* c_wgl_repaint */
#define WSHOW     ((int (*)(u32, u32))0x007404d0)               /* c_wgl_show */
#define SETFOCUS  ((int (*)(u32, u32))0x007404c0)               /* c_wgl_set_focus */
#define WINSERT   ((int (*)(u32, u32, u32, u32))0x007402ec)     /* c_wgl_insert(widget, ref 0, 2 the end of its container's
                                                                   list: drawn last, on top; 3 the head; repaint) */
#define CREATE    ((int (*)(u32, u32, u32, u32, const int *, void *, u32, u32, void *, u32 *))0x007400d8) /* c_wgl_create_widget */
#define W2SLEN    ((u32 (*)(const u16 *))0x00635de8)            /* c_uc_w2s_strlen */
#define MENU_REG  ((int (*)(const void *, u32))0x0066e08c)      /* menu_reg_cb_entries(table, n): ARM */
#define HIDE_ALL  ((int (*)(void))0x0083f01d)                   /* Setup: hide the page decorations (Thumb) */
#define LINE      ((int (*)(u32, u32, u32, u32, u32))0x0083f78d) /* Setup: show a category line (level, row, row) */
#define FRONT_TXT ((void (*)(u32))0x0088adad)                   /* Setup: speaks an OSD message (text to speech; nothing when
                                                                    TTS is off), not the front display */
#define APP_SEND  ((int (*)(u32, u32, const void *, u32, void *, void *))0x00b6b6ec)   /* c_app_send_msg */
#define HGET_OBJ  ((int (*)(u32, void *))0x00784c48)            /* handle_get_obj */
#define HTYPE_OBJ ((int (*)(u32, u16 *, u32 *))0x00784ccc)      /* handle_get_type_obj */
#define TPL_CREATE ((int (*)(u32, u32, u32 *))0x006aecb4)       /* c_wgl_img_tpl_create(segment type, image, &tpl) */
#define GET_RECT  ((int (*)(u32, u32, int *))0x006bbfd0)        /* widget rect (handle, 1, rect) */
#define BAR_POST  ((int (*)(const u32 *))0x00823cf9)            /* Setup: post a private message (Thumb) */
#define BAR_MOVE  ((int (*)(u32, u32, u32))0x008240bd)          /* Setup: move the highlight bar (menu, row, bar) */
#define XU216_VER ((int (*)(char *))0x007b896d)                 /* i4GetXu216FwVersion: "USB-xxxx" (Setup's firmware page) */
#define TM_CREATE ((int (*)(u32 *))0x007802f4)                  /* x_timer_create(&timer), ARM */
#define TM_START  ((int (*)(u32, u32, u32, void (*)(u32, u32), u32))0x00780330)   /* x_timer_start(timer, ms, 1 once | 2 again, cb(timer, arg), arg), ARM */
#define TM_STOP   ((int (*)(u32))0x007805c4)                    /* x_timer_stop(timer), ARM */
#define GETSTATE  ((int (*)(u32, u32 *))0x007402e0)             /* c_wgl_get_state(widget, &state): bit 1 = visible */
#define AM        0x013412c4u                                   /* the application manager: +0x120 app on top, +0x128 + 17 i names */
#define H_SETUP   (*(volatile u32 *)0x01345120)                 /* Setup's app handle */
#define SG        0x0134512cu                                   /* Setup globals: +0x14 language, +0x2c category list */
#define GW(o)     (*(volatile u32 *)(SG + (o)))
#define STRTAB    ((u16 *const *)0x01a55cd4)                    /* osdmsg.bin strings: [id * 12 + language] */
#define STR(id)   (STRTAB[(id) * 12 + GW(0x14)])
#define F_NEXT    (*(volatile u8 *)(0x0123886c + 0xc))          /* the highlighted row opens something */
#define F_25      (*(volatile u8 *)(0x013464c4 + 0x25))
#define F_FOCUS   (*(volatile u8 *)(0x013464c4 + 0x26))          /* a page just got the focus */
#define ROW_BYTE  (*(volatile u8 *)0x0134756f)                   /* Oppo's own copy of the category row (0x3f260) */
#define BAR_RECT  ((const void *)0x012388ec)
#define ROOT_DESC ((struct desc *)0x0126aed4)                    /* the category list's descriptor */
#define CBG       ((volatile u32 *)0x012a6a68)                   /* registered menu callbacks: count, -, array */
#define PAGE_COLS ((const void *)0x0126ad58)                     /* Playback Setup's 5 columns */
#define OPT_COLS  ((const void *)0x012692d8)                     /* Auto Play Mode's option-list columns */
#define BULLET    ((const void *)0x019aae7c)                     /* the dot before a value */
#define RADIO     ((const void *)0x019aae9c)                     /* the mark in an option list */
#define CT_PAGE   0x019aaf10u                                    /* content-type words of those descriptors */
#define CT_OPT    0x019ab4a4u
#define BOX_IMG   (*(volatile u32 *)(0x01342ee4 + 0x1ac))        /* Setup image 107: the category box, 484 x 632 */
#define COLOR_A   (*(const u32 *)0x00fee308)
#define COLOR_B   (*(const u32 *)0x00fee304)
#define COLOR_C   (*(const u32 *)0x00fee30c)
#define PAGE_C2   ((const u32 *)0x0134634c)
#define XT_HDR    ((volatile u32 *)0x01b80000)                   /* oppo-dv-mkv's Extras page header (when mapped) */
#define MC_SET_HLT 0x1000301cu                                   /* menu: highlight row (row, 0): the row's preview too */
#define F_ROWWRAP (*(volatile u8 *)(0x013450cc + 0x5c))          /* Oppo's DOWN layer: 1 after a wrap, 0 after a step */
#define SETUP_RESUME 0x008231b5u                                 /* Setup's resume (AMB record + 0xcc); calls its show */

// ---- the media centre's Home menu (mc_view.c), for the 8th tile -----------------------------------------------------
#define MC        0x013e0588u                                    /* the media centre's view */
#define MW(o)     (*(volatile u32 *)(MC + (o)))                  /* +0x45c tile 8, +0xd40 its icon, +0xd60 its text,
                                                                    +0x430 the strip, +0x42c the bottom frame,
                                                                    +0xd14 the highlight; +0x2480 / 0x2484 / 0x2488
                                                                    tile 8's highlight, icon, background images;
                                                                    +0x458 tile 6 (Favourites), +0xd3c its icon,
                                                                    +0xd5c its text, +0x204c its icon image, +0x2068
                                                                    Network's icon image (0x969088 / 0xa08aa4) */
#define H_MC      (*(volatile u32 *)0x0134e520)                  /* the media centre's app handle */
#define MC_INIT   0x0094ab49u                                    /* its AMB record + 0xc0 ... */
#define MC_PAUSE  0x00957eedu                                    /* + 0xc8 (_mc_app_pause) */
#define MC_RESUME 0x0095eca9u                                    /* + 0xcc */
#define MC_MSG    0x00962f85u                                    /* + 0xd0, its message handler */
#define MC_APP    "mediac"                                       /* its name in the application manager (its registration
                                                                    0x9516e6: strcpy of 0xfb7ac3) */
#define MC_FULL   MW(0x418)                                      /* its 1920 x 1080 frame, child of mc+0x414 (0x96cb40;
                                                                    shown by its resume): the boot message's parent */
#define TIP_FRAME (*(volatile u32 *)0x01344c74)                  /* the misc view's tip popup (created 0x813cd0): Oppo's
                                                                    tips and oppo-dv-mkv's boot / big messages */
#define SEL       (*(volatile i32 *)0x013f4718)                  /* Home: the selected column */
#define WIN       (*(volatile i32 *)0x013f471c)                  /* the first visible column */
#define POS       (*(volatile i32 *)0x013f4720)
#define COLS      ((volatile u32 *)0x013f49b4)                   /* column -> tile widget (8) */
#define F_ANIM    (*(volatile u8 *)0x013f49d4)                   /* a highlight animation runs */
#define F_SCROLL  (*(volatile u8 *)0x013f49d5)                   /* the strip moves */
#define F_WRAP    (*(volatile u8 *)0x013f49d6)                   /* a wrap runs (Oppo's keys wait for it) */
#define F_4480    (*(volatile u8 *)0x013f4480)
#define F_554A    (*(volatile u8 *)0x013f554a)
#define F_5549    (*(volatile u8 *)0x013f5549)                   /* a tile's OK runs */
#define HM_ANIM   ((int (*)(u32, u32))0x00a107a9)                /* Oppo's Home animation (code, column) */
#define HM_LOWER  ((int (*)(u32))0x00a105b9)                     /* lower a tile (column) */
#define HM_PAGE   ((int (*)(u32, u32))0x00a103d9)                /* move the strip to the window's page (strip, column) */
#define HM_LAYOUT ((int (*)(u32))0x00a10145)                     /* tiles laid out, the column's one raised */
#define HM_PREP   ((int (*)(void))0x009cc30d)                    /* what a local tile's OK does first */
#define AMB_RESUME ((int (*)(const char *))0x007aa5b1)           /* a_amb_resume_app */
#define AV_INPUT  ((int (*)(u32))0x00ac6371)                     /* avinput_set_source_idx(n): the input (IP control's
                                                                    #SIS, 0xa75630; the media centre's own 0x94450a) */
#define AV_SOURCE (*(volatile u32 *)0x019a93fc)                  /* the input now: 0 BD player .. 5 USB audio .. 6 */
#define MODEL     (*(volatile u32 *)0x01342db8)                  /* 1 (or 3) UDP-205: inputs 3, 4, 5 there (#SIS) */
#define IS205     ((MODEL & ~2u) == 1)                           /* OPPO's own test (#SIS 0xa7557e, setup_menu_06_select
                                                                    0x85f9b6); 0 / 2 UDP-203 (g_model is 0 when
                                                                    model_read_from_mcu 0x7de424 fails: as a UDP-203) */
#define IN_USB    5u                                             /* "5 USB-AUDIO-IN" (IP control's #QIS names) */
#define IOM_SEND  ((int (*)(u32, u32))0x00b7c984)               /* x_iom_send_evt(key, ms): a remote key, as IP control's
                                                                    key commands send them (0xa7356c: #HOM 0x8f002) */
#define KEY_HOME  0x8f002u
#define TILE_PROC 0x00a02a69u                                    /* the local tiles' widget proc */
#define TEXT_PROC 0x0064cab4u                                    /* a text widget's proc (ARM) */
#define ICON_PROC 0x006448f4u                                    /* an icon widget's proc (ARM) */
#define NAV_LEFT  ((volatile u32 *)0x00950878)                   /* Home LEFT / RIGHT (Thumb, 4-byte aligned) */
#define NAV_RIGHT ((volatile u32 *)0x00950920)
#define WGL_KEY_A 0x103u                                         /* key messages a tile's proc acts on */
#define WGL_KEY_B 0x105u
#define WGL_CMD   0x10bu                                         /* c_wgl_do_cmd: proc(h, 0x10b, cmd, {p1, p2}) */
#define KEY_OK    0x4f000u
#define KEY_RETURN 0x9f003u                                     /* BTN_RETURN (STOP is 0x9f002) */

// ---- the TV page (in Setup's thread): widgets, images decoded from files ------------------------------------------------
#define DEFPROC   ((int (*)(u32, u32, u32, u32))0x007401dc)     /* c_wgl_default_msg_proc, ARM */
#define GETFOCUS  ((int (*)(u32 *))0x007402d8)                  /* c_wgl_get_focus(&widget), ARM */
#define AMB_PAUSE ((int (*)(const char *))0x007aa5e1)           /* a_amb_pause_app: Setup's Exit row does this */
#define SCRN_SVR   ((int (*)(u32))0x008dc235)                    /* dmr_active_scrn_svr(allow): 0x101c0 / 0x101c1 */
// the saver's own key path (1.5.18; omcore.h RQ_WK2_MS): its bytes, timer 3 and its message post (scrn_svr_view_event.c)
#define SS_BYTES  ((const volatile u8 *)0x0166a669)             /* on screen, mode, timer 1 running, timer 2 running */
#define SS_T3     (*(volatile u32 *)0x0166a65c)                 /* its timer 3 (the sweep's steps), 0xa54ce8 / 0xa54aac */
#define SS_T3_MS  (*(volatile u32 *)0x012514b0)                 /* timer 3's period, as 0xa54aac(3) starts it */
#define SS_T3_CB  ((void (*)(u32, u32))0x00a557ad)              /* its timers' callback (arg 3: timer 3), Thumb */
#define SS_POST   ((int (*)(u32, u32, u32))0x00a5412d)          /* c_app_send_msg(saver, msg, data, len): 0 / -1, Thumb */
#define THR_DELAY ((void (*)(u32))0x0077f2a8)                   /* x_thread_delay(ms), ARM */
#define GL_CTX    (*(volatile u32 *)0x012b1530)                 /* the graphics context the fills use */
#define SURF_NEW  ((int (*)(const u32 *, u32 *, const char *, u32))0x006fd568)   /* surface (desc: w, h, mode) */
#define SURF_FILL ((int (*)(u32, u32, const u32 *, u32))0x006fe858)  /* fill a surface with a colour (ctx, surf, &c, 1) */
#define OBJ_FREE  ((int (*)(u32))0x006fcb4c)                    /* c_gl_obj_free */
#define TPL_SURF_NEW ((int (*)(u32, u32, u32 *))0x006aee84)     /* image template on a surface (4, surf, &tpl) */
#define TPL_SURF  ((int (*)(u32, u32 *))0x006aec74)             /* the template's surface */
#define TPL_FREE  ((int (*)(u32))0x006af05c)                    /* c_wgl_img_tpl_destroy */
#define IMG_OPEN  ((int (*)(const char *, u32, u32, u32, u32 *))0x004fe440)   /* x_img_fopen(path, 1, 0, 0, &img) */
#define IMG_DIM   ((int (*)(u32, u32, u32 *, u32 *))0x004ffe58) /* x_img_get_dimension(img, 1, &w, &h) */
#define IMG_LOAD  ((int (*)(u32, u32, u32 *, u32, u32, u32, u32, u32, u32, u32, u32, u32, u32))0x005000b0)
                                                                /* x_img_sync_load(img, 1, info, 0, sx, sy, sw, sh,
                                                                   dx, dy, dw, dh, surface): decoded and scaled */
#define IMG_CLOSE ((int (*)(u32))0x004fe338)                    /* x_img_close */
#define STRETCH   ((int (*)(u32, u32, u32, i32, i32, u32, u32, i32, i32, u32, u32, u32))0x004e95f0)
                                                                /* x_glib_surface_stretch_blt(ctx, dst, src, dx, dy,
                                                                   dw, dh, sx, sy, sw, sh, 1 sync): a copy, alpha too */
#define SURF_LOCK ((int (*)(u32, u32, const void *, u32, u32 *))0x004de4d4)  /* x_glib_surface_lock(ctx, surf, 0, 0,
                                                                   info): info[4] the pixels (CPU), info[7] the pitch */
#define SURF_UNLOCK ((int (*)(u32, const void *))0x004de6bc)    /* x_glib_surface_unlock(surf, 0) */
#define GPU_FLUSH ((int (*)(u32))0x004db944)                    /* x_glib_gpu_flush(ctx): the engine's work done */
#define CMD_FONT  0x1007fc04u                                   /* text: font (WGL font info) */
#define CMD_COLOR 0x1007fc02u                                   /* text: colours (2, {1, normal, disabled, highlighted}) */
#define CMD_ALIGN 0x400f1400u                                   /* text: alignment (0x12 left, 0x22 centre, 0x42 right: the checker at 0x6b27b0
                                                                    takes 0x11/12/14/21/22/24/41/42/44 only) */
#define CMD_NOTE  0x10000803u                                   /* as Setup sends after creating a text */
#define WGL_KEY_UP 0x104u

#define CMD_SETTEXT  0x400f1402u   /* text widget */
#define CMD_ICON_IMG 0x1007fc06u   /* icon: (1 background | 2 foreground, {1, image template x 3}) */
#define MC_ITEM_TEXT 0x10003002u   /* menu: (row << 16 | column), text */
#define MC_GET_SUB   0x10003010u   /* menu: the option list now open, or 0 */
#define MC_GET_HLT   0x1000301du   /* menu: highlighted row */
#define MC_CHECK     0x10003021u   /* menu: mark row (row, 1) */
#define MC_INSERT    0x10003030u   /* menu: insert item (row, item) */
#define MC_GET_TOP   0x10003033u   /* menu: first visible row */

// ---- menu descriptors (wgl_menu) --------------------------------------------------------------------------------
struct item { u8 flags, p1, p2, p3; u32 r4; const void *const *cols; struct desc *sub; u32 r10; };
struct desc {
    u32 parent, r04, id, style, ctype;
    u16 h, w, dist, count;     /* item height, width; gap between items; items */
    struct item *items;
    u32 ncols;
    const void *cols;
    u16 r28, per_page;
    u32 r2c, r30;
    void *rt;
};
_Static_assert(sizeof(struct item) == 0x14, "item");
_Static_assert(sizeof(struct desc) == 0x38, "desc");

// ---- system calls (no libc) ----------------------------------------------------------------------------------------
static u32 sc3(u32 n, u32 a, u32 b, u32 c)
{
    register u32 r0 __asm__("r0") = a;
    register u32 r1 __asm__("r1") = b;
    register u32 r2 __asm__("r2") = c;
    register u32 r7 __asm__("r7") = n;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}
#define SYS_READ 3
#define SYS_WRITE 4
#define SYS_OPEN 5
#define SYS_CLOSE 6
#define SYS_UNLINK 10
#define SYS_ACCESS 33
#define SYS_SYNC 36
#define SYS_RENAME 38
#define SYS_MKDIR 39
#define SYS_MPROTECT 125
#define SYS_CACHEFLUSH 0x0f0002
static i32 sys_open(const char *p, int f, int m) { return (i32)sc3(SYS_OPEN, (u32)p, (u32)f, (u32)m); }
static i32 sys_read(i32 fd, void *b, u32 n) { return (i32)sc3(SYS_READ, (u32)fd, (u32)b, n); }
static i32 sys_write(i32 fd, const void *b, u32 n) { return (i32)sc3(SYS_WRITE, (u32)fd, (u32)b, n); }
static i32 sys_close(i32 fd) { return (i32)sc3(SYS_CLOSE, (u32)fd, 0, 0); }
static i32 sys_rename(const char *a, const char *b) { return (i32)sc3(SYS_RENAME, (u32)a, (u32)b, 0); }
static i32 sys_unlink(const char *p) { return (i32)sc3(SYS_UNLINK, (u32)p, 0, 0); }
static i32 sys_access(const char *p, int m) { return (i32)sc3(SYS_ACCESS, (u32)p, (u32)m, 0); }
static i32 sys_mkdir(const char *p, int m) { return (i32)sc3(SYS_MKDIR, (u32)p, (u32)m, 0); }
static void sys_sync(void) { sc3(SYS_SYNC, 0, 0, 0); }
#define SYS_LSEEK 19
#define SYS_FCNTL 55
#define SYS_SOCKET 281
#define SYS_BIND 282
static i32 sys_lseek(i32 fd, i32 off, int whence) { return (i32)sc3(SYS_LSEEK, (u32)fd, (u32)off, (u32)whence); }
#define SYS_GETTIMEOFDAY 78
#define SYS_CLOCK_GETTIME 263

// ---- compiler runtime (no libc) ----------------------------------------------------------------------------------
void __aeabi_memclr(void *d, u32 n) { u8 *p = d; while (n--) *p++ = 0; }
void __aeabi_memclr4(void *d, u32 n) { __aeabi_memclr(d, n); }
void __aeabi_memclr8(void *d, u32 n) { __aeabi_memclr(d, n); }
void __aeabi_memcpy(void *d, const void *s, u32 n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; }
void __aeabi_memcpy4(void *d, const void *s, u32 n) { __aeabi_memcpy(d, s, n); }
void __aeabi_memcpy8(void *d, const void *s, u32 n) { __aeabi_memcpy(d, s, n); }
void *memset(void *d, int c, u32 n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, u32 n) { __aeabi_memcpy(d, s, n); return d; }

#include "omcore.h"
#include "omtext.h"
// milliseconds of the kernel's monotonic clock (clock_gettime(CLOCK_MONOTONIC), a system call: no firmware code), or
// of the wall clock if it were refused; differences only (the page's timings, its seconds)
static u32 now_ms(void)
{
    i32 t[2] = { 0, 0 };
    if (sc3(SYS_CLOCK_GETTIME, 1, (u32)t, 0) == 0) return (u32)t[0] * 1000 + udiv((u32)t[1], 1000000);
    sc3(SYS_GETTIMEOFDAY, (u32)t, 0, 0);
    return (u32)t[0] * 1000 + udiv((u32)t[1], 1000);
}

// ---- header (written and read by omenu.sh; public, so that other mods can see us) ---------------------------------
#define ID_PAGE 0x300              /* menu ids nobody uses (Setup 1..0xf8, Extras 0x1f0..0x1f8, others from 0x5dd) */
#define ID_OPT0 0x301
#define OM_MSG  0x4f4d0000u        /* our messages: to Setup, OM_MSG | 1 put the row in, | 2 a timer tick, | 3 our row
                                      highlighted (the tile's OK); to the media centre, OM_MSG | 0x10 put the tile in,
                                      | 0x11 the USB audio input's screen is on top (Setup over it), | 0x12 the server's
                                      exit (that screen again: HOME or back), | 0x13 show the input's banner again,
                                      | 0x14 the boot message's tick, | 0x15 start the reopen watch, | 0x16 the
                                      watch: OMUSIC over the USB input's screen, | 0x17 the watch: hide that
                                      input's banner before its screen comes, | 0x18 the watch: that banner shown
                                      again (no OMUSIC after it) */
int om_init(u32 a);
struct ohdr {
    u32 magic;                     // +0   "OMNU"
    u32 version;                   // +4   1
    int (*init)(u32);              // +8
    volatile u32 status;           // +12  0 not started, 1 waiting for the Setup thread, 2 on, 3 failed
    volatile i32 err;              // +16  which step failed (negative), or 0
    volatile u32 mode;             // +20  1 before Exit (Setup as Oppo made it), 2 after Extras (Exit below the 8 rows)
    volatile u32 row;              // +24  our row in the category list
    volatile u32 msgs;             // +28  our messages handled in the Setup thread
    volatile u32 reqs;             // +32  requests written
    volatile i32 req_err;          // +36  last request error
    volatile u32 sets;             // +40  settings changed
    volatile i32 set_err;          // +44  last settings error
    u32 first_id, nids;            // +48  our menu ids
    u32 prev_msg;                  // +56  Setup's message handler before ours
    u32 prev_cb[3];                // +60  the category list's callbacks before ours (select, highlight, focus)
    u32 xt_mapped;                 // +72  set by omenu.sh: oppo-dv-mkv's region 0x1b80000 is mapped
    volatile u32 line;             // +76  our category line (mode 2), 0 = none
    char dir[48];                  // +80  the patch's folder
    char run[32];                  // +128 the helper's folder
    volatile u32 ticks, repaints;  // +160 timer ticks posted to Setup, page values repainted by them
    volatile u32 timer;            // +168 the player timer that refreshes the page (x_timer), 0 = none yet
    volatile u32 tile;             // +172 the Home tile: 0 not wanted (app=dac, no menu.conf, tile.off), 1 waiting for
                                   //      the media centre's thread, 2 on, 3 failed
    volatile i32 tile_err;         // +176 which step failed (negative), or 0
    u32 prev_mc;                   // +180 the media centre's message handler before ours
    u32 prev_resume;               // +184 Setup's resume before ours
    volatile u32 opens;            // +188 OK on the tile
    volatile u32 gotos;            // +192 Setup put on our row after it
    volatile u32 fixes;            // +196 Home window set right after Oppo's code moved the column by itself
    volatile u32 icon;             // +200 1 our tile.png, 2 OPPO's Music icon (no usable tile.png)
    volatile u32 tv;               // +204 the TV page: 0 not built yet, 1 built, 3 failed
    volatile i32 tv_err;           // +208 which step failed, or 0
    volatile u32 tv_opens;         // +212 times opened
    volatile u32 tv_scenes;        // +216 scenes applied (seq changes)
    volatile u32 tv_imgs;          // +220 images decoded
    volatile i32 tv_img_err;       // +224 last image error, or 0: -(slot * 1000 + step * 100 + the library's own
                                   //      code, 0..99); steps 1 open, 2 template or scratch surface, 3 size / the
                                   //      template's surface, 4 decode, 5 stretch into the template, 6 PNG byte order
    volatile u32 tv_keys;          // +228 keys taken by the page
    volatile u32 tv_reopen;        // +232 set by the helper (omenu.sh reopen): the next time Setup is resumed (the server
                                   //      sends the SETUP key) it opens the page, as the tile's OK does (a playback the
                                   //      page started switched the player to its USB input, whose own screen closed the
                                   //      page; HOME there would leave the USB input and stop the sound); with OMUSIC
                                   //      (1.5.9) the page closed, the reopen watch acts on it at once, no key (+512);
                                   //      cleared when done, or by the helper after 45 s
    volatile i32 tv_input;         // +236 the tile's OK and the USB audio input: 0 not yet, 1 switching (waiting for the
                                   //      input's screen), 2 Setup asked over it, 3 already on it (as before), -1 its
                                   //      screen did not come within 10 s, -2 no USB audio input on this model
    volatile u32 tv_exits;         // +240 the server's "exit": page and USB input left (as HOME)
    volatile u32 tv_setups;        // +244 the server's "setup": Setup's own menu instead of the page
    volatile u32 tv_usbsetup;      // +248 Setup resumed over the USB input (its SETUP key): the page instead of its menu
    volatile u32 tv_bnhide;        // +252 the tile's OK (or OMUSIC's pause for the switch) hid the USB input's banner
    volatile u32 tv_bnshow;        // +256 how it was shown again the last time: 1 Setup resumed over it, 2 Setup not
                                   //      asked or refused, 3 the timer (Setup not on top within 10 s, or our resume
                                   //      hook missing)
    volatile u32 tv_backs;         // +260 RETURN at Setup's top level after the server's "setup": the page back
    // the last new scene's timings (ms, the kernel's monotonic clock) and images (header version 9):
    volatile u32 tv_t_read;        // +264 scene.txt read and parsed
    volatile u32 tv_t_apply;       // +268 put on the widgets (texts, boxes, items, focus, images from the cache)
    volatile u32 tv_t_paint;       // +272 its first repaint (before any new image is decoded)
    volatile u32 tv_t_imgs;        // +276 decoding its new images (sum)
    volatile u32 tv_n_imgs;        // +280 its images decoded
    volatile u32 tv_t_max;         // +284 its slowest image
    volatile u32 tv_t_done;        // +288 from reading it to its last image on screen, 0 while images wait
    volatile u32 tv_n_hits;        // +292 its images taken from the cache (no decoding)
    volatile u32 tv_n_wait;        // +296 its images whose file was not there yet (the helper still downloading)
    volatile u32 tv_cache_n;       // +300 decoded images kept (templates)
    volatile u32 tv_cache_kb;      // +304 their size, KiB
    volatile u32 tv_batches;       // +308 its decoding batches (one per tick, the page repainted after each)
    // the boot message (header version 10, patch 1.5.1; omcore.h, bm_step; same place since):
    volatile u32 bm;               // +312 0 off, 1 armed, 2 asked, 3 on screen, 4 over, 5 dropped, 6 failed
    volatile u32 bm_req;           // +316 set by the helper (omenu.sh bootmsg): show it now (once the Home menu is up)
    volatile i32 bm_err;           // +320 which step failed (its widgets), or 0
    volatile u32 bm_shows;         // +324 times put on screen (twice when a tip came over it)
    volatile u32 bm_end;           // +328 how it ended: 1 its 5 s, 2 the Home menu left, 3 a second tip, 4 no Home
                                   //      menu within 2 min of the request, 5 no request within 5 min
    // the OMUSIC application (omapp.h, header version 12; all 0 without the flag file omusic-app.on):
    volatile u32 app;              // +332 0 off (no flag file), 1 the registration thread waits, 2 registered, 3 refused
    volatile i32 app_err;          // +336 why refused: -2 no Home tile, -3 the tile never came, -4 / -5 app_mngr's AEE
                                   //      object not found / not it, -6 its counters out of range, -7 too few handles
                                   //      left, -8 apps table full, -9 the name is taken, -10 our record, -100 + the
                                   //      thread's error, -200 + a_amb_register_app's
    volatile u32 app_left;         // +340 app_mngr's AEE handles left when we registered (+0x72 of its object)
    volatile u32 app_low;          // +344 their lowest since boot (+0x92)
    volatile u32 app_napps;        // +348 apps registered before us (t_g_am +0x118)
    volatile i32 app_ret;          // +352 a_amb_register_app's result
    volatile u32 app_inits;        // +356 our init run by the AM (our first resume starts us)
    volatile i32 app_init_err;     // +360 which init step failed (-1 WGL client, -3 screen, -4 plane, -5 canvas, -6 root,
                                   //      -7 background, -8 text), 0 none
    volatile u32 app_resumes;      // +364 resumed / paused by the AM
    volatile u32 app_pauses;       // +368
    volatile u32 app_msgs;         // +372 messages to our process_msg
    volatile u32 app_keys;         // +376 keys dispatched to our widgets
    volatile u32 app_backs;        // +380 RETURN: a_amb_pause_app
    volatile u32 app_syskeys;      // +384 system keys seen by our +0xd0 hook; HOME among them
    volatile u32 app_homes;        // +388
    volatile u32 app_savers;       // +392 the screen saver's 0x10240 {4, ...}
    volatile u32 app_opens;        // +396 the tile's OK resumed OMUSIC
    volatile u32 app_fallbacks;    // +400 the tile's OK took the page in Setup instead (budget, init failed, resume refused)
    // stock now-playing (header version 12; only with the flag file stock-nowplaying):
    u32 prev_pb;                   // +404 the playback app's message handler before ours
    volatile u32 np;               // +408 0 not wanted (no flag file at start), 1 waiting for the playback thread, 2 on,
                                   //      3 failed
    volatile i32 np_err;           // +412 which step failed (negative), or 0
    volatile u32 np_shown;         // +416 the stock page is up (ours)
    volatile u32 np_shows;         // +420 times shown
    volatile u32 np_hides;         // +424 times hidden by us (input left or stopped, no data, flag removed, power off)
    volatile u32 np_drops;         // +428 times Roon's stub took the view over while it was ours (left to Roon)
    volatile u32 np_updates;       // +432 new track texts put on it
    volatile u32 np_covers;        // +436 covers given to the firmware
    volatile i32 np_cover_err;     // +440 last cover error: -1 open, -2 size, -3 x_mem_alloc, -4 read, -5 not JPEG / PNG
    volatile u32 np_keys;          // +444 keys taken and sent to the server
    volatile u32 np_ticks;         // +448 ticks handled in the playback thread
    volatile i32 np_img;           // +452 pb_normal_id3v2_set_image's last result (0 ok; negative: the image library's)
    // the TV page's host and the page in OMUSIC (header version 13, patch 1.5.5; the tv_* counters above count the page
    // whichever app hosts it):
    volatile u32 tv_host;          // +456 the app whose widgets the page is made of, this boot: 0 none yet, 1 Setup, 2 OMUSIC
    volatile u32 om_opens;         // +460 the page opened in OMUSIC (at each of its resumes)
    volatile u32 om_scenes;        // +464 scenes applied there
    volatile u32 om_imgs;          // +468 images decoded there
    volatile u32 om_keys;          // +472 key requests to the server from there ("tv key ...")
    volatile i32 om_err;           // +476 last error: -1..-6 the page's widgets (tv_build's step), -10 the open message
                                   //      not posted (the grey page stays), -11 no timer (the page shows, does not
                                   //      tick), -20 the server's "setup": Setup not resumed, -21 the server's "reopen"
                                   //      (Setup's resume): OMUSIC not resumed, -22 the switch to the USB input:
                                   //      our resume refused (the banner shown again at once), -23 the reopen
                                   //      watch: OMUSIC not resumed over the USB input's screen, -24 nor over the
                                   //      screen saver (1.5.12)
    volatile u32 om_ticks;         // +480 ticks handled in OMUSIC's thread
    volatile u32 om_stale;         // +484 held keys' repeats dropped (older than the WGL tolerance, 100 ms)
    volatile u32 om_setups;        // +488 the server's "setup" ("OPPO settings"): Setup resumed over OMUSIC
    volatile u32 om_exits;         // +492 the page left by RETURN or the server's "exit" (OMUSIC paused)
    volatile u32 om_reopens;       // +496 Setup's resume with the server's "reopen": Setup paused, OMUSIC resumed
    // the switch to the USB audio input under OMUSIC's page (header version 14, patch 1.5.6; omapp.h oma_back):
    volatile u32 om_switches;      // +500 our pause was that switch's: the input's banner hidden, our resume asked
    volatile u32 om_backs;         // +504 that resume came (the banner shown again under us)
    volatile u32 om_eats;          // +508 the server's SETUP after it consumed by our +0xd0 hook (no Setup over us)
    // the reopen watch (header version 15, patch 1.5.9; omcore.h rq_step, rq_cb below): the page closed, a playback from
    // the phone: the helper's reopen flag (+232) resumes OMUSIC over the USB input's screen, no SETUP key, no Setup
    volatile u32 om_auto;          // +512 0 off (OMUSIC not registered), 1 asked of the media centre, 2 on, 3 failed
    volatile i32 om_auto_err;      // +516 why failed: -1 the message to the media centre, -2 x_timer_create, -3 x_timer_start
    volatile u32 om_autos;         // +520 OMUSIC asked over the USB input's screen by the flag alone
    volatile u32 om_auto_fails;    // +524 refused (the page made in Setup this boot, budget, init failed; -23 above:
                                   //      a_amb_resume_app) or expired (no USB input screen within 10 s): screen left as is
    volatile u32 om_auto_skips;    // +528 flags left to the page's own paths (OMUSIC on top, its page open, our switch)
    volatile u32 om_auto_hides;    // +532 the input's banner hidden before its screen came (the flag before the switch)
    volatile u32 om_auto_last;     // +536 how the last flag ended: 1 OMUSIC asked, 2 refused, 3 a_amb_resume_app
                                   //      refused, 4 expired, 5 skipped, 6 cleared before the screen came
    volatile u32 om_auto_ms;       // +540 the last one asked: ms from the flag seen to OMUSIC asked
    // the spectrum test (header version 16, patch 1.5.10; omcore.h spec_*, sp_* below; all 0 without the flag file
    // spectrum-test.on): fake bars in the scene's "spectrum" box of OMUSIC's page, the page's tick every TV_FAST_MS
    volatile u32 sp_state;         // +544 0 off, 1 the flag seen at the page's last open, 2 drawing, 3 failed
    volatile i32 sp_err;           // +548 -1 a widget not made, -2 a template not made
    volatile u32 sp_frames;        // +552 frames drawn (each: the bars moved, their box repainted)
    volatile u32 sp_ms_sum;        // +556 ms spent in those frames (the box's synchronous repaint included)
    volatile u32 sp_ms_max;        // +560 the longest frame (ms)
    volatile u32 sp_dt_max;        // +564 the longest time between two frames (ms; the tick's period is TV_FAST_MS)
    volatile u32 sp_late;          // +568 frames more than 2 periods after the one before
    // the spectrum test's slow ticks (header version 17, patch 1.5.11; only while the flag file is there): which
    // phase of the page's tick took the time (SPP_*: 0 spectrum frame, 1 clock texts / bar update, 2 their repaint,
    // 3 scene.txt read and parsed, 4 a new scene applied, 5 image decoding, 6 the whole page repainted, 7 the rest)
    volatile u32 sp_slow;          // +572 ticks that took more than SP_SLOW_MS
    volatile u32 sp_waits;         // +576 ticks that came more than SP_WAIT_MS after the one before (that one quick):
                                   //      our thread or the timer held by something else
    volatile u32 sp_ri;            // +580 records written to the ring (the next one at sp_ri & 15)
    volatile u32 sp_ph_max[8];     // +584 the longest ms of each phase in one tick
    volatile u32 sp_ring[16][2];   // +616 the last 16 slow ticks / waits: ms since the page opened, phases << 16 | ms
                                   //      (phases: bit k phase k took >= 10 ms, else the longest one; bit 8 a wait,
                                   //      ms then the gap)
    // the screen saver woken by a playback (header version 18, patch 1.5.12; omcore.h RQM_WAKE, rq_wake): the
    // reopen flag with the saver on top resumes OMUSIC over it, as a key ends the saver
    volatile u32 om_wake_seen;     // +744 flags that came with the saver on top
    volatile u32 om_wakes;         // +748 OMUSIC asked over the saver
    volatile u32 om_wake_last;     // +752 how the last one ended: 1 asked (1.5.17: the saver paused / OMUSIC asked over
                                   //      Home), 2 refused (budget, page in Setup...), 3 a_amb_pause_app (saver) or
                                   //      a_amb_resume_app (Home) refused (om_err -24); 1 s later (1.5.17): 4 OMUSIC on
                                   //      top, 5 the saver still on top after the fallback too, 6 another app on top,
                                   //      7 OMUSIC on top after the fallback (dmr_active_scrn_svr(0))
    volatile u32 om_wake_ms;       // +756 ms from the flag seen to OMUSIC asked
    // the spectrum's real levels (header version 19, patch 1.5.13; omcore.h sp_parse..., sp_drain below; UDP port
    // 47281, scene.md): all 0 without the flag file spectrum-test.on
    volatile u32 sp_src;           // +760 0 off, 1 UDP, 2 fake (spectrum-fake.on)
    volatile i32 sp_sock;          // +764 1 open, 0 closed, < 0 socket's -errno, or -1000 - errno of fcntl / bind
    volatile u32 sp_rx;            // +768 frames taken
    volatile u32 sp_lost;          // +772 frames missing in the sequence (gaps)
    volatile u32 sp_old;           // +776 frames dropped as old (seq not after the last one)
    volatile u32 sp_bad;           // +780 datagrams with a bad magic, length or band count
    volatile u32 sp_age;           // +784 ms since the last frame taken (at the last tick; 0xffffffff none yet)
    volatile u32 sp_flags;         // +788 the last frame's flags | bands << 8
    volatile u32 sp_still;         // +792 ticks with nothing moved (idle): no repaint
    // (header version 20, patch 1.5.14) the reopen watch over the Home menu, SETUP keys eaten after our resumes
    volatile u32 om_homes;         // +796 OMUSIC asked over the Home menu (the flag, the input already USB, 1 s)
    volatile u32 om_eats_ours;     // +800 SETUP keys eaten within RQ_EAT_MS of a resume of ours or of a SETUP eaten
    // the saver held off while a track plays in OMUSIC (header version 21, patch 1.5.15; omcore.h sh_step)
    volatile u32 sh_state;         // +804 0 off (saver-hold.off, or the page not opened yet), 1 allowed, 2 held
    volatile u32 sh_holds;         // +808 hold-offs sent (0x101c1, every 5 s while held)
    volatile u32 sh_allows;        // +812 allows sent (0x101c0) when the hold ended
    volatile u32 sh_held_s;        // +816 seconds held in all
    // the spectrum's styles (header version 22, patch 1.5.16; scene.md "spectrum" 8th field)
    volatile u32 sp_style;         // +820 the style drawn: 0 thin bars, 1 segments with tracks, 2 segments
    volatile u32 sp_widgets;       // +824 widgets made for the spectrum (96, + 24 with style 1's tracks; never more;
                                   //      1.5.21: 96, 192 once style 1 or 3 was drawn)
    volatile u32 sp_tpls;          // +828 its templates alive (2, 3 with style 1's track): constant across style changes
    volatile u32 sp_rebuilds;      // +832 style changes applied
    // the saver's wake, its snapshots (header version 23, patch 1.5.18; omcore.h struct wsnap)
    volatile u32 ws_n;             // +836 wakes snapshotted (the saver's or Home's), the stages of the last one in ws
    struct wsnap ws[3];            // +840 / +948 / +1056: before our calls, 1 s after, 3 s after (the fallback's check)
    // the spectrum's repaint (header version 24, patch 1.5.19)
    volatile u32 sp_px;            // +1164 Kpx repainted by the frames (the moved bars' columns x the rows that changed)
    // the spectrum's bars and colours (header version 25, patch 1.5.20)
    volatile u32 sp_bars;          // +1168 the bars drawn (style at +820)
    volatile u32 sp_recolours;     // +1172 colour changes applied (new templates swapped in, no widget made)
    // the spectrum's widget calls (header version 26, patch 1.5.21: bars 4..48 in styles 1..3)
    volatile u32 sp_moves;         // +1176 c_wgl_move / set_visibility calls of the frames counted at +552 (per frame:
                                   //      2 a moved bar with its peak, x 2 in style 3; with +1164 the frame's cost model)
    // the spectrum's segments (header version 27, patch 1.5.22: the scene's optional pitch)
    volatile u32 sp_seg;           // +1180 styles 1..3: pitch | gap << 8 | rows << 16 (a half's in style 3; slice =
                                   //      pitch - gap); 0 style 0
    // the Emby tile (header version 28: Favourites replaced, emby.conf; fav_install)
    volatile u32 fav;              // +1184 0 not wanted (no emby.conf, or no usable EMBY=), 1 waiting for the media
                                   //      centre's thread, 2 on, 3 failed (Favourites left as OPPO made it)
    volatile i32 fav_err;          // +1188 which check failed (negative), or 0
    volatile u32 fav_opens;        // +1192 OK on the Emby tile
    volatile u32 fav_icon;         // +1196 1 our tile-emby.png, 2 OPPO's Network icon (no usable tile-emby.png)
    volatile u32 tv_src;           // +1200 the source of the page as last shown: 0 OPPO Music, 1 Emby (omcore.h SRC_*)
    // back to the Emby page after a film (header version 29; omcore.h fw_step, fw_* below)
    volatile u32 fw_on;            // +1204 0 off (no Emby tile), 2 on (its timer runs), 3 failed (x_timer_create / start)
    volatile u32 fw_state;         // +1208 FW_*: 0 idle, 1 the page open, 2 left (a playback may come), 3 a playback,
                                   //      4 the Home menu back (settling)
    volatile u32 fw_arms;          // +1212 opens of the page with the Emby source (each arms the watch)
    volatile u32 fw_plays;         // +1216 playbacks seen after the page (state 3 entered)
    volatile u32 fw_asks;          // +1220 the page asked back after one (the Emby tile's OK done by us)
    volatile u32 fw_last;          // +1224 how the last watch ended: FWE_* 1 asked, 2 the page left for Home, 3 another
                                   //      app, (4 version 29 only: "playback" on the USB input), 5 the tile left by the user, 6 Home busy,
                                   //      7 power-off, 8 the message not posted, 9 refused in the media centre's thread
    volatile u32 fw_src;           // +1228 the input (AV_SOURCE) when the last playback was seen
    volatile u32 fw_ms;            // +1232 ms from the Home menu on top to the page asked, the last time
    volatile u32 fw_nseq;          // +1236 changes of the app on top recorded since the last arm (fw_seq: the first 16)
    volatile u8 fw_seq[16];        // +1240 the app on top (AM +0x120 id) after each change, from the arm on
    // its transitions (header version 30; the 1st try on the UDP-205 ended 4 with no way to tell why)
    volatile u32 fw_src_now;       // +1256 the input word (AV_SOURCE) at the last tick of a watch
    volatile u32 fw_ti;            // +1260 transitions recorded since boot (the next one at fw_tr[fw_ti & 7])
    struct fwrec fw_tr[8];         // +1264 the last 8: omcore.h struct fwrec (12 bytes each)
};
_Static_assert(__builtin_offsetof(struct ohdr, xt_mapped) == 72 && __builtin_offsetof(struct ohdr, dir) == 80 &&
               __builtin_offsetof(struct ohdr, run) == 128 && __builtin_offsetof(struct ohdr, ticks) == 160 &&
               __builtin_offsetof(struct ohdr, tile) == 172 && __builtin_offsetof(struct ohdr, prev_mc) == 180 &&
               __builtin_offsetof(struct ohdr, prev_resume) == 184 && __builtin_offsetof(struct ohdr, tv) == 204 &&
               __builtin_offsetof(struct ohdr, tv_reopen) == 232 && __builtin_offsetof(struct ohdr, tv_t_read) == 264 &&
               __builtin_offsetof(struct ohdr, bm) == 312 && __builtin_offsetof(struct ohdr, bm_end) == 328 &&
               __builtin_offsetof(struct ohdr, app) == 332 && __builtin_offsetof(struct ohdr, app_init_err) == 360 &&
               __builtin_offsetof(struct ohdr, prev_pb) == 404 && __builtin_offsetof(struct ohdr, np_img) == 452 &&
               __builtin_offsetof(struct ohdr, tv_host) == 456 && __builtin_offsetof(struct ohdr, om_reopens) == 496 &&
               __builtin_offsetof(struct ohdr, om_eats) == 508 && __builtin_offsetof(struct ohdr, om_auto) == 512 &&
               __builtin_offsetof(struct ohdr, om_auto_ms) == 540 && __builtin_offsetof(struct ohdr, sp_state) == 544 &&
               __builtin_offsetof(struct ohdr, sp_late) == 568 && __builtin_offsetof(struct ohdr, sp_slow) == 572 &&
               __builtin_offsetof(struct ohdr, sp_ph_max) == 584 && __builtin_offsetof(struct ohdr, sp_ring) == 616 &&
               __builtin_offsetof(struct ohdr, om_wake_seen) == 744 && __builtin_offsetof(struct ohdr, sp_src) == 760 &&
               __builtin_offsetof(struct ohdr, om_homes) == 796 && __builtin_offsetof(struct ohdr, sh_state) == 804 &&
               __builtin_offsetof(struct ohdr, sp_style) == 820 && __builtin_offsetof(struct ohdr, ws) == 840 &&
               sizeof(struct wsnap) == 108 && __builtin_offsetof(struct ohdr, sp_px) == 1164 && __builtin_offsetof(struct ohdr, sp_moves) == 1176 &&
               __builtin_offsetof(struct ohdr, sp_seg) == 1180 && __builtin_offsetof(struct ohdr, fav) == 1184 &&
               __builtin_offsetof(struct ohdr, tv_src) == 1200 && __builtin_offsetof(struct ohdr, fw_on) == 1204 &&
               __builtin_offsetof(struct ohdr, fw_seq) == 1240 && __builtin_offsetof(struct ohdr, fw_tr) == 1264 &&
               sizeof(struct fwrec) == 12 && sizeof(struct ohdr) == 1360,
               "omenu.sh, asm");
__attribute__((section(".hdr"), used)) struct ohdr H = {
    0x554e4d4f, 30, om_init, 0, 0, 0, 0, 0, 0, 0, 0, 0, ID_PAGE, NOPT + 1, 0, { 0 }, 0, 0,
    "/mnt/ubi_boot/oppo-dac71", "/tmp/oppo-dac71", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,        // OMUSIC
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                       // stock now-playing
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                             // the page's host, the page in OMUSIC
    0, 0, 0,                                                     // the switch under OMUSIC's page
    0, 0, 0, 0, 0, 0, 0, 0,                                      // the reopen watch
    0, 0, 0, 0, 0, 0, 0,                                         // the spectrum test
    0, 0, 0, { 0 }, { { 0 } },                                   // its slow ticks
    0, 0, 0, 0,                                                  // the screen saver woken
    0, 0, 0, 0, 0, 0, 0, 0, 0,                                   // the spectrum's real levels
    0, 0,                                                        // the watch over Home, SETUPs eaten
    0, 0, 0, 0,                                                  // the saver held off
    0, 0, 0, 0,                                                  // the spectrum's styles
    0, { { 0 } },                                                // the saver's wake, its snapshots
    0,                                                           // the spectrum's repaint
    0, 0,                                                        // its bars and colours
    0,                                                           // its widget calls
    0,                                                           // its segments
    0, 0, 0, 0, 0,                                               // the Emby tile, the page's source
    0, 0, 0, 0, 0, 0, 0, 0, 0, { 0 },                            // back to the Emby page after a film
    0, 0, { { 0 } } };                                           // its transitions

// ---- state --------------------------------------------------------------------------------------------------------
static struct ostate S;
static struct mconf C;                           // menu.conf: which app installed the patch, the category's name
static u16 vbuf[NOPT][64];                       // page values (also the text of the info rows' one entry)
static u16 catlabel[24], cathelp[72];            // our category row: its name and help line
static u8 MAP[NOPT];                             // MAP[k]: the row on line k of the page
static u32 NP;                                   // lines of the page
static int PIDX[NOPT];                           // the line a row is on, or -1
static const void *rcol[5];                      // our row in the category list
static struct item ritem;
static const void *pcol[NOPT][5];                // page rows: -, -, label, bullet, value
static struct item pitem[NOPT];
static struct desc pdesc;
static const void *ocol[NOPT][2][5];             // option rows: -, mark, text, -, -
static struct item oitem[NOPT][2];
static struct desc odesc[NOPT];
static struct { u32 key; const void *fn; } cbt[7 * (NOPT + 1)];
static u32 page_h;                               // our page's widget, once created
static volatile u32 inserted;                    // our row is in (only the Setup thread sets it)
static u32 R;                                    // our row (om_op sets it)
static int (*prev_sel)(u32 *, void *, u32, u32);
static int (*prev_hlt)(u32 *, u32, u32, u32);
static int (*prev_foc)(u32 *, u32, u32, u32);
static char fbuf[1024];

// ---- small helpers ------------------------------------------------------------------------------------------------
static u32 lang(void) { u32 l = GW(0x14); return l < NLANG ? l : 0; }   // Setup's language (osdmsg.bin order)
static void help(const u16 *s) { if (s) DO_CMD(GW(0x70), CMD_SETTEXT, (u32)s, W2SLEN(s) & 0xffff); }
static void hints(u32 v58, u32 v5c, u32 v60, u32 v64)
{
    SETVIS(GW(0x74), 2); SETVIS(GW(0x58), v58); SETVIS(GW(0x5c), v5c); SETVIS(GW(0x60), v60); SETVIS(GW(0x64), v64);
}
static int opt_of(u32 id) { return id >= ID_OPT0 && id < ID_OPT0 + NOPT ? (int)(id - ID_OPT0) : -1; }
static u16 top_row(u32 h)      // first visible row (the menu fills in more than one halfword)
{
    u16 t[8] = { 0 };
    DO_CMD(h, MC_GET_TOP, (u32)t, 0);
    return t[0];
}
static void hide_line(void) { if (H.line) SETVIS(H.line, 2); }
// the line under our category: Oppo's own for row 6 (it takes the page's first visible row off the row it is
// given); for row 7 (mode 2) our copy of it, one row lower
static void cat_line(void)
{
    if (H.mode == 2) { if (H.line) SETVIS(H.line, 0); return; }
    LINE(GW(0x2c), 0, 0, R + (page_h ? top_row(page_h) : 0), 0);
}
static void page_frame(void) { SETVIS(GW(0x3c), 0); cat_line(); }

// ---- what the rows show ------------------------------------------------------------------------------------------
static void load(void)          // settings, version, server, menu.conf (at the start and when the page is built)
{
    char p[96];
    for (int i = 0; i < NOPT; i++) if (FLAG[i]) S.cur[i] = (u8)flag_is(H.dir, FLAG[i]);
    if (!pjoin(p, sizeof(p), H.dir, "menu.conf")) { readfile(p, fbuf, sizeof(fbuf)); parse_menuconf(fbuf, &C); }
    if (!pjoin(p, sizeof(p), H.dir, "version")) { readfile(p, fbuf, sizeof(fbuf)); first_line(fbuf, S.ver, sizeof(S.ver)); }
    if (!pjoin(p, sizeof(p), H.dir, "server.conf")) { readfile(p, fbuf, sizeof(fbuf)); parse_server(fbuf, S.srv, sizeof(S.srv)); }
}
static void refresh(void)       // the helper's menu.status
{
    char p[96];
    if (!pjoin(p, sizeof(p), H.run, "menu.status")) { readfile(p, fbuf, sizeof(fbuf)); parse_status(&S, fbuf); }
}
static void dac_version(void)   // the XMOS receiver's firmware, as Setup's own firmware page asks the driver for it:
{                               // only on a UDP-205, as that page does (0x85f9b6: no XMOS on a UDP-203, no row R_DAC)
    char b[32];
    if (!IS205) return;
    for (u32 i = 0; i < sizeof(b); i++) b[i] = 0;
    if (XU216_VER(b) && b[0] == 'U') {
        u32 k = 0;
        while (b[k] && k + 1 < sizeof(S.dac)) { S.dac[k] = b[k]; k++; }
        S.dac[k] = 0;
    }
}
static void texts(void)         // every row's value in the current language
{
    u32 l = lang();
    struct words w = { STR(1553), STR(1554), T_REQ[l], T_RUNNING[l], T_ACTIVE[l], T_INACTIVE[l],
                       T_UNSUP[l], T_PATCH[l], T_STOPPED[l], T_OTHER[l], T_NONE[l],
                       T_UPTODATE[l], T_UPDATED[l], T_NOANSWER[l], T_FAILED[l], T_DONE[l], T_OPEN[l] };
    for (int i = 0; i < NOPT; i++) {
        value_text(&S, i, &w, vbuf[i], 64);
        pcol[i][2] = T_LABEL[i][l]; pcol[i][4] = vbuf[i];
        if (KIND[i] == K_TOGGLE) {
            ocol[i][0][2] = STR(1553);
            ocol[i][1][2] = STR(1554);
        } else ocol[i][0][2] = i == R_TV ? T_OPEN[l] : KIND[i] == K_ACTION ? T_START[l] : vbuf[i];
    }
    pcol[R_SRV][2] = C.music ? T_SRV_MUSIC[l] : T_LABEL[R_SRV][l];
    catlabel[0] = 0;
    if (C.label[0]) acat(catlabel, 24, C.label);
    else wcat(catlabel, 24, C.music || !IS205 ? T_CAT_MUSIC[l] : T_CAT_DAC[l]);   // a UDP-203: no USB DAC
    cathelp[0] = 0;
    wcat(cathelp, 72, catlabel);
    wcat(cathelp, 72, T_CATHELP[l]);
    acat(cathelp, 72, S.ver);
    rcol[2] = catlabel;
}
static void page_values(u32 h)
{
    refresh();
    texts();
    for (u32 k = 0; k < NP; k++) {
        DO_CMD(h, MC_ITEM_TEXT, k << 16 | 2, (u32)pcol[MAP[k]][2]);
        DO_CMD(h, MC_ITEM_TEXT, k << 16 | 4, (u32)vbuf[MAP[k]]);
    }
}
// ---- the page refreshes by itself -----------------------------------------------------------------------------------
// While the page (or its preview, our category row highlighted) is on screen, a player timer ticks once a second. Its
// callback runs in the player's timer thread and does nothing there but two memory reads and one message: it posts
// OM_MSG | 2 to Setup (never more than one waiting), and stops the timer when Setup is no longer the app on top. The
// message comes back through our handler in Setup's own thread (tick()), which reads menu.status again (every tick
// while an action waits for the helper, else every 5th) and puts the values that changed on the page. The timer is
// started by our callbacks (our category row or page shown, a request) and stopped when another row is highlighted,
// when the page is no longer visible, or when Setup is not on top.
static volatile u32 tick_on, tick_queued;
static int tv_om(void) { return H.tv_host == TVH_OMUSIC; }   // the TV page is OMUSIC's (omapp.h), not Setup's
static volatile u32 tv_on;      // the TV page is on screen (only Setup's thread changes it)
static u32 tv_fast;             // the page's new images are being decoded: its tick every TV_FAST_MS, not 250 ms
static u32 quiet;
static u16 prev[NOPT][64];
static int app_on_top(const char *name)   // memory only: the application manager's app on top is this one
{
    u32 id = *(volatile u32 *)(AM + 0x120);
    if (id >= 0x27) return 0;
    const volatile char *n = (const volatile char *)(AM + 0x128 + 17 * id);
    for (u32 k = 0; k < 16; k++) { if (n[k] != name[k]) return 0; if (!name[k]) return 1; }
    return 0;
}
static int setup_on_top(void) { return app_on_top("SETUP"); }
static void tick_cb(u32 timer, u32 arg)   // the player's timer thread (it does not hold its lock here)
{
    (void)arg;
    if (!setup_on_top()) { TM_STOP(timer); tick_on = 0; return; }
    if (tick_queued) return;
    tick_queued = 1;
    if (APP_SEND(H_SETUP, OM_MSG | 2, 0, 0, 0, 0)) tick_queued = 0;
    else H.ticks++;
}
static void tick_start(void)    // Setup's thread
{
    if (tick_on) return;
    if (!H.timer) { u32 t = 0; if (TM_CREATE(&t) || !t) return; H.timer = t; }
    quiet = 0;
    if (TM_START(H.timer, !tv_on ? 1000 : tv_fast ? TV_FAST_MS : 250, 2, tick_cb, 0) == 0) tick_on = 1;
}
static void tick_stop(void) { if (tick_on) { tick_on = 0; TM_STOP(H.timer); } }
static int shown(u32 h) { u32 st = 0; return h && GETSTATE(h, &st) == 0 && (st & 2); }
static int update_values(void)  // menu.status read again; the values that changed go on the page; 1 if any did
{
    int n = 0;
    for (int i = 0; i < NOPT; i++) for (int k = 0; k < 64; k++) prev[i][k] = vbuf[i][k];
    refresh();
    texts();
    for (u32 k = 0; k < NP; k++)
        if (!wsame(prev[MAP[k]], vbuf[MAP[k]])) { DO_CMD(page_h, MC_ITEM_TEXT, k << 16 | 4, (u32)vbuf[MAP[k]]); n = 1; }
    return n;
}
static void tv_tick(void);
static int tv_open(int from_tile, u32 host);
static volatile u32 tv_want_src;                // the next page's source (omcore.h SRC_*; tv_src_switch)
static void tv_req_on(void);
static void fw_arm(void);
static int oma_go(void);
static int hook_resume(void);
int om_tvproc(u32 h, u32 msg, u32 key, u32 p2);
static void tick(void)          // Setup's thread: OM_MSG | 2
{
    tick_queued = 0;
    if (tv_on && !tv_om()) { if (!setup_on_top()) { tick_stop(); return; } if (!tick_on) tick_start(); tv_tick(); return; }
    if (!inserted || !setup_on_top() || !shown(GW(0x20)) || !shown(page_h)) { tick_stop(); return; }
    if (!tick_on) tick_start();
    if (!tick_due(&quiet, any_pending(&S))) return;
    if (update_values()) { REPAINT(page_h, 0, 0); H.repaints++; }
}
static void request(int i)      // hand a row's change or action to the helper
{
    if (!VERB[i]) return;
    int r = write_req(H.run, ++S.seq, VERB[i]);
    H.reqs++;
    if (r) H.req_err = r;
    else if (KIND[i] == K_ACTION) S.pend[i] = S.seq;
    tick_start();                              // its answer is shown as soon as the helper writes it
}

// ---- category list (id_menu_setup): our row R, Exit after it ------------------------------------------------------
#define S_EXIT 1481
static void root_row(u16 row)   // what Oppo's highlight / get-focus do for a row, for our row and Exit
{
    if (row == R) {
        help(cathelp);
        hints(0, 0, 2, 0);
        F_NEXT = 1; F_25 = 0;
    } else {                    // Exit
        help(STR(1883));
        hints(0, 0, 2, 2);
        F_NEXT = 0; F_25 = 0;
        FRONT_TXT(0x5c9);
    }
}
// After a change of the player's language Setup writes its own category texts into rows 0..6 (row 6 = its Exit text),
// and Extras puts its own back into rows 6 and 7 at every highlight or focus: ours and Exit's are put back each time.
static void root_texts(u32 h)
{
    texts();
    DO_CMD(h, MC_ITEM_TEXT, R << 16 | 2, (u32)rcol[2]);
    DO_CMD(h, MC_ITEM_TEXT, (R + 1) << 16 | 2, (u32)STR(S_EXIT));
}
static void row_hlt(u16 row)    // our row or Exit highlighted: the box, help and hints for it
{
    if (row == R) tick_start();                // our page's preview is on screen
    u32 v[4] = { 1, 0, 0, 0 };
    v[1] = v[2] = v[3] = (*(volatile u8 *)(0x013450d4 + 0x1c) == 0 || *(volatile u8 *)0x0134512a == 0)
                         ? *(volatile u32 *)(0x0134642c + 0xc) : 0;
    DO_CMD(GW(0x20), CMD_ICON_IMG, 1, (u32)v);
    hide_line();
    root_row(row);
    REPAINT(GW(0x20), 0, 0);
}
static int root_sel(u32 *c, u16 *p, u32 a, u32 b)
{
    if (!inserted) return prev_sel(c, p, a, b);
    if (p[0] == R) return 0;
    if (p[0] > R) { u16 q[2] = { (u16)(p[0] - 1), p[1] }; return prev_sel(c, q, a, b); }   // Exit, as numbered before
    return prev_sel(c, p, a, b);
}
static int root_hlt(u32 *c, u32 a, u32 b, u32 d)
{
    u16 row = 0;
    if (!inserted) return prev_hlt(c, a, b, d);
    root_texts(c[2]);
    DO_CMD(c[2], MC_GET_HLT, (u32)&row, 0);
    if (row < R) {
        hide_line();
        tick_stop();                           // our page's preview is gone
        int r = prev_hlt(c, a, b, d);
        if (H.mode == 2) { root_texts(c[2]); REPAINT(c[2], 0, 0); }   // Extras wrote "Exit" into our row
        return r;
    }
    row_hlt(row);
    return 0;
}
static int root_foc(u32 *c, u32 a, u32 b, u32 d)
{
    u16 row = 0;
    if (!inserted) return prev_foc(c, a, b, d);
    root_texts(c[2]);
    DO_CMD(c[2], MC_GET_HLT, (u32)&row, 0);
    hide_line();
    if (row < R) {
        tick_stop();
        int r = prev_foc(c, a, b, d);
        if (H.mode == 2) { root_texts(c[2]); REPAINT(c[2], 0, 0); }
        return r;
    }
    if (row == R) tick_start();
    u32 sub = 0;
    DO_CMD(c[2], MC_GET_SUB, (u32)&sub, 0);
    if (!sub) return 0;
    HIDE_ALL();
    SETVIS(GW(0x30), 0);        // the category box back
    WMOVE(GW(0x28), BAR_RECT, 0);
    root_row(row);
    WSHOW(GW(0x20), 0);
    return 0;
}

// The Home tile's OK opened Setup, and Setup's resume (its show: row 0 highlighted, the list focused) is done: our row
// highlighted instead, as Oppo's DOWN layer (0x3f260) and the menu do for a row: the row byte and the bar's state, the
// menu's highlight (which also builds the row's preview, here our page), the bar moved, then what our highlight
// callback does for our row. Only from Setup's start state (row 0, nothing open); else Setup stays as it is.
static void goto_row(void)
{
    u32 root = GW(0x2c), sub = 0;
    u16 row = 0xffff;
    if (!inserted || H.status != 2 || !root || !setup_on_top()) return;
    if (DO_CMD(root, MC_GET_HLT, (u32)&row, 0) || row != 0 || ROW_BYTE != 0) return;
    if (DO_CMD(root, MC_GET_SUB, (u32)&sub, 0) || sub) return;
    ROW_BYTE = (u8)R; F_ROWWRAP = 0;
    *(volatile u8 *)0x0134756d = 0; *(volatile u16 *)0x01347576 = 0; *(volatile u8 *)0x0134799f = 0;
    if (DO_CMD(root, MC_SET_HLT, R, 0)) { ROW_BYTE = 0; return; }
    BAR_MOVE(root, R, GW(0x28));
    root_texts(root);
    row_hlt((u16)R);
    REPAINT(root, 0, 0);
    H.gotos++;
}

// ---- our page -------------------------------------------------------------------------------------------------------
static void styles(u32 h, int page)   // Oppo's pre-create for a page (Playback Setup) or an option list (Auto Play)
{
    u32 z[7] = { 0 }, col[7];
    DO_CMD(h, 0x40600475, (u32)z, 0);
    DO_CMD(h, 0x40600495, (u32)z, 0);
    col[0] = COLOR_A; col[1] = COLOR_B; col[2] = COLOR_C; col[3] = COLOR_A; col[4] = COLOR_A;
    col[5] = page ? COLOR_B : COLOR_A; col[6] = COLOR_C;
    DO_CMD(h, 0x4060047e, 0x20002, (u32)col);
    if (!page) return;
    u32 m[4] = { 0x1e, 0, 0, 0 };
    DO_CMD(h, 0x4060047a, 2, (u32)m);
    m[0] = 0; m[1] = 0x12;
    DO_CMD(h, 0x4060047a, 3, (u32)m);
    DO_CMD(h, 0x4060047e, 0x40002, (u32)col);
    u32 r[4] = { 0, 0, PAGE_C2[1], PAGE_C2[2] };
    DO_CMD(h, 0x40600471, (u32)r, 0);
}
static void page_row(u16 row)
{
    int i = MAP[row < NP ? row : 0];
    int ro = i == R_VID && vid_dv(&S);          // oppo-dv-mkv's vidinfo serves the port: nothing to set, no list
    help(ro ? T_VIDDV[lang()] : T_HELP[i][lang()]);
    hints(0, 0, 0, 0);
    F_NEXT = ro ? 0 : 1; F_25 = 0;
}
// A list with more rows than are visible: Oppo's UP/DOWN layer (0x3f260 / 0x3f880) leaves the keys at its ends to the
// menu, which wraps by itself; the bar's row (bytes 0x134756d page, 0x1347570 option list) and the row counter
// (0x1347576, 0x1347578) are then the highlight callback's job (Oppo's: 0x841c78 page, 0x856620 option list).
// (oppo-dv-mkv v2.4.3)
static u16 hlt_row(u32 h, u32 n, int page)
{
    volatile u8 *bar = (volatile u8 *)(page ? 0x0134756d : 0x01347570);
    volatile u16 *cnt = (volatile u16 *)(page ? 0x01347576 : 0x01347578);
    u16 row = 0, top;
    u32 to = 0;
    DO_CMD(h, MC_GET_HLT, (u32)&row, 0);
    if (n <= 7 || row >= n) return row;
    if ((*bar && row == 0) || (*bar != 6 && row == n - 1)) {
        to = row ? 6 : 0;
        *bar = (u8)to; *cnt = row;
        *(volatile u8 *)0x01345128 = 1; *(volatile u8 *)0x0134756b = 1;
        *(volatile u8 *)0x0134799f = page ? 0xd : 0xe;
        if (page) { u32 m[4] = { 8, h, to, GW(0x28) }; BAR_POST(m); }
        else BAR_MOVE(h, to, GW(0x28));
    }
    top = top_row(h);
    if (row - top != *bar) row = (u16)(*bar + top);
    *cnt = row;
    return row;
}
static int pg_pre(u32 *c)
{
    page_h = c[2];
    load();
    if (!S.dac[0]) dac_version();               // asked again each time the page is entered (pg_foc)
    styles(c[2], 1);
    page_values(c[2]);
    tick_start();
    return 0;
}
static int pg_sel(void) { return 0; }
static int pg_hlt(u32 *c)
{
    u16 row = 0;
    if (!F_FOCUS) {
        row = hlt_row(c[2], NP, 1);
        page_values(c[2]);                     // the helper may have answered since
        tick_start();
        page_row(row);
        REPAINT(c[2], 0, 0);
        REPAINT(GW(0x70), 0, 0); REPAINT(GW(0x74), 0, 0);
        return 0;
    }
    F_FOCUS = 0;
    HIDE_ALL();
    DO_CMD(c[2], MC_GET_HLT, (u32)&row, 0);
    page_row(row);
    page_frame();
    WMOVE(GW(0x28), BAR_RECT, 0);
    WSHOW(GW(0x20), 0);
    return 0;
}
static int pg_foc(u32 *c)
{
    u16 row = 0; u32 sub = 0;
    page_h = c[2];
    DO_CMD(c[2], MC_GET_HLT, (u32)&row, 0);
    DO_CMD(c[2], MC_GET_SUB, (u32)&sub, 0);
    if (!sub) {                                // the page is entered: the helper says again what runs
        write_req(H.run, ++S.seq, "status");
        dac_version();
        tick_start();
        F_FOCUS = 1;
        return 0;
    }
    WMOVE(GW(0x28), BAR_RECT, 0);
    F_FOCUS = 0;
    HIDE_ALL();
    page_row(row);
    page_frame();
    page_values(c[2]);
    DO_CMD(c[2], 0x4060049d, 5, 0);
    u32 r[4] = { 0, 0, PAGE_C2[1], PAGE_C2[2] };
    DO_CMD(c[2], 0x40600471, (u32)r, 0);
    WSHOW(GW(0x20), 0);
    return 0;
}
static int pg_lose(u32 *c)
{
    u32 sub = 0;
    DO_CMD(GW(0x2c), MC_GET_SUB, (u32)&sub, 0);   // a_get_current_optionmenu_handle, first level
    if (!sub) {
        page_values(c[2]);
        DO_CMD(c[2], 0x4060049d, 5, 0);
    } else if (*(volatile u8 *)0x0134799f != 0xc) {
        DO_CMD(c[2], 0x4060049d, 3, 0);
        u32 r[4] = { 0, 0, *(volatile u32 *)(0x0134630c + 0x10), *(volatile u32 *)(0x0134630c + 0x14) };
        DO_CMD(c[2], 0x40600471, (u32)r, 0);
    }
    SETVIS(GW(0x74), 2);
    F_NEXT = 0; F_25 = 0;
    return 0;
}
static int nop(void) { return 0; }

// ---- option lists ---------------------------------------------------------------------------------------------------
// Only the mark, never a highlight, as Oppo's Auto Play list: the page creates the option list of its highlighted row
// at once (hidden), also while it just gets the focus; a highlight here would run op_hlt with F_FOCUS still set.
static void op_mark(u32 h, int i) { if (KIND[i] == K_TOGGLE) DO_CMD(h, MC_CHECK, S.cur[i], 1); }
static int op_pre(u32 *c)
{
    int i = opt_of(c[3]);
    styles(c[2], 0);
    if (i < 0) return 0;
    texts();
    for (u32 v = 0; v < nvals(i); v++) DO_CMD(c[2], MC_ITEM_TEXT, v << 16 | 2, (u32)ocol[i][v][2]);
    op_mark(c[2], i);
    return 0;
}
static int op_sel(u32 *c, u16 *p)
{
    int i = opt_of(c[3]);
    if (i < 0 || !(p[1] & 0xff)) return 0;
    if (KIND[i] == K_TOGGLE && p[0] < 2 && p[0] != S.cur[i]) {
        S.cur[i] = (u8)p[0];
        int r = flag_set(H.dir, FLAG[i], S.cur[i]);
        H.sets++;
        if (r) H.set_err = r;
        request(i);
        DO_CMD(c[2], MC_CHECK, S.cur[i], 1);
    } else if (i == R_TV && p[0] == 0) {           // "Now Playing": the TV page over Setup (OMUSIC's page: OMUSIC
        SETVIS(c[2], 2);                           // resumed over Setup, which RETURN there comes back to)
        SETFOCUS(c[1], 0);
        tv_want_src = SRC_MUSIC;                   // OPPO Music's now playing
        if (!om_hosts(H.tv_host, H.app, H.app_init_err) || (!oma_go() && !H.tv_host)) tv_open(0, TVH_SETUP);
        return 0;
    } else if (KIND[i] == K_ACTION && p[0] == 0) request(i);
    if (page_h && PIDX[i] >= 0) {
        texts();
        DO_CMD(page_h, MC_ITEM_TEXT, (u32)PIDX[i] << 16 | 4, (u32)vbuf[i]);
        REPAINT(page_h, 0, 0);
    }
    SETVIS(c[2], 2);
    SETFOCUS(c[1], 0);
    return 0;
}
static int op_hlt(u32 *c)
{
    int i = opt_of(c[3]);
    const u16 *h = i >= 0 ? T_HELP[i][lang()] : 0;
    if (F_FOCUS) {
        F_FOCUS = 0;
        HIDE_ALL();
        help(h);
        SETVIS(GW(0x58), 0); SETVIS(GW(0x5c), 0); SETVIS(GW(0x60), 0); SETVIS(GW(0x64), 2);
        SETVIS(GW(0x40), 0);
        cat_line();                           // Oppo has no line of its own for our row into an option list
        WSHOW(GW(0x20), 0);
        F_25 = 0; F_NEXT = 0;
        return 0;
    }
    if (i >= 0) hlt_row(c[2], nvals(i), 0);
    help(h);
    SETVIS(GW(0x58), 0); SETVIS(GW(0x5c), 0); SETVIS(GW(0x60), 0); SETVIS(GW(0x64), 2);
    REPAINT(GW(0x70), 0, 0); REPAINT(GW(0x4c), 0, 0);
    return 0;
}
static int op_foc(u32 *c)
{
    int i = opt_of(c[3]);
    F_FOCUS = 1;
    WMOVE(GW(0x28), BAR_RECT, 0);
    if (i >= 0) op_mark(c[2], i);
    return 0;
}
static int op_lose(u32 *c) { SETVIS(c[2], 2); return 0; }

// ---- the TV page's host: Setup (published) or OMUSIC (omapp.h, flag file omusic-app.on) ---------------------------------
// The same page code runs in the thread of the app that hosts it (H.tv_host, bound for the boot by the first tv_open
// that builds the widgets: omcore.h om_hosts). What differs, here only: the root its frame hangs from (Setup's root
// frame G+0x18, or OMUSIC's root oma_root), its timer (Setup's: tick_start, which posts to Setup and stops when Setup is
// not on top; OMUSIC's: oma_tick_start, which posts to OMUSIC and is stopped by OMUSIC's pause), its requests' seq and
// .tmp name (write_req_as), and how it goes away (tv_close, tv_tokens). With Setup as the host nothing of OMUSIC's runs:
// every OMUSIC branch below is "H.tv_host == TVH_OMUSIC", which only OMUSIC's thread sets (omapp.h oma_open).
static volatile u32 oma_h;                      // OMUSIC's app handle (its init's), 0 before
static u32 oma_root, oma_txt;                   // OMUSIC's root frame and its grey page's text
static u32 oma_seq;                             // OMUSIC's requests: OMA_SEQ0 + 1..
static volatile u32 oma_ton;                    // OMUSIC's page timer runs
static void oma_tick_start(void);
static void oma_tick_stop(void);
static u32 tv_root(void) { return tv_om() ? oma_root : GW(0x18); }
static void tvt_start(void) { if (tv_om()) oma_tick_start(); else tick_start(); }
static void tvt_stop(void) { if (tv_om()) oma_tick_stop(); else tick_stop(); }
static u32 tvt_on(void) { return tv_om() ? oma_ton : tick_on; }

// ---- the TV page: a full-screen page over Setup (or OMUSIC's own page), drawn from the helper's scene -------------
// One frame (child of Setup's root frame G+0x18, focused while shown) over Setup's own frames (G+0x1c hidden while it
// is shown), with pools of widgets made once: TV_IMG icons for images, TV_BOX icons for solid rectangles and bars,
// TV_TXT texts, 4 icons for the highlight frame. The scene file (omcore.h) says what each slot shows; it is read at
// every timer tick (once a second) and applied when its seq changes; the clock, the texts that show it and the bars
// are counted on here between scenes. Images: decoded by the player's image library (x_img_*, as the media centre's
// now-playing cover) into image templates of the slot's size; solid colours: templates filled with the colour. Every
// template is the icon's foreground image, as the media centre's cover (0x99b46a): our icons have no background
// (style 2), and an icon's paint skips its background images then (0x6458c4). The keys are taken in Setup's message
// handler (om_key), before Setup's own key layer sees them. Requests to the helper:
// "tv on <lang>" (again every 10 s), "tv off", "tv key <key> [<item>]" (keys: scene.md). The scene is read 4 times a
// second (a key's answer shows quickly), the clock counted on every 4th tick.
static struct scene SC;
static char tvbuf[16384];
static u32 tv_frame, tv_wimg[TV_IMG], tv_wbox[TV_BOX], tv_wtxt[TV_TXT], tv_whl[4], tv_whf;
// the focus fill / ring (one widget, under the texts): [0] style f's fill or pill, [1] the rounded ring around an item
// without style; each its template and what it was made for (size, colour, radius, ring width)
static struct { u32 tpl, w, h, col, r, t; } tv_hf[2];
// the image slots (omcore.h: the cache, the slot states): what each slot was last given (its key and place), its
// state, the cache entry whose template its widget has (entry + 1; 0: none or the blank one), whether it keeps its
// previous picture while the new one is decoded, whether its file was found missing in this scene
static struct icache IC;
static struct sc_img tv_ak[TV_IMG];
static i32 tv_we[TV_IMG];
static u8 tv_ps[TV_IMG], tv_keep[TV_IMG], tv_waited[TV_IMG];
static u32 tv_blank, tv_stamp, tv_t0;            // a 16 x 16 transparent template for widgets that hold nothing; the
                                                 // scenes' stamp (the cache's LRU); when the last new scene was read
static struct { u32 tpl, w, h, col, r; } tv_ab[TV_BOX];
static struct { u32 font, col, align; } tv_at[TV_TXT];
static u32 tv_hltpl[2], tv_hlcol, tv_from, tv_prevfocus, tv_alive, tv_el, tv_du, tv_play, tv_downkey;
static u32 tv_back;                              // Setup's menu shown by the server's "setup": RETURN at its top level
                                                 // brings the page back (om_key); cleared when the page comes back
                                                 // (tv_open) and at every resume of Setup (resume_after)
static int tv_cur = -1;
static char tv_seq[40], tv_focus[24];
static u16 tv_w16[TV_TEXT + 32];
static const char *const FONTS[3] = { "fnt_Small", "fnt_Default", "fnt_DefaultBig" };

static u32 tv_tpl(u32 w, u32 h, u32 argb)        // an image template of w x h on a new surface, filled with a colour
{
    u32 desc[10] = { 0 }, surf = 0, tpl = 0, c = gl_colour(argb);
    desc[0] = w; desc[1] = h; desc[2] = 0xc;
    if (SURF_NEW(desc, &surf, "omenu", 0) || !surf) return 0;
    SURF_FILL(GL_CTX, surf, &c, 1);
    if (TPL_SURF_NEW(4, surf, &tpl)) tpl = 0;
    GPU_FLUSH(GL_CTX);                           // the template's copy of the surface is a queued blit (0x6ae568)
    OBJ_FREE(surf);
    return tpl;
}
// the template as the icon's foreground image (2): drawn from the top left (the icon's default alignment) at its own
// size, at most the icon's (0x645a4c: a bar narrower than its template is drawn over the bar's width only)
static void tv_icon(u32 w, u32 tpl) { u32 v[4] = { 1, tpl, tpl, tpl }; DO_CMD(w, CMD_ICON_IMG, 2, (u32)v); }
static void tv_move(u32 w, i32 x, i32 y, i32 cx, i32 cy) { int r[4] = { x, y, x + cx, y + cy }; WMOVE(w, r, 0); }
static void tv_font(u32 w, u32 f)
{
    struct { u32 size, style, cmap; char name[32]; u8 adv[2], pad[2]; } fi;   /* adv: a fixed advance width (i16), 0 = the glyphs' own */
    _Static_assert(sizeof(fi) == 0x30, "WGL font info");
    __aeabi_memclr(&fi, sizeof(fi));
    u32 face = f >= 6 ? 2 : f >= 3 ? 1 : 0;
    fi.size = f - face * 3; fi.style = 1; fi.cmap = 0x756e6963;   /* 'unic' */
    for (u32 k = 0; FONTS[face][k]; k++) fi.name[k] = FONTS[face][k];
    DO_CMD(w, CMD_FONT, (u32)&fi, 0);
}
static void tv_colour(u32 w, u32 argb) { u32 c = gl_colour(argb), v[4] = { 1, c, c, c }; DO_CMD(w, CMD_COLOR, 2, (u32)v); }
static void tv_req(const char *a, const char *b)  // "tv <a> [<b>]" for the helper
{
    char line[64];
    u32 k = 0;
    for (const char *p = "tv "; *p; ) line[k++] = *p++;
    for (; *a && k < 40; ) line[k++] = *a++;
    if (b && *b) { line[k++] = ' '; for (; *b && k < 63; b++) line[k++] = *b; }
    line[k] = 0;
    if (!tv_om()) { write_req(H.run, ++S.seq, line); return; }
    if (!scmp(a, "key")) H.om_keys++;
    write_req_as(H.run, oma_seq_next(&oma_seq), line, "req.otmp");
}
static int tv_build(void)
{
    static const int R0[4] = { 0, 0, 1920, 1080 }, Z[4] = { 0, 0, 1, 1 };
    u32 root = tv_root();                        // Setup's root frame, or OMUSIC's (this thread's WGL client either way)
    if (!root || CREATE(root, 0x3c3, 1, 1, R0, (void *)om_tvproc, 0xff, 3, 0, &tv_frame) || !tv_frame) return -1;
    SETVIS(tv_frame, 2);
    WINSERT(tv_frame, 0, 2, 0);                  // over Setup's own frames, whatever they show (OMUSIC: its grey page)
    // Drawing order: x_wgl_create_widget (0x6b9dd0) puts a new child at the head of its container's list (+0x4c,
    // next +0x48); the list is drawn from the head, so the first child made ends up on top (seen on the TV:
    // image slot 0, the 1920x1080 background, hid everything made after it). So the widgets are made from the top
    // down: the focus frame, texts 63..0, boxes 15..0, images 23..0 (slot 0 at the very bottom).
    for (int i = 3; i >= 0; i--) {
        if (CREATE(tv_frame, 0x3c4, 0x201, 1, Z, 0, 0xff, 2, 0, &tv_whl[i]) || !tv_whl[i]) return -5;
        SETVIS(tv_whl[i], 2);
    }
    // texts: Setup's one-line style (0x820003) plus 0x80000, room for 512 UTF-16 units. A text's buffer comes from its
    // style (wgl_text_cnt_inst_create 0x64e570): 64 bytes (32 units) with no size bit, 0x40000 256 bytes (Setup's
    // help line, 0x840000), 0x80000 1 KiB, 0x100000 4 KiB; a longer text is cut there.
    for (int i = TV_TXT - 1; i >= 0; i--) {
        if (CREATE(tv_frame, 0x3c5, 0x401, 1, Z, 0, 0xff, 0x880003, 0, &tv_wtxt[i]) || !tv_wtxt[i]) return -4;
        SETVIS(tv_wtxt[i], 2);
        tv_at[i].font = 0xff;
    }
    // the focus fill (items of style f: rows, buttons, keys): under the texts, over the boxes and images
    if (CREATE(tv_frame, 0x3c4, 0x201, 1, Z, 0, 0xff, 2, 0, &tv_whf) || !tv_whf) return -6;
    SETVIS(tv_whf, 2);
    for (int i = TV_BOX - 1; i >= 0; i--) {
        if (CREATE(tv_frame, 0x3c4, 0x201, 1, Z, 0, 0xff, 2, 0, &tv_wbox[i]) || !tv_wbox[i]) return -3;
        SETVIS(tv_wbox[i], 2);
    }
    for (int i = TV_IMG - 1; i >= 0; i--) {
        if (CREATE(tv_frame, 0x3c4, 0x201, 1, Z, 0, 0xff, 2, 0, &tv_wimg[i]) || !tv_wimg[i]) return -2;
        SETVIS(tv_wimg[i], 2);
    }
    return 0;
}
// The surface layout, found once by a probe (gl_layout): which byte of a pixel is its alpha, and whether the colour
// bytes are premultiplied. -2 not probed yet, -1 the probe failed (the rounded shapes are then square).
static int tv_ab_byte = -2, tv_ab_pre;
static int tv_layout(void)
{
    if (tv_ab_byte != -2) return tv_ab_byte;
    tv_ab_byte = -1;
    u32 desc[10] = { 0 }, surf = 0, info[16] = { 0 }, c = gl_colour(0x12345678);
    desc[0] = 4; desc[1] = 4; desc[2] = 0xc;
    if (SURF_NEW(desc, &surf, "omenu", 0) || !surf) return -1;
    if (SURF_FILL(GL_CTX, surf, &c, 1) == 0 && SURF_LOCK(GL_CTX, surf, 0, 0, info) == 0) {
        if (info[4]) tv_ab_byte = gl_layout(*(volatile u32 *)info[4], &tv_ab_pre);
        SURF_UNLOCK(surf, 0);
    }
    OBJ_FREE(surf);
    return tv_ab_byte;
}
// a template of w x h in a colour, with the pixels outside the shape made transparent: kind 0 style f's pill (radius
// r), 1 the ring (width t, outer radius r) around an item of (w - 2t) x (h - 2t). 0 if it cannot be made.
static u32 tv_shape(u32 w, u32 h, u32 argb, int kind, i32 r, i32 t)
{
    u32 tpl = tv_tpl(w, h, argb), surf = 0, info[16] = { 0 };
    int ab = tv_layout(), done = 0;
    if (tpl && ab >= 0 && !TPL_SURF(tpl, &surf) && surf && !SURF_LOCK(GL_CTX, surf, 0, 0, info)) {
        if (info[4]) { shape_apply((u32 *)info[4], info[7] / 4, (i32)w, (i32)h, kind, r, t, ab, tv_ab_pre); done = 1; }
        SURF_UNLOCK(surf, 0);
    }
    if (!done && kind && tpl) { TPL_FREE(tpl); tpl = 0; }   // a ring that cannot be cut out: none (the square frame)
    return tpl;                                  // a pill: square then
}
// [k]'s template for this size, colour and shape (made again when one of them changed); set as the widget's image
static u32 tv_hf_get(int k, u32 w, u32 h, u32 col, u32 r, u32 t)
{
    if (!tv_hf[k].tpl || tv_hf[k].w != w || tv_hf[k].h != h || tv_hf[k].col != col || tv_hf[k].r != r || tv_hf[k].t != t) {
        if (tv_hf[k].tpl) TPL_FREE(tv_hf[k].tpl);
        tv_hf[k].tpl = r ? tv_shape(w, h, col, k, (i32)r, (i32)t) : tv_tpl(w, h, col);
        tv_hf[k].w = w; tv_hf[k].h = h; tv_hf[k].col = col; tv_hf[k].r = r; tv_hf[k].t = t;
    }
    return tv_hf[k].tpl;
}
// The focused item's highlight: style f a fill of its rectangle under its texts (a pill with hlround), n nothing (the
// server shows it), no style the frame around it (four widgets; a rounded ring with hlring / hlround, on the fill's
// widget: it lies outside the item, over images and boxes), o the same ring as a capsule (radius h / 2 + width).
static void tv_hl(void)
{
    if (tv_cur < 0 || (u32)tv_cur >= SC.nitems) { for (int i = 0; i < 4; i++) SETVIS(tv_whl[i], 2); SETVIS(tv_whf, 2); return; }
    const struct sc_item *it = &SC.item[tv_cur];
    for (u32 k = 0; k < sizeof(tv_focus); k++) tv_focus[k] = it->name[k];
    i32 t = (i32)SC.hlw, ring = hl_ring_r(it, t, SC.hlring, SC.hlround);
    if (it->w <= 0 || it->h <= 0 || it->w > 1920 || it->h > 1080 || it->style == 'n') {
        for (int i = 0; i < 4; i++) SETVIS(tv_whl[i], 2);
        SETVIS(tv_whf, 2);
        return;
    }
    if (it->style == 'f' || (ring > 0 && tv_layout() >= 0)) {
        int k = it->style == 'f' ? 0 : 1;
        u32 w = (u32)it->w + (k ? 2 * (u32)t : 0), h = (u32)it->h + (k ? 2 * (u32)t : 0);
        u32 r = k ? (u32)ring : SC.hlround, tpl = tv_hf_get(k, w, h, k ? SC.hlcol : SC.hlfill, r, k ? (u32)t : 0);
        if (tpl || !k) {
            for (int i = 0; i < 4; i++) SETVIS(tv_whl[i], 2);
            if (!tpl) { SETVIS(tv_whf, 2); return; }
            tv_icon(tv_whf, tpl);
            tv_move(tv_whf, it->x - (k ? t : 0), it->y - (k ? t : 0), (i32)w, (i32)h);
            SETVIS(tv_whf, 0);
            return;
        }
    }
    SETVIS(tv_whf, 2);
    if (!tv_hltpl[0] || tv_hlcol != SC.hlcol) {
        for (int i = 0; i < 2; i++) if (tv_hltpl[i]) TPL_FREE(tv_hltpl[i]);
        tv_hltpl[0] = tv_tpl(1920, 16, SC.hlcol); tv_hltpl[1] = tv_tpl(16, 1080, SC.hlcol); tv_hlcol = SC.hlcol;
        tv_icon(tv_whl[0], tv_hltpl[0]); tv_icon(tv_whl[1], tv_hltpl[0]); tv_icon(tv_whl[2], tv_hltpl[1]); tv_icon(tv_whl[3], tv_hltpl[1]);
    }
    tv_move(tv_whl[0], it->x - t, it->y - t, it->w + 2 * t, t);
    tv_move(tv_whl[1], it->x - t, it->y + it->h, it->w + 2 * t, t);
    tv_move(tv_whl[2], it->x - t, it->y, t, it->h);
    tv_move(tv_whl[3], it->x + it->w, it->y, t, it->h);
    for (int i = 0; i < 4; i++) SETVIS(tv_whl[i], 0);
}
// Slot n's image file into its template: 0 or tv_img_code. As OPPO's own code that decodes files to the screen (the
// photo digest 0x98ffd4, the DLNA list covers 0xa09e90, the music covers 0x962c8c): a surface from 0x6fd568 in mode
// 0xc (ARGB8888), x_img_sync_load(img, 1, info = { 8, .., [8] }, 0, the whole file, 0, 0, w, h, surface). The decoder is
// only ever asked for the whole file, at its own size (or smaller when it is larger than 1920 x 1080, as the digest
// scales photos down): no source rectangle, no scaling up (the PNG decoder failed with -14 on that, and a scene with
// JPEG crops and scaling hung the player, cause not known). Its surface is a scratch one with 16 pixels and more
// to spare on the right and below (a decoder that writes whole 16 x 16 blocks stays inside); the slot's source
// rectangle is then stretched into the template by the graphics engine (x_glib_surface_stretch_blt, as x_gl_surface_blt
// 0x4d85d8 does it). PNG: info[8] = the scene's pngopt (1 by default: OPPO sets 1 where PNG files are decoded, the DLNA
// covers 0xa0a0ec and WGL's templates from a file path, 0x6af27c; 0 everywhere else, as for its JPEGs), and with "pngorder"
// the decoded pixels' bytes put in the surface's order by the CPU (diagnosis: the first PNG decoded with 0 came out with
// its alpha in the blue byte).
static i32 tv_png_order(u32 surf, u32 w, u32 h)
{
    u32 info[16] = { 0 };
    i32 r = SURF_LOCK(GL_CTX, surf, 0, 0, info);
    if (r) return r;
    for (u32 y = 0; y < h; y++) {
        volatile u32 *px = (volatile u32 *)(info[4] + y * info[7]);
        for (u32 x = 0; x < w; x++) px[x] = png_pixel(px[x], SC.pngmap);
    }
    SURF_UNLOCK(surf, 0);
    return 0;
}
// "probe <slot> <x> <y>": when the slot's image is decoded, its pixel at x, y of the slot read back from the scratch
// surface (the decoder's output) and from the template (after the stretch), as little-endian words, into probe.txt
// in the run folder: "probe <slot> <x> <y> decoded <word> slot <word>" (the banding question: 8 bits kept or not)
static char tv_pbuf[TV_PROBE * 48];
static u32 tv_pn;
static u32 tv_px(u32 surf, u32 x, u32 y)
{
    u32 info[16] = { 0 }, v = 0;
    if (SURF_LOCK(GL_CTX, surf, 0, 0, info)) return 0;
    if (info[4]) v = *(volatile u32 *)(info[4] + y * info[7] + 4 * x);
    SURF_UNLOCK(surf, 0);
    return v;
}
static void tv_pput(const char *s) { while (*s && tv_pn < sizeof(tv_pbuf) - 1) tv_pbuf[tv_pn++] = *s++; }
static void tv_pnum(u32 v) { char b[12]; int k = 11; b[k] = 0; do { u32 q = udiv(v, 10); b[--k] = (char)('0' + v - q * 10); v = q; } while (v && k); tv_pput(b + k); }
static void tv_pword(u32 v) { char b[9]; hex8(b, v); b[8] = 0; tv_pput(b); }
static int tv_path(char *p, const char *file)   // the tv folder's file into p[128]; 0, or -1 when it does not fit
{
    if (pjoin(p, 128, H.run, "tv") || slen(p) + 1 + slen(file) + 1 > 128) return -1;
    char q[128];
    for (u32 k = 0; k < sizeof(q); k++) q[k] = p[k];
    return pjoin(p, 128, q, file);
}
// slot n's image decoded into a new template of the slot's size (*out): 0, or tv_img_code (nothing kept then)
static i32 tv_decode(int n, u32 *out)
{
    u32 pdec[TV_PROBE] = { 0 };
    struct sc_img *x = &SC.img[n];
    char p[128];
    u32 himg = 0, w = 0, h = 0, surf = 0, tmp = 0, info[24] = { 0 }, zero = 0;
    *out = 0;
    if (tv_path(p, x->file)) return tv_img_code(n, 1, 0);
    u32 tpl = tv_tpl((u32)x->w, (u32)x->h, 0);
    if (!tpl) return tv_img_code(n, 2, 0);
    i32 r = IMG_OPEN(p, 1, 0, 0, &himg);
    if (r || !himg) { TPL_FREE(tpl); return tv_img_code(n, 1, r); }
    if ((r = IMG_DIM(himg, 1, &w, &h)) != 0 || !w || !h || w > 8192 || h > 8192) { IMG_CLOSE(himg); TPL_FREE(tpl); return tv_img_code(n, 3, r); }
    u32 dw = w, dh = h;                          // decoded size: the file's, or fitted in 1920 x 1080
    if (w > 1920 || h > 1080) {
        if (w * 1080 > h * 1920) { dw = 1920; dh = udiv(h * 1920, w); } else { dh = 1080; dw = udiv(w * 1080, h); }
        if (!dw) dw = 1;
        if (!dh) dh = 1;
    }
    u32 desc[10] = { 0 };
    desc[0] = ((dw + 15) & ~15u) + 16; desc[1] = ((dh + 15) & ~15u) + 16; desc[2] = 0xc;
    if ((r = SURF_NEW(desc, &tmp, "omenu", 0)) != 0 || !tmp) { IMG_CLOSE(himg); TPL_FREE(tpl); return tv_img_code(n, 2, r); }
    SURF_FILL(GL_CTX, tmp, &zero, 1);
    int png = is_png(x->file);
    info[0] = 8; info[8] = png ? SC.pngopt : 0;
    r = IMG_LOAD(himg, 1, info, 0, 0, 0, w, h, 0, 0, dw, dh, tmp);
    IMG_CLOSE(himg);
    if (r < 0) { OBJ_FREE(tmp); TPL_FREE(tpl); return tv_img_code(n, 4, r); }
    if (png && SC.pngmap[0] != 0xff && (r = tv_png_order(tmp, dw, dh)) != 0) { OBJ_FREE(tmp); TPL_FREE(tpl); return tv_img_code(n, 6, r); }
    u32 sx = 0, sy = 0, sw = dw, sh = dh;       // the slot's source rectangle, in decoded pixels
    if (x->sw > 0 && x->sh > 0 && (u32)(x->sx + x->sw) <= w && (u32)(x->sy + x->sh) <= h && x->sx >= 0 && x->sy >= 0) {
        sx = (u32)x->sx; sy = (u32)x->sy; sw = (u32)x->sw; sh = (u32)x->sh;
        if (dw != w || dh != h) { sx = udiv(sx * dw, w); sy = udiv(sy * dh, h); sw = udiv(sw * dw, w); sh = udiv(sh * dh, h); }
        if (!sw) sw = 1;
        if (!sh) sh = 1;
    }
    if ((r = TPL_SURF(tpl, &surf)) != 0 || !surf) { OBJ_FREE(tmp); TPL_FREE(tpl); return tv_img_code(n, 3, r); }
    for (u32 k = 0; k < SC.nprobe; k++) if (SC.probe[k].slot == (u32)n && SC.probe[k].x < (u32)x->w && SC.probe[k].y < (u32)x->h)
        pdec[k] = tv_px(tmp, sx + udiv(SC.probe[k].x * sw, (u32)x->w), sy + udiv(SC.probe[k].y * sh, (u32)x->h));
    SURF_FILL(GL_CTX, surf, &zero, 1);
    r = STRETCH(GL_CTX, surf, tmp, 0, 0, (u32)x->w, (u32)x->h, (i32)sx, (i32)sy, sw, sh, 1);
    GPU_FLUSH(GL_CTX);                           // (as x_glib_surface_lock does first) before the scratch surface goes
    OBJ_FREE(tmp);
    for (u32 k = 0; k < SC.nprobe; k++) if (SC.probe[k].slot == (u32)n && SC.probe[k].x < (u32)x->w && SC.probe[k].y < (u32)x->h) {
        tv_pput("probe "); tv_pnum((u32)n); tv_pput(" "); tv_pnum(SC.probe[k].x); tv_pput(" "); tv_pnum(SC.probe[k].y);
        tv_pput(" decoded "); tv_pword(pdec[k]); tv_pput(" slot "); tv_pword(tv_px(surf, SC.probe[k].x, SC.probe[k].y)); tv_pput("\n");
    }
    if (r) { TPL_FREE(tpl); return tv_img_code(n, 5, r); }
    H.tv_imgs++;
    if (tv_om()) H.om_imgs++;
    *out = tpl;
    return 0;
}
// slot n's widget given entry e's template (e < 0: the blank one, for a hidden widget, so that it holds no cached
// template; without a blank template it keeps what it has, and holds it)
static void tv_slot_set(int n, int e)
{
    u32 t = e >= 0 ? IC.e[e].tpl : tv_blank;
    if (e < 0 && !t) return;
    if (tv_we[n] != e + 1) tv_icon(tv_wimg[n], t);
    tv_we[n] = e + 1;
}
static void tv_slot_show(int n, int e)
{
    struct sc_img *x = &SC.img[n];
    tv_slot_set(n, e);
    IC.e[e].used = tv_stamp;
    tv_move(tv_wimg[n], x->x, x->y, x->w, x->h);
    SETVIS(tv_wimg[n], 0);
    tv_ps[n] = PS_SHOWN; tv_keep[n] = 0;
}
static void tv_slot_hide(int n) { SETVIS(tv_wimg[n], 2); tv_slot_set(n, -1); tv_keep[n] = 0; }
static void tv_cache_stats(void) { H.tv_cache_n = IC.n; H.tv_cache_kb = IC.bytes >> 10; }
static void tv_cache_room(u32 bytes)             // the least recently used templates no widget holds freed, until a
{                                                // new one of that size fits (or none may go)
    int v;
    while ((v = ic_victim(&IC, tv_we, bytes)) >= 0) TPL_FREE(ic_drop(&IC, v));
    tv_cache_stats();
}
static void tv_cache_trim(void)                  // the page put away: only the templates its widgets hold stay (as
{                                                // before the cache: the last scene's images)
    for (int i = 0; i < IC_N; i++) if (IC.e[i].tpl && !ic_held(i, tv_we)) TPL_FREE(ic_drop(&IC, i));
    tv_cache_stats();
}
static void tv_probe_flush(void)                 // the probes' answers so far, and WGL's canvases, into probe.txt
{
    char p[96];
    u32 n = tv_pn;
    // WGL's canvases (_new_canvas 0x6b79a0: the list at 0x12b152c, next +0x1c; width +0x24, height +0x28, colour mode
    // +0x2c, 0xc ARGB8888 as the media centre's resume sets it, 0x95ee10): what the page is drawn on
    u32 cv = *(volatile u32 *)0x012b152c;
    for (int k = 0; k < 4 && cv; k++, cv = *(volatile u32 *)(cv + 0x1c)) {
        tv_pput("canvas "); tv_pnum(*(volatile u32 *)(cv + 0x2c)); tv_pput(" ");
        tv_pnum(*(volatile u32 *)(cv + 0x24)); tv_pput(" "); tv_pnum(*(volatile u32 *)(cv + 0x28)); tv_pput("\n");
    }
    if (!pjoin(p, sizeof(p), H.run, "probe.txt")) { i32 fd = sys_open(p, O_WRCT, 0644); if (fd >= 0) { sys_write(fd, tv_pbuf, tv_pn); sys_close(fd); } }
    tv_pn = n;                                   // the canvases are written again after the next decoded probe slot
}
// One batch of the new images (the tick, Setup's thread): in pend_next's order, from the cache when another slot has
// just been given the same picture, a file not there yet left waiting (PS_WAIT), within TV_BATCH_MS; 1 if a slot
// changed (the page is repainted then)
static int tv_decode_batch(void)
{
    u8 tried[TV_IMG] = { 0 };
    u32 t0 = now_ms(), pn = tv_pn;
    int done = 0, ch = 0, n;
    while ((n = pend_next(tv_ps, tv_keep, tried)) >= 0 && batch_more(done, now_ms() - t0)) {
        struct sc_img *x = &SC.img[n];
        struct ic_key k;
        char p[128];
        tried[n] = 1;
        ic_keyof(&k, x);
        int e = ic_find(&IC, &k);
        if (e >= 0) { tv_slot_show(n, e); H.tv_n_hits++; ch = 1; continue; }
        if (!tv_path(p, x->file) && sys_access(p, 0)) {
            tv_ps[n] = PS_WAIT;
            if (!tv_waited[n]) { tv_waited[n] = 1; H.tv_n_wait++; }
            continue;
        }
        tv_cache_room((u32)x->w * (u32)x->h * 4);
        u32 t = now_ms(), tpl = 0;
        i32 r = tv_decode(n, &tpl);
        t = now_ms() - t;
        H.tv_t_imgs += t;
        if (t > H.tv_t_max) H.tv_t_max = t;
        done = 1; ch = 1;
        if (!r && (e = ic_put(&IC, &k, tpl, (u32)x->w * (u32)x->h * 4, tv_stamp)) < 0) { TPL_FREE(tpl); r = tv_img_code((u32)n, 2, 0); }
        tv_cache_stats();
        if (r) { H.tv_img_err = r; tv_slot_hide(n); tv_ps[n] = PS_FAIL; continue; }
        H.tv_n_imgs++;
        tv_slot_show(n, e);
    }
    if (done) H.tv_batches++;
    if (tv_pn != pn) tv_probe_flush();
    return ch;
}
static void tv_clock(void)                       // the texts that show the clock, and the bars
{
    for (int i = 0; i < TV_TXT; i++) if (SC.txt[i].on && SC.txt[i].timed) {
        tv_text(tv_w16, TV_TEXT + 32, SC.txt[i].text, tv_el, tv_du);
        DO_CMD(tv_wtxt[i], CMD_SETTEXT, (u32)tv_w16, wlen(tv_w16));
    }
    for (int i = 0; i < TV_BOX; i++) if (SC.box[i].on && SC.box[i].bar) {
        struct sc_box *x = &SC.box[i];
        i32 w = bar_w(x->w, tv_el, tv_du);
        if (w > 0 && x->r && (tv_ab[i].w != (u32)w || tv_ab[i].h != (u32)x->h || tv_ab[i].col != x->col || tv_ab[i].r != x->r)) {
            if (tv_ab[i].tpl) TPL_FREE(tv_ab[i].tpl);   // a rounded bar: its template at the bar's width now, both ends round
            tv_ab[i].tpl = tv_shape((u32)w, (u32)x->h, x->col, 0, (i32)x->r, 0);
            tv_ab[i].w = (u32)w; tv_ab[i].h = (u32)x->h; tv_ab[i].col = x->col; tv_ab[i].r = x->r;
            tv_icon(tv_wbox[i], tv_ab[i].tpl);
        }
        if (w > 0 && tv_ab[i].tpl) { tv_move(tv_wbox[i], x->x, x->y, w, x->h); SETVIS(tv_wbox[i], 0); }
        else SETVIS(tv_wbox[i], 2);
    }
}
// ---- the spectrum test (patch 1.5.10; flag file spectrum-test.on, OMUSIC's page only) ------------------------------
// The scene's "spectrum <x> <y> <w> <h> <bars> <colour>" (scene.md) draws n bars with a peak cap each, FAKE levels
// (omcore.h spec_fake), at the tick's TV_FAST_MS (25 a second). Each bar and cap is an icon widget whose template is
// one solid colour of the bar's full size (the caps: SP_PK px high), drawn from its top left and cut to the icon's size
// (0x645a4c), so a frame only moves / resizes the icons (c_wgl_move, no repaint; c_wgl_set_visibility for empty ones)
// and repaints the box alone, synchronously in our thread (c_wgl_repaint(tv_frame, box, 1): _paint_canvas 0x6b843c
// composes the widgets under the box off screen, then one hardware copy of it to the front surface, map 02 §2). No
// new firmware place. The 2 x SP_MAX icons are made at the first spectrum (lazily: without the flag nothing is made)
// and put over the boxes, under the focus fill and the texts (c_wgl_insert after box 15). Timed in the header (+544).
// (1.5.21) The pool is SP_ICONS bar icons and SP_ICONS peak icons (omcore.h sp_tpl_of): the upper set [0, SP_MAX) made
// at the first spectrum, the lower set [SP_MAX, SP_ICONS) at the first style 1 or 3 (style 3's lower half, style 1's
// tracks: before 1.5.21 icons 24 + i and 24 track icons of their own)
static u32 sp_flag;                              // the flag file, read at each open of OMUSIC's page
static u32 sp_w[SP_ICONS], sp_pw[SP_ICONS], sp_made, sp_last;
static struct sptpls SPT;                        // (1.5.20) bars, peaks, track or lower bars, lower peaks (omcore.h sp_swap)
// (1.5.21) the lower set made (style 1's tracks / style 3's lower half), the style the icons are stacked for (0xff
// none yet)
static u32 sp_lmade, sp_z = 0xff;
static i32 sp_hs[SP_MAX], sp_ps[SP_MAX];         // what each bar / cap shows now (px), -1 unknown
static struct sc_spec sp_cur;                    // the box the templates and the levels were made for
static struct spgeom sp_g;
static struct spdyn SPD;
static i32 sp_tgt[SP_MAX];
// The real levels' socket (1.5.13; omcore.h sp_parse / sp_accept / sp_idle / sp_targets): UDP port SP_PORT, made
// non-blocking and close-on-exec (the player forks shells: a child must not keep the port) by raw syscalls, opened
// when the spectrum box shows (sp_apply), drained every tick, closed with the page (tv_close) or the box. With the
// flag file spectrum-fake.on the fake pattern instead, no socket.
static u32 sp_fake;                              // spectrum-fake.on, read at each open of the page
static u32 sh_on;                                // the saver hold (1.5.15): not saver-hold.off, read at each open
static i32 sp_fd = -1;
static struct sprx SPR;
static struct spframe SPF;
static u8 sp_buf[64] __attribute__((aligned(4)));
static void sp_close(void) { if (sp_fd >= 0) { sys_close(sp_fd); sp_fd = -1; H.sp_sock = 0; } }
static void sp_open(void)
{
    if (sp_fd >= 0 || sp_fake) return;
    i32 fd = (i32)sc3(SYS_SOCKET, 2, 2, 0);      // AF_INET, SOCK_DGRAM
    if (fd < 0) { H.sp_sock = fd; return; }
    u32 sa[4] = { 2u | (u32)(SP_PORT >> 8 | (SP_PORT & 0xff) << 8) << 16, 0, 0, 0 };   // family 2, port (big-endian), any
    i32 r = (i32)sc3(SYS_FCNTL, (u32)fd, 2, 1);  // F_SETFD FD_CLOEXEC
    if (r >= 0) r = (i32)sc3(SYS_FCNTL, (u32)fd, 4, 0x800);   // F_SETFL O_NONBLOCK
    if (r >= 0) r = (i32)sc3(SYS_BIND, (u32)fd, (u32)sa, 16);
    if (r < 0) { sys_close(fd); H.sp_sock = r - 1000; return; }   // -1000 - errno: fcntl / bind (-1098 port in use)
    sp_fd = fd; H.sp_sock = 1; SPR.have = 0;
}
static void sp_drain(u32 now)                    // every datagram waiting: the newest valid one kept in SPF
{
    struct spframe f;
    for (int k = 0; k < 32 && sp_fd >= 0; k++) {
        i32 r = sys_read(sp_fd, sp_buf, sizeof(sp_buf));
        if (r < 0) break;                        // -EAGAIN: nothing more
        if (sp_parse(sp_buf, r, &f)) { H.sp_bad++; continue; }
        if (!sp_accept(&SPR, f.seq, now)) continue;
        SPF = f; H.sp_rx++; H.sp_flags = f.flags | f.n << 8;
    }
    H.sp_lost = SPR.lost; H.sp_old = SPR.old;
}
static int sp_on(void) { return tv_om() && sp_flag && H.sp_state == 2 && SC.spec.on; }
static void sp_hide(void)
{
    for (int i = 0; i < SP_MAX && sp_made; i++) { SETVIS(sp_w[i], 2); SETVIS(sp_pw[i], 2); sp_hs[i] = sp_ps[i] = -1; }
    for (int i = SP_MAX; i < SP_ICONS && sp_lmade; i++) { SETVIS(sp_w[i], 2); SETVIS(sp_pw[i], 2); }
    sp_cur.on = 0;                               // (1.5.16) shown again: made again (the tracks placed)
}
// the spectrum's templates (1.5.16): made and freed through these, counted (+828: constant across style changes)
static u32 sp_tnew(u32 tpl) { if (tpl) H.sp_tpls++; return tpl; }
// Style 1 / 2: a template of the bar's width in the colour with every pitch-th row band of sgap px made transparent
// (rows r with r mod pitch >= seg: zero words, transparent whatever the surface's byte order). A bar's icon then shows
// it from its top left cut to k * pitch - sgap px: k segments, aligned on the box's bottom. Solid if it cannot be cut.
static u32 sp_stripes(u32 w, u32 h, u32 argb, i32 pitch, i32 seg)
{
    u32 tpl = tv_tpl(w, h, argb), surf = 0, info[16] = { 0 };
    if (tpl && !TPL_SURF(tpl, &surf) && surf && !SURF_LOCK(GL_CTX, surf, 0, 0, info)) {
        u8 *p = (u8 *)info[4];
        for (u32 y = 0, r = 0; p && y < h; y++, r = r + 1 == (u32)pitch ? 0 : r + 1)
            if (r >= (u32)seg) __aeabi_memclr(p + y * info[7], w * 4);
        SURF_UNLOCK(surf, 0);
    } else if (tpl) H.sp_err = -3;
    return tpl;
}
// the icons stacked for the style: 0 over the boxes (under the focus fill and texts), 1 / 2 just over image slot 0
// (the page's background: under every other image, box and text); within, from the bottom: tracks, bars, peaks
// ((1.5.21) each insert goes just over ref, so the last one is the lowest: the lower set's bars, style 1's tracks,
// end up under every upper bar, all bars under all peaks, as the separate tracks were)
static void sp_stack(u32 style)
{
    u32 st = style ? 1 : 0, ref = st ? tv_wimg[0] : tv_wbox[TV_BOX - 1], n = sp_lmade ? SP_ICONS : SP_MAX;
    if (sp_z == st) return;
    for (u32 i = 0; i < n; i++) WINSERT(sp_pw[i], ref, 0, 0);
    for (u32 i = 0; i < n; i++) WINSERT(sp_w[i], ref, 0, 0);
    sp_z = st;
}
static void sp_fail(i32 e) { H.sp_err = e; H.sp_state = 3; sp_hide(); }
static int sp_build(u32 lo)                      // our thread (tv_frame's client), once per set (1.5.21: lo the lower)
{
    static const int Z[4] = { 0, 0, 1, 1 };
    for (u32 i = lo ? SP_MAX : 0; i < (lo ? SP_ICONS : SP_MAX); i++) {
        if (CREATE(tv_frame, 0x3c4, 0x201, 1, Z, 0, 0xff, 2, 0, &sp_w[i]) || !sp_w[i]) return -1;
        SETVIS(sp_w[i], 2);
        WINSERT(sp_w[i], tv_wbox[TV_BOX - 1], 0, 0);   // just over the boxes (a new child is at the bottom, 01 §6)
        if (CREATE(tv_frame, 0x3c4, 0x201, 1, Z, 0, 0xff, 2, 0, &sp_pw[i]) || !sp_pw[i]) return -1;
        SETVIS(sp_pw[i], 2);
        WINSERT(sp_pw[i], tv_wbox[TV_BOX - 1], 0, 0);
        if (i < SP_MAX) sp_hs[i] = sp_ps[i] = -1;
        H.sp_widgets += 2;
    }
    if (lo) { sp_lmade = 1; sp_z = 0xff; }       // stacked again with them (sp_stack)
    else { sp_made = 1; sp_z = 0; }
    return 0;
}
static u32 sp_capcol(u32 c)                      // the caps: the bars' colour halfway to white, opaque
{
    u32 r = (c >> 16 & 0xff) + 0xff, g = (c >> 8 & 0xff) + 0xff, b = (c & 0xff) + 0xff;
    return 0xff000000u | (r >> 1) << 16 | (g >> 1) << 8 | (b >> 1);
}
static void sp_tdrop(u32 tpl) { TPL_FREE(tpl); }
// (1.5.20) the templates for a line: bars (striped in styles 1..3), peaks (a 4 px line in 1..3), style 1's track or
// style 3's lower bars (dimmer), style 3's lower peaks; made new each time (a new colour: per track), sp_swap'ed in
static void sp_tmake(const struct sc_spec *x, struct sptpls *t)
{
    u32 bw = (u32)sp_g.bw, a = x->col >> 24, pa = a + (a >> 1) > 255 ? 255 : a + (a >> 1);
    u32 pc = (sp_capcol(x->col) & 0xffffff) | pa << 24;
    __aeabi_memclr(t, sizeof *t);
    if (!x->style) {
        t->t[0] = sp_tnew(tv_tpl(bw, (u32)sp_g.top, x->col));
        t->t[1] = sp_tnew(tv_tpl(bw, SP_PK, sp_capcol(x->col)));
        return;
    }
    t->t[0] = sp_tnew(sp_stripes(bw, (u32)sp_g.top, x->col, sp_g.pitch, sp_g.seg));
    t->t[1] = sp_tnew(tv_tpl(bw, (u32)sp_g.pkh, pc));
    if (x->style == 1) t->t[2] = sp_tnew(sp_stripes(bw, (u32)seg_bar_h(&sp_g, sp_g.rows), (x->col & 0xffffff) | (a >> 2) << 24,
                                                    sp_g.pitch, sp_g.seg));
    if (x->style == 3) {
        t->t[2] = sp_tnew(sp_stripes(bw, (u32)sp_g.top, sp_dim(x->col, 17), sp_g.pitch, sp_g.seg));
        t->t[3] = sp_tnew(tv_tpl(bw, (u32)sp_g.pkh, sp_dim(pc, 20)));
    }
}
static void sp_icons(u32 style)                  // every icon made on its template (omcore.h sp_tpl_of; 1.5.21)
{
    for (u32 i = 0; i < (sp_lmade ? SP_ICONS : SP_MAX); i++) {
        tv_icon(sp_w[i], SPT.t[sp_tpl_of(style, i, 0)]); tv_icon(sp_pw[i], SPT.t[sp_tpl_of(style, i, 1)]);
    }
}
static void sp_apply(void)                       // a new scene (tv_apply): the box, templates, levels again if it changed
{
    struct sc_spec *x = &SC.spec;
    if (!tv_om() || !sp_flag || H.sp_state == 3) return;
    if (!x->on) { sp_hide(); sp_close(); return; }
    if (!sp_made && sp_build(0)) { sp_fail(-1); return; }
    sp_open();                                   // the real levels' socket (not with spectrum-fake.on)
    int ch = SPT.t[0] ? sp_change(&sp_cur, x) : SPC_GEOM;
    if (ch == SPC_SAME) { H.sp_state = 2; return; }
    struct sptpls nt;
    if (ch == SPC_COLOUR) {                      // (1.5.20) a new track's colour: new templates, the bars where they are
        sp_tmake(x, &nt);
        if (sp_swap(&SPT, &nt, sp_need_tpls(x->style), (u32 *)&H.sp_tpls, sp_tdrop)) { H.sp_err = -4; return; }   // kept
        sp_icons(x->style);
        sp_cur.col = x->col; H.sp_recolours++;
        return;                                  // (the page's full repaint follows in this tick)
    }
    if (sp_need_widgets(x->style, sp_lmade) && sp_build(1)) { sp_fail(-1); return; }
    spec_geom(x, &sp_g);
    sp_tmake(x, &nt);
    if (sp_swap(&SPT, &nt, sp_need_tpls(x->style), (u32 *)&H.sp_tpls, sp_tdrop)) { sp_fail(-2); return; }
    sp_icons(x->style);
    sp_hide();
    sp_stack(x->style);
    if (x->style == 1)                           // the tracks (lower bar icons, 1.5.21): static, the box's full rows
        for (u32 i = 0; i < x->n; i++) {
            i32 th = seg_bar_h(&sp_g, sp_g.rows);
            tv_move(sp_w[SP_MAX + i], sp_g.x0 + (i32)i * sp_g.slot, x->y + x->h - th, sp_g.bw, th);
            SETVIS(sp_w[SP_MAX + i], 0);
        }
    spec_reset_style(&SPD, x->n, sp_g.top, x->style);
    if (sp_cur.on && sp_cur.style != x->style) H.sp_rebuilds++;
    sp_cur = *x; sp_last = now_ms();
    H.sp_style = x->style; H.sp_bars = x->n;
    H.sp_seg = (u32)sp_g.pitch | (u32)sp_g.sgap << 8 | (u32)sp_g.rows << 16;   // (1.5.22)
    H.sp_state = 2;
}
static void sp_frame(int paint)                  // every tick while on: the levels stepped, the icons moved; paint: the
{                                                // box repainted now (0: the page's own repaint follows in this tick)
    if (!sp_on()) return;
    u32 t = now_ms(), dt = t - sp_last, n = SC.spec.n;
    sp_last = t;
    if (H.sp_frames) { if (dt > H.sp_dt_max) H.sp_dt_max = dt; if (dt > 2 * TV_FAST_MS) H.sp_late++; }
    if (sp_fake) for (u32 i = 0; i < n; i++) sp_tgt[i] = spec_fake(t, i, n, sp_g.top);
    else {                                       // the real levels (1.5.13): the newest datagram, or idle
        sp_drain(t);
        sp_targets(SPF.lv, SPF.n, n, sp_g.top, sp_tgt, sp_idle(&SPR, SPF.flags, t));
        H.sp_age = SPR.have ? t - SPR.at : 0xffffffffu;
    }
    spec_step(&SPD, sp_tgt, dt);
    i32 st0 = SC.spec.style;
    // (1.5.20) y1: the bars' base (style 3: the upper half's; its lower half the mirror around sp_g.mid, icons
    // [SP_MAX + i]); ry0 / ry1: the rows that changed above that base (mirrored too in style 3)
    i32 y1 = st0 ? sp_g.base : SC.spec.y + SC.spec.h, moved = 0, mx0 = 1920, mx1 = 0, ry0 = y1, ry1 = SC.spec.y, st = st0;
    i32 mid = sp_g.mid, mir = st == 3;
    u32 mv = 0;                                  // (1.5.21) widget calls (c_wgl_move / set_visibility) of this frame
    for (u32 i = 0; i < n; i++) {
        i32 h = SPD.lvl[i] >> 8, p = SPD.pk[i] >> 8, x = sp_g.x0 + (i32)i * sp_g.slot, m = 0;
        if (st) { h = seg_rows(&sp_g, h); p = seg_peak_shown(h, seg_rows(&sp_g, p)); }   // in segments; a peak above it
        if (h != sp_hs[i]) {
            mv += (u32)(1 + mir) * (h > 0 && sp_hs[i] <= 0 ? 2 : 1);
            i32 bt = sp_bar_top(&sp_g, st, y1, h);
            sp_acc(&ry0, &ry1, sp_bar_top(&sp_g, st, y1, sp_hs[i]), bt);   // (1.5.19) the band that changed
            if (h > 0) {
                tv_move(sp_w[i], x, bt, sp_g.bw, y1 - bt);
                if (mir) tv_move(sp_w[SP_MAX + i], x, 2 * mid - y1, sp_g.bw, y1 - bt);
                if (sp_hs[i] <= 0) { SETVIS(sp_w[i], 0); if (mir) SETVIS(sp_w[SP_MAX + i], 0); }
            } else { SETVIS(sp_w[i], 2); if (mir) SETVIS(sp_w[SP_MAX + i], 2); }
            sp_hs[i] = h; m = 1;
        }
        if (p != sp_ps[i]) {
            mv += (u32)(1 + mir) * (p > 0 && sp_ps[i] <= 0 ? 2 : 1);
            i32 a, b, c, d;
            sp_cap_rows(&sp_g, st, y1, sp_ps[i], &a, &b); sp_cap_rows(&sp_g, st, y1, p, &c, &d);
            sp_acc(&ry0, &ry1, a, b); sp_acc(&ry0, &ry1, c, d);
            if (p > 0) {
                tv_move(sp_pw[i], x, c, sp_g.bw, d - c);
                if (mir) { i32 e, f; sp_mirror(mid, c, d, &e, &f); tv_move(sp_pw[SP_MAX + i], x, e, sp_g.bw, f - e); }
                if (sp_ps[i] <= 0) { SETVIS(sp_pw[i], 0); if (mir) SETVIS(sp_pw[SP_MAX + i], 0); }
            } else { SETVIS(sp_pw[i], 2); if (mir) SETVIS(sp_pw[SP_MAX + i], 2); }
            sp_ps[i] = p; m = 1;
        }
        if (m) { moved = 1; if (x < mx0) mx0 = x; if (x + sp_g.bw > mx1) mx1 = x + sp_g.bw; }
    }
    // (1.5.16) only the bars that moved: from the first to the last of them; (1.5.19) only the rows that changed;
    // (1.5.20) style 3: those rows and their mirror, two repaints (not the unchanged rows between them)
    if (ry0 < SC.spec.y) ry0 = SC.spec.y;
    if (ry1 > y1) ry1 = y1;
    if (paint && moved && ry1 > ry0) {
        int r[4] = { mx0, ry0, mx1, ry1 };
        REPAINT(tv_frame, (u32)r, 1);
        H.sp_px += (u32)((mx1 - mx0) * (ry1 - ry0)) >> 10;
        if (mir) { sp_mirror(mid, ry0, ry1, &r[1], &r[3]); REPAINT(tv_frame, (u32)r, 1); H.sp_px += (u32)((mx1 - mx0) * (ry1 - ry0)) >> 10; }
    }
    else if (paint) { H.sp_still++; return; }    // nothing moved (idle, bars down): no repaint, not a frame
    u32 ms = now_ms() - t;
    H.sp_frames++; H.sp_ms_sum += ms; H.sp_moves += mv;
    if (ms > H.sp_ms_max) H.sp_ms_max = ms;
}
// A new scene: every slot as it says, at once. Image slots: unchanged ones stay as they are (shown, still to decode,
// or failed); a picture in the cache is shown; any other one is left to decode (tv_decode_batch, from the next tick
// on), its slot hidden meanwhile (or keeping its previous picture: img_keep)
static void tv_apply(void)
{
    u32 t = now_ms();
    tv_pn = 0; tv_stamp++;
    if (!tv_blank) tv_blank = tv_tpl(16, 16, 0);
    H.tv_n_imgs = H.tv_t_imgs = H.tv_t_max = H.tv_t_done = H.tv_n_hits = H.tv_n_wait = H.tv_batches = 0;
    for (int i = 0; i < TV_IMG; i++) {
        struct sc_img *x = &SC.img[i], *b = &tv_ak[i];
        struct ic_key k, kb;
        if (!x->on) { tv_slot_hide(i); tv_ps[i] = PS_NONE; b->on = 0; continue; }
        ic_keyof(&k, x); ic_keyof(&kb, b);
        if (b->on && tv_ps[i] != PS_NONE && ic_same(&k, &kb)) {           // the same picture as before
            if (tv_ps[i] == PS_SHOWN && tv_we[i] > 0) tv_slot_show(i, tv_we[i] - 1);   // (moved, if the scene moved it)
            else if (tv_ps[i] == PS_SHOWN) tv_ps[i] = PS_PEND;
            else if (tv_keep[i] && (x->x != b->x || x->y != b->y)) tv_slot_hide(i);
            if (tv_ps[i] == PS_WAIT) tv_ps[i] = PS_PEND;
            tv_waited[i] = 0;
            *b = *x;
            continue;
        }
        int e = ic_find(&IC, &k);
        if (e >= 0) { tv_slot_show(i, e); H.tv_n_hits++; }
        else {
            int held = (tv_ps[i] == PS_SHOWN || tv_keep[i]) && tv_we[i];
            tv_keep[i] = (u8)(b->on && img_keep(x, b, held));
            if (!tv_keep[i]) tv_slot_hide(i);
            tv_ps[i] = PS_PEND;
        }
        tv_waited[i] = 0;
        *b = *x;
    }
    for (int i = 0; i < TV_BOX; i++) {
        struct sc_box *x = &SC.box[i];
        if (!x->on) { SETVIS(tv_wbox[i], 2); continue; }
        if (x->bar && x->r) { SETVIS(tv_wbox[i], 2); continue; }   // a rounded bar: made at its width by tv_clock
        if (!tv_ab[i].tpl || tv_ab[i].w != (u32)x->w || tv_ab[i].h != (u32)x->h || tv_ab[i].col != x->col || tv_ab[i].r != x->r) {
            if (tv_ab[i].tpl) TPL_FREE(tv_ab[i].tpl);
            tv_ab[i].tpl = x->r ? tv_shape((u32)x->w, (u32)x->h, x->col, 0, (i32)x->r, 0) : tv_tpl((u32)x->w, (u32)x->h, x->col);
            tv_ab[i].w = (u32)x->w; tv_ab[i].h = (u32)x->h; tv_ab[i].col = x->col; tv_ab[i].r = x->r;
            tv_icon(tv_wbox[i], tv_ab[i].tpl);
        }
        tv_move(tv_wbox[i], x->x, x->y, x->w, x->h);
        SETVIS(tv_wbox[i], tv_ab[i].tpl && !x->bar ? 0 : 2);
    }
    sp_apply();                                  // the spectrum test (only with its flag file, in OMUSIC)
    for (int i = 0; i < TV_TXT; i++) {
        struct sc_txt *x = &SC.txt[i];
        u32 w = tv_wtxt[i];
        if (!x->on) { SETVIS(w, 2); continue; }
        if (tv_at[i].font != x->font) { tv_font(w, x->font); tv_at[i].font = x->font; }
        if (tv_at[i].col != x->col || tv_at[i].font == 0xff) { tv_colour(w, x->col); tv_at[i].col = x->col; }
        if (tv_at[i].align != (u32)x->align + 1) {
            DO_CMD(w, CMD_ALIGN, x->align == 1 ? 0x22 : x->align == 2 ? 0x42 : 0x12, 0);
            DO_CMD(w, CMD_NOTE, 0, 0);
            tv_at[i].align = (u32)x->align + 1;
        }
        tv_move(w, x->x, x->y, x->w, x->h);
        tv_text(tv_w16, TV_TEXT + 32, x->text, SC.el, SC.du);
        DO_CMD(w, CMD_SETTEXT, (u32)tv_w16, wlen(tv_w16));
        SETVIS(w, 0);
    }
    tv_cur = -1;                                 // the focused item stays focused if the new scene has it
    for (u32 k = 0; tv_focus[0] && k < SC.nitems; k++) if (!scmp(SC.item[k].name, tv_focus)) tv_cur = (int)k;
    if (tv_cur < 0) tv_cur = item_find(&SC, SC.focus);
    tv_hl();
    H.tv_scenes++;
    if (tv_om()) H.om_scenes++;
    H.tv_t_apply = now_ms() - t;
}
static int tv_read(void)                         // the scene file into SC; 1 if its seq changed
{
    char p[96];
    u32 t = now_ms();
    if (pjoin(p, sizeof(p), H.run, "tv/scene.txt")) return 0;
    readfile(p, tvbuf, sizeof(tvbuf));
    if (!scene_src_ok(tvbuf, H.tv_src)) return 0;   // the other source's (the helper not switched yet): not ours
    parse_scene(tvbuf, &SC);
    if (!scmp(SC.seq, tv_seq) && SC.seq[0]) return 0;
    for (u32 k = 0; k < sizeof(tv_seq); k++) tv_seq[k] = SC.seq[k];
    tv_t0 = t; H.tv_t_read = now_ms() - t;
    return 1;
}
static u32 tv_age;                               // seconds since the scene in SC came (the server sends a scene again
                                                 // only when something else changed: its "time" stays what it was then)
static void tv_sync(int force)                  // the clock from the scene: at once, or when it is 2 s off
{
    u32 want = SC.el + (SC.play ? tv_age : 0);   // where the scene's clock is now (seen on the TV: compared with the
    if (SC.du && want > SC.du) want = SC.du;     // scene's own, the clock went back to it every 2 s)
    i32 d = (i32)want - (i32)tv_el;
    if (force || d > 2 || d < -2 || SC.play != tv_play || SC.du != tv_du) { tv_el = want; tv_du = SC.du; tv_play = SC.play; }
}
static char tv_exit_last[24], tv_setup_last[24]; // the server's last "exit" / "setup" tokens seen
static int tv_tokens(void);
static u32 tv_sec_at, tv_rd_at;                  // when the page's last second was counted, scene.txt last read
static void tv_rate(int fast)                    // the tick's period: TV_FAST_MS while images wait to be decoded
{
    if ((u32)fast == tv_fast) return;
    tv_fast = (u32)fast;
    if (tvt_on()) { tvt_stop(); tvt_start(); }
}
static void tv_paint(u32 h, int first)           // the page repainted; first: a new scene's first repaint (timed)
{
    u32 t = now_ms();
    REPAINT(h, 0, 0);
    if (first) H.tv_t_paint = now_ms() - t;
    if (!H.tv_t_done && !pend_any(tv_ps, PS_PEND) && !pend_any(tv_ps, PS_WAIT)) { t = now_ms() - tv_t0; H.tv_t_done = t ? t : 1; }
}
// Setup's thread, 4 times a second while the page is shown (every TV_FAST_MS while new images are decoded; scene.txt
// then read every TV_READ_MS). The page's seconds come from the kernel's clock. A new scene is applied and repainted
// in its tick; its new images are decoded from the next tick on, one batch per tick, repainted after each batch: the
// keys that came meanwhile are handled between two ticks (their messages are before the next tick's in Setup's queue).
// The spectrum test's tick phases (1.5.10 on the TV: ~1.2 late frames a second, max 138 ms; 1.5.11 measures where
// the time goes): sp_ph(k) gives phase k the ms since the last mark. Only while the flag file is there.
enum { SPP_SPEC, SPP_CLOCK, SPP_CPAINT, SPP_READ, SPP_APPLY, SPP_DECODE, SPP_FULL, SPP_OTHER };
#define SP_SLOW_MS 60
#define SP_WAIT_MS 100
static u32 sp_pm[8], sp_mark, sp_open_at, sp_prev_at, sp_prev_ms;
static void sp_ph(int k) { if (sp_flag) { u32 t = now_ms(); sp_pm[k] += t - sp_mark; sp_mark = t; } }
static void sp_rec(u32 at, u32 bits, u32 ms)
{
    volatile u32 *e = H.sp_ring[H.sp_ri & 15];
    e[0] = at - sp_open_at; e[1] = bits << 16 | (ms > 0xffff ? 0xffff : ms);
    H.sp_ri++;
}
// The clock's texts and bars repainted alone, synchronously (1.5.11, spectrum test only): before, the clock's second
// repainted the whole page (REPAINT(tv_frame, 0, 0): wm_thread composes 1920 x 1080 with every widget), and the
// spectrum's synchronous repaint of the next ticks waited for it on the canvas semaphore
static void tv_clock_paint(void)
{
    for (int i = 0; i < TV_TXT + TV_BOX; i++) {
        i32 x, y, w, h;
        if (i < TV_TXT) { struct sc_txt *t = &SC.txt[i]; if (!t->on || !t->timed) continue; x = t->x; y = t->y; w = t->w; h = t->h; }
        else { struct sc_box *b = &SC.box[i - TV_TXT]; if (!b->on || !b->bar) continue; x = b->x; y = b->y; w = b->w; h = b->h; }
        int r[4];
        if (rect_clip(r, x, y, w, h)) REPAINT(tv_frame, (u32)r, 1);
    }
}
static void sh_tick(int page_on);                // the saver held off while playing (1.5.15; below)
static void tv_tick2(void)
{
    u32 now = now_ms();
    int sec = now - tv_sec_at >= 1000, ch = 0, rd = !tv_fast || now - tv_rd_at >= TV_READ_MS;
    if (sec) {
        tv_sec_at = now - tv_sec_at >= 3000 ? now : tv_sec_at + 1000;
        if (++tv_alive >= 10) { tv_alive = 0; tv_req_on(); }
        if (tv_play && (!tv_du || tv_el < tv_du)) { tv_el++; ch = 1; }
        tv_age++;
        if (tv_om()) sh_tick(1);
    }
    if (rd) {                                    // images whose file was not there: looked for again
        tv_rd_at = now;
        for (int n = 0; n < TV_IMG; n++) if (tv_ps[n] == PS_WAIT) tv_ps[n] = PS_PEND;
    }
    sp_ph(SPP_OTHER);
    int nw = rd ? tv_read() : 0;
    if (rd) sp_ph(SPP_READ);
    if (nw) {
        tv_age = 0; tv_apply(); tv_sync(1);
        if (tv_tokens()) return;
        sp_ph(SPP_APPLY);
        tv_clock(); sp_ph(SPP_CLOCK);
        sp_frame(0); sp_ph(SPP_SPEC);
        tv_paint(tv_frame, 1); sp_ph(SPP_FULL);  // on screen at once; its new images from the next tick on
        tv_rate(pend_any(tv_ps, PS_PEND) || sp_on());
        return;
    }
    if (sec) { u32 e = tv_el; tv_sync(0); ch |= e != tv_el; }
    sp_ph(SPP_OTHER);
    if (pend_any(tv_ps, PS_PEND) && tv_decode_batch()) ch |= 2;
    sp_ph(SPP_DECODE);
    tv_rate(pend_any(tv_ps, PS_PEND) || sp_on());   // the spectrum test: TV_FAST_MS while its bars show
    if (!ch) { sp_frame(1); sp_ph(SPP_SPEC); return; }   // (its box alone repainted)
    if (ch & 1) { tv_clock(); sp_ph(SPP_CLOCK); }
    if (ch == 1 && sp_on()) {                    // the spectrum test, the clock's second: its box and the clock's
        sp_frame(1); sp_ph(SPP_SPEC);            // rectangles repainted alone, not the page
        tv_clock_paint(); sp_ph(SPP_CPAINT);
        return;
    }
    sp_frame(0); sp_ph(SPP_SPEC);
    tv_paint(tv_frame, 0); sp_ph(SPP_FULL);
}
// Setup's thread, 4 times a second while the page is shown (every TV_FAST_MS while new images are decoded or the
// spectrum test's bars show; scene.txt then read every TV_READ_MS). With the spectrum test's flag file, each tick is
// timed by phase (header +572..).
static void tv_tick(void)
{
    if (!sp_flag) { tv_tick2(); return; }
    u32 t0 = now_ms();
    if (sp_prev_at && t0 - sp_prev_at > SP_WAIT_MS && sp_prev_ms <= SP_SLOW_MS && sp_on()) {
        H.sp_waits++; sp_rec(t0, 0x100, t0 - sp_prev_at);
    }
    for (int k = 0; k < 8; k++) sp_pm[k] = 0;
    sp_mark = t0;
    tv_tick2();
    u32 ms = now_ms() - t0;
    for (int k = 0; k < 8; k++) if (sp_pm[k] > H.sp_ph_max[k]) H.sp_ph_max[k] = sp_pm[k];
    if (ms > SP_SLOW_MS) { H.sp_slow++; sp_rec(t0, sp_bits(sp_pm), ms); }
    sp_prev_at = t0; sp_prev_ms = ms;
}
// The page's source (omcore.h SRC_*): tv_want_src, set by a tile's OK (Emby or OPPO Music) and by OPPO Music's own
// paths (Setup's "Now Playing", the server's reopen, the USB input's SETUP), is the one the next open shows; H.tv_src the
// one shown last. Another one than last time: the page starts blank (the last scene's widgets emptied, the image cache
// freed: another server may use the same file names), and only that source's scene.txt is applied (tv_read).
static void tv_req_on(void) { char a[12]; tv_on_arg(a, lang() == 2, H.tv_src); tv_req("on", a); }
static void tv_src_switch(void)
{
    if (tv_want_src == H.tv_src) return;
    H.tv_src = tv_want_src;
    scene_clear(&SC);                            // an empty scene: every slot, box and text hidden, no item
    tv_apply();
    tv_cache_trim();                             // no widget holds a template now: all freed
    tv_seq[0] = 0; tv_focus[0] = 0;
}
// host: the app whose thread calls (TVH_SETUP: Setup's, TVH_OMUSIC: OMUSIC's); -20 when the page is the other one's
static int tv_open(int from_tile, u32 host)
{
    if (H.tv_host && H.tv_host != host) return -20;
    if (tv_on) return 0;
    if (H.tv == 3) return H.tv_err;
    if (!H.tv) { H.tv_host = host; i32 r = tv_build(); if (r) { H.tv = 3; H.tv_err = r; return r; } H.tv = 1; }
    tv_prevfocus = 0;
    if (!tv_om()) GETFOCUS(&tv_prevfocus);
    tv_src_switch();
    tv_from = (u32)from_tile; tv_on = 1; tv_back = 0; tv_alive = 0; tv_seq[0] = 0; tv_downkey = 0;
    tv_req_on();
    fw_arm();                                    // back to the Emby page after a film (Emby source only; else disarmed)
    if (!tv_om()) SETVIS(GW(0x1c), 2);
    else if (oma_txt) SETVIS(oma_txt, 2);        // OMUSIC: its grey page's "OPPO Music" goes (its background stays under)
    WINSERT(tv_frame, 0, 2, 0);                  // on top of Setup's frames (they may be shown again under it)
    SETVIS(tv_frame, 0);
    SETFOCUS(tv_frame, 0);
    if (tv_om()) {                               // the spectrum test's flag file (3, failed, stays so until the restart)
        sp_flag = (u32)flag_is(H.dir, "spectrum-test.on");
        sp_fake = (u32)flag_is(H.dir, "spectrum-fake.on");   // 1.5.13: the fake pattern for look tests
        sh_on = !flag_is(H.dir, "saver-hold.off");          // 1.5.15: the saver held off while playing
        if (!H.sh_state || !sh_on) H.sh_state = sh_on ? 1 : 0;
        H.sp_src = !sp_flag ? 0 : sp_fake ? 2 : 1;
        if (H.sp_state != 3) H.sp_state = !sp_flag ? 0 : H.sp_state ? H.sp_state : 1;
    }
    if (!sp_flag) sp_hide();
    if (!sp_flag || sp_fake) sp_close();
    int nw = tv_read();
    if (nw) tv_apply();                          // its images from the cache at once, the others from the first tick on
    token_new(SC.exit, tv_exit_last, sizeof(tv_exit_last));      // the tokens the page opens with count as seen
    token_new(SC.setup, tv_setup_last, sizeof(tv_setup_last));
    tv_age = 0; tv_sync(1); tv_clock();
    tv_sec_at = tv_rd_at = sp_last = sp_open_at = now_ms();   // (sp_last: the spectrum's first frame after a pause is not late)
    sp_prev_at = 0;                              // (no wait counted across the pause)
    tv_paint(tv_root(), nw);
    tv_fast = (u32)(pend_any(tv_ps, PS_PEND) || sp_on());
    tvt_stop(); tvt_start();                     // 4 times a second while the page is on (faster while images wait)
    H.tv_opens++;
    return 0;
}
static void tv_close(int how)                    // 0 Setup was resumed (just hide; OMUSIC: paused), 1 RETURN
{
    if (!tv_on) return;
    tv_on = 0;
    tvt_stop();
    sp_close();                                  // the spectrum's socket (1.5.13), opened again with the page
    if (tv_om()) sh_tick(0);                     // the saver allowed again if we held it (1.5.15)
    tv_fast = 0; tv_cache_trim();
    if (how) tv_req("off", 0);                   // put away by another screen (the USB input's after a playback the
                                                 // page started): the helper keeps polling its last 30 s, so that it
                                                 // still reads the server's "reopen"
    if (tv_om()) {                               // OMUSIC: the frame stays as it is (OMUSIC's pause hides the whole root,
        if (how) { H.om_exits++; AMB_PAUSE(OMA_NAME); }   // its resume shows the page as left until it is opened
        return;                                  // again: no grey flash); RETURN: the AM pauses us (async) and resumes
    }                                            // what was under us (Home when the tile opened us)
    SETVIS(tv_frame, 2);
    SETVIS(GW(0x1c), 0);
    if (how && tv_from) AMB_PAUSE("SETUP");      // opened by the Home tile: back to the Home menu, as Setup's Exit
    else if (how && tv_prevfocus) SETFOCUS(tv_prevfocus, 0);
    REPAINT(GW(0x18), 0, 0);
}
// The server's "exit" and "setup" (scene.md), each once per new token while the page is open (the tokens of the scene
// it opens with count as seen: a scene keeps its last token). setup: the page goes, Setup stays with its own menu
// (OPPO's settings while on the USB input). exit: on the USB input, the page goes, Setup is paused (back to the
// input's screen) and that screen gets HOME, as the user's HOME would (leave the input, the Home menu): exit_input;
// elsewhere as RETURN.
static void exit_input(void);
static void tv_hide(void)                        // the page put away, Setup's frames back (Setup still resumed)
{
    tv_on = 0;
    tick_stop();
    tv_fast = 0; tv_cache_trim();
    tv_req("off", 0);
    SETVIS(tv_frame, 2);
    SETVIS(GW(0x1c), 0);
}
// OMUSIC: setup resumes Setup over OMUSIC (OMUSIC paused under it: leaving Setup resumes OMUSIC, which opens the page
// again); exit pauses OMUSIC (what was under it comes back) and, on the USB input, gives that screen HOME as above.
static int tv_tokens(void)                       // 1 if the page was put away
{
    if (token_new(SC.setup, tv_setup_last, sizeof(tv_setup_last))) {
        if (tv_om()) {                           // OMUSIC's pause hides the page when the AM gets to it
            H.tv_setups++; H.om_setups++;
            if (AMB_RESUME("SETUP") < 0) H.om_err = -20;
            return 0;
        }
        tv_hide();
        if (tv_prevfocus) SETFOCUS(tv_prevfocus, 0);
        REPAINT(GW(0x18), 0, 0);
        tv_back = hook_resume() == 0;            // only with our resume hook in (it clears tv_back): Setup left by
                                                 // HOME, the SETUP key or its Exit row (paused, no hook of ours) and
                                                 // resumed later starts without it
        H.tv_setups++;
        return 1;
    }
    if (token_new(SC.exit, tv_exit_last, sizeof(tv_exit_last))) {
        H.tv_exits++;
        if (tv_om()) { u32 usb = AV_SOURCE == IN_USB; tv_close(1); if (usb) exit_input(); return 1; }
        if (AV_SOURCE != IN_USB) { tv_close(1); return 1; }
        tv_hide();
        REPAINT(GW(0x18), 0, 0);
        AMB_PAUSE("SETUP");
        exit_input();
        return 1;
    }
    return 0;
}
static const char *const KEYN[4] = { "left", "right", "up", "down" };
static void tv_key2(const char *k)               // "tv key <k> <focused item>"
{
    char b[48];
    u32 n = 0;
    for (; *k && n < 16; ) b[n++] = *k++;
    if (tv_cur >= 0 && (u32)tv_cur < SC.nitems) { b[n++] = ' '; for (const char *p = SC.item[tv_cur].name; *p && n < 47; ) b[n++] = *p++; }
    b[n] = 0;
    tv_req("key", b);
}
static void tv_key(u32 key, const char *word)    // a key the page takes (tv_keyword), down or repeated
{
    H.tv_keys++;
    if (key == KEY_RETURN) { if (SC.ret_server) tv_req("key", "back"); else tv_close(1); return; }   // RETURN
    if (key >= 0x3f000 && key <= 0x3f003) {
        int d = (int)(key - 0x3f000), n = item_next(&SC, tv_cur, d);
        if (n >= 0) { tv_cur = n; tv_hl(); REPAINT(tv_frame, 0, 0); tv_key2("focus"); }
        else tv_key2(KEYN[d]);
        return;
    }
    if (key == KEY_OK) tv_key2(word);
    else tv_req("key", word);
}
// Setup's thread, from om_msg, for every message under 0x10000. Every key comes to Setup as its private message
// (type 0) { 0, 0x103 down / 0x104 up / 0x105 repeat, key, - }, posted by Setup's WGL callback (0x823d40, registered
// at 0x823a2c); Setup's handler (0x824186 / 0x8241d6) runs its own key layer first (UP / DOWN 0x3f260 / 0x3f880,
// OK / RIGHT 0x3ffc8, LEFT 0x4026c: its own, hidden, lists move) and only then hands the key to the focused widget
// (c_wgl_dispatch_event 0x82439e / 0x82459e), or keeps it. While the page is on, its keys are taken here, before
// Setup: 1 = taken (Setup does not see it), 0 = Setup's as before (other keys, or the page is off). The up of a key
// taken down is taken too (RETURN's up after the page closed it). While the page is off after the server's "setup"
// (tv_back), RETURN at Setup's top level (setup_back: the category list focused) opens the page again, as the tile or
// "Now Playing" did (tv_from kept: the page's own RETURN / "exit" behave as before) and is taken, up included; inside
// Setup's sub-levels, or if the page cannot open, Setup's own RETURN as before.
// The page's key handling, whichever thread hosts it (omcore.h tv_keyact): 1 taken.
static int tv_takekey(u32 msg, u32 k)
{
    int a = tv_keyact(msg, k, tv_on != 0, &tv_downkey);
    if (a == TK_KEY) tv_key(k, tv_keyword(k));
    return a != TK_NO;
}
// (OMUSIC's page: its keys come to OMUSIC, omapp.h; none of Setup's are taken here then.)
int om_key(u32 type, const u32 *m)
{
    if (type >= 0x10000 || !m || m[0] != 0 || m[1] < WGL_KEY_A || m[1] > WGL_KEY_B) return 0;
    if (tv_om()) return 0;
    u32 k = m[2];
    if (m[1] == WGL_KEY_UP && k == tv_downkey && k) { tv_downkey = 0; return 1; }
    if (!tv_on && tv_back && k == KEY_RETURN && m[1] == WGL_KEY_A) {
        u32 f = 0;
        GETFOCUS(&f);
        if (setup_back(tv_back, m[1], k, f, GW(0x2c)) && setup_on_top() && tv_open((int)tv_from, TVH_SETUP) == 0 && tv_on) {
            tv_downkey = k;
            H.tv_backs++;
            return 1;
        }
    }
    return tv_takekey(m[1], k);                  // a held arrow moves on (its repeats)
}
int om_tvproc(u32 h, u32 msg, u32 key, u32 p2)  // the page's frame: no keys here (om_key), the rest WGL's default
{
    if (msg == WGL_KEY_A || msg == WGL_KEY_B || msg == WGL_KEY_UP) return 0;
    return DEFPROC(h, msg, key, p2);
}

// ---- descriptors and callbacks --------------------------------------------------------------------------------------
static void build(void)
{
    texts();
    for (int i = 0; i < NOPT; i++) {
        struct desc *d = &odesc[i];
        for (u32 v = 0; v < nvals(i); v++) {
            ocol[i][v][1] = RADIO;               // shown only on the marked entry (toggles)
            oitem[i][v].cols = ocol[i][v];
        }
        d->id = ID_OPT0 + (u32)i; d->style = 0x00208002; d->ctype = CT_OPT;
        d->h = 0x48; d->w = 0x1c2; d->dist = 6; d->count = (u16)nvals(i); d->items = oitem[i];
        d->ncols = 5; d->cols = OPT_COLS; d->r28 = 1; d->per_page = 7; d->r2c = 0x01000203;
        pcol[i][3] = BULLET;
        PIDX[i] = -1;
    }
    NP = page_rows(S.srv[0] != 0, C.music, IS205, MAP);
    for (u32 k = 0; k < NP; k++) { pitem[k].cols = pcol[MAP[k]]; pitem[k].sub = &odesc[MAP[k]]; PIDX[MAP[k]] = (int)k; }
    pdesc.id = ID_PAGE; pdesc.style = 0x10208002; pdesc.ctype = CT_PAGE;
    pdesc.h = 0x48; pdesc.w = 0x3be; pdesc.dist = 6; pdesc.count = (u16)NP; pdesc.items = pitem;
    pdesc.ncols = 5; pdesc.cols = PAGE_COLS; pdesc.r28 = 1; pdesc.per_page = 7; pdesc.r2c = 0x01000203; pdesc.r30 = 0xfe3e;
    ritem.cols = rcol; ritem.sub = &pdesc;
    static const void *const pf[7] = { pg_sel, pg_pre, pg_hlt, pg_foc, pg_lose, nop, nop };
    static const void *const of[7] = { op_sel, op_pre, op_hlt, op_foc, op_lose, nop, nop };
    int k = 0;
    for (int e = 0; e < 7; e++) { cbt[k].key = ID_PAGE << 8 | (u32)e; cbt[k++].fn = pf[e]; }
    for (int i = 0; i < NOPT; i++)
        for (int e = 0; e < 7; e++) { cbt[k].key = (ID_OPT0 + (u32)i) << 8 | (u32)e; cbt[k++].fn = of[e]; }
}
static int cb_has(u32 key)
{
    u32 n = CBG[0], *a = (u32 *)CBG[2];
    for (u32 i = 0; a && i < n; i++) if (a[2 * i] == key) return 1;
    return 0;
}
static volatile u32 *cb_slot(u32 key)
{
    u32 n = CBG[0], *a = (u32 *)CBG[2];
    for (u32 i = 0; a && i < n; i++) if (a[2 * i] == key) return &a[2 * i + 1];
    return 0;
}

// ---- in the Setup thread ----------------------------------------------------------------------------------------------
// Mode 1 (Setup as Oppo made it): what Extras does. Oppo's own UP/DOWN handling for the category list (0x3f260 /
// 0x3f880) keeps the row in a byte and wraps after row 6: 6 -> 7 with our row in. Setup's show routine puts the
// category box back to 848 (0x840516): 926 instead. The code pages are made writable for the halfwords, then
// read/execute again; caches flushed.
#define DOWN_CMP ((volatile u16 *)0x0003f2b2)   /* 2905 cmp r1, #5 -> 2906 */
#define UP_MOV   ((volatile u16 *)0x0003f8ea)   /* 2206 movs r2, #6 -> 2207 */
#define BOX_BOT  ((volatile u16 *)0x00840516)   /* f44f 7354 mov.w r3, #0x350 -> f240 339e movw r3, #926 */
static int patch_code(void)
{
    if ((i32)sc3(SYS_MPROTECT, 0x3f000, 0x1000, 7)) return -1;
    *DOWN_CMP = 0x2906;
    *UP_MOV = 0x2207;
    sc3(SYS_MPROTECT, 0x3f000, 0x1000, 5);
    sc3(SYS_CACHEFLUSH, 0x3f000, 0x40000, 0);
    if ((i32)sc3(SYS_MPROTECT, 0x840000, 0x1000, 7)) return -2;
    BOX_BOT[0] = 0xf240; BOX_BOT[1] = 0x339e;
    sc3(SYS_MPROTECT, 0x840000, 0x1000, 5);
    sc3(SYS_CACHEFLUSH, 0x840000, 0x841000, 0);
    return 0;
}
static u32 menu_inst(u32 root)   // the category list's wgl_menu instance
{
    u32 obj = 0, inst; u16 type = 0;
    if (HTYPE_OBJ(root, &type, &obj) || type != 0x3cf || !obj) return 0;
    inst = *(volatile u32 *)(obj + 0x80);
    return inst && *(volatile u32 *)(inst + 0xd8) == (u32)ROOT_DESC ? inst : 0;
}
// 8 rows visible instead of 7 (Oppo positions the category highlight bar by row number): the list's visible-row count
// and window, the list widget and its box one row taller (downwards), the arrow / OK key hints under the box 56 px lower.
static const int ROOT_RECT[4] = { 238, 240, 688, 828 + 78 }, ROOT_BOX[4] = { 221, 216, 705, 848 + 78 };
static int layout(u32 root)
{
    u32 inst = menu_inst(root);
    if (!inst) return -2;
    volatile u16 *pp = (volatile u16 *)(inst + 0x64), *first = (volatile u16 *)(inst + 0x74), *last = (volatile u16 *)(inst + 0x76);
    if (*pp != 7 || *(volatile u16 *)(inst + 0x7c) != 8) return -3;
    *pp = 8;
    *first = 0; *last = 7;
    *(volatile u8 *)(inst + 0x78) = 0; *(volatile u8 *)(inst + 0x79) = 0;   // nothing above / below
    WMOVE(root, ROOT_RECT, 0);
    u32 img = BOX_IMG, tpl = 0;                 // the box bitmap as a stretchable template, one row taller
    if (img && *(volatile u32 *)img == 0x027801e4 && TPL_CREATE(3, img, &tpl) == 0 && tpl) {
        u32 v[4] = { 1, tpl, tpl, tpl };
        if (DO_CMD(GW(0x30), CMD_ICON_IMG, 1, (u32)v) == 0) WMOVE(GW(0x30), ROOT_BOX, 0);
    }
    SETVIS(GW(0x7c), 2);                                  // the "more below" mark under the box
    static const u8 hint[6] = { 0x4c, 0x54, 0x58, 0x5c, 0x60, 0x64 };
    for (int i = 0; i < 6; i++) {
        int r[4];
        if (GET_RECT(GW(hint[i]), 1, r) == 0) { r[1] += 56; r[3] += 56; WMOVE(GW(hint[i]), r, 0); }
    }
    return 0;
}
// Mode 2 (Extras in): 9 rows, 8 visible (Extras set the window to 0..7): the window is set again after our insert, so
// Exit (row 8) stays below it; Oppo's UP/DOWN layer wraps after row 7 and never highlights it.
static int window8(u32 root)
{
    u32 inst = menu_inst(root);
    if (!inst) return -2;
    if (*(volatile u16 *)(inst + 0x64) != 8 || *(volatile u16 *)(inst + 0x7c) != 9) return -3;
    *(volatile u16 *)(inst + 0x74) = 0; *(volatile u16 *)(inst + 0x76) = 7;
    *(volatile u8 *)(inst + 0x78) = 0; *(volatile u8 *)(inst + 0x79) = 0;
    return 0;
}
// Mode 2: the line under the category for row 7, a copy of Oppo's row-6 line (G+0xa0, 15 px high, 78 px per row), made
// the way Setup makes its own (0x82baca: text widget 0x3c5 in G+0x20, line bitmap G+0xfc4, 0x10000803).
static void make_line(void)
{
    int r[4];
    u32 h = 0, img = GW(0xfc4);
    if (!img || GET_RECT(GW(0xa0), 1, r) || r[3] - r[1] != 15) return;
    r[1] += 78; r[3] += 78;
    if (CREATE(GW(0x20), 0x3c5, 0x401, 1, r, 0, 0xff, 0x820000, 0, &h) || !h) return;
    SETVIS(h, 2);
    u32 v[4] = { 1, img, img, img };
    DO_CMD(h, CMD_ICON_IMG, 1, (u32)v);
    DO_CMD(h, 0x10000803, 0, 0);
    H.line = h;
}
static void fail(i32 e) { H.err = e; H.status = 3; }
int om_op(u32 op)
{
    u32 root = GW(0x2c);
    H.msgs++;
    if (op == 2) { tick(); return 0; }
    if (op == 3) { if (tv_open(1, TVH_SETUP)) { if (tv_frame && !tv_om()) SETVIS(tv_frame, 2); SETVIS(GW(0x1c), 0); goto_row(); } return 0; }   // no page: Setup's menu shown again   // the Home tile's OK: the TV page (else our row)
    if (op != 1 || inserted || H.status != 1) return 0;
    if (!root) { fail(-11); return 0; }
    struct env e;
    e.count = ROOT_DESC->count;
    volatile u32 *s0 = cb_slot(0x100), *s2 = cb_slot(0x102), *s3 = cb_slot(0x103);
    if (!s0 || !s2 || !s3) { fail(-12); return 0; }
    e.cb[0] = *s0; e.cb[1] = *s2; e.cb[2] = *s3;
    e.msg = H.prev_msg;
    e.down = *DOWN_CMP; e.up = *UP_MOV; e.box0 = BOX_BOT[0]; e.box1 = BOX_BOT[1];
    e.xt_mapped = H.xt_mapped;
    e.xt_magic = e.xt_version = e.xt_status = 0;
    if (H.xt_mapped) { e.xt_magic = XT_HDR[0]; e.xt_version = XT_HDR[1]; e.xt_status = XT_HDR[3]; }
    int m = decide_mode(&e);
    if (m < 0) { fail(m); return 0; }
    H.mode = (u32)m;
    R = m == 1 ? 6 : 7;
    H.row = R;
    if (m == 2 && !menu_inst(root)) { fail(-13); return 0; }
    load();
    build();
    int r = MENU_REG(cbt, sizeof(cbt) / sizeof(cbt[0]));
    if (r) { fail(-100 + r); return 0; }
    // menu_reg_cb_entries built a new array (and freed the old one): the slots are looked up again
    s0 = cb_slot(0x100); s2 = cb_slot(0x102); s3 = cb_slot(0x103);
    if (!s0 || !s2 || !s3 || *s0 != e.cb[0] || *s2 != e.cb[1] || *s3 != e.cb[2]) { fail(-14); return 0; }
    prev_sel = (int (*)(u32 *, void *, u32, u32))e.cb[0];
    prev_hlt = (int (*)(u32 *, u32, u32, u32))e.cb[1];
    prev_foc = (int (*)(u32 *, u32, u32, u32))e.cb[2];
    H.prev_cb[0] = e.cb[0]; H.prev_cb[1] = e.cb[1]; H.prev_cb[2] = e.cb[2];
    *s0 = (u32)root_sel; *s2 = (u32)root_hlt; *s3 = (u32)root_foc;   // the previous behaviour until the row is in
    r = DO_CMD(root, MC_INSERT, R, (u32)&ritem);
    if (r) { fail(-200 + r); return 0; }
    inserted = 1;
    u16 row = 0;                                          // Setup open on Exit: keep Oppo's row byte in step
    if (DO_CMD(root, MC_GET_HLT, (u32)&row, 0) == 0 && row == R + 1) ROW_BYTE = (u8)(R + 1);
    if (m == 1) {
        if ((r = patch_code()) != 0) H.err = -50 + r;
        else if ((r = layout(root)) != 0) H.err = -60 + r;
    } else {
        if ((r = window8(root)) != 0) H.err = -70 + r;
        make_line();
    }
    if (C.music) hook_resume();                           // the TV page: put away when Setup is resumed
    REPAINT(GW(0x20), 0, 0);                              // Setup may be on screen
    H.status = 2;
    return 0;
}
// Setup's message handler (AMB record + 0xd0) points here: our message -> om_op; a message under 0x10000 -> om_key
// first (the TV page's keys, while it is on, end there); every other message: a jump (not a call) to the handler
// that was there before (Oppo's, or Extras's, which jumps on to Oppo's), so no return address into this code stays
// on the Setup thread's stack
__attribute__((naked)) int om_msg(u32 h, u32 type, void *msg, u32 len)
{
    __asm__ volatile(
        "movw r12, #0x4f4d          \n"   /* OM_MSG >> 16 */
        "cmp.w r12, r1, lsr #16     \n"
        "bne 1f                     \n"
        "push {r4, lr}              \n"
        "uxth r0, r1                \n"
        "bl om_op                   \n"
        "movs r0, #0                \n"
        "pop {r4, pc}               \n"
        "1: cmp.w r1, #0x10000      \n"   /* under 0x10000: maybe a key (om_key) */
        "bhs 2f                     \n"
        "push {r0, r1, r2, r3, r4, lr} \n"
        "mov r0, r1                 \n"
        "mov r1, r2                 \n"
        "bl om_key                  \n"
        "cmp r0, #0                 \n"
        "pop {r0, r1, r2, r3, r4, lr} \n"
        "beq 2f                     \n"
        "movs r0, #0                \n"   /* taken by the TV page */
        "bx lr                      \n"
        "2: ldr r12, =H             \n"
        "ldr r12, [r12, #56]        \n"   /* H.prev_msg */
        "bx r12                     \n"
        ".ltorg                     \n");
}

// ---- the OMUSIC application (off unless omusic-app.on is there) ------------------------------------------------------
static void pb_hide(void);                       // the USB input's banner and its guard timer (below): OMUSIC's
static void pb_show(u32 how);                    // pause for the switch to that input hides the banner (oma_back)
static int in_start(u32 mode);
static volatile u32 rq_ask_at;                   // (1.5.14) now_ms | 1 of our last resume asked (rq_act, rq_wake,
                                                 // oma_back) or SETUP eaten: SETUP keys within RQ_EAT_MS eaten, 0 none
static volatile u32 rq_hid;                      // the reopen watch hid the input's banner (below; our resume shows it)
#include "omapp.h"

// ---- the Home tile (in the media centre's thread, but for want_row, read in Setup's) -------------------------------
// OPPO's Home has 8 local tiles; the 8th (column 7, mc+0x45c, with its icon mc+0xd40 and text mc+0xd60) is created at
// every start but never reached: the keys wrap at column 6 and its select does nothing (the tile proc's tbb is 0..6).
// It is used as it is: its image slots get our icon (tile.png, else OPPO's Music icon) and the Music tile's highlight
// and background, its text widget's proc is wrapped (any text set on it becomes ours, also after a language change),
// its tile proc is wrapped (OK opens Setup as the Config tile does, then our row), and Oppo's LEFT / RIGHT get an
// 8-byte jump to 8-column versions (nav_left / nav_right in omcore.h) that drive Oppo's own animations.
int om_resume(u32 a, u32 b, u32 c, u32 d);
static volatile u32 want_row;                    // set by the tile's OK; Setup's resume hands it to Setup's thread
static u8 png[20480] __attribute__((aligned(4)));   // tile.png (17.6 KB: stored deflate, see mkicon.py)
static struct pt_image tile_res;                 // stays: the template may decode from it later
static int (*prev_tile)(u32, u32, u32, u32);
static int (*prev_text)(u32, u32, u32, u32);
static int (*prev_fav)(u32, u32, u32, u32);      // the Emby tile (Favourites, column 6): its procs before ours
static int (*prev_ftext)(u32, u32, u32, u32);
static u8 fpng[20480] __attribute__((aligned(4)));   // tile-emby.png (stored deflate as tile.png: 17.6 KB)
static struct pt_image fav_res;                  // stays, as tile_res
static u32 text_arg[2], ftext_arg[2];
static void tile_fail(i32 e) { H.tile_err = e; H.tile = 3; }
static void fav_fail(i32 e) { H.fav_err = e; H.fav = 3; }
static int om_ftext(u32 h, u32 msg, u32 cmd, u32 arg)   // the Emby tile's text widget: whatever text is set, "Emby"
{                                                     // (Favourites' osdmsg 0x6e7c, 0x969244, at every language change)
    if (msg == WGL_CMD && cmd == CMD_SETTEXT) {
        ftext_arg[0] = (u32)T_EMBY; ftext_arg[1] = wlen(T_EMBY);
        arg = (u32)ftext_arg;
    }
    return prev_ftext(h, msg, cmd, arg);
}
static int om_text(u32 h, u32 msg, u32 cmd, u32 arg)   // tile 8's text widget: whatever text is set, ours
{
    if (msg == WGL_CMD && cmd == CMD_SETTEXT) {
        text_arg[0] = (u32)T_TILE; text_arg[1] = wlen(T_TILE);
        arg = (u32)text_arg;
    }
    return prev_text(h, msg, cmd, arg);
}
// With OPPO USB Music (app=music) the tile's OK first puts the player on its USB audio input, the one OPPO Music plays
// through, as IP control's #SIS 5 does (avinput_set_source_idx 0xac6370, in the media centre's thread as its own
// call 0x94450a): it tells the "playback" app (PB_MEDIA_IN_MENU_MSG), whose USB AUDIO screen comes on top. A timer
// (250 ms, the player's timer thread: memory reads and one message; in_step in omcore.h) waits until "playback" is on
// top, then asks the media centre's thread (OM_MSG | 0x11) to resume Setup with our page over it, which keeps the
// input and its sound (HOME there would leave it). Already on the USB input, or without app=music: Setup at once.
// The same timer, for the server's "exit" (mode 2): once Setup is paused and the USB input's screen is on top again,
// the media centre's thread (OM_MSG | 0x12) gives that screen HOME (x_iom_send_evt, as IP control's #HOM), or puts
// back the input the tile switched from when it was another one than the disc player's.
//
// The input's banner. The "playback" app's view (playback_view.c, PBV) shows it: pb_start_audio_in_playback (0x8e06c0,
// in the playback app's thread, for the message above) ends with pb_normal_display(1) (0x8fe3c0), which for an audio
// input (media type 0x19) is pb_normal_audio_in_display (0x8f45ac): the display frame (+0x1c) shown, the input's
// name and ":" (0x8f2260 -> 0x8ecb58: +0xa18 / +0xa1c) and its format ("  LPCM  2.0  32k", 0x8f44fc ->
// pb_parse_usb_audio_info 0x8f4100 -> 0x8ecdbc: +0xa00 / +0xa04 / +0xa08) in the top bar (+0x128), "HDMI (Main): ..."
// and "HDMI (Audio Only): ..." (0x8ed024 -> 0x8ecee0: +0xa40 / +0xa44, texts +0xa48 / +0xa4c) in the bottom bar
// (+0x12c), then both bars slid in from the edges (0x8ed3c0: c_wgl_move only, with repaints, its thread's priority
// raised meanwhile). All it draws is inside those two frames, made once at the view's init as children of the
// display frame (0x92d7e6 / 0x92d82e) and shown there (0x92b3ee / 0x92b448); no other code sets or reads their
// visibility: hiding the banner slides them off the screen. The view's root (+0x14) is hidden by the app's pause
// (0x8bd58e -> 0x8c04c0: c_wgl_show 2) and shown by its resume (0x8dfda8 -> 0x8c0494). Seen on the TV: ~0.1 s of that
// banner between the switch and our page (from the playback app's resume, which shows its root with the banner in, to
// its pause for Setup's resume).
// So the tile's OK hides both bars (their own visibility only, nothing of the app's state) just before the switch,
// in the media centre's thread while the playback app is paused under the Home menu: the app slides in a banner
// nobody sees. They are shown again (pb_show) once Setup is resumed over that screen, in Setup's thread
// (resume_after): the application manager resumes Setup only after the playback app's pause has returned (0x7a8cba ->
// 0x7a74a0, which waits for it on its semaphore) and that pause hid the root, so nothing is drawn then, and the
// app's resume shows the banner as it left it when Setup goes away (as after Oppo's own SETUP key over that screen).
// When Setup does not come over it (not asked: the screen gone; AMB_RESUME failing; the timer's 10 s; our resume
// hook missing), the media centre's thread shows them again and repaints the display frame: the banner as it would
// have been. WGL's lock (0x6b6ec4 / 0x6b6eec, the semaphore at *0x12b1544) guards the widget tree only
// and is released while widget procs and painting run (0x6b6f10): x_wgl_set_visibility (0x6c00b4), x_wgl_show and
// x_wgl_repaint are safe to call from another thread, but a sequence of calls is not atomic.
#define PBV       0x01348200u                                    /* the playback app's view (playback_view.c) */
#define PW(o)     (*(volatile u32 *)(PBV + (o)))                 /* +0x14 its root, +0x1c the display frame, +0x128 /
                                                                    +0x12c the banner's top / bottom bars */
static volatile u32 pb_hid;                      // the bars the tile hid: bit 0 top, bit 1 bottom
static u32 pb_bar(u32 i)                         // the top (0) / bottom (1) bar: a frame (0x3c3), child of the display
{                                                // frame; or 0
    u32 h = PW(0x128 + 4 * i), d = PW(0x1c), f = 0, o = 0;
    u16 t = 0;
    if (!h || !d || HGET_OBJ(d, &f) || !f || HTYPE_OBJ(h, &t, &o) || t != 0x3c3 || !o) return 0;
    return *(volatile u32 *)(o + 0x44) == f ? h : 0;   // the parent's object (as x_wgl's visibility walk, 0x6b5974)
}
static void pb_hide(void)                        // the media centre's thread, just before the switch (or OMUSIC's
                                                 // pause for the page's switch, its thread: omapp.h oma_back)
{
    if (pb_hid) return;                          // an earlier hide not undone yet: still hidden, still to be shown
    u32 m = 0;
    for (u32 i = 0; i < 2; i++) { u32 h = pb_bar(i); if (shown(h)) { SETVIS(h, 2); m |= 1u << i; } }
    if (m) H.tv_bnhide++;
    pb_hid = m;
}
static void pb_show(u32 how)                     // the bars hidden shown again: 1 Setup or OMUSIC resumed over them
{                                                // (Setup's thread; the view's root is hidden), 2 / 3 the media
    u32 m = pb_hid;                              // centre's thread (painted: that screen may be the one on top)
    rq_hid = 0;                                  // whoever hid them: not the reopen watch's any more
    if (!m) return;
    pb_hid = 0;
    for (u32 i = 0; i < 2; i++) if (m & (1u << i)) { u32 h = PW(0x128 + 4 * i); if (h) SETVIS(h, 0); }
    if (how != 1 && PW(0x1c)) REPAINT(PW(0x1c), 0, 0);
    H.tv_bnshow = how;
}
static u32 in_timer, in_ticks, in_mode, in_from;   // in_mode IN_OPEN / IN_WATCH / IN_EXIT / IN_BACK; in_from: the input the tile
                                                   // switched from, plus 1 (0: none known)
static volatile u32 in_on;
static void input_cb(u32 timer, u32 arg)         // the timer thread
{
    (void)arg;
    struct inact a = in_step(in_mode, ++in_ticks, app_on_top("playback") && AV_SOURCE == IN_USB, setup_on_top(),
                             pb_hid != 0);
    in_mode = a.mode;
    if (a.fail) H.tv_input = -1;                 // 10 s: the input's screen did not come
    if (a.stop) { TM_STOP(timer); in_on = 0; }
    if (a.msg) APP_SEND(H_MC, OM_MSG | a.msg, 0, 0, 0, 0);
}
static int in_start(u32 mode)                    // the timer started for this mode; 0 if it cannot be
{
    if (in_on || (!in_timer && (TM_CREATE(&in_timer) || !in_timer))) return 0;
    in_ticks = 0; in_mode = mode; in_on = 1;
    if (TM_START(in_timer, 250, 2, input_cb, 0) == 0) return 1;
    in_on = 0;
    return 0;
}
static void exit_input(void) { in_start(IN_EXIT); }   // Setup's thread, after its pause (the watch after the tile's
                                                      // ask is over by then: it ends at the tick Setup is on top)
// The reopen watch (patch 1.5.9; omcore.h rq_step): the page closed, a playback from the phone put the player on its
// USB input, the helper set the reopen flag: OMUSIC resumed over that input's screen from the media centre's thread,
// as the Home tile's OK does (oma_go: a_amb_resume_app, async; the AM pauses "playback", its root hidden, then resumes
// us: oma_init builds the page the first time), and as Setup's path did over that same screen since 1.5.5 but with no
// Setup to pause (no SETUP key: nothing of Setup shows). A player timer started once OMUSIC is registered (OM_MSG |
// 0x15 from our registration thread: the timer made in the media centre's thread, as the boot message's), every
// RQ_TICK_MS: one header word while no flag is set. Whatever refuses leaves the USB input's screen as it is (counted).
static u32 rq_timer, rq_n, rq_last, rq_tried, rq_t0, rq_home_n, rq_kind;   // rq_kind: 1 the saver, 2 Home (RQM_WAKE)
static volatile u32 rq_wk, rq_wk_at, rq_ss_tried;   // (1.5.17) the wake's check (omcore.h wk_step), when; the saver
                                                 // paused once for this flag
static volatile u32 rq_wk0, rq_t3;               // (1.5.18) the wake's time; the saver's timer 3 stopped by us
static void ws_take(u32 k)                       // the wake's snapshot k (any thread: memory reads only)
{
    if (k < 3) ws_fill(&H.ws[k], (const volatile u8 *)AM, SS_BYTES, k ? now_ms() - rq_wk0 : 0);
}
static volatile u32 rq_state, rq_queued;
static void rq_cb(u32 timer, u32 arg)            // the player's timer thread: memory reads, at most one message
{
    (void)timer; (void)arg;
    u32 flag = H.tv_reopen, st = rq_state;
    int hid = rq_hid && pb_hid;                  // (a show of ours not posted yet: tried again)
    if (rq_wk && !rq_queued && now_ms() - rq_wk_at >= (rq_wk == WK_FALLBACK ? RQ_WK2_MS : RQ_WK_MS)) {
        ws_take(rq_wk == WK_FALLBACK ? 2 : 1);   // (1.5.18) 1 s after the wake, 2 s after the fallback (its calls: [1].r)
        struct wkact w = wk_step(rq_wk, app_on_top(OMA_NAME), app_on_top(SS_NAME), (int)rq_t3);   // (1.5.17)
        rq_wk = w.stage; rq_wk_at = now_ms();
        if (w.end) H.om_wake_last = w.end;
        if (w.end && !w.msg) rq_t3 = 0;          // (1.5.18) ended (woken, or another app): nothing to start again
        if (w.msg) { rq_queued = 1; if (APP_SEND(H_MC, OM_MSG | w.msg, 0, 0, 0, 0)) { rq_queued = 0; rq_wk = WK_NONE; } }
        return;
    }
    if ((!flag && st == RQ_IDLE && !hid) || rq_queued) return;
    if (st != rq_last) { rq_last = st; rq_n = 0; }
    int pbt = app_on_top("playback"), usb = AV_SOURCE == IN_USB, ss = app_on_top(SS_NAME), hm = app_on_top("mediac");
    int busy = app_on_top(OMA_NAME) || oma_bst || tv_on || rq_sw_recent(oma_swt, now_ms());
    rq_home_n = hm && usb ? rq_home_n + 1 : 0;   // (1.5.14) ticks of the Home menu on top on the USB input
    struct rqact a = rq_step_hm(st, ++rq_n, flag, busy, pbt && usb, usb, pbt, hid, rq_tried, ss && !rq_ss_tried, rq_home_n);
    if (ss && st == RQ_IDLE && a.state != RQ_IDLE) H.om_wake_seen++;
    if (a.msg == RQM_WAKE) rq_kind = ss ? 1 : 2;
    if (st == RQ_IDLE && a.state != RQ_IDLE) rq_t0 = now_ms();
    if (a.end) {
        H.om_auto_last = a.end;
        if (a.end == RQE_SKIPPED) H.om_auto_skips++;
        else if (a.end == RQE_EXPIRED) H.om_auto_fails++;
    }
    if (a.state == RQ_IDLE) rq_tried = rq_ss_tried = 0;
    if (a.msg == RQM_HIDE) rq_tried = 1;
    if (a.state != st) { rq_state = a.state; rq_last = a.state; rq_n = 0; }
    if (!a.msg) return;
    rq_queued = 1;
    if (APP_SEND(H_MC, OM_MSG | a.msg, 0, 0, 0, 0)) { rq_queued = 0; if (a.msg == RQM_ACT || a.msg == RQM_WAKE) rq_state = RQ_WATCH; }
}
static void rq_start(void)                       // the media centre's thread: OM_MSG | 0x15, once
{
    if (rq_timer || H.om_auto != 1) return;
    u32 t = 0;
    if (TM_CREATE(&t) || !t) { H.om_auto_err = -2; H.om_auto = 3; return; }
    rq_timer = t;
    if (TM_START(t, RQ_TICK_MS, 2, rq_cb, 0)) { H.om_auto_err = -3; H.om_auto = 3; return; }
    H.om_auto = 2;
}
static void rq_hide(void)                        // OM_MSG | 0x17: the flag before the switch, "playback" paused under
{                                                // whatever is on top: its banner hidden as the tile's OK does
    rq_queued = 0;
    if (rq_state != RQ_WATCH || !H.tv_reopen || pb_hid || AV_SOURCE == IN_USB || app_on_top("playback")) return;
    pb_hide();
    if (pb_hid) { rq_hid = 1; H.om_auto_hides++; }
}
static void rq_refused(u32 end)                  // the screen left as it is: a banner we hid shown again at once
{
    H.om_auto_fails++; H.om_auto_last = end;
    if (rq_hid) pb_show(2);
}
static void rq_act(void)                         // OM_MSG | 0x16: the USB input's screen on top with the flag
{
    rq_queued = 0;
    if (rq_state != RQ_ASKED) return;
    if (!H.tv_reopen || AV_SOURCE != IN_USB || !app_on_top("playback") || app_on_top(OMA_NAME)) {
        rq_state = RQ_WATCH; return;             // changed meanwhile: the timer decides again (IDLE, DONE or ASKED)
    }                                            // (OMUSIC registered: H.app 2, the tile there: menu.conf app=music)
    u32 left = 0, low = 0;
    int st = oma_started(), be = st ? 0 : am_budget_read(&left, &low);
    int how = om_reopen_how(H.tv_host, H.app, H.app_init_err, st, be, left, low);
    rq_state = RQ_DONE;
    if (how != OMR_REOPEN && how != OMR_FIRST) { rq_refused(RQE_REFUSED); return; }   // the flag stays: Setup's path
    H.tv_reopen = 0;                             // consumed (a SETUP key after it: Setup's own menu)
    tv_want_src = SRC_MUSIC;                     // OPPO Music's playback
    if (AMB_RESUME(OMA_NAME) < 0) { H.om_err = -23; rq_refused(RQE_RESUME_ERR); return; }
    if (how == OMR_FIRST) H.app_opens++;         // its first start, as the tile's OK
    rq_ask_at = now_ms() | 1;                    // a SETUP key after it eaten (1.5.14)
    H.om_autos++; H.om_auto_last = RQE_RESUMED; H.om_auto_ms = now_ms() - rq_t0;
}
// (1.5.18, omcore.h RQ_WK2_MS) what _scrn_svr_iom_nfy_fct 0xa54d90 does for a key, in the media centre's thread: the
// saver on screen -> timer 3 stopped (0xa54ce8(3)) and 100 ms for its queued steps; then 0x101c2 (0xa5412c) or, the
// fallback, 0x101c1 (dmr_active_scrn_svr(0): pauses whatever its idle timer's byte says). r: what each returned.
static void ss_kick(struct wsnap *w, int fb)
{
    u32 t = SS_T3;
    int st = !SS_BYTES[0] ? 1 : !t ? 2 : TM_STOP(t);
    if (st == 0) rq_t3 = 1;
    THR_DELAY(100);
    w->r[0] = st;
    w->r[1] = fb ? SCRN_SVR(0) : SS_POST(0x101c2, 0, 0);
}
static void ss_t3_again(void)                    // RQM_SST3: left on top with its timer 3 stopped by us: as 0xa54aac(3)
{
    u32 t = SS_T3;
    if (rq_t3 && t && SS_BYTES[0] && app_on_top(SS_NAME)) H.ws[2].r[0] = TM_START(t, SS_T3_MS, 2, SS_T3_CB, 3);
    rq_t3 = 0;
}
// OM_MSG | 0x19 (patch 1.5.12, omcore.h RQM_WAKE): the screen saver on top with the flag: OMUSIC resumed over it
// as rq_act does over the USB input's screen (the same budget / route checks); the AM pauses the saver as a key would
static void rq_wake(void)
{
    rq_queued = 0;
    if (rq_state != RQ_ASKED) return;
    int ok = rq_kind == 2 ? app_on_top("mediac") && AV_SOURCE == IN_USB : app_on_top(SS_NAME);
    if (!H.tv_reopen || !ok) { rq_state = RQ_WATCH; return; }   // gone meanwhile: decided again
    rq_wk0 = now_ms(); rq_t3 = 0; H.ws_n++;
    for (u32 k = 1; k < 3; k++) { H.ws[k].ms = 0; H.ws[k].nm[0][0] = 0; }
    ws_take(0);
    if (rq_kind != 2) {                          // (1.5.17) the saver: paused as a key does it, the flag kept
        rq_ss_tried = 1;
        ss_kick(&H.ws[0], 0);                    // (1.5.18) its key path, the pause by the saver's own thread
        rq_state = RQ_WATCH;                     // what comes on top goes the usual way (OMUSIC: busy, skipped)
        rq_ask_at = now_ms() | 1;
        rq_wk = WK_PAUSED; rq_wk_at = now_ms();
        H.om_wakes++; H.om_wake_last = RQE_RESUMED; H.om_wake_ms = now_ms() - rq_t0;
        return;
    }
    u32 left = 0, low = 0;
    int st = oma_started(), be = st ? 0 : am_budget_read(&left, &low);
    int how = om_reopen_how(H.tv_host, H.app, H.app_init_err, st, be, left, low);
    rq_state = RQ_DONE;
    if (how != OMR_REOPEN && how != OMR_FIRST) { H.om_wake_last = RQE_REFUSED; H.om_auto_fails++; return; }
    H.tv_reopen = 0;
    tv_want_src = SRC_MUSIC;
    int r = AMB_RESUME(OMA_NAME);
    H.ws[0].r[1] = r;
    if (r < 0) { H.om_err = -24; H.om_wake_last = RQE_RESUME_ERR; H.om_auto_fails++; return; }
    if (how == OMR_FIRST) H.app_opens++;
    rq_ask_at = now_ms() | 1;                    // a SETUP key after it eaten (1.5.14)
    H.om_homes++;
    rq_wk = WK_PAUSED; rq_wk_at = now_ms();      // (1.5.17) checked 1 s later too
    H.om_wake_last = RQE_RESUMED; H.om_wake_ms = now_ms() - rq_t0;
}
static void setup_over(void)                     // Setup resumed with our page (the media centre's thread)
{
    want_row = 1;
    if (AMB_RESUME("SETUP") < 0) { want_row = 0; pb_show(2); }
}
static void tile_ok(u32 src)                     // what the Config tile does (0x98f078), and our row asked for; src:
{                                                // the page's source (SRC_MUSIC tile 8, SRC_EMBY the Emby tile)
    if (setup_on_top() || in_on) return;
    F_5549 = 1;
    int r = HM_PREP();
    F_5549 = 0;
    if (r < 0) return;
    if (src == SRC_EMBY) H.fav_opens++; else H.opens++;
    tv_want_src = src;
    if (oma_tile_ok()) return;                   // OMUSIC registered (omusic-app.on): resumed instead of the page
    if (tv_om()) { setup_over(); return; }       // the page OMUSIC's, OMUSIC not resumed: Setup on our row (op 3 finds
                                                 // the page OMUSIC's), no input switch
    int tr = src_route(src, C.music, AV_SOURCE == IN_USB, IS205);   // omcore.h: -2 on a UDP-203 (no USB audio input),
                                                 // TR_NONE for Emby (its films play through DLNA, not the USB input)
    if (tr == TR_SWITCH) {
        u32 from = AV_SOURCE;
        if (in_start(IN_OPEN)) { H.tv_input = 1; in_from = from + 1; pb_hide(); AV_INPUT(IN_USB); return; }
    } else if (tr != TR_NONE) H.tv_input = tr;  // no timer: Setup at once over whatever is on top
    setup_over();
}
static int om_tile(u32 h, u32 msg, u32 key, u32 p2)   // tile 8's proc: OK is ours, the rest Oppo's
{
    if ((msg == WGL_KEY_A || msg == WGL_KEY_B) && key == KEY_OK && H.tile == 2) { tile_ok(SRC_MUSIC); return 0; }
    return prev_tile(h, msg, key, p2);
}
static int om_fav(u32 h, u32 msg, u32 key, u32 p2)    // the Emby tile's proc (Favourites'): OK is ours, the rest Oppo's
{                                                     // (OK there would be 0x9f4ae8, Favourites' browser)
    if ((msg == WGL_KEY_A || msg == WGL_KEY_B) && key == KEY_OK && H.fav == 2) { tile_ok(SRC_EMBY); return 0; }
    return prev_fav(h, msg, key, p2);
}
// Back to the Emby page after a film (omcore.h fw_step, header versions 29, 30). The timer is made and started in the media
// centre's thread once the Emby tile is in (fav_install), every FW_TICK_MS for good: while idle its callback (the
// player's timer thread) reads two words. The page's open with the Emby source arms it (fw_arm, the page's thread:
// fw_req, taken by the next tick); power-off (the media centre's 0x10002 / 0x10004, mc_after) disarms it. Its only
// action is OM_MSG | FWM_ACT to the media centre, whose thread checks again and calls tile_ok(SRC_EMBY): the same as
// the user's OK on the tile (Setup or OMUSIC resumed, the page opened by its host as usual). Nothing written outside
// our header and our variables; no firmware address that the patch did not use already.
void hm_check(void);
static u32 fw_timer, fw_n, fw_id, fw_home_at;
static volatile u32 fw_req;                      // 1 armed by the page's open, 2 disarmed (power-off), 3 (the page
                                                 // opened with OPPO Music's source), 0 none
static void fw_arm(void) { if (H.fw_on == 2) fw_req = H.tv_src == SRC_EMBY ? 1 : 3; }
static u32 fw_top(void)                          // omcore.h FWT_*
{
    if (tv_on && H.tv_src == SRC_EMBY && app_on_top(tv_om() ? OMA_NAME : "SETUP")) return FWT_PAGE;
    if (app_on_top("playback")) return FWT_PB;
    return app_on_top(MC_APP) ? FWT_HOME : FWT_OTHER;
}
static u32 fw_t0;                                // now_ms of the last arm
static void fw_rec(u32 from, u32 to, u32 end)    // a transition into the ring (the timer thread only)
{
    struct fwrec r;
    fw_rec_fill(&r, (const volatile u8 *)AM, now_ms() - fw_t0, from, to, end, AV_SOURCE);
    H.fw_tr[H.fw_ti & 7] = r;
    H.fw_ti++;
}
static void fw_cb(u32 timer, u32 arg)            // the player's timer thread: memory reads, at most one message
{
    (void)timer; (void)arg;
    u32 rq = fw_req, st = H.fw_state;
    if (rq) {
        fw_req = 0;
        if (rq != 1) {
            if (st) { u32 e = rq == 2 ? FWE_OFF : 0; if (e) H.fw_last = e; fw_rec(st, FW_IDLE, e); }
            H.fw_state = FW_IDLE; return;
        }
        if (st != FW_OPEN) { H.fw_arms++; fw_t0 = now_ms(); fw_rec(st, FW_OPEN, 0); }   // (an open while open: the same watch)
        H.fw_state = st = FW_OPEN; fw_n = 0; H.fw_nseq = 0; fw_id = 0xffffffffu;
    }
    if (st == FW_IDLE) return;
    u32 id = *(volatile u32 *)(AM + 0x120);
    if (id != fw_id) { fw_id = id; u32 k = H.fw_nseq++; if (k < 16) H.fw_seq[k] = (u8)(id < 0x27 ? id : 0xff); }
    H.fw_src_now = AV_SOURCE;
    struct fwact a = fw_step(st, ++fw_n, fw_top(), SEL == 6, F_ANIM || F_SCROLL || F_WRAP);
    if (a.state == FW_PLAYING && st != FW_PLAYING) { if (st != FW_BACK) H.fw_plays++; H.fw_src = AV_SOURCE; }
    if (a.state == FW_BACK && st != FW_BACK) fw_home_at = now_ms();
    if (a.state != st) { fw_n = 0; H.fw_state = a.state; fw_rec(st, a.state, a.end); }
    if (a.end) H.fw_last = a.end;
    if (a.msg && APP_SEND(H_MC, OM_MSG | a.msg, 0, 0, 0, 0)) { H.fw_last = FWE_SEND; fw_rec(FW_IDLE, FW_IDLE, FWE_SEND); }
}
static void fw_start(void)                       // the media centre's thread, the Emby tile just put in
{
    u32 t = 0;
    if (fw_timer || TM_CREATE(&t) || !t) { if (!fw_timer) H.fw_on = 3; return; }
    fw_timer = t;
    H.fw_on = TM_START(t, FW_TICK_MS, 2, fw_cb, 0) ? 3 : 2;
}
static void fw_act(void)                         // OM_MSG | FWM_ACT: the Home menu back on the Emby tile after a film
{
    if (H.fav != 2 || !app_on_top(MC_APP) || SEL != 6 || F_ANIM || F_SCROLL || F_WRAP || setup_on_top() || in_on) {
        H.fw_last = FWE_REFUSED; fw_rec(FW_IDLE, FW_IDLE, FWE_REFUSED); return;   // changed since the tick: Home stays
    }
    u32 o = H.fav_opens;
    tile_ok(SRC_EMBY);                           // (HM_PREP refused: nothing happened, the Home menu stays)
    if (H.fav_opens == o) { H.fw_last = FWE_REFUSED; fw_rec(FW_IDLE, FW_IDLE, FWE_REFUSED); return; }
    H.fav_opens = o;                             // (fav_opens counts the user's OKs only)
    H.fw_asks++; H.fw_ms = now_ms() - fw_home_at;
}
void mc_after(u32 type)                          // after each of the media centre's messages (om_mcmsg): Oppo's handler
{                                                // has run; the power-off broadcasts (synchronous) disarm the watch
    if ((type == 0x10002 || type == 0x10004) && H.fw_state) fw_req = 2;
    hm_check();
}
// Oppo's code that sets the column or moves the highlight by itself (the Home reset, the other rows' moves...) knows
// only window 0: if it ran while the strip showed columns 1..7, things are put back at once (window 0 for columns 0..6,
// window 1 for column 7: strip, highlight, raised tile). Not while an animation runs (its end puts things where they
// belong). After each of the media centre's messages, and before a key.
void hm_check(void)
{
    int r[4];
    if (H.tile != 2 || F_ANIM || F_SCROLL || F_WRAP || WIN == 0) return;
    i32 sel = SEL;
    u32 hl = MW(0xd14);
    if (GET_RECT(hl, 1, r) || win_ok(sel, WIN, r[0])) return;
    i32 w = fix_win(sel);
    if (w < 0) return;
    WIN = w; POS = sel;
    strip_rect(r, w); WMOVE(MW(0x430), r, 0);
    hl_rect(r, sel - w); WMOVE(hl, r, 0);
    HM_LAYOUT((u32)sel);
    REPAINT(MW(0x42c), 0, 1);
    H.fixes++;
}
static int hm_nav(int right)
{
    hm_check();
    if (F_WRAP || (F_4480 && F_554A == 2)) return 0;   // Oppo's guards
    struct hnav n = { SEL, WIN, POS };
    struct hact a = right ? nav_right(&n) : nav_left(&n);
    if (a.code < 0) return 0;
    SEL = n.sel; WIN = n.win; POS = n.pos;
    HM_ANIM((u32)a.code, (u32)a.col);
    if (a.lower >= 0) HM_LOWER((u32)a.lower);
    if (a.strip) { F_SCROLL = 1; HM_PAGE(MW(0x430), (u32)a.col); }
    F_554A = 0;
    return 0;
}
int om_left(void) { return hm_nav(0); }
int om_right(void) { return hm_nav(1); }
// Oppo's LEFT / RIGHT entries become "ldr.w pc, [pc]; .word ours": checked first, then written with the code page
// writable for that time; caches flushed. In the media centre's thread, the only one that runs them.
static int patch_nav(void)
{
    if (NAV_LEFT[0] != 0x4823b538 || NAV_LEFT[1] != 0x68044b23 || NAV_RIGHT[0] != 0x4b244823 || NAV_RIGHT[1] != 0x6804b570)
        return -1;
    if ((i32)sc3(SYS_MPROTECT, 0x950000, 0x1000, 7)) return -2;
    NAV_LEFT[1] = (u32)om_left; NAV_LEFT[0] = 0xf000f8df;
    NAV_RIGHT[1] = (u32)om_right; NAV_RIGHT[0] = 0xf000f8df;
    sc3(SYS_MPROTECT, 0x950000, 0x1000, 5);
    sc3(SYS_CACHEFLUSH, 0x950000, 0x951000, 0);
    return 0;
}
static u32 load_icon(const char *name, u8 *buf, u32 size, struct pt_image *res)   // a 66 x 66 PNG of the patch's
{                                                // folder as an image template, or 0 (buf and res stay: the template
    char p[96];                                  // may decode from them later)
    u32 tpl = 0;
    if (pjoin(p, sizeof(p), H.dir, name)) return 0;
    i32 n = readbin(p, buf, size);
    if (n <= 0 || !png_ok(buf, (u32)n, 66, 66)) return 0;
    png_res(res, 66, 66, (u32)n, (u32)buf);
    return TPL_CREATE(4, (u32)res, &tpl) == 0 ? tpl : 0;
}
static int hook_resume(void)                     // Setup's resume (+0xcc) -> om_resume, once (either thread)
{
    u32 srec = 0;
    if (HGET_OBJ(H_SETUP, &srec) || !srec) return -1;
    volatile u32 *f = (volatile u32 *)(srec + 0xcc);
    if (*f == (u32)om_resume) return 0;
    if (*f != SETUP_RESUME) return -2;
    *f = (u32)om_resume;
    return 0;
}
static i32 tile_install(void)
{
    u32 num = MW(0x45c), icon = MW(0xd40), text = MW(0xd60), on = 0, oi = 0, ot = 0, srec = 0;
    u16 type = 0;
    if (!num || HTYPE_OBJ(num, &type, &on) || type != 0x3c6 || !on) return -11;
    if (COLS[7] != num || *(volatile u32 *)(on + 0x74) != TILE_PROC) return -12;
    if (!icon || HGET_OBJ(icon, &oi) || !oi || *(volatile u32 *)(oi + 0x74) != ICON_PROC || *(volatile u32 *)(oi + 0x44) != on)
        return -13;
    if (!text || HGET_OBJ(text, &ot) || !ot || *(volatile u32 *)(ot + 0x74) != TEXT_PROC || *(volatile u32 *)(ot + 0x44) != on)
        return -14;
    if (!MW(0x205c) || !MW(0x2028) || !MW(0x2060) || !MW(0x430) || !MW(0xd14) || !MW(0x42c)) return -15;
    if (WIN != 0 || SEL < 0 || SEL > 6) return -16;
    if (HGET_OBJ(H_SETUP, &srec) || !srec || (*(volatile u32 *)(srec + 0xcc) != SETUP_RESUME &&
                                             *(volatile u32 *)(srec + 0xcc) != (u32)om_resume)) return -17;
    i32 r = patch_nav();
    if (r) return -20 + r;
    u32 tpl = load_icon("tile.png", png, sizeof(png), &tile_res);
    H.icon = tpl ? 1 : 2;
    if (!tpl) tpl = MW(0x2060);                  // OPPO's Music icon
    MW(0x2484) = tpl; MW(0x2480) = MW(0x205c); MW(0x2488) = MW(0x2028);
    u32 v[4] = { 1, tpl, tpl, tpl };
    DO_CMD(icon, CMD_ICON_IMG, 1, (u32)v);
    prev_text = (int (*)(u32, u32, u32, u32))*(volatile u32 *)(ot + 0x74);
    *(volatile u32 *)(ot + 0x74) = (u32)om_text;
    DO_CMD(text, CMD_SETTEXT, (u32)T_TILE, wlen(T_TILE));
    prev_tile = (int (*)(u32, u32, u32, u32))*(volatile u32 *)(on + 0x74);
    *(volatile u32 *)(on + 0x74) = (u32)om_tile;
    hook_resume();                               // Setup's resume hands want_row to Setup's thread
    REPAINT(MW(0x42c), 0, 1);
    return 0;
}
// The Emby tile (emby.conf): Favourites, column 6, a native column (no navigation change, no code patched). Its widgets
// as _mc_widget_init 0x96ca20 makes them: the tile mc+0x458 (0x3c6 / 0x601, child of the strip mc+0x430, rect
// 1603,45,1913,385, proc 0xa02a69, COLS[6]), its icon mc+0xd3c (0x96a474) and text mc+0xd5c (0x9fec4), children of
// mc+0x458. Every check first: one fails, nothing is written (Favourites stays OPPO's). Then its icon image slot
// mc+0x204c gets ours (0x969088 and _oppo_handle_before_slide_home_hlt 0xa08aa4 case 6 put that slot on the icon and
// on the highlight layer's icon mc+0xd1c at every resume of the media centre; else OPPO's Network icon mc+0x2068),
// its text proc and tile proc are wrapped (om_ftext, om_fav: OK -> tile_ok(SRC_EMBY), no input switch). Favourites'
// highlight mc+0x2050 and background mc+0x2020 (the jailbreak's /mnt/ubi_boot/favorites when there) stay. Favourites'
// list (/var/oppo/favorite) is never touched; its other callers (0x9f5180, Setup's reset 0xa4f920) are not ours.
_Static_assert(FAV_TILE_PROC == TILE_PROC && FAV_ICON_PROC == ICON_PROC && FAV_TEXT_PROC == TEXT_PROC, "fav_check");
static i32 fav_install(void)
{
    struct favw f = { 0 };
    u16 type = 0;
    f.num = MW(0x458); f.icon = MW(0xd3c); f.text = MW(0xd5c);
    if (f.num && !HTYPE_OBJ(f.num, &type, &f.on) && f.on) {
        f.type = type; f.col6 = COLS[6]; f.proc = *(volatile u32 *)(f.on + 0x74);
    }
    if (f.icon && !HGET_OBJ(f.icon, &f.oi) && f.oi) {
        f.iproc = *(volatile u32 *)(f.oi + 0x74); f.ipar = *(volatile u32 *)(f.oi + 0x44);
    }
    if (f.text && !HGET_OBJ(f.text, &f.ot) && f.ot) {
        f.tproc = *(volatile u32 *)(f.ot + 0x74); f.tpar = *(volatile u32 *)(f.ot + 0x44);
    }
    f.slot = MW(0x204c); f.net = MW(0x2068); f.frame = MW(0x42c);
    u32 srec = 0;
    f.setup_ok = !HGET_OBJ(H_SETUP, &srec) && srec && (*(volatile u32 *)(srec + 0xcc) == SETUP_RESUME ||
                                                      *(volatile u32 *)(srec + 0xcc) == (u32)om_resume);
    i32 e = fav_check(&f);                       // omcore.h: every check before the first write
    if (e) return e;
    u32 icon = f.icon, text = f.text, on = f.on, ot = f.ot;
    u32 tpl = load_icon("tile-emby.png", fpng, sizeof(fpng), &fav_res);
    H.fav_icon = tpl ? 1 : 2;
    if (!tpl) tpl = MW(0x2068);                  // OPPO's Network icon
    MW(0x204c) = tpl;                            // (Favourites' own template stays allocated: OPPO never frees it)
    u32 v[4] = { 1, tpl, tpl, tpl };
    DO_CMD(icon, CMD_ICON_IMG, 1, (u32)v);
    prev_ftext = (int (*)(u32, u32, u32, u32))*(volatile u32 *)(ot + 0x74);
    *(volatile u32 *)(ot + 0x74) = (u32)om_ftext;
    DO_CMD(text, CMD_SETTEXT, (u32)T_EMBY, wlen(T_EMBY));
    prev_fav = (int (*)(u32, u32, u32, u32))*(volatile u32 *)(on + 0x74);
    *(volatile u32 *)(on + 0x74) = (u32)om_fav;
    hook_resume();                               // Setup's resume hands want_row to Setup's thread
    REPAINT(MW(0x42c), 0, 1);
    return 0;
}
// ---- the boot message (patch 1.5.1; omcore.h: bm_line1, bm_line2, bm_step) -------------------------------------------
// A frame of our own in the middle of the Home menu (1320 wide, as oppo-dv-mkv's message's bar: x 300..1620, centred
// on line 540), child of the media centre's full-screen frame and put last in its list (drawn over the Home menu's
// own widgets), with a rounded dark box and one or two centred texts. Made, shown and hidden in the media centre's own
// thread (a widget belongs to its app's thread; WGL takes its lock for the calls of other threads), on the ticks a
// player timer posts to it (OM_MSG | 0x14). The Home menu up: the media centre on top, its tile row (mc+0x42c) and its
// full-screen frame shown. Not while the player's tip popup is on screen (oppo-dv-mkv's own boot message is shown
// there: the helper waits for it first, this is the second guard). Hidden after BM_MS, or at once when the Home menu
// goes (Setup, our TV page, a disc...): Setup and the page are other apps' widgets over the media centre's, nothing of
// theirs is touched. Its template is freed when hidden; the hidden widgets stay (a few bytes).
#define BM_W 1320
#define BM_X 300
#define BM_BG 0xe0181c22u                        /* the box: dark, slightly transparent */
#define BM_FG 0xffffffffu                        /* line 1 */
#define BM_FG2 0xffffc04du                       /* line 2: amber */
static struct mconf bm_conf;                     // menu.conf and the version, read by om_init (mc_init)
static char bm_ver[16];
static u32 bm_timer, bm_armt, bm_waited, bm_breaks, bm_t0, bm_h;
static volatile u32 bm_queued;
static u32 bm_frame, bm_box, bm_txt[2], bm_tpl;
static u16 bm_w1[48], bm_w2[96];
static void bm_cb(u32 timer, u32 arg)            // the player's timer thread: memory only, at most one message
{
    (void)arg;
    u32 st = H.bm;
    if (st == BM_ARMED) {
        if (!H.bm_req) {
            if (++bm_armt >= BM_ARM_TICKS) { H.bm = BM_DROPPED; H.bm_end = BM_END_NOREQ; TM_STOP(timer); }
            return;
        }
        H.bm = st = BM_ASKED;
    }
    if (st != BM_ASKED && st != BM_SHOWN) { TM_STOP(timer); return; }
    if (bm_queued) return;
    bm_queued = 1;
    if (APP_SEND(H_MC, OM_MSG | 0x14, 0, 0, 0, 0)) bm_queued = 0;
}
static void bm_start(void)                       // the media centre's thread, once
{
    if (bm_timer) return;
    if (TM_CREATE(&bm_timer) || !bm_timer) { bm_timer = 0; H.bm = BM_OFF; H.bm_err = -1; return; }
    if (TM_START(bm_timer, BM_TICK_MS, 2, bm_cb, 0)) { H.bm = BM_OFF; H.bm_err = -2; }
}
static void bm_text(u32 w, u32 font, u32 argb, i32 y, i32 h, const u16 *t)
{
    tv_font(w, font);
    tv_colour(w, argb);
    DO_CMD(w, CMD_ALIGN, 0x22, 0);
    DO_CMD(w, CMD_NOTE, 0, 0);
    tv_move(w, 24, y, BM_W - 48, h);
    DO_CMD(w, CMD_SETTEXT, (u32)t, wlen(t));
    SETVIS(w, t[0] ? 0 : 2);
}
static i32 bm_show(void)
{
    static const int Z[4] = { 0, 0, 1, 1 };
    u32 l = lang();
    struct bmwords bw = { T_BM_ROW[l], T_BM_TILE[l], T_BM_ERR[l], T_BM_FAV[l] };
    bm_line1(bm_w1, 48, &bm_conf, bm_ver, T_CAT_MUSIC[l], IS205 ? T_CAT_DAC[l] : T_CAT_MUSIC[l], T_BM_PATCH[l]);
    int two = bm_line2(bm_w2, 96, H.status, H.err, H.tile, H.tile_err, H.fav, H.fav_err, &bw);
    u32 h = two ? 180 : 120;
    if (!bm_frame) {                             // made from the top down: a new child goes first in its container's
        u32 p = MC_FULL;                         // list, which is drawn from its head (tv_build)
        int r[4] = { BM_X, 540 - (i32)h / 2, BM_X + BM_W, 540 + (i32)h / 2 };
        if (!p || CREATE(p, 0x3c3, 1, 1, r, 0, 0xff, 3, 0, &bm_frame) || !bm_frame) { bm_frame = 0; return -11; }
        SETVIS(bm_frame, 2);
        for (int i = 1; i >= 0; i--)
            if (CREATE(bm_frame, 0x3c5, 0x401, 1, Z, 0, 0xff, 0x880003, 0, &bm_txt[i]) || !bm_txt[i]) return -12;
        if (CREATE(bm_frame, 0x3c4, 0x201, 1, Z, 0, 0xff, 2, 0, &bm_box) || !bm_box) return -13;
    }
    if (!bm_tpl || bm_h != h) {
        if (bm_tpl) { tv_icon(bm_box, 0); TPL_FREE(bm_tpl); }
        bm_tpl = tv_shape(BM_W, h, BM_BG, 0, 24, 0);   // rounded (square if the surface layout is not known)
        if (!bm_tpl) return -14;
        bm_h = h;
    }
    tv_icon(bm_box, bm_tpl);
    tv_move(bm_box, 0, 0, BM_W, (i32)h);
    tv_move(bm_frame, BM_X, 540 - (i32)h / 2, BM_W, (i32)h);
    // fonts (scene.md): b2 (OPPO's fnt_DefaultBig, about 66 px on the TV), d0 (fnt_Default size 0, about 36 px)
    if (two) { bm_text(bm_txt[0], 8, BM_FG, 14, 92, bm_w1); bm_text(bm_txt[1], 3, BM_FG2, 110, 52, bm_w2); }
    else { bm_text(bm_txt[0], 8, BM_FG, 0, 120, bm_w1); SETVIS(bm_txt[1], 2); }
    WINSERT(bm_frame, 0, 2, 0);                  // last in the full-screen frame's list: over the Home menu
    SETVIS(bm_frame, 0);
    REPAINT(MC_FULL, 0, 0);
    H.bm_shows++;
    return 0;
}
static void bm_hide(void)
{
    if (!bm_frame) return;
    SETVIS(bm_frame, 2);
    if (shown(MC_FULL)) REPAINT(MC_FULL, 0, 0);  // what was under it (the media centre paused: hidden with its frames)
    if (bm_tpl) { tv_icon(bm_box, 0); TPL_FREE(bm_tpl); bm_tpl = 0; }
}
static void bm_tick(void)                        // the media centre's thread: OM_MSG | 0x14
{
    bm_queued = 0;
    u32 st = H.bm;
    if (st != BM_ASKED && st != BM_SHOWN) return;
    if (st == BM_ASKED) bm_waited++;
    int home = app_on_top(MC_APP) && shown(MW(0x42c)) && shown(MC_FULL);
    struct bmact a = bm_step(st, home, shown(TIP_FRAME), st == BM_SHOWN ? now_ms() - bm_t0 : 0, bm_waited, bm_breaks);
    if (a.hide) bm_hide();
    if (a.brk) bm_breaks++;
    if (a.end) H.bm_end = a.end;
    if (a.show) {
        i32 r = bm_show();
        if (r) { H.bm_err = r; bm_hide(); H.bm = BM_FAILED; return; }
        bm_t0 = now_ms();
    }
    H.bm = a.state;
}
int om_mcop(u32 op)                              // the media centre's thread: OM_MSG | 0x10 .. 0x1c
{
    if (op == 0x14) { bm_tick(); return 0; }     // the boot message's timer
    if (op == 0x15) { rq_start(); return 0; }    // the reopen watch: OMUSIC registered
    if (op == RQM_ACT) { rq_act(); return 0; }   // the watch: the USB input's screen on top with the flag
    if (op == RQM_WAKE) { rq_wake(); return 0; } // the watch: the screen saver on top with the flag (1.5.12)
    if (op == RQM_SSFB) { rq_queued = 0; ss_kick(&H.ws[1], 1); return 0; }   // (1.5.17/18) the saver still there
    if (op == RQM_SSOK) { rq_queued = 0; rq_t3 = 0; H.ws[2].r[1] = SCRN_SVR(1); return 0; }   // its idle timer again
    if (op == RQM_SST3) { rq_queued = 0; ss_t3_again(); return 0; }   // (1.5.18) not left frozen
    if (op == FWM_ACT) { fw_act(); return 0; }   // back to the Emby page after a film
    if (op == RQM_HIDE) { rq_hide(); return 0; } // the watch: the flag before the switch
    if (op == RQM_SHOW) { rq_queued = 0; if (rq_hid) pb_show(3); return 0; }   // the watch: its hide, no OMUSIC after it
    if (op == 0x11) {                            // the USB audio input's screen is on top: Setup over it
        if (H.tile == 2 && AV_SOURCE == IN_USB && app_on_top("playback")) { H.tv_input = 2; setup_over(); }
        else pb_show(2);                         // that screen gone meanwhile: its banner as it would be
        return 0;
    }
    if (op == 0x13) { pb_show(3); return 0; }    // the timer: Setup did not come over the input's screen
    if (op == 0x12) {                            // the server's exit: the USB input's screen is back on top
        if (AV_SOURCE == IN_USB && app_on_top("playback")) {
            u32 f = in_from;
            in_from = 0;
            if (f > 1 && f - 1 != IN_USB && f - 1 <= 6) AV_INPUT(f - 1);   // the input the tile came from
            else IOM_SEND(KEY_HOME, 200);        // HOME, as the user's: the input left, the Home menu
        }
        return 0;
    }
    if (op != 0x10) return 0;
    if (H.tile == 1) { i32 r = tile_install(); if (r) tile_fail(r); else H.tile = 2; }
    if (H.fav == 1) { i32 r = fav_install(); if (r) fav_fail(r); else { H.fav = 2; fw_start(); } }
    if (H.bm == BM_ARMED) bm_start();            // after the tiles: its line 2 says whether they are there
    return 0;
}
// Setup's thread, after its resume: the tile asked for our row -> OM_MSG | 3 to Setup (after what the resume posted)
// With the page OMUSIC's (om_hosts), Setup's resume is Setup's own: its menu, also on the USB input; the server's
// "reopen" (a playback the page started switched the player to its USB input, whose screen came over OMUSIC, then the
// server's SETUP key) pauses Setup and resumes OMUSIC over that screen (oma_reopen); with OMUSIC never opened since
// boot (a playback from the phone, the TV on Home), its first start then the same (oma_reopen_first, patch 1.5.8:
// before it the flag was cleared and Setup's menu stayed; refused by the budget: still so). Since 1.5.9 the reopen
// watch (rq_*) acts on that flag first when the page was closed, with no key; this path stays for the server's SETUP
// when one comes (the page open before the switch, or the watch refused). Only a tile's OK that could not
// resume OMUSIC (want_row, before any page was made) still gives the page in Setup, as published.
static int om_setup_only(void) { return om_hosts(H.tv_host, H.app, H.app_init_err) && (tv_om() || !want_row); }
void resume_before(void)                         // Setup's resume is about to show its menu: hidden if the page comes
{
    if (om_setup_only()) return;
    if (!(page_due(C.music, tv_want_src, want_row, H.tv_reopen, AV_SOURCE == IN_USB) && H.tv != 3)) return;
    SETVIS(GW(0x1c), 2);
    u32 src = want_row ? tv_want_src : SRC_MUSIC;   // (reopen, USB input: OPPO Music's, set by resume_after)
    if (H.tv == 1 && tv_frame && src == H.tv_src) { WINSERT(tv_frame, 0, 2, 0); SETVIS(tv_frame, 0); }   // the page (as last left) on top
                                                 // at once: Setup's resume may show its menu again under it   // (seen on the TV: Setup's menu
}                                                                                 // flashed before the page)
void resume_after(void)
{
    tv_back = 0;                                // a new Setup session: RETURN closes Setup as usual
    pb_show(1);                                 // the input's banner the tile hid: its app paused under Setup, unseen
    if (tv_on && !tv_om()) tv_close(0);         // Setup left with the page on (HOME...): it starts again without it
    if (om_setup_only()) {
        if (H.tv_reopen && C.music) { H.tv_reopen = 0; tv_want_src = SRC_MUSIC; oma_reopen_first(); }   // also OMUSIC's first open (1.5.8)
        if (!want_row) return;                   // (want_row with OMUSIC's page: a tile's OK whose resume of OMUSIC
    }                                            // failed: op 3 finds the page OMUSIC's, Setup on our row)
    if (H.tv_reopen && C.music) { H.tv_reopen = 0; want_row = 1; tv_want_src = SRC_MUSIC; }   // the server's SETUP key: back to the page
    if (C.music && AV_SOURCE == IN_USB && H.tv != 3 && !want_row) { want_row = 1; H.tv_usbsetup++; tv_want_src = SRC_MUSIC; }   // the user's SETUP
                                                 // key over the USB input's screen: the page (its own "setup" for the menu)
    if (!want_row) return;
    if ((C.music || tv_want_src == SRC_EMBY) && H.tv != 3) { SETVIS(GW(0x1c), 2); REPAINT(GW(0x18), 0, 0); }   // its menu stays hidden until the page
    want_row = 0;
    if (inserted && H.status == 2) APP_SEND(H_SETUP, OM_MSG | 3, 0, 0, 0, 0);
}
// The media centre's message handler (AMB record + 0xd0) points here: our message -> om_mcop; every other one goes
// to the handler that was there (Oppo's), its stack arguments passed on, then mc_after(type) (hm_check, the power-off
// broadcasts). Setup's resume (+ 0xcc), the same way, then resume_after. (Never unloaded: the return addresses into this code are fine.)
__attribute__((naked)) int om_mcmsg(u32 h, u32 type, void *msg, u32 len)
{
    __asm__ volatile(
        "movw r12, #0x4f4d          \n"   /* OM_MSG >> 16 */
        "cmp.w r12, r1, lsr #16     \n"
        "bne 1f                     \n"
        "push {r4, lr}              \n"
        "uxth r0, r1                \n"
        "bl om_mcop                 \n"
        "movs r0, #0                \n"
        "pop {r4, pc}               \n"
        "1: push {r4-r8, lr}        \n"
        "ldrd r5, r6, [sp, #24]     \n"   /* the caller's stack arguments (4 words) */
        "ldrd r7, r8, [sp, #32]     \n"
        "sub sp, #16                \n"
        "strd r5, r6, [sp]          \n"
        "strd r7, r8, [sp, #8]      \n"
        "mov r5, r1                 \n"   /* (r5 free now, callee-saved) */
        "ldr r12, =H                \n"
        "ldr.w r12, [r12, #180]     \n"   /* H.prev_mc */
        "blx r12                    \n"
        "add sp, #16                \n"
        "mov r4, r0                 \n"
        "mov r0, r5                 \n"   /* the message's type */
        "bl mc_after                \n"
        "mov r0, r4                 \n"
        "pop {r4-r8, pc}            \n"
        ".ltorg                     \n");
}
__attribute__((naked)) int om_resume(u32 a, u32 b, u32 c, u32 d)
{
    __asm__ volatile(
        "push {r4-r8, lr}           \n"
        "push {r0-r3}               \n"   /* the resume's arguments, kept across resume_before */
        "bl resume_before           \n"
        "pop {r0-r3}                \n"
        "ldrd r5, r6, [sp, #24]     \n"
        "ldrd r7, r8, [sp, #32]     \n"
        "sub sp, #16                \n"
        "strd r5, r6, [sp]          \n"
        "strd r7, r8, [sp, #8]      \n"
        "ldr r12, =H                \n"
        "ldr.w r12, [r12, #184]     \n"   /* H.prev_resume */
        "blx r12                    \n"
        "add sp, #16                \n"
        "mov r4, r0                 \n"
        "bl resume_after            \n"
        "mov r0, r4                 \n"
        "pop {r4-r8, pc}            \n"
        ".ltorg                     \n");
}
// From om_init (the loader's thread): menu.conf, the version, tile.off and bootmsg.off read into its own buffers
// (Setup's thread may be reading fbuf already); for the Home tile (app=music, no tile.off) or the boot message (no
// bootmsg.off), the media centre's record checked, its message handler hooked, our message sent to it.
static void mc_fail(i32 e)
{
    if (H.tile == 1) tile_fail(e);
    if (H.fav == 1) fav_fail(e);
    if (H.bm == BM_ARMED) { H.bm = BM_OFF; H.bm_err = e; }
}
static void mc_init(void)
{
    char p[96], b[256];
    u32 rec = 0;
    bm_conf.music = 0; bm_conf.label[0] = 0;
    if (!pjoin(p, sizeof(p), H.dir, "menu.conf")) { readfile(p, b, sizeof(b)); parse_menuconf(b, &bm_conf); }
    if (!pjoin(p, sizeof(p), H.dir, "version")) { readfile(p, b, sizeof(b)); first_line(b, bm_ver, sizeof(bm_ver)); }
    if (tile_wanted(&bm_conf, flag_is(H.dir, "tile.off"))) H.tile = 1;
    char url[96];
    int there = !pjoin(p, sizeof(p), H.dir, "emby.conf") && sys_access(p, 0) == 0;
    if (there) readfile(p, b, sizeof(b)); else b[0] = 0;
    if (fav_wanted(there, parse_embyconf(b, url, sizeof(url)))) H.fav = 1;   // the Emby tile (Favourites replaced)
    if (!flag_is(H.dir, FLAG[R_BOOT])) H.bm = BM_ARMED;
    if (H.tile != 1 && H.fav != 1 && H.bm != BM_ARMED) return;
    if (!H_MC || HGET_OBJ(H_MC, &rec) || !rec) { mc_fail(-1); return; }
    volatile u32 *m = (volatile u32 *)(rec + 0xc0);   // its thread argument copy by heap adjacency (map 03 2.; as
                                                      // published, checked: aee_copy_find reaches it by pointers)
    if (m[0] != MC_INIT || m[2] != MC_PAUSE || m[3] != MC_RESUME || m[4] != MC_MSG) { mc_fail(-2); return; }
    H.prev_mc = m[4];
    m[4] = (u32)om_mcmsg;
    int r = APP_SEND(H_MC, OM_MSG | 0x10, 0, 0, 0, 0);
    if (r) { m[4] = H.prev_mc; mc_fail(-300 + r); }
}

// ---- stock now-playing (flag file stock-nowplaying): the playback app's ID3V2 page over the USB DAC input -----------
// The firmware's own music page (map 04 section 2.5: the view DLNA pushes and Roon fill; omcore.h: the data, the keys,
// the cover's ownership) shown over the USB DAC input's screen and fed with what OPPO USB Music plays. Every call on the
// view runs in the playback app's own thread: its message handler (its thread argument copy + 0x10, 0x8bd715; found
// by pointers, not at the object + 0xd0 as Setup's and the media centre's, see np_init) points to om_pbmsg,
// which takes our messages (a 1 s player timer posts OM_MSG | 0x20; its callback only reads memory and posts), the
// keys this page takes, and after every other message the stock handler has run checks that the input is still ours
// (so the page goes the moment the input stops or changes, before a later message could show another playback's page).
// Why that hook and not a code hook at pb_normal_audio_in_display's entry (0x8f45ac, map 04 5(a) 2.): that function
// runs only when the input's banner is shown or hidden (DISPLAY, a format change), so it could neither tick each second
// nor see keys; the handler word is the same technique the patch uses for Setup and the media centre (the same word of
// their copies, checked and hooked the same way), written only when the copy's five words hold
// playback_app_register's callbacks (np_rec_ok).
// Show / hide reproduce playback_roon_turn_to_nowplaying_page (0x949f0c) and playback_roon_exit_nowplaying_page
// (0x949fe4) call for call, without: Roon's flag 0x134e509 (it routes every key of any later playback to Roon), the
// {3, 4} / {3, 3} "playback active / stopped" notices to Setup (the input's own playback state; Roon's {3, 4} even
// carries an unset media type), and the PB_MSG_PBC_STT push to the phone app. The screen saver as Roon's stub keeps
// it (0xac7408): held off (dmr_active_scrn_svr(0)) while playing, allowed when paused and when the page goes (the
// input's own start allows it, 0x101c0).
#define NP_FLAG    "stock-nowplaying"
#define PB_H       (*(volatile u32 *)0x0134814c)                 /* the playback app's handle (playback_app_init 0x8bdffc
                                                                    stores its 2nd argument there, as _mc_app_init H_MC) */
#define PB_MEDIA   ((u32 (*)(void))0x00910621)                   /* pb_get_cur_media_type: 25 AUDIO_IN, 0x2d none */
#define PB_UI      (*(volatile u32 *)0x01a9bf8c)                 /* g_pb_ui_state (a word: ldr at 0x8bd802), 0 normal */
#define PB_ROON    (*(volatile u8 *)0x0134e509)                  /* Roon's now-playing flag (0x9495d4 returns it) */
#define ID3_TEXT   ((int (*)(u32, const u16 *, u32, u32))0x008f6901)   /* pb_normal_id3v2_set_text_roon(field 9 header |
                                                                    2 | 3 | 4, text, units, 1 = UTF-16) */
#define ID3_IMAGE  ((int (*)(void))0x008f7ae9)                   /* pb_normal_id3v2_set_image: from 0x19afa60 / 64 */
#define ID3_VIS    ((void (*)(u32))0x008f6805)                   /* pb_id3v2_view_set_visible(on): view show / hide */
#define ID3_ITEM   ((int (*)(u32, u32, u32, u32))0x008fae49)     /* pb_id3v2_show_file_item(on, -, -, -) */
#define ID3_LBCLR  ((int (*)(u32, u32, u32, u32))0x008f06a9)     /* the detail list cleared (0x1348cc0) */
#define ID3_BUFICON ((int (*)(u32))0x008f6681)                   /* pb_normal_dmr_music_buffering_icon_show(on) */
#define ID3_FREE   ((int (*)(void))0x00af0b11)                   /* pb_aud_normal_free_id3v2_info: x_mem_free(0x19afa60) */
#define ID3_PIC    (*(volatile u32 *)0x019afa60)                 /* g_pb_id3v2_pic_data / _len */
#define ID3_LEN    (*(volatile u32 *)0x019afa64)
#define ID3_ROW    (*(volatile u8 *)0x019afa6c)                  /* the stacked rows' counter (strb at 0x949f58) */
#define NP_TOTAL   ((int (*)(u32))0x00949b39)                    /* playback_roon_set_total_time(s) */
#define NP_ELAPSED ((int (*)(u32))0x00949995)                    /* playback_roon_update_elapsed(s): texts, progress,
                                                                    front display time (skipped while 0x19afa74 == 2) */
#define NP_PLAYING ((int (*)(void))0x00949d6d)                   /* playback_roon_show_playing / _paused (icon, text, */
#define NP_PAUSED  ((int (*)(void))0x00949dc9)                   /*  front display 10 / 0xb) */
// The saver held off while a track plays in OMUSIC (1.5.15, omcore.h sh_step): OMUSIC's thread, at the page's
// every second (page_on 1) and when the page closes (0: one allow if we held it)
static u32 sh_held, sh_at;
static void sh_tick(int page_on)
{
    u32 now = now_ms(), since = udiv(now - sh_at, 1000);
    int a = sh_step((int)sh_on, app_on_top(OMA_NAME), page_on && tv_on, sh_playing(tv_play, tv_el, tv_du), (int)sh_held, since);
    if (sh_held) H.sh_held_s++;
    if (a == SH_HOLD) { SCRN_SVR(0); sh_held = 1; sh_at = now; H.sh_holds++; H.sh_state = 2; }
    else if (a == SH_ALLOW) { SCRN_SVR(1); sh_held = 0; H.sh_allows++; H.sh_state = sh_on ? 1 : 0; }
}
#define VFD_CMD    ((int (*)(u32, const u8 *))0x007dd4c5)        /* a_vfdmg_set_command(5, &on): 0x949f0c 1, 0x949fe4 0 */
#define VFD_TRACK  (*(volatile u16 *)0x01342ab4)                 /* the front display's track number (strh 1, 0x949fc8) */
#define MEM_ALLOC  ((u32 (*)(u32))0x00780d78)                    /* x_mem_alloc (ARM), freed by x_mem_free */
#define MEM_FREE   ((void (*)(u32))0x00780d84)                   /* x_mem_free (ARM), what 0xaf0b10 calls */
#define ID3_MAIN   (*(volatile u32 *)0x01348ca0)                 /* ID3V2_MAIN, the info frame, the detail frame and its */
#define ID3_INFO   (*(volatile u32 *)0x01348ca4)                 /* scroll bar (0x949f0c: ca4 shown, cb4 / cbc hidden) */
#define ID3_DETAIL (*(volatile u32 *)0x01348cb4)
#define ID3_SCROLL (*(volatile u32 *)0x01348cbc)
#define MEDIA_AUDIO_IN 25u
int om_pbmsg(u32 h, u32 type, void *msg, u32 len);
static char np_dir[48], np_buf[1280], np_cov_have[40];   // np.txt read up to 1279 bytes (scene.md: at
                                                 // most 1279, texts cut at the 102 characters the player shows)
static struct np NPN, NPO;                       // np.txt now, and as last applied
static struct npclk NPC;
static u32 np_timer, np_last, np_rem, np_seq, np_downkey, np_gave, np_cov_pending;
static volatile u32 np_queued, np_want, np_shown;
static u16 np_w[NP_WMAX + 1];
static int np_path(char *p, u32 n, const char *f) { return pjoin(p, n, np_dir, f); }
static void np_want_set(int on)                  // $RUN/np/want: the helper polls the server while it is there
{
    char p[96];
    np_want = (u32)on;
    if (np_path(p, sizeof(p), "want")) return;
    if (on) { sys_mkdir(H.run, 0755); sys_mkdir(np_dir, 0755); i32 fd = sys_open(p, O_WRCT, 0644); if (fd >= 0) sys_close(fd); }
    else sys_unlink(p);
}
static int np_input(void) { return AV_SOURCE == IN_USB && PB_MEDIA() == MEDIA_AUDIO_IN; }
static void np_text(u32 field, const char *s) { u32 n = np_w16(np_w, s); ID3_TEXT(field, np_w, n, 1); }
static void np_texts(void)                       // 0x949f0c's rows: counter 0, header = title, then title, artist, album
{
    ID3_ROW = 0;
    np_text(9, NPN.title); np_text(2, NPN.title); np_text(3, NPN.artist); np_text(4, NPN.album);
}
static void np_free_ours(void) { if (np_ours(ID3_PIC, np_gave)) ID3_FREE(); np_gave = 0; }
static void np_id3_free(void) { ID3_FREE(); }
// the cover file into an x_mem_alloc buffer handed to the firmware: 1 given, 0 not there yet, < 0 an error
static i32 np_cover_load(const char *file)
{
    char p[96];
    if (np_path(p, sizeof(p), file)) return -1;
    i32 fd = sys_open(p, O_RD, 0);
    if (fd < 0) return 0;                        // the helper is still downloading it (it renames when complete)
    i32 n = sys_lseek(fd, 0, 2), r = -2;
    u32 buf = 0;
    if (n >= 16 && (u32)n <= NP_COVER_MAX && sys_lseek(fd, 0, 0) == 0) {
        buf = MEM_ALLOC((u32)n);
        r = buf ? 0 : -3;
        for (u32 k = 0; !r && k < (u32)n; ) { i32 g = sys_read(fd, (u8 *)buf + k, (u32)n - k); if (g <= 0) r = -4; else k += (u32)g; }
        if (!r && !np_cover_ok((const u8 *)buf, (u32)n)) r = -5;
    }
    sys_close(fd);
    if (r) { if (buf) MEM_FREE(buf); H.np_cover_err = r; return r; }
    np_cover_give(&ID3_PIC, &ID3_LEN, buf, (u32)n, np_id3_free);
    np_gave = buf;
    H.np_covers++;
    return 1;
}
// np.txt's cover as wanted: 1 if the view's image must be set again (a new cover given, or none any more)
static int np_cover(void)
{
    if (!NPN.cover[0]) { int had = np_cov_have[0] != 0; np_cov_have[0] = 0; np_cov_pending = 0; if (had) np_free_ours(); return had; }
    if (!scmp(NPN.cover, np_cov_have) && !np_cov_pending) return 0;
    i32 r = np_cover_load(NPN.cover);
    for (u32 k = 0; k < sizeof(np_cov_have); k++) np_cov_have[k] = NPN.cover[k];
    np_cov_pending = r == 0;                     // looked for again at the next tick
    return r == 1;
}
static void np_image(void) { H.np_img = ID3_IMAGE(); ID3_VIS(1); }   // as Roon's cover update (0x949eac)
static void np_state(u32 play)                   // play state icon, front display, screen saver (Roon's stub)
{
    if (play) { NP_PLAYING(); SCRN_SVR(0); } else { NP_PAUSED(); SCRN_SVR(1); }
}
static void np_show(void)
{
    static const u8 one = 1;
    if (!ID3_MAIN || !ID3_INFO || !ID3_DETAIL || !ID3_SCROLL || !PW(0x14)) { H.np_err = -30; return; }   // view not built
    VFD_CMD(5, &one);
    SETVIS(ID3_INFO, 0); SETVIS(ID3_DETAIL, 2); SETVIS(ID3_SCROLL, 2);
    ID3_LBCLR(0, 0, 0, 0);
    ID3_BUFICON(0);
    np_texts();
    ID3_ITEM(0, 0, 0, 0);
    ID3_FREE(); np_gave = 0; np_cov_have[0] = 0; np_cov_pending = 0;   // as 0x949e5c: the old picture freed first
    np_cover();
    H.np_img = ID3_IMAGE();
    ID3_VIS(1);
    VFD_TRACK = 1;
    NPC.el = NPN.el; NPC.du = NPN.du; NPC.play = NPN.play;
    NP_TOTAL(NPC.du); NP_ELAPSED(NPC.el);
    np_state(NPC.play);
    np_last = now_ms(); np_rem = 0;
    NPO = NPN;
    np_shown = 1; H.np_shown = 1; H.np_shows++;
}
static void np_hide(void)
{
    static const u8 zero = 0;
    VFD_CMD(5, &zero);
    ID3_ITEM(1, 0, 0, 0);
    ID3_VIS(0);
    np_free_ours();                              // only while it is still the cover we gave
    np_cov_have[0] = 0; np_cov_pending = 0;
    SCRN_SVR(1);
    np_shown = 0; H.np_shown = 0; H.np_hides++;
}
static void np_drop(void) { np_shown = 0; H.np_shown = 0; np_gave = 0; np_cov_have[0] = 0; np_cov_pending = 0; H.np_drops++; }
static void np_update(void)
{
    u32 t = now_ms(), d = t - np_last + np_rem, s = udiv(d, 1000);
    np_rem = d - s * 1000; np_last = t;
    int fresh = NPN.el != NPO.el || NPN.du != NPO.du || NPN.play != NPO.play;
    u32 du = NPC.du, play = NPC.play, el = NPC.el;
    if (scmp(NPN.ver, NPO.ver)) { np_texts(); H.np_updates++; }
    if (np_cover()) np_image();
    np_clock(&NPC, &NPN, fresh, s);
    if (NPC.du != du) NP_TOTAL(NPC.du);
    if (NPC.el != el || NPC.du != du) NP_ELAPSED(NPC.el);
    if (NPC.play != play) np_state(NPC.play);
    else if (NPC.play && app_on_top("scrn_svr")) SCRN_SVR(0);   // as Roon's position update: woken while playing
    NPO = NPN;
}
static void np_tick(void)                        // the playback app's thread, once a second
{
    H.np_ticks++;
    int en = flag_is(H.dir, NP_FLAG), in = np_input(), roon = PB_ROON != 0, data = 0;
    int w = np_wanted(en, in, roon);
    if ((u32)w != np_want) np_want_set(w);
    if (w) { char p[96]; if (!np_path(p, sizeof(p), "np.txt")) { readfile(p, np_buf, sizeof(np_buf)); data = parse_np(np_buf, &NPN); } }
    switch (np_step((int)np_shown, en, in, roon, data)) {
    case NPA_SHOW: np_show(); break;
    case NPA_UPDATE: np_update(); break;
    case NPA_HIDE: np_hide(); break;
    case NPA_DROP: np_drop(); break;
    }
}
// after each message the stock handler has run, while the page is up: still on the input (else hidden at once, before
// a later message could start another playback whose page and cover the hide would take); before power-off as well
// (pb_app_process_msg's 0x10002 case closes Roon's page too)
void om_pbafter(u32 type, const u32 *m)
{
    (void)m;
    if (!np_shown) return;
    if (PB_ROON) { np_drop(); return; }
    if (type == 0x10002 || type == 0x10004 || !np_input()) { np_hide(); if (np_want) np_want_set(0); }
}
// keys while the page is up, before the stock handler: {0, 0x103 down / 0x104 up / 0x105 repeat, key, -} as Setup's
// (the playback handler's type 0, 0x8bd8xx); only in the normal UI state (no option menu or pop-up of the playback app)
// and on the USB DAC input: the down goes to the server ("key <word>" for the helper), a held arrow again, the up of a
// key taken down is taken too. 1 = taken.
int om_pbkey(u32 type, const u32 *m)
{
    if (type != 0 || !m || m[0] != 0 || m[1] < WGL_KEY_A || m[1] > WGL_KEY_B) return 0;
    u32 k = m[2];
    if (m[1] == WGL_KEY_UP) { if (k && k == np_downkey) { np_downkey = 0; return 1; } return 0; }
    const char *w = np_keyword(k);
    if (!w || !np_shown || PB_UI != 0 || !np_input()) return 0;
    if (m[1] == WGL_KEY_A || (k >= 0x3f000 && k <= 0x3f003)) {
        char line[24];
        u32 n = 0;
        for (const char *p = "key "; *p; ) line[n++] = *p++;
        for (; *w && n < sizeof(line) - 1; ) line[n++] = *w++;
        line[n] = 0;
        if (m[1] == WGL_KEY_A) np_downkey = k;
        write_req(np_dir, ++np_seq, line);
        H.np_keys++;
    }
    return 1;
}
static void np_cb(u32 timer, u32 arg)            // the player's timer thread: memory reads and at most one message
{
    (void)timer; (void)arg;
    if (np_queued || !(AV_SOURCE == IN_USB || np_shown || np_want)) return;
    np_queued = 1;
    if (APP_SEND(PB_H, OM_MSG | 0x20, 0, 0, 0, 0)) np_queued = 0;
}
int om_pbop(u32 op)                              // the playback app's thread: OM_MSG | 0x20 a tick, | 0x21 the start
{
    if (op == 0x20) { np_queued = 0; if (H.np == 2) np_tick(); return 0; }
    if (op != 0x21 || H.np != 1) return 0;
    if (TM_CREATE(&np_timer) || !np_timer) { H.np_err = -20; H.np = 3; return 0; }
    if (TM_START(np_timer, 1000, 2, np_cb, 0)) { H.np_err = -21; H.np = 3; return 0; }
    H.np = 2;
    return 0;
}
// The playback app's message handler (its thread argument copy + 0x10) points here: our message -> om_pbop; a message under 0x10000
// -> om_pbkey first (taken: not passed on); every other one goes to the handler that was there (stock 0x8bd715), its
// stack arguments passed on (its 5th argument is one), then om_pbafter(type, msg). Never unloaded.
__attribute__((naked)) int om_pbmsg(u32 h, u32 type, void *msg, u32 len)
{
    __asm__ volatile(
        "movw r12, #0x4f4d          \n"   /* OM_MSG >> 16 */
        "cmp.w r12, r1, lsr #16     \n"
        "bne 1f                     \n"
        "push {r4, lr}              \n"
        "uxth r0, r1                \n"
        "bl om_pbop                 \n"
        "movs r0, #0                \n"
        "pop {r4, pc}               \n"
        "1: cmp.w r1, #0x10000      \n"   /* under 0x10000: maybe a key (om_pbkey) */
        "bhs 2f                     \n"
        "push {r0, r1, r2, r3, r4, lr} \n"
        "mov r0, r1                 \n"
        "mov r1, r2                 \n"
        "bl om_pbkey                \n"
        "cmp r0, #0                 \n"
        "pop {r0, r1, r2, r3, r4, lr} \n"
        "beq 2f                     \n"
        "movs r0, #0                \n"   /* taken by the page */
        "bx lr                      \n"
        "2: push {r4-r8, lr}        \n"
        "ldrd r5, r6, [sp, #24]     \n"   /* the caller's stack arguments (4 words) */
        "ldrd r7, r8, [sp, #32]     \n"
        "sub sp, #16                \n"
        "strd r5, r6, [sp]          \n"
        "strd r7, r8, [sp, #8]      \n"
        "mov r5, r1                 \n"   /* type and msg kept for om_pbafter (callee-saved) */
        "mov r6, r2                 \n"
        "ldr r12, =H                \n"
        "ldr.w r12, [r12, #404]     \n"   /* H.prev_pb */
        "blx r12                    \n"
        "add sp, #16                \n"
        "mov r4, r0                 \n"
        "mov r0, r5                 \n"
        "mov r1, r6                 \n"
        "bl om_pbafter              \n"
        "mov r0, r4                 \n"
        "pop {r4-r8, pc}            \n"
        ".ltorg                     \n");
}
// From om_init (the loader's thread), only with the flag file: the playback app's thread argument copy found by the
// firmware's pointers (aee_copy_find: handle -> AEE object (type 0x5c0 / 0x5c1) -> its OSAI thread record -> the copy;
// patch 1.5.2 took object + 0xc0, which is not the copy for this app: np 3 err -3, nothing written) and checked (its
// five callbacks), the view built; its message handler word (copy + 0x10, re-read by app_main_loop at every message)
// hooked with one aligned word store, our start message sent to it (the timer is made in its thread). np_err -41..-46:
// the step of aee_copy_find that refused. Without the flag file nothing here runs: the player behaves exactly as
// without this code.
static u32 rd32(u32 a) { return *(volatile u32 *)a; }
static void np_init(void)
{
    if (!flag_is(H.dir, NP_FLAG)) return;
    H.np = 1;
    if (pjoin(np_dir, sizeof(np_dir), H.run, "np")) { H.np_err = -1; H.np = 3; return; }
    np_want_set(0);                              // a want file left by an earlier run of the player
    u32 h = PB_H, obj = 0;
    u16 ty = 0;
    if (!h || HTYPE_OBJ(h, &ty, &obj) || !obj || (u16)(ty - 0x5c0) > 1) { H.np_err = -2; H.np = 3; return; }
    u32 c = aee_copy_find(rd32, h, obj);         // its thread argument copy, by the firmware's pointers (omcore.h)
    if (c < 0x10000) { H.np_err = -40 - (i32)c; H.np = 3; return; }
    volatile u32 *f = (volatile u32 *)c;
    if (!np_rec_ok(f, (u32)om_pbmsg)) { H.np_err = -3; H.np = 3; return; }
    if (!ID3_MAIN || !ID3_INFO || !ID3_DETAIL || !ID3_SCROLL || !PW(0x14)) { H.np_err = -4; H.np = 3; return; }
    if (f[4] == (u32)om_pbmsg) return;           // already (cannot happen: once per boot)
    H.prev_pb = f[4];
    f[4] = (u32)om_pbmsg;
    int r = APP_SEND(h, OM_MSG | 0x21, 0, 0, 0, 0);
    if (r) { f[4] = H.prev_pb; H.np_err = -300 + r; H.np = 3; }
}

// ---- init (once per boot, from the loader stub in some player thread: memory only, then a message to Setup) ---------
// Only two writes outside our region: Setup's message handler (one aligned word, the old one kept for the jump) and
// the message. Callbacks, the row, the patches and our widget are done by om_op in Setup's own thread: at once at
// boot, else when Setup is opened next. The row is never taken out again (the menu library's delete calls back into
// Setup's handler). With the Home tile: also the media centre's message handler and a message to it; the tile, its
// patches and Setup's resume hook are done by om_mcop in the media centre's own thread. With the flag file
// stock-nowplaying: also the playback app's message handler and a message to it (np_init; its timer is made in its
// thread). With omusic-app.on: also our registration thread (oma_start, omapp.h; nothing hooked).
int om_init(u32 arg)
{
    (void)arg;
    if (H.status) return 1;
    extern char __bss_start[], __bss_end[];
    __aeabi_memclr(__bss_start, (u32)(__bss_end - __bss_start));
    H.status = 1; H.err = 0;
    u32 root = GW(0x2c), rec = 0;
    if (!root || !ROOT_DESC->rt || !H_SETUP) { fail(-1); return -1; }          // Setup not built yet
    if (cb_has(ID_PAGE << 8)) { fail(-4); return -4; }                          // our ids are taken
    if (HGET_OBJ(H_SETUP, &rec) || !rec) { fail(-6); return -6; }
    volatile u32 *f = (volatile u32 *)(rec + 0xc0);
    if (f[0] != 0x008239a9 || f[3] != 0x008231b5) { fail(-7); return -7; }      // not Setup's record
    u32 prev = f[4];
    if (prev != OPPO_MSG && !(H.xt_mapped && in_xt(prev))) { fail(-8); return -8; }   // a handler we do not know
    H.prev_msg = prev;
    f[4] = (u32)om_msg;
    int r = APP_SEND(H_SETUP, OM_MSG | 1, 0, 0, 0, 0);
    if (r) { f[4] = prev; fail(-300 + r); return H.err; }
    H.prev_resume = SETUP_RESUME;               // om_resume's way on (hooked later, with the tile or the TV page)
    mc_init();                                  // the Home tile (app=music, no tile.off): its own status, H.tile;
                                                // the boot message (no bootmsg.off): H.bm
    // the two flag features are independent (each does nothing without its own flag file). Stock now-playing first:
    // its record checks and its one-word hook on the playback app are done synchronously here, before OMUSIC's thread
    // exists; that thread registers a new app of its own (no existing record touched) after the Home tile is in.
    np_init();                                  // stock now-playing (flag file stock-nowplaying): its own status, H.np
    oma_start();                                // OMUSIC, only with omusic-app.on: its registration thread, H.app
    return 0;                                   // H.status becomes 2 once the Setup thread has put the row in
}
