// Host tests of the DLNA disc images hook's pure helpers (dlnacls.h): which pushed URLs the start hook takes over
// (Emby.Oppo's ISO, Blu-ray / DVD folder and reduced-disc links, other control points' links), the shell-line guard,
// the time search argument (Seek), the state strings. Derived from oppo-dv-mkv's classification (MIT, see
// LICENSE-oppo-dv-mkv). Built and run by build.sh.
#include <stdio.h>
#include <string.h>
#include "dlnacls.h"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

int main(void) {
    // Emby.Oppo 0.27 (study table): ISO (video/iso), folders and the reduced disc (video/mpeg + /BDMV/ or /VIDEO_TS/)
    CHECK(dc_kind("http://10.0.0.5:8099/disc/abc/Movie.iso", "http-get:*:video/iso:*") == 1);
    CHECK(dc_kind("http://10.0.0.5:8099/disc/abc/BDMV/index.bdmv", "http-get:*:video/mpeg:*") == 2);
    CHECK(dc_kind("http://10.0.0.5:8099/disc/abc/VIDEO_TS/VIDEO_TS.IFO", "http-get:*:video/mpeg:*") == 2);
    // files that stay with the stock player
    CHECK(dc_kind("http://10.0.0.5:8099/disc/abc/Movie.mkv", "http-get:*:video/x-matroska:*") == 0);
    CHECK(dc_kind("http://10.0.0.5:8099/disc/abc/00800.m2ts", "http-get:*:video/mp2t:*") == 0);
    CHECK(dc_kind("http://h/videos/BDMVfoo/x.mkv", "http-get:*:video/x-matroska:*") == 0);   // a part, not a prefix
    CHECK(dc_kind("http://h/a.isox", 0) == 0);
    CHECK(dc_kind("http://h/iso", 0) == 0);
    CHECK(dc_kind(0, "http-get:*:video/iso:*") == 0);
    // MIME alone, any case, with parameters; the other ISO MIME types
    CHECK(dc_kind("http://h/stream?id=4", "http-get:*:VIDEO/ISO;foo=bar:*") == 1);
    CHECK(dc_kind("http://h/s", "http-get:*:application/x-iso9660-image:DLNA.ORG_OP=01") == 1);
    CHECK(dc_kind("http://h/s", "http-get:*:application/x-iso-image:*") == 1);
    CHECK(dc_kind("http://h/s", "http-get:*:application/x-cd-image:*") == 1);
    CHECK(dc_kind("http://h/s", "http-get:*:video/x-iso:*") == 1);
    CHECK(dc_kind("http://h/s", "http-get:*:video/isox:*") == 0);
    CHECK(dc_kind("http://h/s", "video/iso") == 0);   // not a protocolInfo
    // extensions: last segment, query and fragment ignored
    CHECK(dc_kind("http://h/a/Film.ISO?token=1", 0) == 1);
    CHECK(dc_kind("http://h/a/Film.blurayiso", 0) == 1);
    CHECK(dc_kind("http://h/a/Film.DvdIso#t=3", 0) == 1);
    CHECK(dc_kind("http://h/a.iso/file.mkv", 0) == 0);
    CHECK(dc_kind("http://h/a/b?x=.iso", 0) == 0);
    // folder links: any case, the folder itself, a file deep inside; not in the query
    CHECK(dc_kind("http://h/share/Film/bdmv", 0) == 2);
    CHECK(dc_kind("http://h/share/Film/BDMV/STREAM/00800.m2ts", 0) == 2);
    CHECK(dc_kind("http://h/share/Film/Video_TS/", 0) == 2);
    CHECK(dc_kind("http://h/share?p=/BDMV/index.bdmv", 0) == 0);
    CHECK(dc_kind("http://h/share#/BDMV", 0) == 0);
    // the shell-line guard
    CHECK(dc_safe("http://h/a.iso"));
    CHECK(dc_safe("HTTPS://h/a.iso"));
    CHECK(!dc_safe("ftp://h/a.iso"));
    CHECK(!dc_safe("http://h/it's.iso"));
    CHECK(!dc_safe("http://h/a\n.iso"));
    CHECK(!dc_safe("http://h/a\t.iso"));
    {
        static char u[2100];
        memset(u, 'a', sizeof u - 1); memcpy(u, "http://", 7);
        u[2000] = 0; CHECK(dc_safe(u));
        u[2000] = 'a'; u[2001] = 0; CHECK(!dc_safe(u));
    }
    // the shell line as publish() builds it
    {
        char cmd[256], *q;
        q = dc_put(cmd, "sh /tmp/oppo-dac71/dlnaiso.sh ");
        q = dc_put(q, "dmr"); q = dc_putu(q, 12); q = dc_put(q, ".iso '"); q = dc_put(q, "http://h/a.iso"); dc_put(q, "'");
        CHECK(!strcmp(cmd, "sh /tmp/oppo-dac71/dlnaiso.sh dmr12.iso 'http://h/a.iso'"));
        dc_putu(cmd, 0); CHECK(!strcmp(cmd, "0"));
        dc_putu(cmd, 4294967295u); CHECK(!strcmp(cmd, "4294967295"));
    }
    // Seek: the time search's {hour, min, sec} bytes (IP control SRH T); 00:10:00 -> 600 s
    CHECK(dc_seek_arg(600) == (0 | 10 << 8 | 0 << 16));
    CHECK(dc_seek_arg(3600 + 2 * 60 + 3) == (1 | 2 << 8 | 3 << 16));
    CHECK(dc_seek_arg(99 * 3600 + 59 * 60 + 59) == (99 | 59 << 8 | 59 << 16));
    CHECK(dc_seek_arg(0) == 0);
    // state strings
    {
        char t[12];
        dc_hms(t, 0); CHECK(!strcmp(t, "00:00:00"));
        dc_hms(t, 7384); CHECK(!strcmp(t, "02:03:04"));
        dc_hms(t, 1000 * 3600); CHECK(!strcmp(t, "99:00:00"));
    }
    // the session's URL hash (FNV-1a): a Play of the same URL resumes, another one ends the session
    CHECK(dc_fnv("") == 2166136261u);
    CHECK(dc_fnv("a") == 0xe40c292cu);
    CHECK(dc_fnv("http://h/a.iso") != dc_fnv("http://h/b.iso"));
    printf("dlna host tests: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
