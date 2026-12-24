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

/* Diagnostic firmware (OPPO_DIAG): stereo on DATA0 only, i.e. the same lines as OPPO's firmware (1M, 1N, 1O); the
 * extra lines 1E-1H are only surveyed, never driven. Later: 8 channels to the 7.1 board's ES9038PRO (4 I2S lines:
 * DATA0 on 1M, then three of 1E/1F/1G/1H), no input. */
#ifndef OPPO_DIAG
#define OPPO_DIAG                  (0)
#endif
#ifndef OPPO_ONE_LINE
#define OPPO_ONE_LINE              (0)
#endif
#ifndef OPPO_TWO_USB
#define OPPO_TWO_USB               (0)
#endif
#if OPPO_DIAG
#define I2S_CHANS_DAC              (2)
#define NUM_USB_CHAN_OUT           (2)
#elif OPPO_ONE_LINE
/* Test build (3.90): the multichannel firmware with OPPO's line usage only (PCM on DATA0, DSD on DSD0/DSD1), to see
 * whether the extra lines keep the stereo board's DAC from locking above 96 kHz and in DSD. */
#define I2S_CHANS_DAC              (2)
#define NUM_USB_CHAN_OUT           (8)
#elif OPPO_TWO_USB
/* Test build (3.91): the 3.13 audio lines (DATA0-4, FL/FR copied to 1H) but only two USB channels, a quarter of the
 * USB traffic, as OPPO's firmware: does the USB load keep the stereo board's DAC from locking at 176.4 / 192 kHz and
 * in DSD (DoP at 176.4 kHz)? */
#define I2S_CHANS_DAC              (10)
#define NUM_USB_CHAN_OUT           (2)
#else
/* 8 USB channels on DATA0-3 (1M 1E 1F 1G) for the 7.1 board, plus DATA4 (1H) for the stereo board's DAC, which reads
 * that line in PCM (service manual: DAC_I2S_DATA4_DSD3): it carries a copy of FL/FR (UserBufferManagement, oppo_stereo.c).
 * Left floating, 1H picked up the clocks and the stereo DAC took 176.4 kHz PCM for DSD (27/11). */
#define I2S_CHANS_DAC              (10)
#define NUM_USB_CHAN_OUT           (8)
#endif
#define I2S_CHANS_ADC              (0)
/* Multichannel: the host sees 7.1 (FL FR FC LFE BL BR SL SR, Windows' order), so its speaker test and surround
 * playback work; DATA0 (1M) carries FL/FR, DATA1-3 the next pairs (line order on 1E-1G to be checked by ear). */
#if OPPO_TWO_USB
#define XUA_OUT_CHANNEL_CONFIG     (0x00000003)
#elif !OPPO_DIAG
#define XUA_OUT_CHANNEL_CONFIG     (0x0000063F)
#endif
#if !OPPO_DIAG
/* DSD up to 5.1 on the board's six DSD lines (oppo205.xn), native (raw DSD alternate setting, as OPPO's firmware)
 * or DoP; up to DSD128 native, DSD64 DoP (MAX_FREQ 192 kHz). USB channel n goes to DSD line n (order to be checked
 * by ear against the player's DSD switches). Our lib_xua change lifts its two-channel limit. */
