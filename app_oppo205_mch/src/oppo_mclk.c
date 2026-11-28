// Start-up survey of the board (tile 0), diagnostic firmware.
//
// 1. Pins: the MCLK select candidates (4E bits 0-3, 4F bits 0-3, 1P) and the extra I2S lines (1E-1H, wired to the
//    B inputs of U402) are read with the weak pull-down then the weak pull-up, never driven (oppo_pins.c).
// 2. Master clock: the board has two oscillators (45.1584 and 49.152 MHz) next to U104; what selects them is not
//    known. The frequency reaching the MCLK input (1L) is measured:
//    - with every candidate left at its weak pull-down (the state the chip comes out of reset in);
//    - with the weak pull-up on all of 4E, then 4F, then 1P (still nothing driven);
//    - with each candidate pin that is driven by nobody ('f') driven high in turn, the others left to their weak
//      pull-down. A pin held by another chip is never driven.
//    If no clock is seen at all, the measurements are repeated for about a minute (the player may
//    start the oscillators only once its USB DAC input is selected).
// 3. Everything goes back to an input with the weak pull-down, and the result is reported (USB product name).
//
// Report, e.g. "OPPO ffff ffff f ffff|45|444|494444444|E1>9|1P49":
//   pins 4E0-3 4F0-3 1P 1E1F1G1H | MCLK at rest (MHz) | weak pull-up on 4E, 4F, 1P | each free pin driven high
//   (4E0-3 4F0-3 1P) | select found | 1P driven high, then low (see test_1p). MCLK per test: 4 = 45.1584 MHz family, 9 = 49.152 MHz family, - = no clock,
//   ? = another frequency, x = not tested (pin not free). Select: "E1>9" = 4E bit 1 high gives 49.152 MHz,
//   "E1+F2" = 4E bit 1 enables 45.1584 MHz and 4F bit 2 enables 49.152 MHz, "?" = not found.
#include <xs1.h>
#include <string.h>
#include "xua.h"
#include "oppo_mclk.h"
#include "oppo_pins.h"

#define PORT_1E    0x10600      /* pin 62 -> U402-3 */
#define PORT_1F    0x10400      /* pin 63 -> U402-6 */
#define PORT_1G    0x10500      /* pin 64 -> U402-10 */
#define PORT_1H    0x10700      /* pin 66 -> U402-13 */
#define PORT_1K    0x10900      /* used only as an MCLK edge counter (input) */
#define PORT_1L    0x10b00      /* MCLK in (pin 91) */
#define PORT_1P    0x10f00      /* pin 7 */
#define PORT_4E    0x40400      /* pins 93 94 95 97 */
#define PORT_4F    0x40500      /* pins 96 98 99 100 (bit 3 -> U408 -> probably the player's GPIO 24) */
#define CLKBLK_DIAG XS1_CLKBLK_4
#ifdef OPPO_SIM_PRINT
#define SETTLE_TICKS   (30 * XS1_TIMER_KHZ / 100)  /* simulator: 0.3 ms */
#define WAIT_TRIES     0
#define PULSE_TICKS    (XS1_TIMER_KHZ)              /* simulator: 1 ms */
#else
#define SETTLE_TICKS   (30 * XS1_TIMER_KHZ)        /* 30 ms: oscillator start-up after an enable */
#define WAIT_TRIES     30                          /* about a minute (each try takes up to 1.8 s) */
#define PULSE_TICKS    (300 * XS1_TIMER_KHZ)        /* 300 ms: the player polls its GPIO 24 every 20 ms */
#endif

static inline void res_setc(unsigned r, unsigned v) { asm volatile("setc res[%0], %1" :: "r"(r), "r"(v)); }
static inline void res_setclk(unsigned r, unsigned s) { asm volatile("setclk res[%0], %1" :: "r"(r), "r"(s)); }
static inline void port_out(unsigned r, unsigned v) { asm volatile("out res[%0], %1" :: "r"(r), "r"(v)); }
static inline unsigned port_ts(unsigned r) { unsigned v; asm volatile("getts %0, res[%1]" : "=r"(v) : "r"(r)); return v; }
static inline unsigned now(void) { unsigned t; asm volatile("gettime %0" : "=r"(t)); return t; }
static void wait_ticks(unsigned n) { unsigned t0 = now(); while (now() - t0 < n); }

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

