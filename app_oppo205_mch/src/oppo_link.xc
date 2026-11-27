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

on tile[XUA_XUD_TILE_NUM]: port p_oppo_scl = PORT_OPPO_I2C_SCL;
on tile[XUA_XUD_TILE_NUM]: port p_oppo_sda = PORT_OPPO_I2C_SDA;

unsafe chanend uc_oppo_link;

/* oppo_safety.c */
unsigned oppo_usb_reset_count(void);
unsigned oppo_host_was_active(void);
void oppo_set_report(char s[]);
uint8_t oppo_reg_read(unsigned n);
void oppo_reg_write(unsigned n, uint8_t v);
void oppo_regs_set_format(unsigned rate, unsigned dsd);
unsigned oppo_revert_requested(void);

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
    i2c_slave_callback_if i_i2c;
    [[combine]]
    par
    {
        i2c_slave(i_i2c, p_oppo_scl, p_oppo_sda, OPPO_I2C_ADDR);
        oppo_regs(i_i2c);
    }
}

void oppo_supervisor(chanend c_audio, chanend c_recover)
{
    timer tw;
    unsigned next, ticks = 0, wd_seconds = 0;
    int reverting = 0;
    tw :> next;

    while (1)
    {
        select
        {
            /* From the audio tile: start-up report, or a new stream format (AudioHwConfig). */
            case c_audio :> unsigned msg:
                if (msg == OPPO_MSG_REPORT)
                {
                    char s[OPPO_REPORT_LEN];
                    for (int i = 0; i < OPPO_REPORT_LEN; i++)
                    {
                        unsigned ch;
                        c_audio :> ch;
                        s[i] = (char) ch;
                    }
                    s[OPPO_REPORT_LEN - 1] = 0;
                    oppo_set_report(s);         /* USB product string, then the bus attach may go on */
                }
                else
                {
                    unsigned rate, dsd;
                    c_audio :> rate;
                    c_audio :> dsd;
                    oppo_regs_set_format(rate, dsd);
                }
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
                if (++ticks < 20)
                    break;
                ticks = 0;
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
