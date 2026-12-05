#ifndef BL_SLOT_H
#define BL_SLOT_H

#include <stdint.h>

/* Verify the slot that starts at slot_addr (SLOT_A_ADDR or SLOT_B_ADDR).
 * Checks are done from cheapest to most expensive and stop at the first failure.
 * Returns 0 if the slot is good, otherwise:
 *   1 = bad magic number
 *   2 = unknown header version
 *   3 = header CRC mismatch (the header itself is damaged)
 *   4 = link address does not match this slot (image built for the other slot)
 *   5 = firmware size is zero or too big
 *   6 = firmware CRC mismatch (the firmware is damaged)
 */
int slot_verify(uint32_t slot_addr);

#endif /* BL_SLOT_H */
