#ifndef BL_BOOTINFO_H
#define BL_BOOTINFO_H

#include <stdint.h>
#include "boot_info.h"

/* Read the two boot info pages and return the newest VALID record in *out.
 * Returns 1 if a valid record was found.
 * Returns 0 if neither page holds a valid record (a brand new board); in that
 * case *out is filled with the default: seq 0, slot A, CONFIRMED, 0 trials. */
int bootinfo_load(boot_info_t *out);

/* Save a new record. The caller sets boot_slot, state and trials_left.
 * This function fills in magic, seq (newest + 1) and the CRC, and writes the
 * record into the page that is NOT the newest, so one valid copy always survives
 * a power cut. Returns 0 on success, 1 if the flash write failed, 2 if the
 * read-back did not match. */
int bootinfo_save(const boot_info_t *rec);

#endif /* BL_BOOTINFO_H */
