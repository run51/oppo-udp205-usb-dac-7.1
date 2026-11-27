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
    /* Diagnostic 3: flash layout and master clock at start-up (tile 1 shows it as the USB product name); the MCLK
     * watch (oppo_watch.xc) then reports every change through the player's log. The pin survey and the 1P test of
     * diagnostics 1 and 2 (oppo_mclk_probe) are done. */
    char report[OPPO_REPORT_LEN];
    oppo_diag3_report(report, OPPO_REPORT_LEN);
    unsafe
    {
        uc_oppo_link <: (unsigned) OPPO_MSG_REPORT;
        for (int i = 0; i < OPPO_REPORT_LEN; i++)
            uc_oppo_link <: (unsigned) report[i];
    }
}

void AudioHwConfig(unsigned samFreq, unsigned mClk, unsigned dsdMode, unsigned sampRes_DAC, unsigned sampRes_ADC)
{
    /* Diagnostic firmware: nothing is driven for the master clock. The player's registers (tile 1) follow the
     * stream format; the MCLK watch then pulses the interrupt line (1P) so that the player reads them. */
    unsafe
    {
        uc_oppo_link <: (unsigned) OPPO_MSG_FORMAT;
        uc_oppo_link <: samFreq;
        uc_oppo_link <: dsdMode;
    }
    oppo_format_bump();
}
