// From oppo-dv-mkv (https://github.com/fandangos/oppo-dv-mkv), MIT licence, Copyright (c) 2026 fandangos: see
// LICENSE-oppo-dv-mkv next to this file.
//
// vidinfo: what the player decodes and what it sends out, over HTTP, for remote control apps and home automation; and
// the kernel log, kept (the player's own log buffer is so small that the video decoder's lines are gone within half a
// minute, and nobody else reads /proc/kmsg).
//
//   vidinfo serve [-p PORT] [-c CLIPROG] [-k KMSG]   run (foreground, log on stderr). Default port 8436; -k: another
//                                                    kernel log source (tests: a FIFO)
//
//   GET /info          JSON: the source (codec, size, frame rate, bit depth, HDR / Dolby Vision, layers), the HDMI
//                      output (mode, colour, HDR / Dolby Vision TV-led or player-led) and its audio (codec, channels,
//                      rate, mute; the main HDMI output, the driver's status does not cover HDMI 2). Answered from the
//                      driver's own status (fixed read-only driver CLI queries, never a command from the network) and
//                      the video decoder's kernel log lines. The driver's status is read again only when the kernel
//                      log moved since the last reading (a film starts, pauses or stops, the output or the TV changes),
//                      after 60 s, or on /info?fresh=1: a remote asking every few seconds during a film no longer runs
//                      the driver's CLI each time. "status_age" / "status_reads" say how old the reading is and how many
//                      there were. "audio": what the audio decoder plays (DSD, PCM, Dolby, DTS…: codec, rate, channels) and
//                      what goes out on each output (HDMI 1 and 2, S/PDIF, the analogue DAC), with the timing of the last
//                      start, read from the audio driver's own kernel log lines only (no query: some audio CLI commands
//                      of this firmware crash the kernel, 2026-11-24).
//   GET /audio         the "audio" block of /info alone, from the kernel log only: no driver query (cheap; for
//                      music players that ask often)
//   GET /log[?n=N]     the last N kernel log lines (default 300), with the uptime they came at. Lines of our own
//                      queries and two chatty, useless sources (the USB DAC's interrupt poll, eth0 promiscuous) are
//                      left out; ?all=1 keeps the query lines. ASCII (other bytes become '?').
//
// Only one program can read /proc/kmsg: what is read here is no longer in /proc/kmsg, but dmesg still shows the
// buffer as before.
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef VERSION
#define VERSION "dev"
#endif

// ---- kernel log ring ---------------------------------------------------------------------------------------------
#define NLINE 4096
#define LLEN 200
struct kline { double t; unsigned char q; char s[LLEN]; };
static struct kline ring[NLINE];
static unsigned long nlines;                    // lines ever stored (ring index = nlines % NLINE)
static unsigned long dropped;                   // noise lines not stored
#define NDEC 64
static struct kline dring[NDEC];                // the video decoder's lines, kept apart (a log flood does not push them out)
static unsigned long ndec;
#define NAUD 192
static struct kline aring[NAUD];                // the audio driver's lines, kept apart too
static unsigned long naud;
static int cli_broken;                          // a cliprog that would not end even when killed: no more queries
static int kfd = -1;
static char kpart[1024];
static int kplen;
static int qmode;                               // a query runs: its lines are flagged and copied to qbuf
static unsigned long ext_lines;                 // lines from anything but our queries (noise left out): the log moved
static char *qbuf;
static size_t qlen, qcap;

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void logf_(const char *fmt, ...)
{
    va_list ap;
    fprintf(stderr, "[%.2f] vidinfo: ", now());
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

static void qappend(const char *s, size_t n)
{
    if (qlen + n + 2 > qcap) {
        size_t c = qcap ? qcap * 2 : 65536;
        while (c < qlen + n + 2) c *= 2;
        char *b = realloc(qbuf, c);
        if (!b) return;
        qbuf = b; qcap = c;
    }
    memcpy(qbuf + qlen, s, n);
    qlen += n;
    qbuf[qlen++] = '\n';
    qbuf[qlen] = 0;
}

static int deco_line(const char *s);
static int aud_line(const char *s);
static int noise(const char *s)
{
    // the USB receiver's (XMOS XU216) chatter, but not its "xu216 info, …" lines: what it is given (usb_json)
    return (strstr(s, "xu216") && !strstr(s, "xu216 info,")) || strstr(s, "Promiscuous mode");
}

static void add_line(const char *s, int n)
{
    if (n >= 3 && s[0] == '<') {                // "<6>" priority
        const char *e = memchr(s, '>', n < 5 ? n : 5);
        if (e) { n -= (int)(e + 1 - s); s = e + 1; }
    }
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) n--;
    int i = 0;
    while (i < n && (s[i] == ' ' || s[i] == '\t')) i++;
    if (i == n) return;
    char tmp[LLEN];
    int m = n < LLEN - 1 ? n : LLEN - 1;
    memcpy(tmp, s, m); tmp[m] = 0;
    if (qmode) qappend(s, (size_t)n);
    if (noise(tmp)) { dropped++; return; }
    if (!qmode) ext_lines++;
    struct kline *k = &ring[nlines % NLINE];
    k->t = now(); k->q = (unsigned char)qmode;
    memcpy(k->s, tmp, (size_t)m + 1);
    nlines++;
    if (!qmode && deco_line(tmp)) { dring[ndec % NDEC] = *k; ndec++; }
    // The audio driver's lines are kept even while a query of ours runs: our queries print none of them (checked on
    // drv.hdmi.status: its "HDMI AUDIO u1Aud_Codec_Fmt= 0x1" has no colon), and a query every few seconds (a status
    // poll during music) otherwise lost the lines of a start: the outputs kept the format of the play before.
    if (aud_line(tmp)) { aring[naud % NAUD] = *k; naud++; }
}

static int kread(void)
{
    char b[8192];
    ssize_t r = read(kfd, b, sizeof b);
    if (r <= 0) return (int)r;
    for (ssize_t i = 0; i < r; i++) {
        if (b[i] == '\n') { add_line(kpart, kplen); kplen = 0; }
        else if (kplen < (int)sizeof kpart - 1) kpart[kplen++] = b[i];
    }
    return (int)r;
}

// ---- driver CLI queries (read-only commands only, fixed in this file) ------------------------------------------------
static const char *cliprog = "/usr/local/bin/cliprog";

