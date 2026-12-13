#ifndef PORT_H
#define PORT_H

#include <stdint.h>

/*
 * The port: everything the shared code needs from the hardware.
 *
 * The code in core/ never touches a chip register. When it needs the hardware
 * it calls one of the functions below. Each board supplies its own version of
 * them (boards/<board>/port/port_<chip>.c).
 *
 * To support a new chip you write these functions. The rules in core/ stay the same.
 */

/* ---- Flash ---------------------------------------------------------------- */

/* Erase every flash page (or sector) that overlaps the bytes [addr, addr + len).
 * Returns 0 on success, non-zero on failure.
 *
 * Careful: on a chip with big sectors, this also erases the rest of those sectors. */
int port_flash_erase(uint32_t addr, uint32_t len);

/* Program len bytes from data into flash starting at addr.
 * The area must have been erased first.
 * Returns 0 on success, non-zero on failure. */
int port_flash_write(uint32_t addr, const void *data, uint32_t len);

#endif /* PORT_H */