#if OPPO_ONE_LINE || OPPO_TWO_USB
#define DSD_CHANS_DAC              (2)
#else
#define DSD_CHANS_DAC              (6)
#endif
#if OPPO_ONE_LINE || OPPO_TWO_USB
/* Test builds: 32-bit PCM, 24-bit PCM, raw DSD */
#define STREAM_FORMAT_OUTPUT_1_RESOLUTION_BITS   (32)
#define STREAM_FORMAT_OUTPUT_2_RESOLUTION_BITS   (24)
#else
/* 3.30: four stream formats (our lib_xua change allows four, each with its own channel count, highest rate and
 * channel configuration), the stereo ones reaching OPPO's own limits (0118: PCM 768 kHz, DSD512), within USB 2.0's
 * 1024 bytes per microframe:
 *   alt 1  PCM 32-bit  7.1   up to 192 kHz     (8 x 4 x 25 = 800 bytes)
 *   alt 2  PCM 32-bit  2.0   up to 768 kHz     (2 x 4 x 97 = 776 bytes; DoP up to DSD256)
 *   alt 3  DSD raw     2.0   up to DSD512      (768 kHz words: 2 x 4 x 97 = 776 bytes, as OPPO's 0118)
 *   alt 4  DSD raw     5.1   up to DSD128      (176.4 kHz words: 6 x 4 x 24 = 576 bytes)
 *   alt 5  DSD raw     7.1   up to DSD128      (192 kHz words: 8 x 4 x 25 = 800 bytes; channels 7-8 unused, the
 *                                               board has six DSD lines)
 *   alt 6  PCM 24-bit  5.1   up to 384 kHz     (3-byte samples: 6 x 3 x 49 = 882 bytes; 32-bit samples would need
 *                                               1176 bytes)
 * Linux enables native DSD (DSD_U32_BE) on every raw alternate of OPPO devices (vendor 0x22D9) and picks the
 * alternate by channel count (alts 3 and 4). OPPO's Windows driver (Thesycon, bdp 3.34) offers native DSD only for
 * the selected PCM format's raw twin of the same channel count (its first one): alt 5 is the 7.1 format's twin, so
 * that native DSD up to DSD128 works with the driver set to 8 channels; stereo DSD256/512 needs the 2-channel
 * setting (or the driver's automatic mode, registry StreamFormatSelectionMode = 2). The packet sizes are the
 * driver's own check: ceil(rate / 8000) + 1 samples. The hub gets only the format's channels (XUA_COMPACT_OUT) and
 * in stereo drives DATA0 (1M) and its copy on 1H only. */
