/* dsfgen out.dsf ch seconds: 5.1 DSD64 DSF (FL FR C LFE BL BR), channel ch carries (ch+1) beeps then a tone,
   the others DSD silence. 2nd-order sigma-delta modulator, -12 dBFS. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define FS 2822400u
#define NCH 6
#define BLK 4096
static void w32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void w64(FILE *f, uint64_t v) { fwrite(&v, 8, 1, f); }
int main(int argc, char **argv)
{
    if (argc < 4) return 1;
    int ch = atoi(argv[2]); double secs = atof(argv[3]);
    uint64_t nbits = (uint64_t)(FS * secs);
    uint64_t nblocks = (nbits / 8 + BLK - 1) / BLK;
    uint64_t datasize = nblocks * BLK * NCH;
    FILE *f = fopen(argv[1], "wb"); if (!f) return 2;
    fwrite("DSD ", 1, 4, f); w64(f, 28); w64(f, 28 + 52 + 12 + datasize); w64(f, 0);
    fwrite("fmt ", 1, 4, f); w64(f, 52); w32(f, 1); w32(f, 0); w32(f, 7); w32(f, NCH); w32(f, FS); w32(f, 1);
    w64(f, nbits); w32(f, BLK); w32(f, 0);
    fwrite("data", 1, 4, f); w64(f, 12 + datasize);
    double freq = (ch == 3) ? 60.0 : 440.0, amp = 0.25;
    /* beep pattern: (ch+1) x [0.25 s on, 0.1 s off], 1.5 s on, 0.6 s off */
    double period = (ch + 1) * 0.35 + 2.1;
    double i1 = 0, i2 = 0, y = 1;
    unsigned char *blk = malloc(BLK), *sil = malloc(BLK);
    memset(sil, 0x69, BLK);
    uint64_t bit = 0;
    for (uint64_t b = 0; b < nblocks; b++)
    {
        for (int i = 0; i < BLK; i++)
        {
            unsigned char byte = 0;
            for (int k = 0; k < 8; k++, bit++)
            {
                double t = (double)bit / FS, tt = fmod(t, period), x = 0;
                int on;
                double beeps = (ch + 1) * 0.35;
                if (tt < beeps) on = fmod(tt, 0.35) < 0.25; else on = (tt - beeps) < 1.5;
                if (on && bit < nbits) x = amp * sin(2 * M_PI * freq * t);
                i1 += x - y; i2 += i1 - y;
                y = (i2 >= 0) ? 1.0 : -1.0;
                if (y > 0) byte |= (1u << k);          /* DSF: LSB first */
            }
            blk[i] = byte;
        }
        for (int c = 0; c < NCH; c++) fwrite(c == ch ? blk : sil, 1, BLK, f);
    }
    fclose(f);
    return 0;
}
