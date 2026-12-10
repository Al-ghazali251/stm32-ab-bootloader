#include "main.h"
#include "bl_bootinfo.h"
#include "bl_crc.h"             /* bl_crc32() */
#include "flash_layout.h"

/* Is this record usable? Checks the marker, the values, and the CRC. */
static int record_ok(const boot_info_t *r)
{
    if (r->magic != BOOT_INFO_MAGIC)
    {
        return 0;
    }
    if (r->boot_slot > BOOT_SLOT_B || r->state > BOOT_STATE_TRIAL)
    {
        return 0;
    }
    if (bl_crc32((const uint8_t *)r, BOOT_INFO_CRC_BYTES) != r->record_crc)
    {
        return 0;
    }
    return 1;
}

/* Which page holds the newest valid record? 0 = page 0, 1 = page 1, -1 = none. */
static int newest_page(void)
{
    const boot_info_t *p0 = (const boot_info_t *)BOOT_INFO_PAGE0_ADDR;
    const boot_info_t *p1 = (const boot_info_t *)BOOT_INFO_PAGE1_ADDR;
    int ok0 = record_ok(p0);
    int ok1 = record_ok(p1);

    if (ok0 && ok1)
    {
        return (p1->seq > p0->seq) ? 1 : 0;
    }
    if (ok0)
    {
        return 0;
    }
    if (ok1)
    {
        return 1;
    }
    return -1;
}

int bootinfo_load(boot_info_t *out)
{
    int page = newest_page();

    if (page < 0)
    {
        out->magic       = BOOT_INFO_MAGIC;
        out->seq         = 0;
        out->boot_slot   = BOOT_SLOT_A;
        out->state       = BOOT_STATE_CONFIRMED;
        out->trials_left = 0;
        out->record_crc  = 0;
        return 0;
    }

    *out = *(const boot_info_t *)((page == 0) ? BOOT_INFO_PAGE0_ADDR : BOOT_INFO_PAGE1_ADDR);
    return 1;
}

/* Erase one boot info page, write the record into it, and read it back. */
static int page_write(uint32_t page_addr, const boot_info_t *rec)
{
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t page_error = 0;
    HAL_StatusTypeDef st;
    const uint32_t *words = (const uint32_t *)rec;
    const uint32_t count = sizeof(boot_info_t) / sizeof(uint32_t);

    HAL_FLASH_Unlock();

    erase.TypeErase   = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = page_addr;
    erase.NbPages     = 1;
    st = HAL_FLASHEx_Erase(&erase, &page_error);

    for (uint32_t i = 0; (st == HAL_OK) && (i < count); i++)
    {
        st = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, page_addr + (i * 4U), words[i]);
    }

    HAL_FLASH_Lock();

    if (st != HAL_OK)
    {
        return 1;
    }

    /* Read it back: this is the device's memory, so a silent failure is not acceptable */
    for (uint32_t i = 0; i < count; i++)
    {
        if (*(volatile uint32_t *)(page_addr + (i * 4U)) != words[i])
        {
            return 2;
        }
    }

    return 0;
}

int bootinfo_save(const boot_info_t *rec)
{
    boot_info_t out = *rec;
    int page = newest_page();
    uint32_t old_seq = 0;
    uint32_t target;

    if (page >= 0)
    {
        old_seq = ((const boot_info_t *)((page == 0) ? BOOT_INFO_PAGE0_ADDR
                                                     : BOOT_INFO_PAGE1_ADDR))->seq;
    }

    /* Write into the page that is NOT the newest. With no valid record, use page 0. */
    target = (page == 0) ? BOOT_INFO_PAGE1_ADDR : BOOT_INFO_PAGE0_ADDR;

    out.magic      = BOOT_INFO_MAGIC;
    out.seq        = old_seq + 1U;
    out.record_crc = bl_crc32((const uint8_t *)&out, BOOT_INFO_CRC_BYTES);

    return page_write(target, &out);
}
