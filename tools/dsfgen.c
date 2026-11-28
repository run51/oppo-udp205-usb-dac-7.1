/* dsfgen out.dsf ch seconds [nch [mult]]: DSD DSF test file, nch channels (default 6: FL FR C LFE BL BR; 2: FL FR) at
   DSD64 x mult (1, 2, 4, 8 = DSD64..DSD512).
   ch >= 0: channel ch carries (ch+1) beeps then a tone, the others DSD silence.
   ch = -1: every channel at once, each with its own beep count and tone (440 Hz, 660 Hz, ...).
   ch = -2: round: each channel in turn, (ch+1) beeps then a tone, 3.5 s per channel, the others DSD silence.
   2nd-order sigma-delta modulator, -12 dBFS; LFE (channel 3 of 6) at 60 Hz. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define BLK 4096
#define MAXCH 8
static void w32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void w64(FILE *f, uint64_t v) { fwrite(&v, 8, 1, f); }
int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: dsfgen out.dsf ch seconds [nch [mult]]\n"); return 1; }
    int ch = atoi(argv[2]); double secs = atof(argv[3]);
    int nch = argc > 4 ? atoi(argv[4]) : 6, mult = argc > 5 ? atoi(argv[5]) : 1;
    if (nch < 1 || nch > MAXCH || mult < 1 || mult > 8) return 1;
    uint32_t fs = 2822400u * mult;
    uint64_t nbits = (uint64_t)(fs * secs);
    uint64_t nblocks = (nbits / 8 + BLK - 1) / BLK;
    uint64_t datasize = nblocks * BLK * nch;
    uint32_t chtype = nch == 6 ? 7 : nch == 2 ? 2 : 0;   /* DSF channel type: 2 stereo, 7 5.1 */
    FILE *f = fopen(argv[1], "wb"); if (!f) return 2;
    fwrite("DSD ", 1, 4, f); w64(f, 28); w64(f, 28 + 52 + 12 + datasize); w64(f, 0);
    fwrite("fmt ", 1, 4, f); w64(f, 52); w32(f, 1); w32(f, 0); w32(f, chtype); w32(f, nch); w32(f, fs); w32(f, 1);
    w64(f, nbits); w32(f, BLK); w32(f, 0);
    fwrite("data", 1, 4, f); w64(f, 12 + datasize);
    const double amp = 0.25, slot = 3.5;
    double s1[MAXCH], s0[MAXCH], k2[MAXCH], i1[MAXCH], i2[MAXCH], y[MAXCH];
    for (int c = 0; c < nch; c++)
    {
        double freq = (nch == 6 && c == 3) ? 60.0 : 440.0 * (1 + 0.5 * c);
        double w = 2 * M_PI * freq / fs;
        s0[c] = 0; s1[c] = sin(w); k2[c] = 2 * cos(w);          /* oscillator: s[n+1] = 2 cos(w) s[n] - s[n-1] */
        i1[c] = i2[c] = 0; y[c] = 1;
    }
    unsigned char *blk = malloc((size_t)BLK * nch);
    uint64_t bit = 0;
    for (uint64_t b = 0; b < nblocks; b++)
    {
        memset(blk, 0, (size_t)BLK * nch);
        for (int i = 0; i < BLK; i++)
        {
            for (int k = 0; k < 8; k++, bit++)
            {
                double t = (double)bit / fs;
                for (int c = 0; c < nch; c++)
                {
                    double sv = s1[c], sn = k2[c] * s1[c] - s0[c]; s0[c] = s1[c]; s1[c] = sn;
                    int on = 0, active;
                    double tt, beeps = (c + 1) * 0.35;
                    if (ch == -2) { active = ((int)(t / slot) % nch) == c; tt = fmod(t, slot); }
                    else { active = (ch == -1) || (ch == c); tt = fmod(t, beeps + 2.1); }
                    if (!active) { blk[c * BLK + i] = 0x69; continue; }      /* DSD silence pattern */
                    if (tt < beeps) on = fmod(tt, 0.35) < 0.25; else on = (tt - beeps) < 1.5;
                    double x = (on && bit < nbits) ? amp * sv : 0;
                    i1[c] += x - y[c]; i2[c] += i1[c] - y[c];
                    y[c] = (i2[c] >= 0) ? 1.0 : -1.0;
                    if (y[c] > 0) blk[c * BLK + i] |= (1u << k);     /* DSF: LSB first */
                }
            }
        }
        fwrite(blk, 1, (size_t)BLK * nch, f);
    }
    fclose(f);
    return 0;
}