#define OUTPUT_FORMAT_COUNT                      (6)
#define STREAM_FORMAT_OUTPUT_1_RESOLUTION_BITS   (32)
#define STREAM_FORMAT_OUTPUT_2_RESOLUTION_BITS   (32)
#define STREAM_FORMAT_OUTPUT_3_RESOLUTION_BITS   (32)
#define STREAM_FORMAT_OUTPUT_4_RESOLUTION_BITS   (32)
#define STREAM_FORMAT_OUTPUT_5_RESOLUTION_BITS   (32)
#define STREAM_FORMAT_OUTPUT_6_RESOLUTION_BITS   (24)
#define HS_STREAM_FORMAT_OUTPUT_6_SUBSLOT_BYTES  (3)
#define STREAM_FORMAT_OUTPUT_1_DATAFORMAT        UAC_FORMAT_TYPEI_PCM
#define STREAM_FORMAT_OUTPUT_2_DATAFORMAT        UAC_FORMAT_TYPEI_PCM
#define STREAM_FORMAT_OUTPUT_3_DATAFORMAT        UAC_FORMAT_TYPEI_RAW_DATA
#define STREAM_FORMAT_OUTPUT_4_DATAFORMAT        UAC_FORMAT_TYPEI_RAW_DATA
#define STREAM_FORMAT_OUTPUT_5_DATAFORMAT        UAC_FORMAT_TYPEI_RAW_DATA
#define STREAM_FORMAT_OUTPUT_6_DATAFORMAT        UAC_FORMAT_TYPEI_PCM
#define HS_STREAM_FORMAT_OUTPUT_1_CHAN_COUNT     (8)
#define HS_STREAM_FORMAT_OUTPUT_2_CHAN_COUNT     (2)
#define HS_STREAM_FORMAT_OUTPUT_3_CHAN_COUNT     (2)
#define HS_STREAM_FORMAT_OUTPUT_4_CHAN_COUNT     (6)
#define HS_STREAM_FORMAT_OUTPUT_5_CHAN_COUNT     (8)
#define HS_STREAM_FORMAT_OUTPUT_6_CHAN_COUNT     (6)
#define HS_STREAM_FORMAT_OUTPUT_1_MAX_FREQ       (192000)
#define HS_STREAM_FORMAT_OUTPUT_2_MAX_FREQ       (768000)
#define HS_STREAM_FORMAT_OUTPUT_3_MAX_FREQ       (768000)
#define HS_STREAM_FORMAT_OUTPUT_4_MAX_FREQ       (176400)
#define HS_STREAM_FORMAT_OUTPUT_5_MAX_FREQ       (192000)
#define HS_STREAM_FORMAT_OUTPUT_6_MAX_FREQ       (384000)
#define XUA_OUT_CHANNEL_CONFIG_1                 (0x0000063F)   /* FL FR FC LFE BL BR SL SR */
#define XUA_OUT_CHANNEL_CONFIG_2                 (0x00000003)   /* FL FR */
#define XUA_OUT_CHANNEL_CONFIG_3                 (0x00000003)
#define XUA_OUT_CHANNEL_CONFIG_4                 (0x0000003F)   /* FL FR FC LFE BL BR */
#define XUA_OUT_CHANNEL_CONFIG_5                 (0x0000063F)   /* FL FR FC LFE BL BR SL SR */
#define XUA_OUT_CHANNEL_CONFIG_6                 (0x0000003F)   /* FL FR FC LFE BL BR */
#define XUA_COMPACT_OUT                          (1)
#ifndef XUA_COMPACT_OUT_EXTRA_WIRE
#define XUA_COMPACT_OUT_EXTRA_WIRE               (4)            /* 1H: the copy of FL/FR (oppo_stereo.c) */
#endif
#ifndef XUA_PIPELINED_XFER
#define XUA_PIPELINED_XFER                       (1)            /* samples requested one frame ahead... */
#endif
#ifndef XUA_PIPELINED_MAX_CHANS
#define XUA_PIPELINED_MAX_CHANS                  (6)            /* ...up to 5.1 (5.1 at 352.8 kHz: 3-byte unpacking) */
#endif
#endif
#endif
#define NUM_USB_CHAN_IN            (0)
#define CODEC_MASTER               (0)        /* the XMOS drives BCLK and LRCK, as OPPO's firmware does */
#define XUA_SYNCMODE               XUA_SYNCMODE_ASYNC
/* MCLK only reaches tile 0 (measured: pin 91 not connected to tile-1 1L, pin 13): the async feedback's MCLK
 * timestamps are taken on tile 0 and sent to the USB tile (our lib_xua change). */
#define XUA_MCLK_COUNT_ON_AUDIO_TILE (1)

/* Master clocks: oscillators XU2 "45.158" and XO3 "49.152" next to U104 (read on the board 27/11), i.e. 1024 fs.
 * 8 channels x 32 bits fit a USB 2.0 high-speed isochronous packet up to 192 kHz. DSD (native, up to 6 channels on
 * the board) comes later (DSD_CHANS_DAC). */
#define MCLK_441                   (1024*44100)   /* 45.1584 MHz */
#define MCLK_48                    (1024*48000)   /* 49.152 MHz */
#define MIN_FREQ                   (44100)
#if OPPO_DIAG || OPPO_ONE_LINE || OPPO_TWO_USB
#define MAX_FREQ                   (192000)
#else
#define MAX_FREQ                   (768000)       /* 3.30: stereo formats up to 768 kHz / DSD512 */
#endif

/* Same identity as OPPO's firmware, so that OPPO's Windows driver and its DFU tool still work. */
#define VENDOR_ID                  (0x22D9)
#define PID_AUDIO_2                (0x0461)
#define PID_AUDIO_1                (0x0461)
#define DFU_PID                    (0x0461)    /* OPPO 0118 keeps the same PID in DFU mode */
#define VENDOR_STR                 "OPPO"
#define PRODUCT_STR_A2             "OPPO UDP-205 USB DAC 7.1"
#define PRODUCT_STR_A1             "OPPO UDP-205 USB DAC 7.1"
/* bcdDevice (OPPO: 0x0118): shown by the DFU tool, and the player reads it over I2C (registers 3/2). The player's
 * patched driver (oppo-dv-mkv mchfix.sh) gives channels 3-8 of the 7.1 DAC the volume only for major version 3, the
 * multichannel firmware: 0x0300. The stereo diagnostic firmware is 0x0200 (channels 3-8 stay muted). */
