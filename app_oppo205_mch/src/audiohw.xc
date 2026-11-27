// Board hooks called by lib_xua on the audio tile (tile 0).
#include <xs1.h>
#include <platform.h>
#include "xua.h"
#include "oppo_link.h"

void AudioHwInit()
{
    /* Nothing to set up yet: the 7.1 board's ES9038PRO and the input switches are driven by the player. */
}

void AudioHwConfig(unsigned samFreq, unsigned mClk, unsigned dsdMode, unsigned sampRes_DAC, unsigned sampRes_ADC)
{
    /* TODO: select the 44.1 kHz or 48 kHz family master clock (U104 / the two oscillators, wiring to measure). */

    /* Tell the player (I2C registers + interrupt line, on tile 1). */
    unsafe
    {
        uc_oppo_link <: samFreq;
        uc_oppo_link <: dsdMode;
    }
}
