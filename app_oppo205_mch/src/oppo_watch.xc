// Diagnostic 3 (tile 0): MCLK watch. Every 250 ms the master clock reaching 1L is measured; when it changes (or the
// stream format does), its frequency in MHz goes to register 0x0B and the interrupt line is pulsed: the player
// reads the registers and logs "XU216_MQA_SAMPLE_RATE_CODE 0x2d" (45 MHz) or "0x31" (49 MHz) next to the sample
// rate, which vidinfo shows without any access to the XMOS from the player side.
#include <xs1.h>
#include <platform.h>
#include "xua.h"
#include "oppo_link.h"
#include "oppo_mclk.h"

#if !OPPO_DIAG && OPPO_PIN_WATCH
/* 3.19: the free pins of tile 0, sampled every 20 ms (never driven), reported in our registers 0x19-0x1B and 0x1E
 * and the master clock in 0x18 (MHz): to find the line by which the player asks for the 44.1 / 48 kHz oscillator
 * during its own playback (OPPO's 0118 follows it; the driver writes no rate to the XMOS for that source). */
#define W_4E 0x40400
#define W_4F 0x40500
#define W_8A 0x80000
#define W_8B 0x80100
#define W_1I 0x10a00
#define W_1J 0x10800
static inline unsigned w_peek(unsigned r) { unsigned v; asm volatile("peek %0, res[%1]" : "=r"(v) : "r"(r)); return v; }
static inline void w_inuse(unsigned r) { asm volatile("setc res[%0], 0x8" :: "r"(r)); }
static void w_send(chanend c, unsigned reg, unsigned val)
{
    c <: (unsigned) OPPO_MSG_SETREG;
    c <: reg;
    c <: val;
}
#endif

void oppo_mclk_watch(chanend c_regs)
{
#if !OPPO_DIAG && OPPO_PIN_WATCH
    {
        timer t;
        unsigned next, last[5] = {0x100, 0x100, 0x100, 0x100, 0x100};
        while (!oppo_mclk_counter_ready())      /* AudioHwInit enabled 4E/4F and the MCLK counter */
            ;
        w_inuse(W_8A); w_inuse(W_8B); w_inuse(W_1I); w_inuse(W_1J);    /* inputs, no pull */
        t :> next;
        while (1)
        {
            t when timerafter(next) :> void;
            next += 20 * XS1_TIMER_KHZ;
            unsigned v[5];
            v[0] = (w_peek(W_4E) & 0xF) | ((w_peek(W_4F) & 0xF) << 4);
            v[1] = w_peek(W_8A) & 0xFF;
            v[2] = w_peek(W_8B) & 0xFF;
            v[3] = (w_peek(W_1I) & 1) | ((w_peek(W_1J) & 1) << 1);
            v[4] = (oppo_mclk_measure_khz() + 500) / 1000;
            const unsigned regs[5] = {0x1E, 0x1A, 0x1B, 0x19, 0x18};
            for (int i = 0; i < 5; i++)
                if (v[i] != last[i])
                {
                    w_send(c_regs, regs[i], v[i]);
                    last[i] = v[i];
                }
        }
    }
#endif
#if !OPPO_DIAG
    return;
#endif
    timer t;
    unsigned next, last_mhz = 0xFF, last_seq = 0;
    oppo_irq_init();
    while (!oppo_mclk_counter_ready())          /* set up by AudioHwInit */
        ;
    t :> next;
    while (1)
    {
        t when timerafter(next) :> void;
        next += 250 * XS1_TIMER_KHZ;
        unsigned mhz = (oppo_mclk_measure_khz() + 500) / 1000;
        unsigned seq = oppo_format_seq();
        if (mhz != last_mhz || seq != last_seq)
        {
            c_regs <: (unsigned) OPPO_MSG_SETREG;
            c_regs <: (unsigned) OPPO_REG_MQA_RATE;
            c_regs <: mhz;
            oppo_irq_set(1);
            t :> next;
            t when timerafter(next + 40 * XS1_TIMER_KHZ) :> void;     /* 40 ms: the player polls every 20 ms */
            oppo_irq_set(0);
            last_mhz = mhz;
            last_seq = seq;
            t :> next;
            next += 250 * XS1_TIMER_KHZ;
        }
    }
}
