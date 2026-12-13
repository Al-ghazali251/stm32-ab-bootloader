#include "main.h"
#include "port.h"
#include <string.h>

/*
 * Port for the STM32F103 (Blue Pill): flash is erased in 1 KB pages and
 * programmed in 16-bit halves, which the HAL does for us.
 */

int port_flash_erase(uint32_t addr, uint32_t len)
{
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t page_error = 0;
    HAL_StatusTypeDef st;

    if (len == 0U)
    {
        return 0;
    }

    HAL_FLASH_Unlock();

    erase.TypeErase   = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = addr;
    erase.NbPages     = (len + FLASH_PAGE_SIZE - 1U) / FLASH_PAGE_SIZE;   /* round up */
    st = HAL_FLASHEx_Erase(&erase, &page_error);

    HAL_FLASH_Lock();

    return (st == HAL_OK) ? 0 : 1;
}

int port_flash_write(uint32_t addr, const void *data, uint32_t len)
{
    const uint8_t *src = (const uint8_t *)data;
    HAL_StatusTypeDef st = HAL_OK;

    HAL_FLASH_Unlock();

    for (uint32_t i = 0; (st == HAL_OK) && (i < len); i += 4U)
    {
        uint32_t word = 0xFFFFFFFFU;                 /* unused bytes of the last word stay erased */
        uint32_t n    = ((len - i) >= 4U) ? 4U : (len - i);

        memcpy(&word, src + i, n);
        st = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr + i, word);
    }

    HAL_FLASH_Lock();

    return (st == HAL_OK) ? 0 : 1;
}