// runs CLI lines (one cliprog: it takes about a second to start, whatever it runs); returns their kernel log output
// (malloc'd, may be empty), or NULL
static char *query(const char *cmd)
{
    if (kfd < 0 || cli_broken || access(cliprog, X_OK)) return NULL;
    int p[2];
    if (pipe(p)) return NULL;
    qlen = 0; if (qbuf) qbuf[0] = 0;
    qmode = 1;
    pid_t pid = fork();
    if (pid < 0) { close(p[0]); close(p[1]); qmode = 0; return NULL; }
    if (pid == 0) {
        int nul = open("/dev/null", O_WRONLY);
        dup2(p[0], 0); dup2(nul, 1); dup2(nul, 2);
        close(p[0]); close(p[1]);
        execl(cliprog, "cliprog", (char *)NULL);   /* kfd and the sockets are close-on-exec */
        _exit(127);
    }
    close(p[0]);
    char line[512];
    int n = snprintf(line, sizeof line, "%s\nquit\n", cmd);
    if (write(p[1], line, (size_t)n) < 0) { /* the child exits on EOF anyway */ }
    close(p[1]);
    // the output is in the log by the time cliprog is done; keep reading until 150 ms without a new line
    double t0 = now(), last = t0;
    int done = 0;
    while (now() - t0 < 4) {
        if (!done && waitpid(pid, NULL, WNOHANG) == pid) { done = 1; last = now(); }
        struct pollfd pf = { kfd, POLLIN, 0 };
        if (poll(&pf, 1, 30) > 0 && kread() > 0) last = now();
        if (done && now() - last > 0.15) break;
    }
    if (!done) {
        // A cliprog stuck in the kernel (a driver command that crashed it, 2026-11-24) does not die even from SIGKILL:
        // waiting for it would hang vidinfo for good. Wait 2 s at most, then stop querying (the kernel log goes on).
        kill(pid, SIGKILL);
        double k0 = now();
        while (waitpid(pid, NULL, WNOHANG) != pid) {
            if (now() - k0 > 2) { cli_broken = 1; logf_("'%s': cliprog does not end even when killed: no more driver queries", cmd); break; }
            usleep(50000);
        }
        if (!cli_broken) logf_("'%s': no end, stopped", cmd);
    }
    qmode = 0;
    return strdup(qbuf ? qbuf : "");
}

// ---- small parsers -------------------------------------------------------------------------------------------------
static const char *after(const char *b, const char *key)
{
    const char *p = b ? strstr(b, key) : NULL;
    return p ? p + strlen(key) : NULL;
}
static long num(const char *b, const char *key, long def)   // "key 12" / "key 0x1f" / "key = 0x1"
{
    const char *p = after(b, key);
    if (!p) return def;
    while (*p == ' ' || *p == '=' || *p == ':' || *p == '\t') p++;
    char *e;
    long v = strtol(p, &e, 0);
    return e == p ? def : v;
}
static void word(const char *b, const char *key, char *out, size_t sz)   // "key VALUE" up to a space or line end
{
    out[0] = 0;
    const char *p = after(b, key);
    if (!p) return;
    while (*p == ' ' || *p == '=' || *p == '\t') p++;
    size_t i = 0;
    while (p[i] && p[i] != ' ' && p[i] != '\n' && p[i] != '\r' && p[i] != ',' && i + 1 < sz) { out[i] = p[i]; i++; }
    out[i] = 0;
}
static void rest(const char *b, const char *key, char *out, size_t sz)   // "key" to the end of the line, trimmed
{
    out[0] = 0;
    const char *p = after(b, key);
    if (!p) return;
    while (*p == ' ' || *p == '=' || *p == '\t') p++;
    size_t i = 0;
    while (p[i] && p[i] != '\n' && p[i] != '\r' && i + 1 < sz) { out[i] = p[i]; i++; }
    while (i > 0 && out[i - 1] == ' ') i--;
    out[i] = 0;
}

// "RES_2160P_23_976HZ" -> 2160, 'p', 23.976; "RES_1080I50HZ" -> 1080, 'i', 50
static int parse_mode(const char *m, int *lines, char *scan, double *hz)
{
    const char *p = strstr(m, "RES_");
    if (!p) return 0;
    p += 4;
    char *e;
    long l = strtol(p, &e, 10);
    if (e == p || (*e != 'P' && *e != 'I')) return 0;
    *lines = (int)l; *scan = *e == 'P' ? 'p' : 'i';
    char r[16]; size_t i = 0;
    for (e++; *e && *e != 'H' && i + 1 < sizeof r; e++) if (*e != '_' || i) r[i++] = *e == '_' ? '.' : *e;
    r[i] = 0;
    *hz = atof(r);
    return 1;
}

// ---- the video decoder's kernel log lines (same reading as the Emby.Oppo plugin) ------------------------------------
// "[VDEC]: [H265-0]: u4H265NotiDataInfo, w:3840, h:2160, fps:1" per decoder (-0 base layer, -1 Dolby Vision
// enhancement layer), "ucBitMode:10", "HDR_Type : 1", "dolby HDR10/SDR source -> DOVI output", "Nfy Size Change start".
struct dec {
    int ok, width, height, fps_code, bits, enhancement, to_dv, complete;
    char codec[16], hdr[16];
    double at;
    int el_w, el_h;
};
static int deco_line(const char *s)
{
    return strstr(s, "NotiDataInfo") || strstr(s, "NotiHdrInfo") || strstr(s, "HDR_Type") || strstr(s, "ucBitMode") ||
           strstr(s, "DOVI output") || strstr(s, "Size Change start");
}
// a data line: tag (H265), layer (-1 none), w, h, fps code
static int data_line(const char *s, char *tag, size_t tsz, int *layer, int *w, int *h, int *fps)
{
    const char *d = strstr(s, "NotiDataInfo, w:");
    if (!d) return 0;
    const char *b = NULL;                        // the bracket group right before it
    for (const char *p = s; p < d; p++) if (*p == '[') b = p;
    if (!b) return 0;
    const char *c = strchr(b, ']');
    if (!c || c > d) return 0;
    size_t n = 0;
    *layer = -1;
    for (const char *p = b + 1; p < c && n + 1 < tsz; p++) {
        if (*p == '-') { *layer = atoi(p + 1); break; }
        tag[n++] = *p;
    }
    tag[n] = 0;
    return sscanf(d, "NotiDataInfo, w:%d, h:%d, fps:%d", w, h, fps) == 3;
}
static void decoder(struct dec *r)
{
    memset(r, 0, sizeof *r);
    // the kept decoder lines, oldest first
    const struct kline *L[NDEC];
    int n = 0;
    for (unsigned long i = ndec > NDEC ? ndec - NDEC : 0; i < ndec; i++) L[n++] = &dring[i % NDEC];
    char tag[16]; int layer, w, h, fps, base = -1;
    for (int i = n - 1; i >= 0 && base < 0; i--)
        if (data_line(L[i]->s, tag, sizeof tag, &layer, &w, &h, &fps) && layer <= 0) base = i;
    if (base < 0) return;
    for (int i = base >= 2 ? base - 2 : 0; i < n; i++) {
        const char *s = L[i]->s;
        if (data_line(s, tag, sizeof tag, &layer, &w, &h, &fps)) {
            if (layer > 0) {
                if (i < base) continue;
                r->enhancement = 1; r->el_w = w; r->el_h = h;
            } else if (i != base) continue;     // another film's base layer
            if (!r->ok || h > r->height) {
                r->ok = 1; r->width = w; r->height = h; r->fps_code = fps;
                if (layer <= 0) { snprintf(r->codec, sizeof r->codec, "%s", tag); r->at = L[i]->t; }
            }
            continue;
        }
        const char *p;
        if ((p = strstr(s, "ucBitMode:"))) { int b = atoi(p + 10); if (b > r->bits) r->bits = b; }
        if ((p = strstr(s, "HDR_Type"))) {
            p += 8; while (*p == ' ' || *p == ':') p++;
            snprintf(r->hdr, sizeof r->hdr, "%s", *p == '1' ? "HDR10" : *p == '0' ? "SDR" : "");
        }
        if (i > base && strstr(s, "-> DOVI output")) r->to_dv = 1;
        if (i > base && strstr(s, "Size Change start")) r->complete = 1;
    }
    if (r->enhancement) { snprintf(r->hdr, sizeof r->hdr, "Dolby Vision"); r->to_dv = 0; }
}

