#ifndef BL_BOOT_H
#define BL_BOOT_H

/* Decide which slot to boot, using the boot info, and jump to it.
 *
 * Returns ONLY if no slot could be booted. The return value is the error code
 * of the slot that was tried first:
 *   1 = no magic, 2 = header version, 3 = header CRC, 4 = link address,
 *   5 = size, 6 = firmware CRC, 7 = verified but the jump returned
 */
int boot_run(void);

#endif /* BL_BOOT_H */