static char fam_char(unsigned khz)
{
    switch (family(khz)) { case 0: return '-'; case 441: return '4'; case 48: return '9'; default: return '?'; }
}

static const struct { unsigned port, mask; const char *name; } cand[] = {
    {PORT_4E, 1, "E0"}, {PORT_4E, 2, "E1"}, {PORT_4E, 4, "E2"}, {PORT_4E, 8, "E3"},
    {PORT_4F, 1, "F0"}, {PORT_4F, 2, "F1"}, {PORT_4F, 4, "F2"}, {PORT_4F, 8, "F3"},
    {PORT_1P, 1, "P"},
};
#define NCAND (sizeof(cand) / sizeof(cand[0]))
#define NOT_TESTED 0xffffffff

static unsigned free_4e, free_4f, free_1p;

static unsigned is_free(unsigned port, unsigned mask)
{
    unsigned f = (port == PORT_4E) ? free_4e : (port == PORT_4F) ? free_4f : free_1p;
    return (f & mask) != 0;
}

/* Weak pull-up on a whole port, nothing driven. */
static unsigned weak_test(unsigned port)
{
    oppo_pin_input(port, OPPO_PULL_UP);
    wait_ticks(SETTLE_TICKS);
    unsigned k = measure_khz();
    oppo_pin_input(port, OPPO_PULL_DOWN);
    wait_ticks(SETTLE_TICKS);
    return k;
}

/* One free pin driven high: drive-high mode, so the other pins of the port (output 0) stay undriven with their
 * weak pull-down. */
static unsigned strong_test(unsigned port, unsigned mask)
{
    res_setc(port, OPPO_PULL_DOWN);
    port_out(port, mask);
    wait_ticks(SETTLE_TICKS);
    unsigned k = measure_khz();
    port_out(port, 0);
    oppo_pin_input(port, OPPO_PULL_DOWN);
    wait_ticks(SETTLE_TICKS);
    return k;
}

/* 1P (pin 7): firmware 0118 drives it itself, both levels (its audio loop sets it on format changes), so it is
 * driven here regardless of the survey: high, then low for 300 ms, then high again, measuring MCLK at each level.
 * Either it selects the master clock (the 45.1584 MHz oscillator's enable pin seemed linked to it on the board), or
 * it is the interrupt line to the player (its GPIO 24, active low): the player then reads registers 5/7/9/0x0B,
 * which the audio tile set to recognisable values just before (it logs them). Left an input, as found. */
static void test_1p(unsigned *k_high, unsigned *k_low)
{
    res_setc(PORT_1P, OPPO_PULL_NONE);          /* still an input: nothing driven yet */
    port_out(PORT_1P, 1);                       /* its level at rest */
    wait_ticks(SETTLE_TICKS);
    *k_high = measure_khz();
    port_out(PORT_1P, 0);
    wait_ticks(SETTLE_TICKS);
    *k_low = measure_khz();
    wait_ticks(PULSE_TICKS - SETTLE_TICKS);
    port_out(PORT_1P, 1);
    wait_ticks(PULSE_TICKS);
    oppo_pin_input(PORT_1P, OPPO_PULL_DOWN);
}

static void cat(char *s, unsigned len, const char *t) { strncat(s, t, len - strlen(s) - 1); }
static void catc(char *s, unsigned len, char c) { char t[2] = {c, 0}; cat(s, len, t); }