// ---- JSON --------------------------------------------------------------------------------------------------------
static char *out;
static size_t olen, ocap;
static void put(const char *fmt, ...)
{
    va_list ap;
    for (;;) {
        va_start(ap, fmt);
        int n = vsnprintf(out ? out + olen : NULL, out ? ocap - olen : 0, fmt, ap);
        va_end(ap);
        if (n < 0) return;
        if (out && olen + (size_t)n < ocap) { olen += (size_t)n; return; }
        size_t c = ocap ? ocap * 2 : 16384;
        while (c < olen + (size_t)n + 1) c *= 2;
        char *b = realloc(out, c);
        if (!b) return;
        out = b; ocap = c;
    }
}
static void put_str(const char *s)
{
    put("\"");
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') put("\\%c", c);
        else if (c < 0x20) put("\\u%04x", c);
        else if (c < 0x80) put("%c", c);
        else put("?");                           // the driver's text is ASCII; anything else is not trusted as UTF-8
    }
    put("\"");
}
static void kv_str(const char *k, const char *v, int comma) { put("\"%s\":", k); if (v && *v) put_str(v); else put("null"); if (comma) put(","); }

// ---- the audio driver's kernel log lines ----------------------------------------------------------------------------
// Seen on a UDP-205 (2026-11-24, DSF, FLAC 5.1 24/96, SACD disc image, Tidal FLAC 16/44 over DLNA; Denon on HDMI 2, TV
// on HDMI 1). A start: "DRV(0) receives PLAY command, 96.745613", "Load AUD_SACD_DEC1 Decode", the output setup
// "u1Aud_Codec_Fmt:[01:AVD_LPCM]->[0x09][09:AVD_DSD]/Fs[FS512_44K]/Ch[9][AUD_INPUT_5_1]", "AVD Decide Spdif Output =
// 0x0[0:PCM,1:RAW]", the analogue DAC "[ADAC] ADAC_SetFs(11[512_44.1K#DSD64], PCM->DSD) Src:2-CH", each HDMI output
// "schdmi: aud 2|_prAvd2AVInfo->e_aud_code = AVD_DSD" (… ui1_aud_out_ch_number = 6 CH, e_dsp_fs = FS512_44K,
// e_hdmi_fs = HDMI_FS_44K, bMuteHdmiAudio = 0), "AMUTE 2: AUDIO MUTE OFF"; a new sampling rate:
// "Sampling rate changed. sleep 2000ms."; playing: "(0) Real Play Notify, 99.188746". A stop: "DRV(0) receives STOP
// command" or "Aud decoder[0][0] Stop Command Done".
static int aud_line(const char *s)
{
    return strstr(s, "receives PLAY command") || strstr(s, "receives STOP command") || strstr(s, "Stop Command Done") ||
           strstr(s, "Real Play Notify") || strstr(s, "Load AUD_") || strstr(s, "u1Aud_Codec_Fmt:") ||
           strstr(s, "Decide Spdif Output") || strstr(s, "ADAC_SetFs(") || strstr(s, "AMUTE ") ||
           strstr(s, "Sampling rate changed. sleep") ||
           // the USB DAC input (usb_json): the receiver's rate and DSD mode, what the DAC is given and from where
           strstr(s, "xu216 info,") || strstr(s, "vMCU_Set_DSD(") || strstr(s, "ES9038_Set_Source(") ||
           strstr(s, "ES9038_Mute_2CH(") || strstr(s, "ES9038_Set_Volume_2CH(") ||
           (strstr(s, "schdmi: aud ") && (strstr(s, "e_aud_code") || strstr(s, "aud_out_ch_number") || strstr(s, "e_dsp_fs") ||
                                          strstr(s, "e_hdmi_fs") || strstr(s, "bMuteHdmiAudio")));
}

