#ifndef OPPO_PINS_H
#define OPPO_PINS_H
#include <xs1.h>

/* Pull resistor of an input port (XS2: the drive-high mode enables the weak pull-down, the drive-low mode the
 * weak pull-up; see xs1.h, set_port_pull_down / set_port_pull_up). */
#define OPPO_PULL_DOWN   XS1_SETC_DRIVE_PULL_DOWN
#define OPPO_PULL_UP     XS1_SETC_DRIVE_PULL_UP
#define OPPO_PULL_NONE   XS1_SETC_DRIVE_DRIVE

/* Port (already in use) made an input with the given pull. */
void oppo_pin_input(unsigned res_id, unsigned pull);

/* Reads every pin of the port with the weak pull-down, then the weak pull-up, never driving it; one character per
 * pin, bit 0 first: 'f' follows both pulls (driven by nobody), 'H' stays high, 'L' stays low, '~' moves on its own.
 * Leaves the port an input with the weak pull-down. Returns the mask of the 'f' pins. */
#ifdef __XC__
unsigned oppo_pin_survey(unsigned res_id, unsigned width, char cls[]);
#else
unsigned oppo_pin_survey(unsigned res_id, unsigned width, char *cls);
#endif
#endif