void oppo_mclk_probe(char *report, unsigned len)
{
    char pe[4], pf[4], pp[1], pd[4];
    unsigned base, wk[3], st[NCAND];

    oppo_mclk_counter_init();

    /* 1. pins */
    res_setc(PORT_4E, XS1_SETC_INUSE_ON);
    res_setc(PORT_4F, XS1_SETC_INUSE_ON);
    res_setc(PORT_1P, XS1_SETC_INUSE_ON);
    free_4e = oppo_pin_survey(PORT_4E, 4, pe);
    free_4f = oppo_pin_survey(PORT_4F, 4, pf);
    free_1p = oppo_pin_survey(PORT_1P, 1, pp);
    {
        const unsigned dl[4] = {PORT_1E, PORT_1F, PORT_1G, PORT_1H};
        for (int i = 0; i < 4; i++)
        {
            res_setc(dl[i], XS1_SETC_INUSE_ON);
            oppo_pin_survey(dl[i], 1, &pd[i]);
            res_setc(dl[i], XS1_SETC_INUSE_OFF);    /* not used by this (stereo) build */
        }
    }

    /* 2. master clock */
    for (unsigned tries = 0; ; tries++)
    {
        wait_ticks(SETTLE_TICKS);
        base = measure_khz();
        wk[0] = weak_test(PORT_4E);
        wk[1] = weak_test(PORT_4F);
        wk[2] = weak_test(PORT_1P);
        int any = family(base) != 0 || family(wk[0]) != 0 || family(wk[1]) != 0 || family(wk[2]) != 0;
        for (unsigned i = 0; i < NCAND; i++)
        {
            st[i] = is_free(cand[i].port, cand[i].mask) ? strong_test(cand[i].port, cand[i].mask) : NOT_TESTED;
            if (st[i] != NOT_TESTED && family(st[i]) != 0)
                any = 1;
        }
        if (any || tries >= WAIT_TRIES)
            break;
        wait_ticks(XS1_TIMER_HZ - 3 * SETTLE_TICKS);
    }

    unsigned k1p_high, k1p_low;
    test_1p(&k1p_high, &k1p_low);

    /* select: one output that switches the family, or one enable per oscillator */
    int sel_kind = 0, sa = -1, sb = -1, fb = family(base);
    if (fb == 441 || fb == 48)
    {
        for (unsigned i = 0; i < NCAND && !sel_kind; i++)
        {
            if (st[i] == NOT_TESTED) continue;
            int f = family(st[i]);
            if ((f == 441 || f == 48) && f != fb) { sel_kind = 1; sa = i; }
        }
    }
    else if (fb == 0)
    {
        for (unsigned i = 0; i < NCAND; i++)
        {
            if (st[i] == NOT_TESTED) continue;
            int f = family(st[i]);
            if (f == 441 && sa < 0) sa = i;
            if (f == 48 && sb < 0) sb = i;
        }
        if (sa >= 0 && sb >= 0) sel_kind = 2;
    }

    /* 3. report (the pins are all inputs with the weak pull-down again) */
    report[0] = 0;
    cat(report, len, "OPPO ");
    for (int i = 0; i < 4; i++) catc(report, len, pe[i]);
    catc(report, len, ' ');
    for (int i = 0; i < 4; i++) catc(report, len, pf[i]);
    catc(report, len, ' ');
    catc(report, len, pp[0]);
    catc(report, len, ' ');
    for (int i = 0; i < 4; i++) catc(report, len, pd[i]);
    catc(report, len, '|');
    {
        unsigned m = base / 1000;
        if (family(base) == 0) cat(report, len, "--");
        else if (m < 100) { catc(report, len, '0' + m / 10); catc(report, len, '0' + m % 10); }
        else cat(report, len, "??");
    }
    catc(report, len, '|');
    for (int i = 0; i < 3; i++) catc(report, len, fam_char(wk[i]));
    catc(report, len, '|');
    for (unsigned i = 0; i < NCAND; i++)
    {
        catc(report, len, st[i] == NOT_TESTED ? 'x' : fam_char(st[i]));
    }
    catc(report, len, '|');
    if (sel_kind == 1) { cat(report, len, cand[sa].name); catc(report, len, '>'); catc(report, len, fam_char(st[sa])); }
    else if (sel_kind == 2) { cat(report, len, cand[sa].name); catc(report, len, '+'); cat(report, len, cand[sb].name); }
    else catc(report, len, '?');
    cat(report, len, "|1P");
    catc(report, len, fam_char(k1p_high));
    catc(report, len, fam_char(k1p_low));
}

/* Diagnostic 4: which of pins 93-100 (4E, 4F) selects the 49.152 MHz oscillator. Every pin was found held by
 * something (survey of diagnostic 1: 'H' or 'L', none free), so each is forced to the opposite level for 10 ms
 * while the rest of its port is driven to the level it already holds (no fight on those), and MCLK is measured near
 * the end. Pairs follow if no single pin gives the 48 kHz family. A pin that moves on its own ('~') is never
 * driven; a free one ('f') is taken as low. Everything is an input with the weak pull-down again afterwards. */
