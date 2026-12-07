// Player patch, DLNA disc images: the player hook, loaded by dlna.sh into its own 16 KiB region at 0x1b7c000.
// Derived from oppo-dv-mkv src/dlnaiso/hook/dmrhook.c (MIT, (c) 2026 fandangos, see LICENSE-oppo-dv-mkv), branch
// int-2.2 of our fork: Victor's start hook, state thread, Pause / Play / Stop and browser strings; ours (run51, already
// MIT in the fork): the Seek (bb3d197), the disc replaced while another is loaded (ce5425f), the log. Changes for the
// patch: the place (0x1b7c000 instead of the jailbreak's .text1 cave 0x1c06000), a header for dlna.sh (magic, the
// sites' targets, counters), the shell line and image path in .bss (no mmap'd page), our own paths
// (/tmp/oppo-dac71/dlnaiso.sh, /mnt/oppo-dac71-iso, /tmp/oppo-dac71/dlnahook.log). Same sites as oppo-dv-mkv: the
// two never run together (dlna.sh steps aside when oppo-dv-mkv's own DLNA Disc Images is on, or a site is not stock).
//
// For bdpprog 82e04bcf (RU 65-0131 jailbreak): a pushed URL that is a disc image (MIME video/iso & co, or URL path
// *.iso / *.blurayiso / *.dvdiso) is published through dlnaiso (/tmp/oppo-dac71/dlnaiso.sh NAME URL ->
// /mnt/oppo-dac71-iso/NAME, an NFS view of the HTTP URL) and handed to the jailbreak's ISO player
// (bd_play_ISO_and_file 0x1c02d78: losetup + udf mount + disc playback). So is a URL inside a Blu-ray or DVD folder
// (path part /BDMV/ or /VIDEO_TS/, e.g. Emby.Oppo's .../BDMV/index.bdmv, its "movie only" reduced disc included):
// dlnaiso lists the folder by WebDAV and serves it as a UDF image. Anything else, or a folder dlnaiso can't list:
// stock playback.
#include "dlnacls.h"

typedef unsigned u32;
typedef int (*fn_ipcd_exec)(const char *cmd, int flags);
typedef int (*fn_access)(const char *path, int mode);
typedef int (*fn_play_iso)(const char *path, int a, int b, int c);
#define IPCD_EXEC ((fn_ipcd_exec)0x00031d60)  /* PLT ipcd_exec (runs a shell command, waits) */
#define ACCESS ((fn_access)0x000306f8)        /* PLT access */
#define PLAY_ISO ((fn_play_iso)0x01c02d78)    /* JB bd_play_ISO_and_file (ARM) */

int dmr_entry(void);   // entry.S: 0x944484's jump
int dmc_entry(void);   // entry.S: 0x946318's jump
int jb_isofix(void);   // jbfix.S: 0x1c004ac's beq (ARM)

// On-screen DLNA browser: its item classifier FUN_00c04198 strstr()s the item URL for video extensions and drops
// items it can't type. dlna.sh repoints two of its literal-pool words to these strings so disc images are listed:
// 0xc04628 ".mpe" -> ".iso" (type MPE), 0xc04630 ".xvid" -> "blurayiso" (Emby's Blu-ray ISO container, type XVID).
// Playing such an item goes through the same start function as a push, so dmr_try() takes it over.
__attribute__((used, section(".rodata.ext"))) const char ext_iso[8] = ".iso";
__attribute__((used, section(".rodata.ext"))) const char ext_bdiso[12] = "blurayiso";

// ---- header (0x1b7c000), read by dlna.sh ---------------------------------------------------------------------------
// +0 "OMDL", +4 version, +8.. the sites' targets (dlna.sh builds the patched bytes from them), +28.. counters
struct hdr {
    u32 magic, version;
    u32 t_dmr, t_dmc, t_jbfix, t_iso, t_bdiso;   // +8 dmr_entry, dmc_entry (Thumb, bit 0 set), jb_isofix (ARM), strings
    volatile u32 pushes;     // +28 disc URLs seen by the start hook
    volatile u32 started;    // +32 handed to the ISO player
    volatile u32 fallbacks;  // +36 not published (folder not listed, server down...): stock playback
    volatile u32 switches;   // +40 pushed while another disc was loaded (switcher)
    volatile u32 actions;    // +44 control point actions handled during a disc (not counting position requests)
    volatile u32 seeks;      // +48 Seek requests turned into a time search
    volatile int seekret;    // +52 the last time search's result
    volatile u32 stops;      // +56 sessions ended (STOPPED sent)
    volatile u32 refused;    // +60 disc URLs refused (unsafe on a shell line)
};
__attribute__((section(".hdr"), used)) struct hdr om = {
    0x4c444d4f, 1, (u32)dmr_entry, (u32)dmc_entry, (u32)jb_isofix, (u32)ext_iso, (u32)ext_bdiso,
    0, 0, 0, 0, 0, 0, 0, 0, 0 };

