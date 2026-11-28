// The OPPO player's view of the XMOS: an I2C slave at 0x3C (registers read and written by the player's driver,
// bdpdrv1) and an interrupt line (the player's GPIO 24, active low, XMOS tile 0 port 4F bit 3 through U408) that
// tells it to read them again.
#ifndef OPPO_LINK_H
#define OPPO_LINK_H

#define OPPO_I2C_ADDR          (0x3C)

/* Registers, as the player's driver uses them */
#define OPPO_REG_VERSION_LO    (0x02)   /* firmware version, low byte  (OPPO 0118: 0x18) */
#define OPPO_REG_VERSION_HI    (0x03)   /* firmware version, high byte (OPPO 0118: 0x01) */
#define OPPO_REG_RATE          (0x05)   /* sample-rate code, see oppo_rate_code() */
#define OPPO_REG_DSD_MODE      (0x07)   /* 0 = PCM, else DSD */
#define OPPO_REG_DSD_SUBMODE   (0x08)
#define OPPO_REG_MQA_AUTH      (0x09)   /* 0 = no MQA (MQA decoder not present in this firmware) */
#define OPPO_REG_MQA_RATE      (0x0B)
#define OPPO_REG_INPUT         (0x14)   /* written: 1 USB, 2 optical, 3 coaxial, else 0 */
#define OPPO_REG_PCM_DSD       (0x15)   /* written: 1 PCM, 0 DSD */
#define OPPO_REG_UPSAMPLE      (0x16)   /* written: the player's upsampling setting */
#define OPPO_REG_SRC_GUESS     (0x17)   /* ours: 1 = USB source inferred from the player's answer to our interrupt (3.33) */
#define OPPO_REG_MCLK_CHECK    (0x1C)   /* ours: 0x41 / 0x48 = 44.1 / 48 kHz family seen as wanted, 0xE1 / 0xE8 = not seen (wanted 44.1 / 48) */
#define OPPO_REG_STREAM        (0x1D)   /* ours, read-only for us: lib_xua stream mode, 0 PCM, 1 DoP, 2 native DSD */
#define OPPO_REG_RECOVER       (0x1F)   /* ours: write 0xA5 then 0x5A to go back to the factory firmware */
#define OPPO_REG_COUNT         (0x80)   /* 3.20: 0x20-0x7F only record what the player writes there */

#define OPPO_REVERT_MAGIC      (0x0BAD5AFE)
#define OPPO_INPUT_MSG         (0x1A570000)     /* | value the player wrote to register 0x14 (source), tile 1 -> tile 0 */
#define OPPO_PCMDSD_MSG        (0x1A580000)     /* | value the player wrote to register 0x15 (1 PCM, 0 DSD) */

/* Messages from the audio tile to the player link (first word) */
#define OPPO_MSG_FORMAT        (1)      /* then sample rate, DSD mode */
#define OPPO_MSG_REPORT        (2)      /* then OPPO_REPORT_LEN characters: start-up measurements */
#define OPPO_MSG_SETREG        (3)      /* then register, value (diagnostic: values the player then reads) */
#define OPPO_USB_WATCHDOG_S    (300)    /* host resets the bus but never configures us for 5 min: revert */

#ifdef __XC__
extern unsafe chanend uc_oppo_link;
void oppo_player_link(void);
void oppo_supervisor(chanend c_audio, chanend c_recover, chanend c_watch);
void oppo_mclk_watch(chanend c_regs);
void oppo_recovery(chanend c);
#endif

#endif
