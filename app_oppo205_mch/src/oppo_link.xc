// The OPPO player's I2C interface, as the player's driver (bdpdrv1) uses it with OPPO's firmware 0118:
// one-byte registers, the first byte of a write sets the register pointer, reads continue from it.
#include <xs1.h>
#include <platform.h>
#include <stdint.h>
#include "xua.h"
#include "i2c.h"
#include "oppo_link.h"

on tile[XUA_XUD_TILE_NUM]: port p_oppo_scl = PORT_OPPO_I2C_SCL;
on tile[XUA_XUD_TILE_NUM]: port p_oppo_sda = PORT_OPPO_I2C_SDA;

/* Interrupt line to the player (its GPIO 24, polled every 20 ms, active low): pin not identified yet. */
#ifdef PORT_OPPO_IRQ
on tile[XUA_XUD_TILE_NUM]: out port p_oppo_irq = PORT_OPPO_IRQ;
#endif
#define IRQ_PULSE_TICKS        (100 * XS1_TIMER_KHZ)   /* 100 ms: the player sees it low at least once, then high */

unsafe chanend uc_oppo_link;

unsigned oppo_usb_reset_count(void);
unsigned oppo_host_was_active(void);

/* Sample-rate code of register 5 (from the player's side: OPPO Music decodes the same code from the driver). */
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

[[combinable]]
static void oppo_regs(server i2c_slave_callback_if i2c, chanend c_audio, chanend c_recover)
{
    uint8_t regs[OPPO_REG_COUNT] = {0};
    unsigned ptr = 0;
    int first = 0;                    /* next written byte is the register pointer */
    timer t;
    unsigned irq_end;
    int irq_on = 0;
    timer tw;
    unsigned wd_next, wd_seconds = 0;
    int recover_armed = 0;              /* 0xA5 written to 0x1F, waiting for 0x5A */
    tw :> wd_next;

    regs[OPPO_REG_VERSION_HI] = BCD_DEVICE_J;
    regs[OPPO_REG_VERSION_LO] = (BCD_DEVICE_M << 4) | BCD_DEVICE_N;
#ifdef PORT_OPPO_IRQ
    p_oppo_irq <: 1;
#endif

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
                {
                    if (ptr == OPPO_REG_RECOVER)
                    {
                        if (recover_armed && data == 0x5A)
                            c_recover <: (unsigned) OPPO_REVERT_MAGIC;     /* tile 0 erases and reboots */
                        recover_armed = (data == 0xA5);
                    }
                    else if (ptr < OPPO_REG_COUNT)
                        regs[ptr] = data;      /* 0x14 input, 0x15 PCM/DSD, 0x16 upsampling: kept for now */
                    ptr++;
                }
                r = I2C_SLAVE_ACK;
                break;

            case i2c.master_requires_data() -> uint8_t data:
                data = (ptr < OPPO_REG_COUNT) ? regs[ptr] : 0;
                ptr++;
                break;

            case i2c.stop_bit():
                break;

            /* From AudioHwConfig on the audio tile: a new stream format. */
            case c_audio :> unsigned rate:
                unsigned dsd;
                c_audio :> dsd;
                regs[OPPO_REG_RATE] = oppo_rate_code(rate);
                regs[OPPO_REG_DSD_MODE] = dsd ? 1 : 0;
                regs[OPPO_REG_DSD_SUBMODE] = 0;
                regs[OPPO_REG_MQA_AUTH] = 0;
                regs[OPPO_REG_MQA_RATE] = 0;
#ifdef PORT_OPPO_IRQ
                p_oppo_irq <: 0;
#endif
                t :> irq_end;
                irq_end += IRQ_PULSE_TICKS;
                irq_on = 1;
                break;

            /* USB watchdog, once a second */
            case tw when timerafter(wd_next) :> void:
                wd_next += XS1_TIMER_HZ;
                if (oppo_host_was_active())
                    wd_seconds = 0;                         /* configured since power-up: never fires */
                else if (oppo_usb_reset_count() != 0 && wd_seconds < 0xFFFFFFFF)
                {
                    wd_seconds++;
                    if (wd_seconds == OPPO_USB_WATCHDOG_S)
                        c_recover <: (unsigned) OPPO_REVERT_MAGIC;
                }
                break;

            case irq_on => t when timerafter(irq_end) :> void:
#ifdef PORT_OPPO_IRQ
                p_oppo_irq <: 1;
#endif
                irq_on = 0;
                break;
        }
    }
}

void oppo_player_link(chanend c, chanend c_recover)
{
    i2c_slave_callback_if i_i2c;
    [[combine]]
    par
    {
        i2c_slave(i_i2c, p_oppo_scl, p_oppo_sda, OPPO_I2C_ADDR);
        oppo_regs(i_i2c, c, c_recover);
    }
}
