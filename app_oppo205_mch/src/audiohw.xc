// Board hooks called by lib_xua on the audio tile (tile 0).
#include <xs1.h>
#include <platform.h>
#include "xua.h"
#include "oppo_link.h"
#include "oppo_mclk.h"

static int probed = 0;

#if OPPO_DIAG
void AudioHwInit()
{
    if (probed)
        return;
    probed = 1;
    /* Diagnostic 4: which of pins 93-100 selects the 49.152 MHz oscillator (oppo_force_test); the MCLK watch
     * (oppo_watch.xc) still reports every change through the player's log. Earlier diagnostics: pin survey and 1P
     * (oppo_mclk_probe), flash layout (oppo_diag3_report). */
    char report[OPPO_REPORT_LEN];
    oppo_force_test(report, OPPO_REPORT_LEN);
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

#else /* multichannel firmware */

void AudioHwInit()
{
    if (probed)
        return;
    probed = 1;
    oppo_mclk_counter_init();       /* MCLK measurement, to wait for the oscillator after a switch */
    oppo_mclk_sel_init();           /* pin 93 low: 45.1584 MHz */
    oppo_irq_init();                /* pin 7 high: no interrupt */
}

void AudioHwConfig(unsigned samFreq, unsigned mClk, unsigned dsdMode, unsigned sampRes_DAC, unsigned sampRes_ADC)
{
    timer t;
    unsigned t0;

    /* Master clock of the stream's family, then the player's registers (tile 1), then the interrupt line low for
     * 40 ms: the player polls it every 20 ms and reads registers 5/7/9/0x0B, as with OPPO's firmware. */
    oppo_mclk_format(mClk == MCLK_48, dsdMode != 0);   /* pin 93 and, on the USB input, 4F2 (as 0118) */
    unsafe
    {
        /* In DSD, lib_xua gives the DSD bit rate (2822400 for DSD64): the player expects the rate code of the 32-bit
         * word rate (2 = 88.2 kHz for DSD64, as OPPO's firmware reports it). */
        uc_oppo_link <: (unsigned) OPPO_MSG_FORMAT;
        uc_oppo_link <: (dsdMode ? samFreq / 32 : samFreq);
        uc_oppo_link <: dsdMode;
    }
    unsigned w0 = oppo_pcm_writes();
    int unknown = !oppo_source_known();
    oppo_irq_set(1);
    t :> t0;
    t when timerafter(t0 + 40 * XS1_TIMER_KHZ) :> void;
    oppo_irq_set(0);
    /* Source not written since start-up (we restarted, e.g. after a DFU update, with the player already on an input;
     * it writes 0x14 only when its input changes): the player answers our interrupt with a write to 0x15 only when
     * its source is the USB DAC (bdpdrv1 adac_xu216_i2c_irq_det calls vMCU_Set_DSD for source 1 only). Its other
     * writes to 0x15 follow its own playback, not our interrupt. A write within 300 ms of the interrupt = USB. */
#ifdef OPPO_SIM_PRINT
    unknown = 0;                    /* simulator: no player to answer, do not wait */
#endif
    if (unknown)
    {
        unsigned now;
        do
        {
            t :> now;
        } while ((oppo_pcm_writes() == w0) && ((now - t0) < 300 * XS1_TIMER_KHZ));
        if ((oppo_pcm_writes() != w0) && !oppo_source_known())
        {
            oppo_board_source(1);
            oppo_mclk_format(mClk == MCLK_48, dsdMode != 0);   /* 4F2 for this stream */
            unsafe
            {
                uc_oppo_link <: (unsigned) OPPO_MSG_SETREG;
                uc_oppo_link <: (unsigned) OPPO_REG_SRC_GUESS;
                uc_oppo_link <: 1u;
            }
        }
    }
    /* The player picks the oscillator once it has read the rate: check it got the right family (register 0x1C) */
    {
        unsigned chk = oppo_mclk_wait_family(mClk == MCLK_48);
        unsafe
        {
            uc_oppo_link <: (unsigned) OPPO_MSG_SETREG;
            uc_oppo_link <: (unsigned) OPPO_REG_MCLK_CHECK;
            uc_oppo_link <: chk;
        }
    }
}
#endif
