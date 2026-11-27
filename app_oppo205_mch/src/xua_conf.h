// OPPO UDP-205 multichannel USB DAC: lib_xua configuration.
#ifndef _XUA_CONF_H_
#define _XUA_CONF_H_

/* Tiles: the board is wired for USB on tile 1 and every audio line on tile 0 (OPPO's own firmware 0118 runs USB on
 * tile 0 and the MQA decoder on tile 1, which leaves the extra data lines on ports the USB PHY takes). */
#define XUA_AUDIO_IO_TILE_NUM      (0)
#define XUA_XUD_TILE_NUM           (1)
#define XUA_PLL_REF_TILE_NUM       (0)
#define XUA_MIDI_TILE_NUM          (1)

#define AUDIO_CLASS                (2)
#define MIXER                      (0)
#define MAX_MIX_COUNT              (0)
#define MIDI                       (0)
#define XUA_SPDIF_TX_EN            (0)
#define XUA_SPDIF_RX_EN            (0)
#define XUA_ADAT_TX_EN             (0)
#define XUA_ADAT_RX_EN             (0)
#define HID_CONTROLS               (0)

/* 8 channels to the 7.1 board's ES9038PRO (4 I2S lines: DATA0 on 1M, then three of 1E/1F/1G/1H), no input. */
#define I2S_CHANS_DAC              (8)
#define I2S_CHANS_ADC              (0)
#define NUM_USB_CHAN_OUT           (8)
#define NUM_USB_CHAN_IN            (0)
#define CODEC_MASTER               (0)        /* the XMOS drives BCLK and LRCK, as OPPO's firmware does */
#define XUA_SYNCMODE               XUA_SYNCMODE_ASYNC
/* MCLK only reaches tile 0 (measured: pin 91 not connected to tile-1 1L, pin 13): the async feedback's MCLK
 * timestamps are taken on tile 0 and sent to the USB tile (our lib_xua change). */
#define XUA_MCLK_COUNT_ON_AUDIO_TILE (1)

/* Master clocks: two oscillators next to U104 (to confirm by their markings). 8 channels x 32 bits fit a USB 2.0
 * high-speed isochronous packet up to 192 kHz. DSD (native, up to 6 channels on the board) comes later (DSD_CHANS_DAC). */
#define MCLK_441                   (512*44100)
#define MCLK_48                    (512*48000)
#define MIN_FREQ                   (44100)
#define MAX_FREQ                   (192000)

/* Same identity as OPPO's firmware, so that OPPO's Windows driver and its DFU tool still work. */
#define VENDOR_ID                  (0x22D9)
#define PID_AUDIO_2                (0x0461)
#define PID_AUDIO_1                (0x0461)
#define DFU_PID                    (0x0461)    /* OPPO 0118 keeps the same PID in DFU mode */
#define VENDOR_STR                 "OPPO"
#define PRODUCT_STR_A2             "OPPO UDP-205 USB AUDIO 2.0 DAC"
#define PRODUCT_STR_A1             "OPPO UDP-205 USB AUDIO 2.0 DAC"
/* bcdDevice 0x0200 (OPPO: 0x0118): shown by the DFU tool, and the player reads it over I2C (registers 3/2) - the
 * player's patched driver opens channels 3-8 of the 7.1 DAC only for this major version. */
#define BCD_DEVICE_J               (2)
#define BCD_DEVICE_M               (0)
#define BCD_DEVICE_N               (0)

/* DFU through OPPO's tool: plain SPI boot flash on tile 0 ports 1A-1D (not quad SPI). */
#define XUA_DFU_EN                 (1)
#define XUA_QUAD_SPI_FLASH         (0)

#define XUA_POWERMODE              XUA_POWERMODE_SELF

#endif
