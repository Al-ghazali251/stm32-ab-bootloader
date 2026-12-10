#ifndef BL_CRC_H
#define BL_CRC_H

#include <stdint.h>

/* CRC-32 (same result as Python's zlib.crc32). Shared by the slot checks and by
 * the boot info code, in BOTH the bootloader and the app. */
uint32_t bl_crc32(const uint8_t *data, uint32_t len);

#endif /* BL_CRC_H */