// ---- log: /tmp/oppo-dac71/dlnahook.log -----------------------------------------------------------------------------
// Raw system calls (no new PLT entry to check); a small formatter (%s %d %u %x); the file is restarted past 64 KB.
static int sc3(int n, int a, int b, int c) {
    register int r0 __asm__("r0") = a;
    register int r1 __asm__("r1") = b;
    register int r2 __asm__("r2") = c;
    register int r7 __asm__("r7") = n;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}
#define SYS_READ 3
#define SYS_WRITE 4
#define SYS_OPEN 5
#define SYS_CLOSE 6
#define SYS_LSEEK 19
#define SYS_CLOCK_GETTIME 263
#define SYS_SOCKET 281
#define SYS_CONNECT 283
#define LOGF "/tmp/oppo-dac71/dlnahook.log"
static void lg(const char *fmt, unsigned a, unsigned b, unsigned c, unsigned d) {
    char o[200];
    int n = 0;
    unsigned args[4] = {a, b, c, d}, ai = 0;
    struct { int s, ns; } ts = {0, 0};
    sc3(SYS_CLOCK_GETTIME, 1, (int)&ts, 0);   // CLOCK_MONOTONIC, seconds since boot
    unsigned v = (unsigned)ts.s, cs = (unsigned)ts.ns / 10000000u;
    char t[12]; int k = 0;
    do { t[k++] = '0' + v % 10; v /= 10; } while (v);
    o[n++] = '[';
    while (k) o[n++] = t[--k];
    o[n++] = '.'; o[n++] = '0' + cs / 10; o[n++] = '0' + cs % 10; o[n++] = ']'; o[n++] = ' ';
    for (const char *f = fmt; *f && n < (int)sizeof o - 24; f++) {
        if (*f != '%' || !f[1]) { o[n++] = *f; continue; }
        unsigned x = ai < 4 ? args[ai++] : 0;
        f++;
        if (*f == 's') { const char *q = (const char *)x; while (q && *q && n < (int)sizeof o - 24) o[n++] = *q++; }
        else if (*f == 'x') { int st = 0; for (int sh = 28; sh >= 0; sh -= 4) { int h = (x >> sh) & 15; if (h || st || !sh) { o[n++] = h < 10 ? '0' + h : 'a' + h - 10; st = 1; } } }
        else {   // d / u
            if (*f == 'd' && (int)x < 0) { o[n++] = '-'; x = -x; }
            k = 0;
            do { t[k++] = '0' + x % 10; x /= 10; } while (x);
            while (k) o[n++] = t[--k];
        }
    }
    o[n++] = '\n';
    int fd = sc3(SYS_OPEN, (int)LOGF, 01 | 0100 | 02000, 0644);   // O_WRONLY | O_CREAT | O_APPEND
    if (fd < 0) return;
    if (sc3(SYS_LSEEK, fd, 0, 2) > 65536) {
        sc3(SYS_CLOSE, fd, 0, 0);
        fd = sc3(SYS_OPEN, (int)LOGF, 01 | 0100 | 01000, 0644);   // O_TRUNC
        if (fd < 0) return;
    }
    sc3(SYS_WRITE, fd, (int)o, n);
    sc3(SYS_CLOSE, fd, 0, 0);
}
#define LOG0(f) lg(f, 0, 0, 0, 0)
#define LOG1(f, a) lg(f, (unsigned)(a), 0, 0, 0)
#define LOG2(f, a, b) lg(f, (unsigned)(a), (unsigned)(b), 0, 0)
#define LOG3(f, a, b, c) lg(f, (unsigned)(a), (unsigned)(b), (unsigned)(c), 0)

// the shell line and the image path: in the region's .bss (the fork kept them in an mmap'd page: its cave was full)
static char cmd[2304];
static char path[64];
static unsigned seq;