// "FS512_44K" (DSD64), "FS_96K", "HDMI_FS_44K", "512_44.1K#DSD64", " 96K" -> Hz (0: unknown)
static long fs_hz(const char *v)
{
    if (!v) return 0;
    if (strstr(v, "DSD256") || strstr(v, "2048_44")) return 11289600;
    if (strstr(v, "DSD128") || strstr(v, "1024_44")) return 5644800;
    if (strstr(v, "DSD64") || strstr(v, "512_44")) return 2822400;
    const char *p = v;
    while (*p && (*p < '0' || *p > '9')) p++;
    long k = strtol(p, NULL, 10);
    switch (k) { case 32: return 32000; case 44: return 44100; case 48: return 48000; case 88: return 88200; case 96: return 96000;
                 case 176: return 176400; case 192: return 192000; default: return 0; }
}
// the text in v between "open" and the next "close" (both after key, if given)
static void between(const char *v, const char *key, const char *open, const char *close, char *out, size_t sz)
{
    out[0] = 0;
    const char *p = key ? strstr(v, key) : v;
    if (!p || !(p = strstr(p, open))) return;
    p += strlen(open);
    const char *e = strstr(p, close);
    size_t n = e ? (size_t)(e - p) : strlen(p);
    if (n >= sz) n = sz - 1;
    memcpy(out, p, n); out[n] = 0;
}
static const char *decoder_name(const char *d)   // "SACD" of AUD_SACD_DEC1
{
    static const char *const map[][2] = { { "SACD", "DSD" }, { "PCM", "PCM" }, { "LPCM", "PCM" }, { "AC3", "Dolby Digital" },
        { "EAC3", "Dolby Digital Plus" }, { "DDP", "Dolby Digital Plus" }, { "MLP", "Dolby TrueHD" }, { "TRUEHD", "Dolby TrueHD" },
        { "DTS", "DTS" }, { "DTSHD", "DTS-HD" }, { "DTSHDMA", "DTS-HD MA" }, { "FLAC", "FLAC" }, { "MP3", "MP3" }, { "AAC", "AAC" } };
    for (unsigned i = 0; i < sizeof map / sizeof *map; i++) if (!strcmp(d, map[i][0])) return map[i][1];
    return d;
}
struct aport { int seen, ch, muted, mute_known, dsd; long hz; char codec[24]; double at; };
static void audio_json(void)
{
    const struct kline *L[NAUD];
    int n = 0;
    for (unsigned long i = naud > NAUD ? naud - NAUD : 0; i < naud; i++) L[n++] = &aring[i % NAUD];
    // the last start (PLAY command of the main decoder), and whether a stop came after it
    int start = -1, playing = 0;
    for (int i = 0; i < n; i++) {
        const char *s = L[i]->s;
        if (strstr(s, "DRV(0) receives PLAY command")) { start = i; playing = 1; }
        else if (strstr(s, "DRV(0) receives STOP command") || strstr(s, "Aud decoder[0][0] Stop Command Done")) playing = 0;
    }
    char dec[24] = "", codec[24] = "", fs[24] = "", chs[24] = "", v[64];
    double cmd_at = -1, play_at = -1;
    int waited = 0, spdif = -1;
    struct aport hdmi[3], dac;
    memset(hdmi, 0, sizeof hdmi); memset(&dac, 0, sizeof dac);
    char dac_mode[8] = "";
    // outputs keep their last setting (lines come only when it changes); the source is the last start's
    for (int i = 0; i < n; i++) {
        const char *s = L[i]->s, *p;
        int cur = i >= start && start >= 0;
        if (cur && (p = strstr(s, "receives PLAY command,"))) cmd_at = atof(p + 22);
        if (cur && (p = strstr(s, "Real Play Notify,")) && strstr(s, "(0)")) play_at = atof(p + 17);
        if (cur && strstr(s, "Sampling rate changed. sleep")) waited = 1;
        if (cur && (p = strstr(s, "Load AUD_"))) { between(p, NULL, "AUD_", "_DEC", v, sizeof v); snprintf(dec, sizeof dec, "%s", v); }
        if (cur && strstr(s, "u1Aud_Codec_Fmt:")) {
            between(s, "->", ":AVD_", "]", codec, sizeof codec);
            between(s, NULL, "/Fs[", "]", fs, sizeof fs);
            between(s, NULL, "AUD_INPUT_", "]", chs, sizeof chs);
            for (char *c = chs; *c; c++) if (*c == '_') *c = '.';
        }
        if ((p = strstr(s, "Decide Spdif Output ="))) spdif = (int)strtol(p + 21, NULL, 0);
        if ((p = strstr(s, "ADAC_SetFs("))) {
            between(p, NULL, "[", "]", v, sizeof v); dac.hz = fs_hz(v);
            between(p, "], ", "->", ")", dac_mode, sizeof dac_mode);
            if (!dac_mode[0]) between(p, NULL, "], ", ")", dac_mode, sizeof dac_mode);
            long c = num(s, "Src:", 0); if (c > 0) dac.ch = (int)c;    /* the "End." line gives no channels */
            dac.seen = 1; dac.at = L[i]->t;
        }
        if ((p = strstr(s, "schdmi: aud ")) && (p[12] == '1' || p[12] == '2')) {
            struct aport *h = &hdmi[p[12] - '0'];
            h->seen = 1; h->at = L[i]->t;
            if (strstr(s, "e_aud_code")) { word(s, "e_aud_code =", v, sizeof v); snprintf(h->codec, sizeof h->codec, "%s", strncmp(v, "AVD_", 4) ? v : v + 4); }
            if (strstr(s, "aud_out_ch_number")) h->ch = (int)num(s, "aud_out_ch_number =", 0);
            // DSD: the DSP's rate (FS512_44K, DSD64; the HDMI clock then says 44.1 kHz); PCM: the HDMI one
            if (strstr(s, "e_dsp_fs")) { word(s, "e_dsp_fs =", v, sizeof v); long hz = fs_hz(v); h->dsd = hz >= 2822400; if (h->dsd) h->hz = hz; }
            if (strstr(s, "e_hdmi_fs") && !h->dsd) { word(s, "e_hdmi_fs =", v, sizeof v); h->hz = fs_hz(v); }
            if (strstr(s, "bMuteHdmiAudio")) { h->muted = num(s, "bMuteHdmiAudio =", 0) != 0; h->mute_known = 1; }
        }
        if ((p = strstr(s, "AMUTE ")) && (p[6] == '1' || p[6] == '2')) {
            struct aport *h = &hdmi[p[6] - '0'];
            h->seen = 1; h->mute_known = 1; h->muted = strstr(s, "MUTE ON") != NULL; h->at = L[i]->t;
        }
    }
    put("\"audio\":{\"playing\":%s,", start >= 0 && playing ? "true" : "false");
    kv_str("decoder", dec[0] ? decoder_name(dec) : NULL, 1);
    put("\"source\":{");
    kv_str("codec", codec, 1);
    long shz = fs_hz(fs);
    if (shz) put("\"rate\":%ld,", shz); else put("\"rate\":null,");
    kv_str("channels", chs, 0);
    put("},\"outputs\":{");
    for (int k = 1; k <= 2; k++) {
        struct aport *h = &hdmi[k];
        put("\"hdmi%d\":", k);
        if (!h->seen) put("null,");
        else {
            put("{"); kv_str("codec", h->codec, 1);
            if (h->ch) put("\"channels\":%d,", h->ch); else put("\"channels\":null,");
            if (h->hz) put("\"rate\":%ld,", h->hz); else put("\"rate\":null,");
            if (h->mute_known) put("\"muted\":%s,", h->muted ? "true" : "false"); else put("\"muted\":null,");
            put("\"age\":%.1f},", now() - h->at);
        }
    }
    put("\"spdif\":");
    if (spdif < 0) put("null,"); else put_str(spdif == 0 ? "PCM" : spdif == 1 ? "bitstream" : "re-encoded"), put(",");
    put("\"analog\":");
    if (!dac.seen) put("null");
    else {
        put("{"); kv_str("mode", dac_mode, 1);
        if (dac.hz) put("\"rate\":%ld,", dac.hz); else put("\"rate\":null,");
        if (dac.ch) put("\"channels\":%d", dac.ch); else put("\"channels\":null");
        put("}");
    }
    put("},\"start\":");
    if (cmd_at < 0) put("null");
    else {
        put("{\"command_at\":%.3f,", cmd_at);
        if (play_at >= cmd_at) put("\"playing_at\":%.3f,\"seconds\":%.3f,", play_at, play_at - cmd_at); else put("\"playing_at\":null,\"seconds\":null,");
        put("\"rate_change_wait\":%s}", waited ? "true" : "false");
    }
    put(",\"lines\":%lu},", naud);
}

