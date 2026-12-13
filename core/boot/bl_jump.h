#ifndef BL_JUMP_H
#define BL_JUMP_H

#include <stdint.h>

/* Jump to the firmware whose vector table is at fw_addr
 * (SLOT_A_FW_ADDR or SLOT_B_FW_ADDR).
 * Returns ONLY if the slot does not look like a program, so the caller
 * can stay in the bootloader and report the problem. */
void JumpToSlot(uint32_t fw_addr);

#endif /* BL_JUMP_H */
