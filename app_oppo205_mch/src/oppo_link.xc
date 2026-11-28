// Tile 1: the OPPO player's I2C interface (as the player's driver, bdpdrv1, uses it with OPPO's firmware 0118:
// one-byte registers, the first byte of a write sets the register pointer, reads continue from it), and the
// supervisor (start-up report, stream format, USB watchdog, revert requests).
//
// The two run on separate cores and share the registers through oppo_safety.c: lib_i2c's slave waits for SDA high
// before anything else, so on a wrong pin guess (the I2C pins are not confirmed) only the I2C side stalls - the
// report, the watchdog and the audio tile's messages keep working.
#include <xs1.h>
#include <platform.h>
#include <stdint.h>
#include "xua.h"
#include "i2c.h"
#include "oppo_link.h"
#include "oppo_mclk.h"
#include "oppo_pins.h"

on tile[XUA_XUD_TILE_NUM]: port p_oppo_scl = PORT_OPPO_I2C_SCL;
on tile[XUA_XUD_TILE_NUM]: port p_oppo_sda = PORT_OPPO_I2C_SDA;
/* The same two ports as resource IDs, for the survey (must match PORT_OPPO_I2C_SCL/SDA in oppo205.xn) */
#define I2C_SCL_ID  XS1_PORT_1C
#define I2C_SDA_ID  XS1_PORT_1D

unsafe chanend uc_oppo_link;

/* oppo_safety.c */
unsigned oppo_usb_reset_count(void);
unsigned oppo_host_was_active(void);
void oppo_set_report(char s[]);
uint8_t oppo_reg_read(unsigned n);
unsigned oppo_reg_write_count(unsigned which);
void oppo_reg_write(unsigned n, uint8_t v);
void oppo_regs_set_format(unsigned rate, unsigned dsd);
void oppo_reg_set(unsigned n, unsigned v);
unsigned oppo_revert_requested(void);
void oppo_set_i2c_pins(char scl, char sda);

[[combinable]]
static void oppo_regs(server i2c_slave_callback_if i2c)
{
    unsigned ptr = 0;
    int first = 0;                    /* next written byte is the register pointer */

    while (1)
    {
        select
        {
            case i2c.ack_write_request(void) -> i2c_slave_ack_t r:
                first = 1;
                r = I2C_SLAVE_ACK;
                break;

            case i2c.ack_read_request(void) -> i2c_slave_ack_t r:
                r = I2C_SLAVE_ACK;
                break;

            case i2c.master_sent_data(uint8_t data) -> i2c_slave_ack_t r:
                if (first)
                {
                    ptr = data;
                    first = 0;
                }
                else
                    oppo_reg_write(ptr++, data);
                r = I2C_SLAVE_ACK;
                break;

            case i2c.master_requires_data() -> uint8_t data:
                data = oppo_reg_read(ptr++);
                break;

            case i2c.stop_bit():
                break;
        }
    }
}

void oppo_player_link(void)
{
    /* The I2C pins are a guess (1C/1D, pins 121/122, from OPPO's firmware): survey them first, never driven. An I2C
     * bus has pull-ups (idle 'H') or traffic ('~'); anything else ('f' driven by nobody, 'L' held low) is not one,
     * and the slave is not started there (it pulls SDA low to acknowledge). */
    char scl[1], sda[1];
    oppo_pin_survey(I2C_SCL_ID, 1, scl);
    oppo_pin_survey(I2C_SDA_ID, 1, sda);
    oppo_pin_input(I2C_SCL_ID, OPPO_PULL_NONE);              /* lib_i2c's default: no pull */
    oppo_pin_input(I2C_SDA_ID, OPPO_PULL_NONE);
    oppo_set_i2c_pins(scl[0], sda[0]);
    if ((scl[0] != 'H' && scl[0] != '~') || (sda[0] != 'H' && sda[0] != '~'))
        return;

    i2c_slave_callback_if i_i2c;
    [[combine]]
    par
    {
        i2c_slave(i_i2c, p_oppo_scl, p_oppo_sda, OPPO_I2C_ADDR);
        oppo_regs(i_i2c);
    }
}