// ---- DMR state while a pushed disc image plays ----------------------------------------------------------------
// The jailbreak's ISO player is plain disc playback: nothing tells the DLNA renderer about it, so the control point
// (Emby "Play on", BubbleUPnP, ...) saw TRANSITIONING forever and its Stop/Pause did nothing. A thread per pushed
// image reports the disc's state and title time through the renderer's player callback, exactly like the stock DLNA
// file player does, and dmc_try() turns the control point's Stop/Pause/Play into remote keys.
typedef void (*fn_dmrcb)(int inst, int action, unsigned arg);
typedef int (*fn_thread)(unsigned *tid, void *attr, void *(*start)(void *), void *arg);
#define DMR_CB (*(fn_dmrcb volatile *)0x0134e418)            /* gpf_dmrCallback (DMR lib 0xc0200c) */
#define PTHREAD_CREATE ((fn_thread)0x0003105c)                 /* PLT */
#define PTHREAD_DETACH ((int (*)(unsigned))0x00032894)         /* PLT */
#define USLEEP ((int (*)(unsigned))0x0003294c)                 /* PLT */
#define PB_HANDLE ((unsigned (*)(void))0x009105c5)             /* current playback-manager handle (Thumb) */
#define PBC_STT ((int (*)(unsigned, int *))0x0013a921)         /* c_pbmg_pbc_stt_get: 0 stop 1 play 2 pause 3.. */
#define TIME_GET ((int (*)(unsigned, int, unsigned char *))0x00237a0d) /* c_pbmg_time_info_get: h, m, s */
#define IN_MENU ((int (*)(void))0x007de00d)                    /* IP control QPL: PLAY vs DISC MENU (Thumb) */
#define SEND_KEY ((int (*)(unsigned, unsigned))0x0071410c)     /* remote key, as IP control does (ARM) */
#define STRSET ((int (*)(char **, const char *))0x00c067d5)    /* DMR lib: free + strdup into a state string */
// The time search of the IP control's "SRH T hh:mm:ss" (handler at 0x7dfdda): (mode, {hour, min, sec, n}, 0); mode 0 =
// a time in the title; it picks the search of the medium playing (Blu-ray: 0xafd764). Thumb.
#define TIME_SEARCH ((int (*)(int, unsigned, unsigned))0x008fce71)
// DMR state strings TrackDuration / CurrentMediaDuration. The callback's duration action only fills them while they
// read 00:00:00, so a disc's first title (an intro) would keep its length: they are set here directly.
#define DMR_DUR1 ((char **)0x0127e238)
#define DMR_DUR2 ((char **)0x0127e240)
// player callback actions (DLNA_DMR_PLAYER_ACTION_*) and remote keys (IP control PLA/PAU/STP)
enum { A_START = 0, A_PAUSE = 1, A_STOP = 2, A_POS = 5, A_DUR = 6 };
#define KEY_PLAY 0x9f000
#define KEY_PAUSE 0x9f001
#define KEY_STOP 0x9f002

static volatile unsigned gen;     // session number; a newer push ends the older thread
static volatile int active;       // a pushed disc image is playing (thread running)
static volatile int paused;
static volatile int renotify;     // the renderer went TRANSITIONING (seek): mon() reports the state again
static unsigned url_hash;

static void notify(int action, unsigned arg) {
    fn_dmrcb f = DMR_CB;
    if (f) f(0, action, arg);
}

static unsigned secs(const unsigned char *t) { return t[0] * 3600u + t[1] * 60u + t[2]; }

static int disc_mounted(void) { return ACCESS("/mnt/iso/BDMV", 0) == 0 || ACCESS("/mnt/iso/VIDEO_TS", 0) == 0; }

