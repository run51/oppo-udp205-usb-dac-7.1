// Diagnostic 3 (tile 0): where the images are in the boot flash, read at start-up through lib_xua's flash code
// (read only), and a counter of stream format changes for the MCLK watch (oppo_watch.xc).
#include <xs1.h>
#include <flash.h>
#include <string.h>
#include "oppo_mclk.h"

int flash_cmd_init(void);
int flash_cmd_deinit(void);

static void hexn(char *s, unsigned len, unsigned v, int digits)
{
    char t[9];
    for (int i = digits - 1; i >= 0; i--, v >>= 4)
        t[i] = "0123456789ABCDEF"[v & 15];
    t[digits] = 0;
    strncat(s, t, len - strlen(s) - 1);
}

/* e.g. "F00400+1A800v0001 U20000+10000v0001 Z80000": factory image start+size, version; upgrade image (the one
 * running); flash size. "FLASH?" if lib_xua cannot open the flash or find the factory image. */
void oppo_flash_layout(char *s, unsigned len)
{
    fl_BootImageInfo f, u;
    s[0] = 0;
    if (flash_cmd_init() != 0)
    {
        strncat(s, "FLASH?", len - 1);
        flash_cmd_deinit();
        return;
    }
    unsigned z = fl_getFlashSize();
    int hf = (fl_getFactoryImage(&f) == 0);
    u = f;
    int hu = hf && (fl_getNextBootImage(&u) == 0);
    flash_cmd_deinit();
    if (hf)
    {
        strncat(s, "F", len - strlen(s) - 1); hexn(s, len, f.startAddress, 5);
        strncat(s, "+", len - strlen(s) - 1); hexn(s, len, f.size, 5);
        strncat(s, "v", len - strlen(s) - 1); hexn(s, len, f.version, 4);
    }
    else
        strncat(s, "F?", len - strlen(s) - 1);
    if (hu)
    {
        strncat(s, " U", len - strlen(s) - 1); hexn(s, len, u.startAddress, 5);
        strncat(s, "+", len - strlen(s) - 1); hexn(s, len, u.size, 5);
        strncat(s, "v", len - strlen(s) - 1); hexn(s, len, u.version, 4);
    }
    else
        strncat(s, " U?", len - strlen(s) - 1);
    strncat(s, " Z", len - strlen(s) - 1); hexn(s, len, z, 5);
}

static volatile unsigned g_format_seq = 0;
unsigned oppo_format_seq(void) { return g_format_seq; }
void oppo_format_bump(void) { g_format_seq++; }

/* Start-up report of diagnostic 3: the flash layout, then the master clock in MHz (" M45"). */
void oppo_diag3_report(char *s, unsigned len)
{
    oppo_mclk_counter_init();
    oppo_flash_layout(s, len);
    unsigned t0, t;
    asm volatile("gettime %0" : "=r"(t0));
    do asm volatile("gettime %0" : "=r"(t)); while (t - t0 < 30 * XS1_TIMER_KHZ);
    unsigned mhz = (oppo_mclk_measure_khz() + 500) / 1000;
    char m[5] = {' ', 'M', (char)('0' + (mhz / 10) % 10), (char)('0' + mhz % 10), 0};
    strncat(s, m, len - strlen(s) - 1);
}
