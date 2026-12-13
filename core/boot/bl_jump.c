#include "bl_jump.h"
#include "flash_layout.h"
#include "port.h"

void JumpToSlot(uint32_t fw_addr)
{
    /* The first two words of the firmware are its vector table entries:
     *   word 0 = initial stack pointer
     *   word 1 = address of its Reset_Handler (first instruction)        */
    uint32_t appStack = *(volatile uint32_t *)fw_addr;
    uint32_t appReset = *(volatile uint32_t *)(fw_addr + 4U);

    /* Sanity check 1: the stack pointer must point into RAM.
     * Erased flash reads 0xFFFFFFFF, which fails this test.
     * What counts as "RAM" is a fact about the chip, so the port answers it. */
    if (!port_ram_contains(appStack))
    {
        return;
    }

    /* Sanity check 2: the reset handler must have the Thumb bit set (odd). */
    if ((appReset & 1U) == 0U)
    {
        return;
    }

    /* Sanity check 3: the reset handler must lie INSIDE this slot's
     * firmware area. This catches an image built for the other slot. */
    if (appReset < fw_addr || appReset >= (fw_addr + SLOT_FW_MAX_SIZE))
    {
        return;
    }

    /* Starting a program takes chip-specific steps (SysTick, vector table, stack),
     * so the port does it. This call does not return. */
    port_start_app(fw_addr);
}