// ---- the USB DAC input (XMOS XU216 receiver -> ES9038PRO DAC) ------------------------------------------------------
// Seen on a UDP-205 fed by a Zidoo over USB (2026-11-26): on each change of what it is given the driver logs
// "adac_xu216_i2c_irq_det:xu216 info, sample rate is 0x8." (the USB word rate: 0 44.1, 1 48, 2 88.2, 3 96, 4 176.4,
// 5 192, 6 352.8, 8 705.6 kHz; 7 and 9 taken as 384 and 768) and "xu216 info, DSD_MODE 0x2." (0 PCM, 2 native DSD:
// its rate is the word rate x 32, so 0x8 is DSD512; 1 taken as DoP), then the DAC's microcontroller says what the DAC
// is given, "[ADAC][MCU_Rx] vMCU_Set_DSD(Lo)--DSD" or "(Hi)--PCM", about 2.6 s after the start of a track. The DAC's
// source is "ES9038: ES9038_Set_Source(1-XMOS(PCM/DSD)->DAC)" (0-MT8581: the player's own decoder), its mute
// "ES9038_Mute_2CH(unMute)" / "(  Mute)" and its volume "ES9038_Set_Volume_2CH(100[0x06])" (100: nothing taken off).
// Nothing is logged again while the same format goes on.
static void usb_json(void)
{
    static const long rates[] = { 44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000, 705600, 768000 };
    long code = -1, mode = -1, mqa = -1, vol = -1;
    double rate_at = -1, mode_at = -1, dsd_at = -1, mute_at = -1, src_at = -1;
    const char *dac = NULL, *src = NULL;
    int muted = -1;
    for (unsigned long i = naud > NAUD ? naud - NAUD : 0; i < naud; i++) {
        const struct kline *k = &aring[i % NAUD];
        const char *s = k->s, *p;
        if ((p = strstr(s, "sample rate is 0x"))) { code = strtol(p + 15, NULL, 16); rate_at = k->t; }
        else if ((p = strstr(s, "DSD_MODE 0x"))) { mode = strtol(p + 9, NULL, 16); mode_at = k->t; }
        else if ((p = strstr(s, "XU216_MQA_AUTH_STATE 0x"))) mqa = strtol(p + 21, NULL, 16);
        else if ((p = strstr(s, "vMCU_Set_DSD("))) { if (strstr(p, "--DSD")) dac = "DSD"; else if (strstr(p, "--PCM")) dac = "PCM"; dsd_at = k->t; }
        else if ((p = strstr(s, "ES9038_Set_Source("))) { src = p[18] == '1' ? "USB" : "player"; src_at = k->t; }
        else if ((p = strstr(s, "ES9038_Mute_2CH("))) { muted = strstr(p, "unMute") ? 0 : 1; mute_at = k->t; }
        else if ((p = strstr(s, "ES9038_Set_Volume_2CH("))) vol = strtol(p + 22, NULL, 10);
    }
    long hz = code >= 0 && code < 10 ? rates[code] : 0;
    put("\"usb\":{");
    if (code >= 0) put("\"rate_code\":%ld,", code); else put("\"rate_code\":null,");
    if (hz) put("\"rate\":%ld,", hz); else put("\"rate\":null,");
    if (mode >= 0) put("\"dsd_mode\":%ld,", mode); else put("\"dsd_mode\":null,");
    kv_str("format", mode == 0 ? "PCM" : mode == 2 ? "DSD" : mode == 1 ? "DoP" : NULL, 1);
    if (hz && mode == 2) put("\"dsd\":\"DSD%ld\",", (hz * 32 + 22050) / 44100);
    else if (hz && mode == 1) put("\"dsd\":\"DSD%ld\",", (hz * 16 + 22050) / 44100);
    else put("\"dsd\":null,");
    if (mqa >= 0) put("\"mqa\":%ld,", mqa); else put("\"mqa\":null,");
    if (rate_at >= 0 || mode_at >= 0) put("\"age\":%.1f,", now() - (rate_at > mode_at ? rate_at : mode_at)); else put("\"age\":null,");
    put("\"dac\":{");
    kv_str("source", src, 1);
    if (src_at >= 0) put("\"source_age\":%.1f,", now() - src_at); else put("\"source_age\":null,");
    kv_str("mode", dac, 1);
    if (dsd_at >= 0) put("\"mode_age\":%.1f,", now() - dsd_at); else put("\"mode_age\":null,");
    if (muted >= 0) put("\"muted\":%s,", muted ? "true" : "false"); else put("\"muted\":null,");
    if (mute_at >= 0) put("\"mute_age\":%.1f,", now() - mute_at); else put("\"mute_age\":null,");
    if (vol >= 0) put("\"volume\":%ld", vol); else put("\"volume\":null");
    put("}},");
}

static const char *codec_name(const char *tag)
{
    if (!strcmp(tag, "H265")) return "HEVC";
    if (!strcmp(tag, "H264")) return "AVC";
    if (!strcmp(tag, "WMV")) return "VC-1";
    if (!strcmp(tag, "MPV") || !strcmp(tag, "MPEG2")) return "MPEG-2";
    return tag;
}
static double fps_of(int code)
{
    static const double r[] = { 0, 23.976, 24, 25, 29.97, 30, 50, 59.94, 60 };
    return code > 0 && code < 9 ? r[code] : 0;
}
static const char *colorspace(const char *v)
{
    if (strstr(v, "YCBCR_422")) return "YCbCr 4:2:2";
    if (strstr(v, "YCBCR_444")) return "YCbCr 4:4:4";
    if (strstr(v, "YCBCR_420")) return "YCbCr 4:2:0";
    if (strstr(v, "RGB")) return "RGB";
    return v;
}
static int deep_bits(const char *v)
{
    if (strstr(v, "NO_DEEP")) return 8;
    if (strstr(v, "10")) return 10;
    if (strstr(v, "12")) return 12;
    if (strstr(v, "16")) return 16;
    return 0;
}

// The status queries and the line each answer starts with (in this order in the output). cliprog's answers reach the
// log all at once when it is done, and the kernel's log buffer keeps about 24 KB: a round must stay well under it.
// The main round (about 11 KB) always; the decoder and the plane's data (up to 15 KB: the decoder adds a 7 KB frame
// buffer dump with some films) only when the decoder's own log lines are missing.
// Q1's answer reaches the log in one burst; during a Dolby Vision film it can overflow the kernel's buffer and lose its
// first lines (2026-11-24, after v2.2.0: "VDP[0]" and "Enable = 2" gone two readings out of three, so no film was
// seen). The main plane, the one that matters most, is asked last; the enhancement layer's plane first.
static const char *const Q1 = "drv.vdp.st 1\ndrv.hdmi.status\ndrv.vdp.st 0";
static const char *const M1[] = { "VDP[1]", "HDMI status", "VDP[0]" };
enum { S_V1, S_HD, S_V0 };
static const char *const Q2 = "drv.mpv.st 0\ndrv.vdp.data 0";
static const char *const M2[] = { "[VDEC]:", "VdpData[0]" };
static void split(const char *all, const char *const *mark, int nq, char **seg)
{
    const char *at[8];
    const char *from = all;
    for (int i = 0; i < nq; i++) {
        const char *p = all ? strstr(from, mark[i]) : NULL;
        at[i] = p;
        if (p) from = p + strlen(mark[i]);
    }
    for (int i = 0; i < nq; i++) {
        seg[i] = NULL;
        if (!at[i]) continue;
        const char *e = NULL;
        for (int j = i + 1; j < nq && !e; j++) e = at[j];
        if (!e) e = at[i] + strlen(at[i]);
        seg[i] = strndup(at[i], (size_t)(e - at[i]));
    }
}

