#include "main.h"
#include "bl_slot.h"
#include "bl_crc.h"
#include "flash_layout.h"
#include "slot_header.h"

int slot_verify(uint32_t slot_addr)
{
    const slot_header_t *hdr = (const slot_header_t *)slot_addr;
    uint32_t fw_addr = slot_addr + SLOT_HEADER_SIZE;

    /* 1. Is there a header at all? (an empty slot reads 0xFFFFFFFF) */
    if (hdr->magic != SLOT_HDR_MAGIC)
    {
        return 1;
    }

    /* 2. Do we understand this header layout? */
    if (hdr->header_version != SLOT_HDR_VERSION)
    {
        return 2;
    }

    /* 3. Is the header itself intact? (24 bytes, very quick) */
    if (bl_crc32((const uint8_t *)hdr, SLOT_HDR_CRC_BYTES) != hdr->header_crc)
    {
        return 3;
    }

    /* 4. Was this firmware built for THIS slot? */
    if (hdr->link_addr != fw_addr)
    {
        return 4;
    }

    /* 5. Is the size believable? (now that we trust the header) */
    if (hdr->fw_size == 0U || hdr->fw_size > SLOT_FW_MAX_SIZE)
    {
        return 5;
    }

    /* 6. Is the firmware itself intact? (the slow check, done last) */
    if (bl_crc32((const uint8_t *)fw_addr, hdr->fw_size) != hdr->fw_crc)
    {
        return 6;
    }

    return 0;   /* the slot is good */
}