#ifdef OPPO_SIM_PRINT
#define FORCE_SETTLE   (XS1_TIMER_KHZ / 10)
#define FORCE_RECOVER  (XS1_TIMER_KHZ / 10)
#else
#define FORCE_SETTLE   (8 * XS1_TIMER_KHZ)      /* + 1 ms of measurement: 9 ms forced */
#define FORCE_RECOVER  (30 * XS1_TIMER_KHZ)     /* an oscillator restarting after its enable came back */
#endif

static unsigned held_e, held_f, live_e, live_f;

/* Pin index 0-7: 4E bits 0-3 (pins 93 94 95 97), 4F bits 0-3 (pins 96 98 99 100) */
static unsigned force(unsigned flip_e, unsigned flip_f)
{
    if (flip_e) { res_setc(PORT_4E, OPPO_PULL_NONE); port_out(PORT_4E, held_e ^ flip_e); }
    if (flip_f) { res_setc(PORT_4F, OPPO_PULL_NONE); port_out(PORT_4F, held_f ^ flip_f); }
    wait_ticks(FORCE_SETTLE);
    unsigned k = measure_khz();
    if (flip_e) oppo_pin_input(PORT_4E, OPPO_PULL_DOWN);
    if (flip_f) oppo_pin_input(PORT_4F, OPPO_PULL_DOWN);
    wait_ticks(FORCE_RECOVER);
    return k;
}

static const char *pin_name[8] = {"E0", "E1", "E2", "E3", "F0", "F1", "F2", "F3"};
static unsigned bit_e(int i) { return i < 4 ? 1u << i : 0; }
static unsigned bit_f(int i) { return i >= 4 ? 1u << (i - 4) : 0; }
static int usable(int i) { return i < 4 ? !(live_e & (1u << i)) : !(live_f & (1u << (i - 4))); }

/* e.g. "OPPO LLHL LLLH|45|4-44 4494|E2+F1>9" */
void oppo_force_test(char *report, unsigned len)
{
    char ce[4], cf[4], r[8];
    oppo_mclk_counter_init();
    res_setc(PORT_4E, XS1_SETC_INUSE_ON);
    res_setc(PORT_4F, XS1_SETC_INUSE_ON);
    oppo_pin_survey(PORT_4E, 4, ce);
    oppo_pin_survey(PORT_4F, 4, cf);
    held_e = held_f = live_e = live_f = 0;
    for (int b = 0; b < 4; b++)
    {
        if (ce[b] == 'H') held_e |= 1u << b;
        if (ce[b] == '~') live_e |= 1u << b;
        if (cf[b] == 'H') held_f |= 1u << b;
        if (cf[b] == '~') live_f |= 1u << b;
    }
    wait_ticks(SETTLE_TICKS);
    unsigned base = measure_khz();
    int fb = family(base), found = 0, pa = -1, pb = -1, first_other = -1;
    unsigned other_khz = 0;
    for (int i = 0; i < 8; i++)
    {
        if (!usable(i)) { r[i] = 'x'; continue; }
        unsigned k = force(bit_e(i), bit_f(i));
        r[i] = fam_char(k);
        if (family(k) == -1 && first_other < 0) { first_other = i; other_khz = k; }
        if (!found && family(k) != fb && family(k) > 0) { found = 1; pa = i; }
    }
    if (!found)
        for (int i = 0; i < 8 && !found; i++)
            for (int j = i + 1; j < 8 && !found; j++)
            {
                if (!usable(i) || !usable(j)) continue;
                unsigned k = force(bit_e(i) | bit_e(j), bit_f(i) | bit_f(j));
                if (family(k) != fb && family(k) > 0) { found = 2; pa = i; pb = j; }
            }

    report[0] = 0;
    cat(report, len, "OPPO ");
    for (int b = 0; b < 4; b++) catc(report, len, ce[b]);
    catc(report, len, ' ');
    for (int b = 0; b < 4; b++) catc(report, len, cf[b]);
    catc(report, len, '|');
    {
        unsigned m = (base + 500) / 1000;
        catc(report, len, '0' + (m / 10) % 10); catc(report, len, '0' + m % 10);
    }
    catc(report, len, '|');
    for (int i = 0; i < 8; i++) { if (i == 4) catc(report, len, ' '); catc(report, len, r[i]); }
    catc(report, len, '|');
    if (found == 1) { cat(report, len, pin_name[pa]); catc(report, len, '>'); catc(report, len, fb == 441 ? '9' : '4'); }
    else if (found == 2) { cat(report, len, pin_name[pa]); catc(report, len, '+'); cat(report, len, pin_name[pb]); catc(report, len, '>'); catc(report, len, fb == 441 ? '9' : '4'); }
    else catc(report, len, '?');
    if (first_other >= 0)
    {
        unsigned m = (other_khz + 500) / 1000;
        catc(report, len, '|'); cat(report, len, pin_name[first_other]); catc(report, len, '=');
        catc(report, len, '0' + (m / 10) % 10); catc(report, len, '0' + m % 10);
    }
}

