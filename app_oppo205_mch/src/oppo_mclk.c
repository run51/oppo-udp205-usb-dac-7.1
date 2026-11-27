// Master clock selection, found at start-up (tile 0).
// The board has two oscillators (45.1584 and 49.152 MHz) behind U104; which XMOS output selects them is not known
// (nothing measurable with a multimeter). At start-up we measure the frequency reaching the MCLK input (port 1L) with
// all candidate outputs low, then with each candidate high in turn (4E bits 0-3, 4F bits 0-2, 1P; 4F bit 3 is the
// interrupt line to the player and is left alone), and keep the one that switches between the two families.
#include <xs1.h>
#include <string.h>
#include "xua.h"
#include "oppo_mclk.h"

#define PORT_1L    0x10b00      /* MCLK in (pin 91) */
#define PORT_1K    0x10900      /* spare tile-0 1-bit port (pin 90), used only as an MCLK edge counter */
#define PORT_1P    0x10f00      /* pin 7 */
#define PORT_4E    0x40400      /* pins 93 94 95 97 */
#define PORT_4F    0x40500      /* pins 96 98 99 100 (bit 3 = interrupt to the player) */
#define CLKBLK_DIAG XS1_CLKBLK_4
#ifdef OPPO_SIM_PRINT
#define SETTLE_TICKS (30 * XS1_TIMER_KHZ / 100)     /* simulator: 0.3 ms */
#else
#define SETTLE_TICKS (30 * XS1_TIMER_KHZ)           /* 30 ms: oscillator start-up after an enable */
#endif

static inline void res_setc(unsigned r, unsigned v) { asm volatile("setc res[%0], %1" :: "r"(r), "r"(v)); }
static inline void res_setclk(unsigned r, unsigned s) { asm volatile("setclk res[%0], %1" :: "r"(r), "r"(s)); }
static inline void port_out(unsigned r, unsigned v) { asm volatile("out res[%0], %1" :: "r"(r), "r"(v)); }
static inline unsigned port_ts(unsigned r) { unsigned v; asm volatile("getts %0, res[%1]" : "=r"(v) : "r"(r)); return v; }
static inline unsigned now(void) { unsigned t; asm volatile("gettime %0" : "=r"(t)); return t; }
static void wait_ticks(unsigned n) { unsigned t0 = now(); while (now() - t0 < n); }

/* Current levels of the candidate outputs (4F bit 3, the interrupt line, is kept by oppo_irq()) */
static unsigned lv_4e, lv_4f, lv_1p;
static unsigned irq_bit = 0x8;          /* 4F bit 3: idle level; set by oppo_irq_set() */

/* Result */
static int sel_kind = 0;                /* 0 unknown, 1 one output selects, 2 one output per oscillator */
static unsigned sel_port_a, sel_mask_a, sel_level_441;     /* kind 1: level for 44.1 kHz family */
static unsigned sel_port_b, sel_mask_b;                    /* kind 2: a enables 45.1584, b enables 49.152 */

static void apply(void)
{
    port_out(PORT_4E, lv_4e);
    port_out(PORT_4F, (lv_4f & 0x7) | irq_bit);
    port_out(PORT_1P, lv_1p);
}

static void set_level(unsigned port, unsigned mask, unsigned on)
{
    unsigned *lv = (port == PORT_4E) ? &lv_4e : (port == PORT_4F) ? &lv_4f : &lv_1p;
    if (on) *lv |= mask; else *lv &= ~mask;
    apply();
}

/* MCLK edges in 1 ms = frequency in kHz (16-bit counter: fine up to 65 MHz) */
static unsigned measure_khz(void)
{
    unsigned t0 = now();
    unsigned a = port_ts(PORT_1K);
    while (now() - t0 < XS1_TIMER_KHZ);
    unsigned b = port_ts(PORT_1K);
    return (b - a) & 0xffff;
}

static int family(unsigned khz)
{
    if (khz < 100) return 0;                              /* no clock */
    if (khz > 44700 && khz < 45600) return 441;
    if (khz > 48650 && khz < 49650) return 48;
    return -1;                                            /* something else */
}

static const struct { unsigned port, mask; const char *name; } cand[] = {
    {PORT_4E, 1, "E0"}, {PORT_4E, 2, "E1"}, {PORT_4E, 4, "E2"}, {PORT_4E, 8, "E3"},
    {PORT_4F, 1, "F0"}, {PORT_4F, 2, "F1"}, {PORT_4F, 4, "F2"}, {PORT_1P, 1, "P"},
};
#define NCAND (sizeof(cand) / sizeof(cand[0]))

