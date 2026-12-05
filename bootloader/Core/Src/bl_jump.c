#include "main.h"
#include "bl_jump.h"
#include "flash_layout.h"

typedef void (*pFunction)(void);

void JumpToSlot(uint32_t fw_addr)
{
    /* The first two words of the firmware are its vector table entries:
     *   word 0 = initial stack pointer
     *   word 1 = address of its Reset_Handler (first instruction)        */
    uint32_t appStack = *(volatile uint32_t *)fw_addr;
    uint32_t appReset = *(volatile uint32_t *)(fw_addr + 4U);

    /* Sanity check 1: the stack pointer must point into RAM.
     * Erased flash reads 0xFFFFFFFF, which fails this test. */
    if ((appStack & 0x2FFE0000U) != 0x20000000U)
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

    __disable_irq();

    /* Stop SysTick */
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;

    /* The firmware's interrupts must use ITS vector table */
    SCB->VTOR = fw_addr;

    __set_MSP(appStack);
    __enable_irq();

    ((pFunction)appReset)();
}