/* MCLK counter: a port clocked from MCLK through our own clock block (an input: drives nothing) */
static volatile unsigned counter_ready = 0;
void oppo_mclk_counter_init(void)
{
    if (counter_ready)
        return;
    res_setc(CLKBLK_DIAG, XS1_SETC_INUSE_ON);
    res_setclk(CLKBLK_DIAG, PORT_1L);
    res_setc(PORT_1K, XS1_SETC_INUSE_ON);
    res_setclk(PORT_1K, CLKBLK_DIAG);
    res_setc(CLKBLK_DIAG, XS1_SETC_RUN_STARTR);
    counter_ready = 1;
}
unsigned oppo_mclk_counter_ready(void) { return counter_ready; }

unsigned oppo_mclk_measure_khz(void) { return measure_khz(); }

/* 1P (pin 7) is the interrupt line to the player's GPIO 24, active low (confirmed 27/11 by the player's log with
 * diagnostic 2): driven high at rest, as OPPO's firmware does; low tells the player to read registers 5/7/9/0x0B
 * (it reads them every 60 ms while the line stays low). */
void oppo_irq_init(void)
{
    res_setc(PORT_1P, XS1_SETC_INUSE_ON);
    res_setc(PORT_1P, OPPO_PULL_NONE);
    port_out(PORT_1P, 1);
}
void oppo_irq_set(unsigned asserted) { port_out(PORT_1P, asserted ? 0 : 1); }

/* The board's switches, as OPPO's 0118 drives them (its tile-0 helpers at 0x40124 / 0x4016a: peek the port, set or
 * clear one bit, output the whole port; called from its register handler and its AudioHwConfig, decoded 28/11):
 *   4E0 (pin 93)  master clock: low = 45.1584 MHz, high = 49.152 MHz, from each stream format (USB);
 *   on each write of the player to register 0x14 (source):
 *     0 player       4F1 0, 4F2 1, 4F3 1
 *     1 USB          4F1 1, 4F2 1 (then the stream's PCM / DSD), 4F3 1
 *     2 optical      4F1 0, 4F3 0, 4E2 0         3 coaxial      4F1 0, 4F3 0, 4E2 1
 *     4 optical raw  4F1 0, 4F2 1, 4F3 1, 4E2 0  5 coaxial raw  4F1 0, 4F2 1, 4F3 1, 4E2 1
 *   on each write to register 0x15 (1 PCM, 0 DSD): 4F2 = the value.
 * 4E2 is the optical / coaxial select, 4F3 the stereo DAC's I2S-DSD / S/PDIF select, 4F2 PCM / DSD, 4F1 high only for
 * the USB DAC. Left floating (until 3.20) they broke the stereo DAC above 96 kHz and in DSD, and the player's own
 * 48 kHz-based playback (28/11). The other pins (4E1, 4E3, 4F0) keep the level read before the first change. */
#include <hwlock.h>
static hwlock_t g_board_lock;
static volatile unsigned g_sel_ready = 0;
static unsigned g_board_started = 0;
static unsigned g_4e = 0, g_4f = 0;               /* shadows of the outputs */
static volatile unsigned g_source = 0xFF;         /* last value written to 0x14 (0xFF: none since start-up) */
static volatile unsigned g_pcm_writes = 0;        /* the player's writes to 0x15, counted */
static inline unsigned port_peek(unsigned r) { unsigned v; asm volatile("peek %0, res[%1]" : "=r"(v) : "r"(r)); return v; }
static inline unsigned bit(unsigned v, unsigned mask, int on) { return on ? (v | mask) : (v & ~mask); }