static void *mon(void *arg) {
    unsigned my = (unsigned)arg;
    int started = 0, stops = 0, last = -1, tick = 0, raw = -2, rawm = -1;
    unsigned lastdur = ~0u;
    char t[12];
    for (;;) {
        USLEEP(1000000);
        tick++;
        if (gen != my) return 0;
        int s = -1;
        unsigned h = PB_HANDLE();
        if (PBC_STT(h, &s) != 0) s = -1;
        int mounted = disc_mounted();
        if (s != raw || mounted != rawm) {   // the player's own state, as it is (to tell its stop states apart)
            LOG3("state %d, disc mounted %d, menu %d", s, mounted, mounted && s >= 0 ? IN_MENU() : -1);
            raw = s; rawm = mounted;
        }
        if (!started) {
            if (mounted && s >= 1 && s <= 9) {
                started = 1;
                LOG0("DMR state: disc playing");
            } else if (tick > 180) {
                LOG0("DMR state: disc never started");
                break;
            } else
                continue;
        }
        if (!mounted || s == 0) {
            if (++stops >= 3) break;
            continue;
        }
        if (s < 0) continue;
        stops = 0;
        int st = (s == 2 || s == 7) ? A_PAUSE : A_START;  // PAUSE, STEP
        paused = st == A_PAUSE;
        if (renotify) { renotify = 0; last = -1; }
        if (st != last) {
            notify(st, 0);
            last = st;
        }
        unsigned pos = 0, dur = 0;
        if (!IN_MENU()) {
            unsigned char a[16] = {0}, b[16] = {0};
            if (TIME_GET(h, 0, a) == 0) pos = secs(a);
            if (TIME_GET(h, 1, b) == 0) dur = pos + secs(b);
        }
        if (dur + 2 < lastdur || dur > lastdur + 2) {  // elapsed + remaining wobbles by a second
            dc_hms(t, dur);
            STRSET(DMR_DUR1, t);
            STRSET(DMR_DUR2, t);
            lastdur = dur;
        }
        dc_hms(t, pos);
        notify(A_POS, (unsigned)t);
    }
    if (gen == my) {
        LOG0("DMR state: STOPPED");
        active = 0;
        om.stops++;
        notify(A_STOP, 0);
    }
    return 0;
}

static void session_start(unsigned hash) {
    unsigned tid = 0;
    url_hash = hash;
    paused = 0;
    active = 1;
    if (PTHREAD_CREATE(&tid, 0, mon, (void *)++gen) == 0)
        PTHREAD_DETACH(tid);
    else
        active = 0;
}

// lu_dmr_player_msg_cb (0x946318): control point actions for the player (0 play [url], 1 pause, 2 stop, 3 seek,
// 9 position request = every GetPositionInfo). While a pushed disc image plays they become remote keys; returns 1
// when handled (stock code skipped).
int dmc_try(int type, char **p) {
    if (!active) return 0;
    if (type == 9) return 1;  // stock would answer with the disc menu's clip time; mon() keeps the position
    LOG1("DMC action %d during disc playback", type);
    switch (type) {
    case 0:  // Play: the same URL again = resume, not a new push
        if (!p || !p[0]) return 0;
        if (dc_fnv(p[0]) != url_hash) {  // another item: our session ends without a STOPPED that could land on it
            gen++;
            active = 0;
            return 0;
        }
        om.actions++;
        if (paused) SEND_KEY(KEY_PLAY, 200);
        return 1;
    case 1:
        om.actions++;
        SEND_KEY(KEY_PAUSE, 200);
        return 1;
    case 2:
        om.actions++;
        SEND_KEY(KEY_STOP, 200);
        return 1;
    case 3: {   // Seek: [0xd] the unit (0 REL_TIME), [0xe] the target in seconds (seen: 00:10:00 -> 0, 0x258)
        unsigned u = p ? (unsigned)p[0xd] : ~0u, t = p ? (unsigned)p[0xe] : 0;
        om.actions++;
        if (u <= 1 && t < 100 * 3600u) {   // REL_TIME, ABS_TIME: a time in the title, as the IP control's SRH T
            int r = TIME_SEARCH(0, dc_seek_arg(t), 0);
            om.seeks++;
            om.seekret = r;
            LOG3("seek to %u s (unit %u): time search %d", t, u, r);
        } else
            LOG2("seek %x %x: not a time, ignored", u, t);
        renotify = 1;
        return 1;
    }
    }
    return 0;
}

static volatile int switching;
static int publish(const char *url);
static void *switcher(void *arg);