// The driver's status, kept between readings. A reading runs cliprog: about a second, and some 300 log lines that push
// everything else out of the player's own small log buffer. While a film plays steadily the kernel log is silent
// (UDP-205, 2026-11-24: lines come with a start, a pause, a stop, an output or TV change), so the status is read again
// only when lines came in since the last reading, and at the latest after STATUS_MAX_AGE. Should something log all the
// time, readings that find nothing new space themselves out (up to 30 s apart) until one finds a change.
#define STATUS_MAX_AGE 60.0
static char *st_all, *st_all2;                  // the last answers to Q1 and Q2 (Q2 only when it was needed)
static int st_q2;                               // Q2 was asked with this Q1
static unsigned long st_ext;                    // ext_lines at the last reading
static double st_at = -1, st_gap = 1.5;         // when (-1: never); least time between readings while lines come in
static unsigned long st_reads;
static char st_sig[512];                        // what the last reading said, in short (did it change?)

static void status_sig(char *sig, size_t sz, const char *all)
{
    char *sg[3];
    split(all, M1, 3, sg);
    const char *v0 = sg[S_V0], *v1 = sg[S_V1], *hd = sg[S_HD];
    char mode[40], cs[40], dc[40], ac[24], fs[24], sink[64];
    word(hd, "HDMI output resolution =", mode, sizeof mode);
    word(hd, "HDMI output colorspace =", cs, sizeof cs);
    word(hd, "HDMI output deepcolor =", dc, sizeof dc);
    word(hd, "HDMI output audio Codec =", ac, sizeof ac);
    word(hd, "HDMI output Audio Fs =", fs, sizeof fs);
    rest(hd, "_bMonitorName =", sink, sizeof sink);
    snprintf(sig, sz, "%ld %ld %ld %ld %ld %ld %ld|%s %s %s %d %ld %ld %ld %ld %ld|%s %ld %s %ld %ld %ld|%s",
             num(v0, "Enable =", -1), num(v0, "Ready-to-play =", 0), num(v0, "STC valid =", 0), num(v1, "Enable =", -1),
             num(v0, "DolbySrcType", -1), num(v0, "DynamicRangeType", -1), num(v1, "DolbySrcType", -1),
             mode, cs, dc, hd && strstr(hd, "HPD ON") != NULL, num(hd, "[HDMI]_fgDolbyHdrEnable =", 0),
             num(hd, "_fgLowLatencyDolbyVisionEnable =", 0), num(hd, "[HDMI]_bStaticHdrStatus =", 0),
             num(hd, "_fgHdrPlusEnable =", 0), num(hd, "[HDMI]_fgBT2020Enable =", 0),
             ac, num(hd, "HDMI output audio Channel Number =", -1), fs, num(hd, "bMuteHdmiAudio =", 0),
             num(hd, "_fgDrvSetHDMIAudioMuteOnly =", 0), num(hd, "_fgHDMIAVMute =", 0), sink);
    for (int i = 0; i < 3; i++) free(sg[i]);
}

// Q1 read again when needed (fresh: asked by the client)
static void read_status(int fresh)
{
    double t = now();
    int why = st_at < 0 ? 1 : fresh ? 2 : t - st_at >= STATUS_MAX_AGE ? 3 : ext_lines != st_ext && t - st_at >= st_gap ? 4 : 0;
    if (!why) return;
    free(st_all); free(st_all2);
    st_all = query(Q1); st_all2 = NULL; st_q2 = 0;
    st_ext = ext_lines; st_at = now(); st_reads++;
    char sig[sizeof st_sig];
    status_sig(sig, sizeof sig, st_all);
    if (strcmp(sig, st_sig)) st_gap = 1.5;                         // something changed: follow it closely
    else if (why == 4) st_gap = st_gap * 2 > 30 ? 30 : st_gap * 2;  // lines, but nothing new: they are not about us
    memcpy(st_sig, sig, sizeof sig);
}

