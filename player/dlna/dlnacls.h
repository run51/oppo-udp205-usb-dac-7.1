// Player patch, DLNA disc images: the pure helpers of the hook (omdlna.c), also built on the host by test_dlna.c.
// Derived from oppo-dv-mkv src/dlnaiso/hook/dmrhook.c (MIT, (c) 2026 fandangos, see LICENSE-oppo-dv-mkv): the
// classification (MIME, extension, BDMV / VIDEO_TS path part) is fandangos's, unchanged; dc_seek_arg is ours (the
// fork's Seek, bb3d197); dc_kind / dc_safe only gather what dmr_try() tested inline.
#ifndef DLNACLS_H
#define DLNACLS_H

static int dc_lc(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static int dc_slen(const char *s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}

// a[0..n) equals the lower-case string b, ignoring case
static int dc_ieq(const char *a, int n, const char *b) {
    for (int i = 0; i < n; i++)
        if (!b[i] || dc_lc(a[i]) != b[i]) return 0;
    return b[n] == 0;
}

// protocolInfo "http-get:*:MIME:..."
static int dc_iso_mime(const char *pi) {
    if (!pi) return 0;
    int f = 0;
    while (*pi && f < 2) {
        if (*pi == ':') f++;
        pi++;
    }
    if (f < 2) return 0;
    int n = 0;
    while (pi[n] && pi[n] != ':' && pi[n] != ';') n++;
    return dc_ieq(pi, n, "video/iso") || dc_ieq(pi, n, "video/x-iso") || dc_ieq(pi, n, "application/x-iso9660-image") ||
           dc_ieq(pi, n, "application/x-iso-image") || dc_ieq(pi, n, "application/x-cd-image");
}

// extension of the last path segment (query and fragment ignored)
static int dc_iso_url(const char *u) {
    int end = 0;
    while (u[end] && u[end] != '?' && u[end] != '#') end++;
    int dot = -1;
    for (int i = end - 1; i >= 0 && u[i] != '/'; i--)
        if (u[i] == '.') { dot = i; break; }
    if (dot < 0) return 0;
    const char *e = u + dot + 1;
    int n = end - dot - 1;
    return dc_ieq(e, n, "iso") || dc_ieq(e, n, "blurayiso") || dc_ieq(e, n, "dvdiso");
}

// a/n starts with the lower-case path part b ("bdmv"), followed by '/' or the end
static int dc_ipart(const char *a, int n, const char *b) {
    int i;
    for (i = 0; b[i]; i++)
        if (i >= n || dc_lc(a[i]) != b[i]) return 0;
    return i == n || a[i] == '/';
}

// a file in a Blu-ray or DVD folder, or the BDMV / VIDEO_TS folder itself (query and fragment ignored)
static int dc_disc_path(const char *u) {
    int end = 0;
    while (u[end] && u[end] != '?' && u[end] != '#') end++;
    for (int i = 0; i < end; i++)
        if (u[i] == '/' && (dc_ipart(u + i + 1, end - i - 1, "bdmv") || dc_ipart(u + i + 1, end - i - 1, "video_ts")))
            return 1;
    return 0;
}

// what dmr_try() takes over: 0 not a disc (stock playback), 1 a disc image (MIME or extension), 2 a disc folder link
static int dc_kind(const char *url, const char *pi) {
    if (!url) return 0;
    if (dc_disc_path(url)) return 2;
    return dc_iso_mime(pi) || dc_iso_url(url) ? 1 : 0;
}

// the URL may go inside '...' on the ipcd_exec shell line: http..., at most 2000 characters, no ' and no control
// character
static int dc_safe(const char *url) {
    if (dc_lc(url[0]) != 'h' || dc_slen(url) > 2000) return 0;
    for (const char *p = url; *p; p++)
        if (*p == '\'' || (unsigned char)*p < 0x20) return 0;
    return 1;
}

static char *dc_put(char *d, const char *s) {
    while (*s) *d++ = *s++;
    *d = 0;
    return d;
}

static char *dc_putu(char *d, unsigned v) {
    char t[12];
    int n = 0;
    do { t[n++] = '0' + v % 10; v /= 10; } while (v);
    while (n) *d++ = t[--n];
    *d = 0;
    return d;
}

static unsigned dc_fnv(const char *s) {
    unsigned h = 2166136261u;
    while (*s) h = (h ^ (unsigned char)*s++) * 16777619u;
    return h;
}

// "hh:mm:ss" (each part capped at 99)
static void dc_hms(char *d, unsigned s) {
    unsigned v[3] = {s / 3600, s / 60 % 60, s % 60};
    for (int i = 0; i < 3; i++) {
        if (v[i] > 99) v[i] = 99;
        *d++ = '0' + v[i] / 10;
        *d++ = '0' + v[i] % 10;
        *d++ = i < 2 ? ':' : 0;
    }
}

// the time search's argument (IP control "SRH T hh:mm:ss", 0x8fce71): {hour, min, sec, 0} as bytes of one word
static unsigned dc_seek_arg(unsigned t) { return t / 3600 | (t / 60 % 60) << 8 | (t % 60) << 16; }

#endif