// FUN_00944484 (pb_center DMR "start media"): info[0] url, [1] protocolInfo; 1 when the disc player took it
int dmr_try(char **info) {
    const char *url = info[0], *pi = info[1];
    if (!dc_kind(url, pi)) return 0;
    om.pushes++;
    if (!dc_safe(url)) { om.refused++; LOG0("disc URL not usable on a shell line: stock playback"); return 0; }
    // A disc image still loaded (playing, paused, stopped with resume): the jailbreak's ISO player keeps it, so the new
    // one never started while the control point got OK (seen 2026-11-24: the old disc went on playing, its image already
    // unpublished). A thread of ours stops it (keys sent from here only act once this function has returned), then sends
    // the renderer its own Play again: the new URL then comes back here, in the player's thread (the ISO player started
    // from another thread mounts the image but does not play it).
    if (disc_mounted()) {
        LOG1("a disc image is still loaded: stopping it, then %s", url);
        gen++;   // its state thread ends without a STOPPED that could land on the new item
        active = 0;
        if (!switching) {
            unsigned tid = 0;
            switching = 1;
            if (PTHREAD_CREATE(&tid, 0, switcher, 0) == 0) { PTHREAD_DETACH(tid); om.switches++; }
            else { switching = 0; LOG0("no thread: stock playback"); return 0; }
        }
        return 1;
    }
    if (!publish(url)) { om.fallbacks++; return 0; }
    PLAY_ISO(path, 0, 0, 8);
    om.started++;
    session_start(dc_fnv(url));
    return 1;
}

// publish URL through dlnaiso as /mnt/oppo-dac71-iso/dmrN.iso (path); 1 when it is there
static int publish(const char *url) {
    char name[24], *q;
    q = dc_put(name, "dmr");
    q = dc_putu(q, ++seq);
    dc_put(q, ".iso");
    q = dc_put(cmd, "sh /tmp/oppo-dac71/dlnaiso.sh ");
    q = dc_put(q, name);
    q = dc_put(q, " '");
    q = dc_put(q, url);
    dc_put(q, "'");
    LOG3("DMR disc %s -> %s: %s", dc_disc_path(url) ? "folder" : "image", name, url);
    IPCD_EXEC(cmd, 0);
    q = dc_put(path, "/mnt/oppo-dac71-iso/");
    dc_put(q, name);
    if (ACCESS(path, 0) != 0) {
        LOG1("%s not available, stock playback", path);
        return 0;
    }
    return 1;
}

// the renderer's own AVTransport Play, on 127.0.0.1:49152 (raw socket calls: no PLT entry needed)
#define PLAY_BODY "<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" " \
    "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:Play xmlns:u=\"urn:schemas-upnp-org:" \
    "service:AVTransport:1\"><InstanceID>0</InstanceID><Speed>1</Speed></u:Play></s:Body></s:Envelope>"
static int self_play(void) {
    int fd = sc3(SYS_SOCKET, 2, 1, 0);   // socket(AF_INET, SOCK_STREAM, 0)
    if (fd < 0) return fd;
    unsigned char sa[16] = {2, 0, 0xc0, 0x00, 127, 0, 0, 1};   // AF_INET, port 49152, 127.0.0.1
    int r = sc3(SYS_CONNECT, fd, (int)sa, 16);
    if (r == 0) {
        char *q = dc_put(cmd, "POST /control/AVTransport HTTP/1.1\r\nHost: 127.0.0.1:49152\r\n"
                              "Content-Type: text/xml; charset=\"utf-8\"\r\n"
                              "SOAPACTION: \"urn:schemas-upnp-org:service:AVTransport:1#Play\"\r\nContent-Length: ");
        q = dc_putu(q, sizeof PLAY_BODY - 1);
        q = dc_put(q, "\r\nConnection: close\r\n\r\n" PLAY_BODY);
        r = sc3(SYS_WRITE, fd, (int)cmd, q - cmd);
        if (r > 0) r = sc3(SYS_READ, fd, (int)cmd, 512);   // the answer comes once the renderer has handled it
    }
    sc3(SYS_CLOSE, fd, 0, 0);
    return r;
}

// the previous disc out (STOP, again for a resume stop), then the renderer's Play for the URL it now holds
static void *switcher(void *arg) {
    (void)arg;
    SEND_KEY(KEY_STOP, 200);
    int i;
    for (i = 0; i < 60 && disc_mounted(); i++) {
        USLEEP(250000);
        if (i == 12 || i == 32) SEND_KEY(KEY_STOP, 200);
    }
    int out = !disc_mounted();
    LOG2("previous disc %s (%d x 250 ms)", out ? "released" : "still loaded after 15 s", i);
    switching = 0;
    if (out) {
        USLEEP(1500000);   // the player closes the old disc (CLOSE, then HOME MENU) after /mnt/iso has gone
        LOG1("Play again through the renderer: %d", self_play());
    }
    return 0;
}