static void build_info(int fresh)
{
    olen = 0;
    read_status(fresh);
    char *sg[3], *sg2[2] = { NULL, NULL };
    split(st_all, M1, 3, sg);
    char *v0 = sg[S_V0], *v1 = sg[S_V1], *hd = sg[S_HD];
    struct dec d;
    decoder(&d);
    long en0 = num(v0, "Enable =", -1), en1 = num(v1, "Enable =", -1);
    // a film (not the screen saver, which also shows on the video plane): synced, ready to play
    int playing = en0 == 2 && num(v0, "Ready-to-play =", 0) == 1 && num(v0, "STC valid =", 0) == 1;
    // the decoder's and the plane's data, once per reading of the status, when the decoder's own lines are missing
    if (playing && !d.ok && !st_q2) { st_all2 = query(Q2); st_q2 = 1; }
    if (playing && !d.ok) split(st_all2, M2, 2, sg2);
    char *m0 = sg2[0], *vd = sg2[1];
    long pw = num(vd, "PicW=", 0), ph = num(vd, "PicH=", 0);   // the plane's picture (the decoder's, if no data)
    if (pw <= 0 || ph <= 0) { pw = num(m0, "u4PicWidth=", 0); ph = num(m0, "u4PicHeight=", 0); }
    char fps_src[8] = "";
    double fps = 0;
    if (playing && d.ok && fps_of(d.fps_code) > 0) { fps = fps_of(d.fps_code); snprintf(fps_src, sizeof fps_src, "decoder"); }
    else if (playing && vd) {                                  // the plane's input period (90 kHz clock)
        long per = num(vd, "InStcPeriod=", 0);
        if (per > 0) {
            static const double std_rates[] = { 23.976, 24, 25, 29.97, 30, 50, 59.94, 60 };
            fps = 90000.0 / per;
            for (unsigned i = 0; i < sizeof std_rates / sizeof *std_rates; i++)
                if (fps > std_rates[i] - 0.01 && fps < std_rates[i] + 0.01) fps = std_rates[i];
            snprintf(fps_src, sizeof fps_src, "plane");
        }
    }

    put("{\"vidinfo\":1,\"version\":"); put_str(VERSION); put(",\"uptime\":%.1f,", now());
    put("\"cli\":%s,\"playing\":%s,\"status_age\":%.1f,\"status_reads\":%lu,", v0 ? "true" : "false",
        playing ? "true" : "false", now() - st_at, st_reads);

    // source
    put("\"source\":{");
    int w = 0, h = 0;
    if (playing && d.ok) { w = d.width; h = d.height; }
    else if (playing && pw > 0 && ph > 0) { w = (int)pw; h = (int)ph; }
    int layers = playing ? ((d.ok && d.enhancement) || en1 == 2 ? 2 : 1) : 0;
    // Without the decoder's lines (it started before vidinfo), from the plane's status. Seen on a UDP-205 in player-led
    // Dolby Vision output: DolbySrcType 3 Dolby Vision source, 16 SDR source and 17 HDR10 source turned into Dolby
    // Vision, 0 no Dolby Vision processing; DynamicRangeType 1 HDR10 (PQ), 0 SDR or a Dolby Vision base layer. Picture
    // coding type 21 HEVC, 10 VC-1.
    long dst = num(v0, "DolbySrcType", -1), drt = num(v0, "DynamicRangeType", -1), ct = num(vd, "Picture Coding Type=", -1);
    const char *pl_codec = ct == 21 ? "HEVC" : ct == 10 ? "VC-1" : NULL;
    const char *pl_hdr = dst == 3 ? "Dolby Vision" : dst == 17 ? "HDR10" : dst == 16 ? "SDR" : drt == 1 ? "HDR10" : drt == 0 ? "SDR" : NULL;
    // Blu-ray and DVD video (VC-1, AVC, MPEG-2) is SDR, 8 bits: their decoders write no HDR / bit depth lines
    int sdr_codec = d.ok ? strcmp(d.codec, "H265") != 0 : pl_codec && strcmp(pl_codec, "HEVC") != 0;
    // The main plane says a Dolby Vision source too (DolbySrcType 3): used when the enhancement layer's plane is not in
    // the answer (the first lines of a reading can be lost, and that plane is asked first)
    const char *hdr = !playing ? "" : layers == 2 || dst == 3 ? "Dolby Vision" : d.ok && d.hdr[0] ? d.hdr : sdr_codec ? "SDR"
                    : !d.ok && pl_hdr ? pl_hdr : "";
    if (playing && sdr_codec && !d.bits) d.bits = 8;
    if (playing && !d.ok && hdr[0] && strcmp(hdr, "SDR")) d.bits = 10;   // HDR10 and Dolby Vision are 10 bits
    kv_str("codec", !playing ? NULL : d.ok ? codec_name(d.codec) : pl_codec, 1);
    put("\"width\":%d,\"height\":%d,", w, h);
    if (fps > 0) put("\"fps\":%.3f,", fps); else put("\"fps\":null,");
    kv_str("fps_from", fps_src, 1);
    if (playing && d.bits) put("\"bits\":%d,", d.bits); else put("\"bits\":null,");
    kv_str("hdr", hdr, 1);
    put("\"layers\":%d,", layers);
    if (layers == 2) {
        long ew = num(v1, "Disp = (", 0), eh = 0;
        const char *p = after(v1, "Disp = (");
        if (p && (p = strchr(p, ','))) eh = strtol(p + 1, NULL, 10);
        if (d.ok && d.enhancement) { ew = d.el_w; eh = d.el_h; }
        put("\"enhancement_layer\":{\"width\":%ld,\"height\":%ld},", ew, eh);
    }
    put("\"to_dolby_vision\":%s,", playing && (d.ok ? d.to_dv : dst == 16 || dst == 17) ? "true" : "false");
    long rate = num(m0, "u8BitrateData=", 0);
    if (playing && rate > 0) put("\"bitrate\":%ld,", rate); else put("\"bitrate\":null,");
    if (d.ok) put("\"decoder_lines_age\":%.1f", now() - d.at); else put("\"decoder_lines_age\":null");
    put("},");

    // HDMI output
    char mode[40], cs[40], dc[40], sink[64], rx[64];
    word(hd, "HDMI output resolution =", mode, sizeof mode);
    word(hd, "HDMI output colorspace =", cs, sizeof cs);
    word(hd, "HDMI output deepcolor =", dc, sizeof dc);
    rest(hd, "_bMonitorName =", sink, sizeof sink);
    word(hd, "SI_HDMI_RECEIVER_STATUS =", rx, sizeof rx);
    int lines = 0; char scan = 0; double hz = 0;
    int hpd = hd && strstr(hd, "HPD ON") != NULL;
    long dv = num(hd, "[HDMI]_fgDolbyHdrEnable =", 0), ll = num(hd, "_fgLowLatencyDolbyVisionEnable =", 0);
    long st = num(hd, "[HDMI]_bStaticHdrStatus =", 0), hp = num(hd, "_fgHdrPlusEnable =", 0), bt = num(hd, "[HDMI]_fgBT2020Enable =", 0);
    put("\"output\":{\"connected\":%s,", hd ? (hpd ? "true" : "false") : "null");
    if (parse_mode(mode, &lines, &scan, &hz)) put("\"resolution\":\"%d%c\",\"refresh\":%.3f,", lines, scan, hz);
    else put("\"resolution\":null,\"refresh\":null,");
    kv_str("mode", mode, 1);
    kv_str("colorspace", cs[0] ? colorspace(cs) : NULL, 1);
    int bits = strstr(cs, "422") ? 12 : dc[0] ? deep_bits(dc) : 0;   // YCbCr 4:2:2 always carries 12 bits over HDMI
    if (bits) put("\"bits\":%d,", bits); else put("\"bits\":null,");
    put("\"bt2020\":%s,", bt ? "true" : "false");
    kv_str("hdr", !hd ? NULL : dv ? "Dolby Vision" : ll ? "Dolby Vision (player-led)" : hp ? "HDR10+" : st ? "HDR" : "SDR", 1);
    kv_str("sink", sink, 1);
    kv_str("receiver", rx, 0);
    put("},");

    // HDMI audio
    char ac[24], fs[24];
    word(hd, "HDMI output audio Codec =", ac, sizeof ac);
    word(hd, "HDMI output Audio Fs =", fs, sizeof fs);
    long ch = num(hd, "HDMI output audio Channel Number =", -1);
    long mute = num(hd, "bMuteHdmiAudio =", 0) | num(hd, "_fgDrvSetHDMIAudioMuteOnly =", 0), avm = num(hd, "_fgHDMIAVMute =", 0);
    int rate_hz = 0;
    const char *f = strstr(fs, "FS_");
    if (f) { rate_hz = atoi(f + 3); if (strstr(f, "44")) rate_hz = 44100; else if (strstr(f, "88")) rate_hz = 88200;
             else if (strstr(f, "176")) rate_hz = 176400; else rate_hz *= 1000; }
    put("\"audio_out\":{\"port\":\"HDMI 1\",");   // the driver's status covers the video output only (not HDMI 2, audio)
    kv_str("codec", ac, 1);
    if (ch >= 0) put("\"channels\":%ld,", ch); else put("\"channels\":null,");
    if (rate_hz) put("\"sample_rate\":%d,", rate_hz); else put("\"sample_rate\":null,");
    put("\"muted\":%s,\"av_mute\":%s},", mute ? "true" : "false", avm ? "true" : "false");

    // what the audio decoder plays and each output gets (kernel log)
    audio_json();
    usb_json();

    // as the driver gave them
    put("\"raw\":{\"vdp0\":{\"enable\":%ld,\"dynamic_range_type\":%ld,\"dolby_src_type\":%ld,\"output_mode\":%ld,"
        "\"coding_type\":%ld,\"color_primaries\":%ld,\"in_frame_rate\":%ld,\"in_stc_period\":%ld},",
        en0, num(v0, "DynamicRangeType", -1), num(v0, "DolbySrcType", -1), num(v0, "Output Mode =", -1),
        num(vd, "Picture Coding Type=", -1), num(vd, "Color Primaries=", -1), num(vd, "InFrameRate=", -1), num(vd, "InStcPeriod=", -1));
    put("\"vdp1\":{\"enable\":%ld,\"dynamic_range_type\":%ld,\"dolby_src_type\":%ld},",
        en1, num(v1, "DynamicRangeType", -1), num(v1, "DolbySrcType", -1));
    put("\"hdmi\":{\"dolby_hdr\":%ld,\"low_latency_dv\":%ld,\"static_hdr\":%ld,\"hdr10plus\":%ld,\"bt2020\":%ld}},", dv, ll, st, hp, bt);

    // the decoder lines this is read from
    put("\"decoder_lines\":[");
    int nd = 0;
    for (unsigned long i = ndec > 24 ? ndec - 24 : 0; i < ndec; i++) {
        const struct kline *k = &dring[i % NDEC];
        put("%s{\"t\":%.2f,\"line\":", nd++ ? "," : "", k->t); put_str(k->s); put("}");
    }
    put("]}\n");
    for (int i = 0; i < 3; i++) free(sg[i]);
    free(sg2[0]); free(sg2[1]);
}

