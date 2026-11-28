// Tile 0 task: waits for a revert request from tile 1 (USB watchdog or the player's I2C command).
#include <xs1.h>
#include <platform.h>
#include "xua.h"
#include "oppo_link.h"
#include "oppo_mclk.h"

void oppo_revert_to_factory(void);

void oppo_recovery(chanend c)
{
    unsigned magic;
    while (1)
    {
        c :> magic;
        if (magic == OPPO_REVERT_MAGIC)
            oppo_revert_to_factory();      /* does not return */
        else if ((magic & 0xFFFF0000) == OPPO_INPUT_MSG)
            oppo_board_source(magic & 0xFF);
        else if ((magic & 0xFFFF0000) == OPPO_PCMDSD_MSG)
            oppo_board_pcm(magic & 0xFF);
    }
}
