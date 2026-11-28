// Ways back to the factory firmware (OPPO's, kept in flash): erase our upgrade image, then reboot.
// - USB watchdog (tile 1): a host keeps resetting the bus but never configures this firmware, for 5 minutes after
//   power-up: our USB side is broken, revert. Disarmed for good once a host has configured us since power-up.
// - The player's I2C command: 0xA5 then 0x5A written to register 0x1F (oppo_reg_write below, polled by the
//   supervisor in oppo_link.xc).
// - The DFU tool's "revert to factory" request (handled by lib_xua).
#include <xs1.h>
#include "xua.h"

extern volatile unsigned g_xua_usb_reset_count;        /* lib_xua endpoint 0 (our change) */
static volatile unsigned g_host_was_active = 0;

/* lib_xua hook: called with 1 when the host sets our configuration */
void UserHostActive(int active)
{
    if (active)
        g_host_was_active = 1;
}

unsigned oppo_usb_reset_count(void) { return g_xua_usb_reset_count; }
unsigned oppo_host_was_active(void) { return g_host_was_active; }

/* The player's registers (oppo_link.xc): written by the supervisor (stream format), read and written by the I2C
 * side. One byte each, so a read never sees half an update. */
#include <stdint.h>
#include "oppo_link.h"
static volatile uint8_t g_regs[OPPO_REG_COUNT] = {
    [OPPO_REG_VERSION_HI] = BCD_DEVICE_J,
    [OPPO_REG_VERSION_LO] = (BCD_DEVICE_M << 4) | BCD_DEVICE_N,
};
static volatile unsigned g_revert_request = 0;
static unsigned g_recover_armed = 0;             /* 0xA5 written to 0x1F, waiting for 0x5A (I2C core only) */

uint8_t oppo_reg_read(unsigned n)
{
    return (n < OPPO_REG_COUNT) ? g_regs[n] : 0;
}

/* The player's writes to the source (0x14) and PCM/DSD (0x15) registers, counted so that tile 1 forwards each one
 * to tile 0, which sets the board's switches as OPPO's 0118 does on every such write. */
static volatile unsigned g_wcount[2] = {0, 0};
unsigned oppo_reg_write_count(unsigned which) { return g_wcount[which & 1]; }

void oppo_reg_write(unsigned n, uint8_t v)
{
    if (n == OPPO_REG_RECOVER)
    {
        if (g_recover_armed && v == 0x5A)
            g_revert_request = 1;
        g_recover_armed = (v == 0xA5);
        return;
    }
    if (n < OPPO_REG_COUNT && n != OPPO_REG_VERSION_HI && n != OPPO_REG_VERSION_LO)
        g_regs[n] = v;
    if (n == OPPO_REG_INPUT)                     /* the counts change after the value, for the reader on the other side */
        g_wcount[0]++;
    else if (n == OPPO_REG_PCM_DSD)
        g_wcount[1]++;
}

unsigned oppo_revert_requested(void) { return g_revert_request; }

/* From the audio tile (diagnostic): any register but the version and the revert one. */
void oppo_reg_set(unsigned n, unsigned v)
{
    if (n < OPPO_REG_COUNT && n != OPPO_REG_VERSION_HI && n != OPPO_REG_VERSION_LO && n != OPPO_REG_RECOVER)
        g_regs[n] = (uint8_t) v;
}

/* Sample-rate code of register 5 (OPPO Music decodes the same code from the player's driver). */
static uint8_t oppo_rate_code(unsigned rate)
{
    switch (rate)
    {
        case 44100:  return 0;
        case 48000:  return 1;
        case 88200:  return 2;
        case 96000:  return 3;
        case 176400: return 4;
        case 192000: return 5;
        case 352800: return 6;
        case 384000: return 7;
        case 705600: return 8;
        case 768000: return 9;
        default:     return 0;
    }
}

void oppo_regs_set_format(unsigned rate, unsigned dsd)
{
    g_regs[OPPO_REG_RATE] = oppo_rate_code(rate);
    g_regs[OPPO_REG_DSD_MODE] = dsd ? 2 : 0;          /* 2 = DSD (native or DoP: DSD reaches the DACs natively) */
    g_regs[OPPO_REG_DSD_SUBMODE] = 0;
    g_regs[OPPO_REG_MQA_AUTH] = 0;
    g_regs[OPPO_REG_MQA_RATE] = 0;
    g_regs[OPPO_REG_STREAM] = (uint8_t) dsd;          /* lib_xua's DSD mode, for checks over I2C (never read by the player) */
}

/* Tile 0 (flash ports 1A-1D): erase every upgrade image so that the factory image boots, then reboot. */
int flash_cmd_init(void);
int flash_cmd_erase_all(void);
int flash_cmd_deinit(void);
void device_reboot(void);

void oppo_revert_to_factory(void)
{
    if (flash_cmd_init() == 0)
    {
        flash_cmd_erase_all();
        flash_cmd_deinit();
    }
    device_reboot();
}

/* Start-up report (oppo_mclk.c, sent from tile 0) followed by the I2C pins (surveyed here on tile 1): shown as the
 * USB product name, e.g. in OPPO's DFU tool or Windows' device manager. The bus attach waits for it (XUA_UserPreXUD):
 * the survey can wait about a minute for the master clock. Under 60 characters (lib_xud's string buffer). */
#include <string.h>
#include "oppo_mclk.h"
#ifdef OPPO_SIM_PRINT
#include <print.h>
#endif
#define REPORT_WAIT_S   75
void XUA_Endpoint0_setProductStr(char *product_str);
static volatile unsigned g_report_done = 0;
static char g_report[OPPO_REPORT_LEN + 8];
static volatile unsigned g_i2c_done = 0;
static char g_i2c_pins[3] = "??";

void oppo_set_i2c_pins(char scl, char sda)
{
    g_i2c_pins[0] = scl;
    g_i2c_pins[1] = sda;
    g_i2c_done = 1;
}

static inline unsigned now(void) { unsigned t; asm volatile("gettime %0" : "=r"(t)); return t; }

void oppo_set_report(char s[])
{
    unsigned t0 = now();
    while (!g_i2c_done && now() - t0 < XS1_TIMER_HZ / 10)     /* done long before: a few ms after power-up */
        ;
    g_report[0] = 0;
    strncat(g_report, s, OPPO_REPORT_LEN - 1);
    strcat(g_report, " I2C ");
    strcat(g_report, g_i2c_pins);
#if OPPO_REPORT_AS_PRODUCT
    XUA_Endpoint0_setProductStr(g_report);
#endif
    g_report_done = 1;
#ifdef OPPO_SIM_PRINT
    printstr("report: "); printstrln(g_report);
#endif
}

void XUA_UserPreXUD(void)
{
#if !OPPO_REPORT_AS_PRODUCT
    return;                         /* no start-up report outside the diagnostic firmware */
#endif
    for (unsigned s = 0; s < REPORT_WAIT_S && !g_report_done; s++)
    {
        unsigned t0 = now();
        while (!g_report_done && now() - t0 < XS1_TIMER_HZ)
            ;
    }
}
