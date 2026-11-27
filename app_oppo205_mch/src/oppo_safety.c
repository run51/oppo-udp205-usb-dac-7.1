// Ways back to the factory firmware (OPPO's, kept in flash): erase our upgrade image, then reboot.
// - USB watchdog (tile 1): a host keeps resetting the bus but never configures this firmware, for 5 minutes after
//   power-up: our USB side is broken, revert. Disarmed for good once a host has configured us since power-up.
// - The player's I2C command (tile 1, oppo_link.xc): magic writes to register 0x1F.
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
