// Pin survey without driving anything: each pin of a port is read with the XMOS's internal weak pull-down, then
// with its weak pull-up, the port staying an input all along. A pin that follows both pulls is driven by nobody
// (an input of another chip, or unconnected); one that keeps its level is held by another chip or a resistor.
// Used on both tiles (tile 0 at start-up for the MCLK select candidates and the I2S lines, tile 1 for the I2C pins).
#include <xs1.h>
#include "oppo_pins.h"

#ifdef OPPO_SIM_PRINT
#define PULL_SETTLE   (XS1_TIMER_KHZ / 100)     /* simulator: 10 us */
#define SAMPLE_GAP    (XS1_TIMER_KHZ / 1000)    /* 1 us */
#else
#define PULL_SETTLE   (XS1_TIMER_KHZ)           /* 1 ms: a weak pull and a few tens of pF settle in microseconds */
#define SAMPLE_GAP    (XS1_TIMER_KHZ / 10)      /* 100 us, 32 samples: 3.2 ms per pull */
#endif
#define SAMPLES       32

static inline void res_setc(unsigned r, unsigned v) { asm volatile("setc res[%0], %1" :: "r"(r), "r"(v)); }
static inline unsigned port_in(unsigned r) { unsigned v; asm volatile("in %0, res[%1]" : "=r"(v) : "r"(r)); return v; }
static inline unsigned port_peek(unsigned r) { unsigned v; asm volatile("peek %0, res[%1]" : "=r"(v) : "r"(r)); return v; }
static inline unsigned now(void) { unsigned t; asm volatile("gettime %0" : "=r"(t)); return t; }
static void wait_ticks(unsigned n) { unsigned t0 = now(); while (now() - t0 < n); }

void oppo_pin_input(unsigned port, unsigned pull)
{
    /* The drive mode only selects the pull resistor here: an input drives nothing. */
    res_setc(port, pull);
    (void) port_in(port);
}

static void sample(unsigned port, unsigned pull, unsigned all, unsigned *v_and, unsigned *v_or)
{
    unsigned a = all, o = 0;
    oppo_pin_input(port, pull);
    wait_ticks(PULL_SETTLE);
    for (int i = 0; i < SAMPLES; i++)
    {
        unsigned v = port_peek(port) & all;
        a &= v;
        o |= v;
        wait_ticks(SAMPLE_GAP);
    }
    *v_and = a;
    *v_or = o;
}

unsigned oppo_pin_survey(unsigned port, unsigned width, char out[])
{
    unsigned all = (1u << width) - 1, la, lo, ha, ho, free_mask = 0;
    sample(port, OPPO_PULL_DOWN, all, &la, &lo);
    sample(port, OPPO_PULL_UP, all, &ha, &ho);
    oppo_pin_input(port, OPPO_PULL_DOWN);           /* back to the reset state: input with the weak pull-down */
    for (unsigned b = 0; b < width; b++)
    {
        unsigned m = 1u << b;
        if (!(lo & m) && (ha & m)) { out[b] = 'f'; free_mask |= m; }   /* follows both pulls: nobody drives it */
        else if ((la & m) && (ha & m)) out[b] = 'H';                   /* stays high */
        else if (!(lo & m) && !(ho & m)) out[b] = 'L';                 /* stays low */
        else out[b] = '~';                                             /* moves on its own: a live signal */
    }
    return free_mask;
}
