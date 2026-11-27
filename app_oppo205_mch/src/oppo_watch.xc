// Diagnostic 3 (tile 0): MCLK watch. Every 250 ms the master clock reaching 1L is measured; when it changes (or the
// stream format does), its frequency in MHz goes to register 0x0B and the interrupt line is pulsed: the player
// reads the registers and logs "XU216_MQA_SAMPLE_RATE_CODE 0x2d" (45 MHz) or "0x31" (49 MHz) next to the sample
// rate, which vidinfo shows without any access to the XMOS from the player side.
#include <xs1.h>
#include <platform.h>
#include "xua.h"
#include "oppo_link.h"
#include "oppo_mclk.h"

void oppo_mclk_watch(chanend c_regs)
{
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