static void board_begin(void)
{
    hwlock_acquire(g_board_lock);
    if (!g_board_started)
    {
        g_4e = port_peek(PORT_4E) & 0xF;           /* like 0118's first peek */
        g_4f = port_peek(PORT_4F) & 0xF;
        g_board_started = 1;
    }
}
static void board_end(void)
{
    port_out(PORT_4E, g_4e);
    port_out(PORT_4F, g_4f);
    hwlock_release(g_board_lock);
}

void oppo_mclk_sel_init(void)
{
    res_setc(PORT_4F, XS1_SETC_INUSE_ON);           /* inputs until the first change, then push-pull outputs */
    res_setc(PORT_4E, XS1_SETC_INUSE_ON);
    g_board_lock = hwlock_alloc();
    g_sel_ready = 1;
}

/* Tile 1 forwards each value the player writes to register 0x14 (source) */
void oppo_board_source(unsigned src)
{
    if (!g_sel_ready)
        return;
    board_begin();
    g_source = src;
    switch (src)
    {
        case 0: g_4f = bit(g_4f, 2, 0); g_4f = bit(g_4f, 4, 1); g_4f = bit(g_4f, 8, 1); break;
        case 1: g_4f = bit(g_4f, 2, 1); g_4f = bit(g_4f, 4, 1); g_4f = bit(g_4f, 8, 1); break;
        case 2: g_4f = bit(g_4f, 2, 0); g_4e = bit(g_4e, 4, 0); g_4f = bit(g_4f, 8, 0); break;
        case 3: g_4f = bit(g_4f, 2, 0); g_4e = bit(g_4e, 4, 1); g_4f = bit(g_4f, 8, 0); break;
        case 4: g_4f = bit(g_4f, 2, 0); g_4f = bit(g_4f, 4, 1); g_4f = bit(g_4f, 8, 1); g_4e = bit(g_4e, 4, 0); break;
        case 5: g_4f = bit(g_4f, 2, 0); g_4f = bit(g_4f, 4, 1); g_4f = bit(g_4f, 8, 1); g_4e = bit(g_4e, 4, 1); break;
        default: break;
    }
    board_end();
}

/* ... and to register 0x15 (1 PCM, 0 DSD) */
void oppo_board_pcm(unsigned pcm)
{
    g_pcm_writes++;
    if (!g_sel_ready)
        return;
    board_begin();
    g_4f = bit(g_4f, 4, pcm != 0);
    board_end();
}

/* Each stream format (AudioHwConfig): the master clock's family; on the USB input, 4F2 = PCM (1) / DSD (0) of the
 * stream (0118's own AudioHwConfig helper does both). */
void oppo_mclk_format(int want48, int dsd)
{
    if (!g_sel_ready)
        return;
    board_begin();
    g_4e = bit(g_4e, 1, want48);
    if (g_source == 1)
        g_4f = bit(g_4f, 4, !dsd);
    board_end();
}
void oppo_mclk_input(unsigned input) { oppo_board_source(input); }   /* older name */
unsigned oppo_pcm_writes(void) { return g_pcm_writes; }
int oppo_source_known(void) { return g_source != 0xFF; }
int oppo_mclk_select48(int want48) { oppo_mclk_format(want48, 0); return 1; }

/* Waits (150 ms at most) for the master clock of the wanted family: the player selects it after reading register 5
 * (interrupt line). Returns the OPPO_REG_MCLK_CHECK code. */
unsigned oppo_mclk_wait_family(int want48)
{
    unsigned t0 = now();
#ifdef OPPO_SIM_PRINT
    while (now() - t0 < XS1_TIMER_KHZ)
#else
    while (now() - t0 < 150 * XS1_TIMER_KHZ)
#endif
    {
        int f = family(measure_khz());
        if ((want48 && f == 48) || (!want48 && f == 441))
            return want48 ? 0x48 : 0x41;
    }
    return want48 ? 0xE8 : 0xE1;
}
