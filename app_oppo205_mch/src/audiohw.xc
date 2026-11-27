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
    /* Survey the pins and the master clock (oppo_mclk.c), report what was seen (tile 1: USB product name). */
    /* Recognisable values for the player to read if 1P turns out to be its interrupt line (see oppo_mclk.c):
     * rate code 5 (192 kHz), MQA rate code 0x0A (192 kHz); OPPO's firmware at rest gives 0/1 and 0x00/0x08. */
    unsafe
    {
        uc_oppo_link <: (unsigned) OPPO_MSG_SETREG; uc_oppo_link <: (unsigned) OPPO_REG_RATE; uc_oppo_link <: 5u;
        uc_oppo_link <: (unsigned) OPPO_MSG_SETREG; uc_oppo_link <: (unsigned) OPPO_REG_MQA_RATE; uc_oppo_link <: 0x0Au;
    }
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
    /* Diagnostic firmware: nothing is driven for the master clock or the interrupt line (their pins are what the
     * start-up survey looks for); the player's registers (tile 1) follow the stream format. */
    unsafe
    {
        uc_oppo_link <: (unsigned) OPPO_MSG_FORMAT;
        uc_oppo_link <: samFreq;
        uc_oppo_link <: dsdMode;
    }
}