// ---- HTTP ----------------------------------------------------------------------------------------------------------
static void send_all(int fd, const char *b, size_t n)
{
    while (n > 0) {
        ssize_t w = send(fd, b, n, MSG_NOSIGNAL);
        if (w <= 0) return;
        b += w; n -= (size_t)w;
    }
}
static void reply(int fd, int code, const char *type, const char *body, size_t n)
{
    char h[256];
    int k = snprintf(h, sizeof h, "HTTP/1.0 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\n"
                     "Access-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n", code, code == 200 ? "OK" : "Not Found", type, n);
    send_all(fd, h, (size_t)k);
    send_all(fd, body, n);
}
static void client(int fd)
{
    struct timeval tv = { 2, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    char req[2048];
    size_t n = 0;
    while (n < sizeof req - 1) {
        ssize_t r = recv(fd, req + n, sizeof req - 1 - n, 0);
        if (r <= 0) break;
        n += (size_t)r; req[n] = 0;
        if (strstr(req, "\r\n\r\n") || strstr(req, "\n\n")) break;
    }
    req[n] = 0;
    char path[256] = "";
    if (sscanf(req, "GET %255s", path) != 1) { reply(fd, 404, "text/plain", "GET only\n", 9); return; }
    if (!strcmp(path, "/info") || !strncmp(path, "/info?", 6)) {
        build_info(strstr(path, "fresh=1") != NULL);
        reply(fd, 200, "application/json", out, olen);
    } else if (!strcmp(path, "/audio")) {
        olen = 0;
        put("{\"vidinfo\":1,\"version\":"); put_str(VERSION); put(",\"uptime\":%.1f,", now());
        audio_json();
        usb_json();
        if (olen && out[olen - 1] == ',') olen--;
        put("}\n");
        reply(fd, 200, "application/json", out, olen);
    } else if (!strcmp(path, "/log") || !strncmp(path, "/log?", 5)) {
        const char *q = strchr(path, '?');
        long want = 300;
        int all = 0;
        if (q) {
            const char *p = strstr(q, "n=");
            if (p) want = strtol(p + 2, NULL, 10);
            all = strstr(q, "all=1") != NULL;
        }
        if (want <= 0 || want > NLINE) want = NLINE;
        olen = 0;
        unsigned long first = nlines > NLINE ? nlines - NLINE : 0, from = nlines;
        long k = 0;
        while (from > first && k < want) { from--; if (all || !ring[from % NLINE].q) k++; }
        put("# vidinfo %s, uptime %.1f, %lu lines read, %lu noise lines not kept\n", VERSION, now(), nlines, dropped);
        for (unsigned long i = from; i < nlines; i++) {
            const struct kline *l = &ring[i % NLINE];
            if (all || !l->q) {
                char a[LLEN];
                size_t j = 0;
                for (; l->s[j] && j + 1 < sizeof a; j++) a[j] = (unsigned char)l->s[j] < 0x80 ? l->s[j] : '?';
                a[j] = 0;
                put("%9.2f%s %s\n", l->t, l->q ? "q" : " ", a);
            }
        }
        reply(fd, 200, "text/plain; charset=us-ascii", out, olen);
    } else {
        static const char help[] = "vidinfo " VERSION ": GET /info[?fresh=1] (JSON: source, HDMI output, audio), /audio (audio only, no driver query), /log?n=300 (kernel log)\n";
        reply(fd, strcmp(path, "/") ? 404 : 200, "text/plain", help, sizeof help - 1);
    }
}

int main(int argc, char **argv)
{
    int port = 8436;
    const char *kmsg = "/proc/kmsg";
    if (argc < 2 || strcmp(argv[1], "serve")) {
        fprintf(stderr, "usage: vidinfo serve [-p PORT] [-c CLIPROG] [-k KMSG]\n");
        return 2;
    }
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-c") && i + 1 < argc) cliprog = argv[++i];
        else if (!strcmp(argv[i], "-k") && i + 1 < argc) kmsg = argv[++i];
    }
    signal(SIGPIPE, SIG_IGN);
    kfd = open(kmsg, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (kfd < 0) logf_("%s: %s (no kernel log, no driver status)", kmsg, strerror(errno));
    int lfd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0), one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = { 0 };
    a.sin_family = AF_INET; a.sin_port = htons((unsigned short)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (lfd < 0 || bind(lfd, (struct sockaddr *)&a, sizeof a) || listen(lfd, 8)) {
        logf_("port %d: %s", port, strerror(errno));
        return 1;
    }
    logf_("%s on port %d (cliprog %s)", VERSION, port, access(cliprog, X_OK) ? "missing" : cliprog);
    for (;;) {
        struct pollfd pf[2] = { { kfd, POLLIN, 0 }, { lfd, POLLIN, 0 } };
        int r = poll(kfd >= 0 ? pf : pf + 1, kfd >= 0 ? 2 : 1, -1);
        if (r < 0) { if (errno == EINTR) continue; logf_("poll: %s", strerror(errno)); return 1; }
        if (kfd >= 0 && (pf[0].revents & POLLIN)) while (kread() > 0) { }
        if (pf[1].revents & POLLIN) {
            int c = accept4(lfd, NULL, NULL, SOCK_CLOEXEC);
            if (c >= 0) { client(c); close(c); }
        }
    }
}
