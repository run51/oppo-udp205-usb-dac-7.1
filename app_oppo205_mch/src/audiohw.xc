// Board hooks called by lib_xua on the audio tile (tile 0).
#include <xs1.h>
#include <platform.h>
#include "xua.h"
#include "oppo_link.h"
#include "oppo_mclk.h"

static int probed = 0;

void AudioHwInit()
{
    if (probed)
        return;
    probed = 1;
    /* Find which output selects the 44.1 / 48 kHz master clock (see oppo_mclk.c) and report what was seen. */
    char report[OPPO_REPORT_LEN];
    oppo_mclk_probe(report, OPPO_REPORT_LEN);
    unsafe
    {
        uc_oppo_link <: (unsigned) OPPO_MSG_REPORT;
        for (int i = 0; i < OPPO_REPORT_LEN; i++)
            uc_oppo_link <: (unsigned) report[i];
    }
}

void AudioHwConfig(unsigned samFreq, unsigned mClk, unsigned dsdMode, unsigned sampRes_DAC, unsigned sampRes_ADC)
{
    timer t;
    unsigned t0;

    /* Master clock of the right family (no-op if the selection was not found at start-up). */
    oppo_mclk_select(mClk);

    /* Tell the player: registers first (tile 1), then the interrupt line (4F bit 3, this tile), low for 60 ms -
     * the player polls it every 20 ms. */
    unsafe
    {
        uc_oppo_link <: (unsigned) OPPO_MSG_FORMAT;
        uc_oppo_link <: samFreq;
        uc_oppo_link <: dsdMode;
    }
    oppo_irq_set(1);
    t :> t0;
    t when timerafter(t0 + 60 * XS1_TIMER_KHZ) :> void;
    oppo_irq_set(0);
}
