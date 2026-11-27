// The stereo board's DAC reads "DATA4" (XMOS 1H) in PCM, where the player's own decoder puts its stereo signal: give
// it the front pair, bit for bit. Called by lib_xua's audio hub for every sample frame, after the USB samples arrive;
// samplesOut has I2S_CHANS_DAC (10) entries, 8 and 9 being the fifth I2S line. Harmless in DSD (those slots unused).
#include "xua.h"

#if (I2S_CHANS_DAC >= 10)
void UserBufferManagement(unsigned sampsFromUsbToAudio[], unsigned sampsFromAudioToUsb[])
{
    sampsFromUsbToAudio[8] = sampsFromUsbToAudio[0];
    sampsFromUsbToAudio[9] = sampsFromUsbToAudio[1];
}
#endif
