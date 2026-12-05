#ifndef SLOT_HEADER_H
#define SLOT_HEADER_H

#include <stdint.h>

/* Every slot starts with a 512-byte header, followed by the firmware.
 * The header is created AUTOMATICALLY by make_image.py after the build.
 * Only the first 28 bytes (7 words) are used; the rest is 0xFF.
 * All fields are 32-bit, little-endian. */

#define SLOT_HDR_MAGIC       0x41423031UL     /* "AB01" */
#define SLOT_HDR_VERSION     1U               /* layout version of this header */

typedef struct
{
    uint32_t magic;            /* +0x00  SLOT_HDR_MAGIC                          */
    uint32_t header_version;   /* +0x04  SLOT_HDR_VERSION                        */
    uint32_t link_addr;        /* +0x08  address the firmware was built to run at */
    uint32_t fw_size;          /* +0x0C  firmware size in bytes                  */
    uint32_t fw_crc;           /* +0x10  CRC-32 of the firmware bytes            */
    uint32_t fw_version;       /* +0x14  firmware version number                 */
    uint32_t header_crc;       /* +0x18  CRC-32 of the six words above           */
} slot_header_t;               /* 28 bytes; the rest of the 512 bytes is 0xFF    */

/* header_crc covers everything before it: the first 24 bytes */
#define SLOT_HDR_CRC_BYTES   24U

#endif /* SLOT_HEADER_H */