static void fmt_mhz(char *s, unsigned khz)
{
    int f = family(khz);
    if (f == 0) { s[0] = '-'; s[1] = '-'; }
    else if (f == 441) { s[0] = '4'; s[1] = '5'; }
    else if (f == 48) { s[0] = '4'; s[1] = '9'; }
    else { unsigned m = khz / 1000; s[0] = (m >= 10 && m < 100) ? '0' + m / 10 : '?'; s[1] = (m < 100) ? '0' + m % 10 : '?'; }
    s[2] = 0;
}

void oppo_mclk_probe(char *report, unsigned len)
{
    unsigned base, res[NCAND];

    /* counter: a spare port clocked from MCLK through our own clock block */
    res_setc(CLKBLK_DIAG, XS1_SETC_INUSE_ON);
    res_setclk(CLKBLK_DIAG, PORT_1L);
    res_setc(PORT_1K, XS1_SETC_INUSE_ON);
    res_setclk(PORT_1K, CLKBLK_DIAG);
    res_setc(CLKBLK_DIAG, XS1_SETC_RUN_STARTR);
    /* candidate outputs */
    res_setc(PORT_4E, XS1_SETC_INUSE_ON);
    res_setc(PORT_4F, XS1_SETC_INUSE_ON);
    res_setc(PORT_1P, XS1_SETC_INUSE_ON);

    lv_4e = lv_4f = lv_1p = 0;
    apply();
    wait_ticks(SETTLE_TICKS);
    base = measure_khz();
    for (unsigned i = 0; i < NCAND; i++)
    {
        lv_4e = lv_4f = lv_1p = 0;
        set_level(cand[i].port, cand[i].mask, 1);
        wait_ticks(SETTLE_TICKS);
        res[i] = measure_khz();
    }
    lv_4e = lv_4f = lv_1p = 0;
    apply();

    /* one output that switches the family */
    int fb = family(base);
    if (fb == 441 || fb == 48)
    {
        for (unsigned i = 0; i < NCAND && !sel_kind; i++)
        {
            int f = family(res[i]);
            if ((f == 441 || f == 48) && f != fb)
            {
                sel_kind = 1;
                sel_port_a = cand[i].port; sel_mask_a = cand[i].mask;
                sel_level_441 = (f == 441);
            }
        }
    }
    else if (fb == 0)
    {
        /* both oscillators off when all low: one enable each */
        int a = -1, b = -1;
        for (unsigned i = 0; i < NCAND; i++)
        {
            int f = family(res[i]);
            if (f == 441 && a < 0) a = i;
            if (f == 48 && b < 0) b = i;
        }
        if (a >= 0 && b >= 0)
        {
            sel_kind = 2;
            sel_port_a = cand[a].port; sel_mask_a = cand[a].mask;
            sel_port_b = cand[b].port; sel_mask_b = cand[b].mask;
        }
    }

    /* report, e.g. "OPPO MCH 45|49 45 45 45|45 45 45|45 sel=E1" */
    char t[4];
    report[0] = 0;
    strncat(report, "OPPO MCH ", len - 1);
    fmt_mhz(t, base); strncat(report, t, len - strlen(report) - 1);
    for (unsigned i = 0; i < NCAND; i++)
    {
        strncat(report, (i == 0 || i == 4 || i == 7) ? "|" : " ", len - strlen(report) - 1);
        fmt_mhz(t, res[i]); strncat(report, t, len - strlen(report) - 1);
    }
    strncat(report, " sel=", len - strlen(report) - 1);
    if (sel_kind == 0) strncat(report, "?", len - strlen(report) - 1);
    else
    {
        for (unsigned i = 0; i < NCAND; i++)
            if (cand[i].port == sel_port_a && cand[i].mask == sel_mask_a) strncat(report, cand[i].name, len - strlen(report) - 1);
        if (sel_kind == 2)
            for (unsigned i = 0; i < NCAND; i++)
                if (cand[i].port == sel_port_b && cand[i].mask == sel_mask_b) { strncat(report, "+", len - strlen(report) - 1); strncat(report, cand[i].name, len - strlen(report) - 1); }
    }
}

int oppo_mclk_select(unsigned mclk)
{
    int want441 = (mclk == MCLK_441);
    if (sel_kind == 1)
        set_level(sel_port_a, sel_mask_a, want441 ? sel_level_441 : !sel_level_441);
    else if (sel_kind == 2)
    {
        set_level(sel_port_a, sel_mask_a, want441);
        set_level(sel_port_b, sel_mask_b, !want441);
    }
    else
        return 0;
    wait_ticks(SETTLE_TICKS);
    return 1;
}

unsigned oppo_mclk_measure_khz(void) { return measure_khz(); }

/* Interrupt line to the player (4F bit 3 through U408). Level of the asserted state: to confirm (U408's part is
 * not identified); the player waits for a 0 on its GPIO 24. */
void oppo_irq_set(unsigned asserted)
{
    irq_bit = asserted ? 0x0 : 0x8;
    apply();
}
