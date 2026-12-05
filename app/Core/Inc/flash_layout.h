#ifndef INC_FLASH_LAYOUT_H_
#define INC_FLASH_LAYOUT_H_

#include <stdint.h>

/* STM32F103C8T6: 64 KB flash, 1 KB pages, 0x08000000 .. 0x0800FFFF */

/* ======================================================================
 * OLD single-application layout (still used by the current code).
 * These names are retired in a later step, once nothing uses them.
 * ====================================================================== */

/* Bootloader: 16 KB */
#define BL_START_ADDR           0x08000000UL

/* Application Header: 1 KB */
#define APP_HEADER_ADDR         0x08004000UL

/* Application: 47 KB */
#define APP_START_ADDR          0x08004400UL
#define APP_MAX_SIZE            (47UL * 1024UL)


/* ======================================================================
 * NEW A/B layout
 *
 *   0x08000000  Bootloader                  16 KB
 *   0x08004000  Boot info page 0             1 KB
 *   0x08004400  Boot info page 1             1 KB
 *   0x08004800  Slot A  (header + firmware) 23 KB
 *   0x0800A400  Slot B  (header + firmware) 23 KB
 *   0x08010000  end of flash
 * ====================================================================== */

#define BL_SIZE                 0x4000UL                    /* 16 KB */

/* Boot info: two pages used in turn, so one copy is always intact */
#define BOOT_INFO_PAGE0_ADDR    0x08004000UL
#define BOOT_INFO_PAGE1_ADDR    0x08004400UL
#define BOOT_INFO_PAGE_SIZE     0x0400UL                    /* 1 KB */

/* Slots: each = 512-byte image header + firmware */
#define SLOT_SIZE               0x5C00UL                    /* 23 KB */
#define SLOT_HEADER_SIZE        0x0200UL                    /* 512 bytes */

#define SLOT_A_ADDR             0x08004800UL                /* slot A header starts here */
#define SLOT_B_ADDR             0x0800A400UL                /* slot B header starts here */

/* Firmware (vector table) starts right after each header.
 * 0x200-aligned, which is what VTOR needs. */
#define SLOT_A_FW_ADDR          (SLOT_A_ADDR + SLOT_HEADER_SIZE)   /* 0x08004A00 */
#define SLOT_B_FW_ADDR          (SLOT_B_ADDR + SLOT_HEADER_SIZE)   /* 0x0800A600 */

/* Largest firmware that fits in a slot: 23 KB - 512 B = 22.5 KB */
#define SLOT_FW_MAX_SIZE        (SLOT_SIZE - SLOT_HEADER_SIZE)     /* 0x5A00 = 23040 bytes */

#define FLASH_END_ADDR          0x08010000UL                /* first address after flash */

#endif /* INC_FLASH_LAYOUT_H_ */