#if OPPO_DIAG
#define BCD_DEVICE_J               (2)
#else
#define BCD_DEVICE_J               (3)
#endif
#if OPPO_DIAG
#define BCD_DEVICE_M               (0)
#elif OPPO_ONE_LINE || OPPO_TWO_USB
#define BCD_DEVICE_M               (9)    /* 3.9x: test builds */
#else
#define BCD_DEVICE_M               (1)    /* 3.10: DSD */
#endif
#if OPPO_DIAG
#define BCD_DEVICE_N               (3)    /* diagnostic 4: pins 93-100 forced one by one, MCLK measured */
#elif OPPO_ONE_LINE
#define BCD_DEVICE_N               (0)
#elif OPPO_TWO_USB
#define BCD_DEVICE_N               (1)    /* 3.91: two USB channels */
#else
#undef BCD_DEVICE_M
#define BCD_DEVICE_M               (4)    /* 3.4x: first public release (3.36 validated, renumbered) */
#ifndef OPPO_TEST_N
#define OPPO_TEST_N                (3)
#endif
#define BCD_DEVICE_N               (OPPO_TEST_N)    /* 3.43 */
/* 3.42: one data line (1M, as in OPPO's own firmware) above 384 kHz, and above 705.6 kHz stereo PCM runs in a minimal
 * hub loop (LRCK, left, LRCK, right, then the sample transfer - what 0118 does): at 768 kHz the full loop left only
 * ~0.5 us for a late reply of the USB decoupler (dropouts on a tone), the minimal loop ~0.86 us. */
#ifndef XUA_EXTRA_WIRE_MAX_FREQ
#define XUA_EXTRA_WIRE_MAX_FREQ    (384000)
#endif
#ifndef XUA_STEREO_FAST_MIN_FREQ
#define XUA_STEREO_FAST_MIN_FREQ   (705601)
#endif
#endif

/* DFU through OPPO's tool: plain SPI boot flash on tile 0 ports 1A-1D (not quad SPI). U105 is a cFeon EN25F40
 * (4 Mbit, JEDEC 0x1C3113), not in libflash's default list: same description as in OPPO's firmware 0118.
 * 3.43: OPPO's 0115 and 0118 accept TWO flash chips (first the EN25F40, then a Winbond W25X40, JEDEC 0xEF3013, same
 * commands and 64 KB sectors; read from their spec tables). 3.40-3.42 knew only the first one: on a player whose DAC
 * board carries the Winbond, the DFU could not open the flash (no answer to the first block, and the player's
 * revert command did nothing). Both are listed now, matched by their JEDEC id. */
#define XUA_DFU_EN                 (1)
#define XUA_QUAD_SPI_FLASH         (0)
/* Safety (our lib_xua changes): DFU runs in its own task and never waits for the audio path; a dead master clock
 * makes the I2S ports run from the 100 MHz reference instead of blocking. */
