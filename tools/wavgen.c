/* wavgen out.wav nch rate seconds mode: 32-bit PCM WAV (WAVE_FORMAT_EXTENSIBLE) test file at -12 dBFS.
   mode 0: every channel at once, channel c: (c+1) beeps then a tone (440 Hz x (1 + c/2)).
   mode 1: round: each channel in turn, (c+1) beeps then a tone, 3.5 s per channel, the others silent.
   Channel masks: 2 FL FR, 6 FL FR FC LFE BL BR, 8 FL FR FC LFE BL BR SL SR; LFE (channel 3) at 60 Hz. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#define MAXCH 8
static void w16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }
static void w32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
int main(int argc, char **argv)
{
    if (argc < 6) { fprintf(stderr, "usage: wavgen out.wav nch rate seconds mode\n"); return 1; }
    int nch = atoi(argv[2]), mode = atoi(argv[5]); uint32_t rate = (uint32_t)atol(argv[3]); double secs = atof(argv[4]);
    if (nch < 1 || nch > MAXCH) return 1;
    uint32_t mask = nch == 2 ? 0x3 : nch == 6 ? 0x3f : nch == 8 ? 0x63f : 0;
    uint64_t frames = (uint64_t)(rate * secs);
    uint32_t data = (uint32_t)(frames * nch * 4);
    FILE *f = fopen(argv[1], "wb"); if (!f) return 2;
    fwrite("RIFF", 1, 4, f); w32(f, 4 + 8 + 40 + 8 + data); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f); w32(f, 40); w16(f, 0xFFFE); w16(f, nch); w32(f, rate); w32(f, rate * nch * 4);
    w16(f, nch * 4); w16(f, 32); w16(f, 22); w16(f, 32); w32(f, mask);
    static const unsigned char pcm_guid[16] = {1,0,0,0, 0,0, 0x10,0, 0x80,0,0,0xaa,0,0x38,0x9b,0x71};
    fwrite(pcm_guid, 1, 16, f);
    fwrite("data", 1, 4, f); w32(f, data);
    double s1[MAXCH], s0[MAXCH], k2[MAXCH];
    for (int c = 0; c < nch; c++)
    {
        double freq = (nch >= 6 && c == 3) ? 60.0 : 440.0 * (1 + 0.5 * c), w = 2 * M_PI * freq / rate;
        s0[c] = 0; s1[c] = sin(w); k2[c] = 2 * cos(w);
    }
    const double amp = 0.25 * 2147483647.0, slot = 3.5;
    int32_t *buf = malloc(sizeof(int32_t) * nch * 4096); size_t n = 0;
    for (uint64_t fr = 0; fr < frames; fr++)
    {
        double t = (double)fr / rate;
        for (int c = 0; c < nch; c++)
        {
            double sv = s1[c], sn = k2[c] * s1[c] - s0[c]; s0[c] = s1[c]; s1[c] = sn;
            double tt, beeps = (c + 1) * 0.35; int active, on;
            if (mode == 1) { active = ((int)(t / slot) % nch) == c; tt = fmod(t, slot); }
            else { active = 1; tt = fmod(t, beeps + 2.1); }
            on = active && (tt < beeps ? fmod(tt, 0.35) < 0.25 : (tt - beeps) < 1.5);
            buf[n++] = on ? (int32_t)lrint(amp * sv) : 0;
        }
        if (n == (size_t)nch * 4096) { fwrite(buf, 4, n, f); n = 0; }
    }
    fwrite(buf, 4, n, f);
    fclose(f);
    return 0;
}