static void oppo_message(chanend c, unsigned msg)
{
    if (msg == OPPO_MSG_REPORT)
    {
        char s[OPPO_REPORT_LEN];
        for (int i = 0; i < OPPO_REPORT_LEN; i++)
        {
            unsigned ch;
            c :> ch;
            s[i] = (char) ch;
        }
        s[OPPO_REPORT_LEN - 1] = 0;
        oppo_set_report(s);         /* USB product string, then the bus attach may go on */
    }
    else if (msg == OPPO_MSG_SETREG)
    {
        unsigned reg, val;
        c :> reg;
        c :> val;
        oppo_reg_set(reg, val);
    }
    else
    {
        unsigned rate, dsd;
        c :> rate;
        c :> dsd;
        oppo_regs_set_format(rate, dsd);
    }
}

void oppo_supervisor(chanend c_audio, chanend c_recover, chanend c_watch)
{
    timer tw;
    unsigned next, ticks = 0, wd_seconds = 0, up_seconds = 0;
    int reverting = 0;
    unsigned seen_w14 = 0, seen_w15 = 0;  /* player's writes to 0x14 / 0x15 already forwarded */
    tw :> next;

    while (1)
    {
        select
        {
            /* From the audio tile: start-up report, or a new stream format (AudioHwConfig). */
            case c_audio :> unsigned msg:
                oppo_message(c_audio, msg);
                break;

            /* From the MCLK watch (tile 0, diagnostic): register values */
            case c_watch :> unsigned msg:
                oppo_message(c_watch, msg);
                break;

            /* Every 50 ms: the player's revert command; every second: the USB watchdog. */
            case tw when timerafter(next) :> void:
                next += 50 * XS1_TIMER_KHZ;
                if (reverting)
                    break;
                if (oppo_revert_requested())
                {
                    reverting = 1;
                    c_recover <: (unsigned) OPPO_REVERT_MAGIC;     /* tile 0 erases and reboots */
                    break;
                }
                {
                    /* Each write of the player to the source (0x14) and PCM/DSD (0x15) registers goes to tile 0,
                     * which sets the board's switches (4E/4F) as OPPO's 0118 does. */
                    unsigned w14 = oppo_reg_write_count(0), w15 = oppo_reg_write_count(1);
                    if (w14 != seen_w14)
                    {
                        seen_w14 = w14;
                        c_recover <: (unsigned) (OPPO_INPUT_MSG | oppo_reg_read(OPPO_REG_INPUT));
                    }
                    if (w15 != seen_w15)
                    {
                        seen_w15 = w15;
                        c_recover <: (unsigned) (OPPO_PCMDSD_MSG | oppo_reg_read(OPPO_REG_PCM_DSD));
                    }
                }
                if (++ticks < 20)
                    break;
                ticks = 0;
                up_seconds++;
#if OPPO_DIAG_REVERT_S
                /* Diagnostic firmware: meant to be read once from a computer, then replaced. No host has configured
                 * it within OPPO_DIAG_REVERT_S of power-up (USB not working, or the player used without a computer):
                 * go back to the factory firmware. */
                if (!oppo_host_was_active() && up_seconds >= OPPO_DIAG_REVERT_S)
                {
                    reverting = 1;
                    c_recover <: (unsigned) OPPO_REVERT_MAGIC;
                    break;
                }
#endif
                if (oppo_host_was_active())
                    wd_seconds = 0;                         /* configured since power-up: never fires */
                else if (oppo_usb_reset_count() != 0)
                {
                    wd_seconds++;
                    if (wd_seconds == OPPO_USB_WATCHDOG_S)
                    {
                        reverting = 1;
                        c_recover <: (unsigned) OPPO_REVERT_MAGIC;
                    }
                }
                break;
        }
    }
}