#define XUA_DFU_STANDALONE         (1)
#define XUA_MCLK_FALLBACK_REF      (1)
#define DFU_FLASH_DEVICE           FL_DEVICE_CFEON_EN25F40, FL_DEVICE_OPPO_W25X40
#define OPPO_FL_DEVICE(TYPE_ID, JEDEC_ID) \
{ \
    TYPE_ID,                /* flash type id, as OPPO's */ \
    256,                    /* page size */ \
    2048,                   /* num pages (512 KB) */ \
    3,                      /* address size */ \
    4,                      /* clock divider */ \
    0x9F,                   /* SPI_RDID */ \
    0,                      /* id dummy bytes */ \
    3,                      /* id size in bytes */ \
    JEDEC_ID,               /* device id */ \
    0xD8,                   /* sector erase (64 KB) */ \
    0,                      /* erases the whole sector */ \
    0x06,                   /* SPI_WREN */ \
    0x04,                   /* SPI_WRDI */ \
    PROT_TYPE_NONE,         /* no sector protection */ \
    {{0,0},{0,0}},          /* protection values */ \
    0x02,                   /* SPI_PP */ \
    0x0B,                   /* SPI_READ_FAST */ \
    1,                      /* read dummy byte */ \
    SECTOR_LAYOUT_REGULAR,  /* regular sectors */ \
    {65536,{0,{0}}},        /* 64 KB sectors */ \
    0x05,                   /* SPI_RDSR */ \
    0x01,                   /* SPI_WRSR */ \
    0x01,                   /* SPI_WIP_BIT_MASK */ \
}
#define FL_DEVICE_CFEON_EN25F40    OPPO_FL_DEVICE(0x84, 0x1C3113)
#define FL_DEVICE_OPPO_W25X40      OPPO_FL_DEVICE(0x83, 0xEF3013)   /* Winbond W25X40, as in OPPO's 0115/0118 */

/* DFU writes through OPPO's Thesycon tool (27/11: with lib_xua's defaults the first block failed):
 * - lib_xua reserves FLASH_MAX_UPGRADE_SIZE (default 512 KB) for the new image: the whole EN25F40, so there was no
 *   room after the boot loader and the factory image. 128 KB: room for OPPO's 0118 (103 KB) and our images (64 KB).
 * - The erase is done while handling the first block, as older lib_xua releases did (and OPPO's firmware). */
#define FLASH_MAX_UPGRADE_SIZE     (128 * 1024)
/* I2S clocks exactly as OPPO's 0118 makes them (its ConfigAudioPorts at 0x42402, decoded 28/11): master clock input
 * inverted (setc 0x600f on 1L), bit clock = a clock block dividing it (divide 1 at 768 kHz: BCLK = MCLK), output on
 * 1O, word clock and data clocked by that same clock block - lib_xua's own scheme plus the inversion. The stereo DAC's
 * failure above 96 kHz was the board switches (4F, 3.21), not the clocks: the software bit clock and the pin-clocked
 * word clock tried in 3.14-3.16 are off again (they cannot do BCLK = MCLK anyway). */
#define XUA_MCLK_INVERT            (1)
#ifndef XUA_I2S_CLK_FROM_PIN
#define XUA_I2S_CLK_FROM_PIN       (0)
#endif
/* 3.19: report the free tile-0 pins in registers (oppo_watch.xc) */
#ifndef OPPO_PIN_WATCH
#define OPPO_PIN_WATCH             (1)
#endif
#ifndef XUA_I2S_BCLK_SOFT
#define XUA_I2S_BCLK_SOFT          (0)
#endif
#define XUA_DFU_BLOCKING_ERASE     (1)

/* Bus-powered, like OPPO's firmware (configuration descriptor bmAttributes 0x80, 500 mA): in self-powered mode XUD
 * waits for VBUS on the chip's USB_VBUS pin, which may not be wired on this board - the USB would never attach. */
#define XUA_POWERMODE              XUA_POWERMODE_BUS

/* Diagnostic build: the start-up survey replaces the USB product name (shown by OPPO's DFU tool and Windows), and
 * the firmware goes back to the factory one by itself if no computer has configured it within 5 minutes of
 * power-up (it is meant to be read once, then replaced). */
#ifndef OPPO_REPORT_AS_PRODUCT
#define OPPO_REPORT_AS_PRODUCT     (OPPO_DIAG)
#endif
#ifndef OPPO_DIAG_REVERT_S
#define OPPO_DIAG_REVERT_S         (OPPO_DIAG ? 300 : 0)
#endif

#endif
