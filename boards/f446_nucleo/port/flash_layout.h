#ifndef FLASH_LAYOUT_H
#define FLASH_LAYOUT_H

/* ----------------------------------------------------------------------
 * Flash map: Nucleo-F446RE (512 KB flash, uneven sectors)
 *
 *   sector 0   16 KB  0x08000000 \
 *   sector 1   16 KB  0x08004000 /  BOOTLOADER           (32 KB)
 *   sector 2   16 KB  0x08008000     boot info copy 0    (16 KB)
 *   sector 3   16 KB  0x0800C000     boot info copy 1    (16 KB)
 *   sector 4   64 KB  0x08010000     spare (unused)
 *   sector 5  128 KB  0x08020000     SLOT A              (128 KB)
 *   sector 6  128 KB  0x08040000     SLOT B              (128 KB)
 *   sector 7  128 KB  0x08060000     spare (staging area for later)
 *
 * Every region starts exactly on a sector start, so erasing one region
 * never damages its neighbour.
 * ---------------------------------------------------------------------- */

#define BL_SIZE                 0x8000UL        /* 32 KB */

#define BOOT_INFO_PAGE0_ADDR    0x08008000UL
#define BOOT_INFO_PAGE1_ADDR    0x0800C000UL
#define BOOT_INFO_PAGE_SIZE     0x4000UL        /* 16 KB: one whole sector */

#define SLOT_SIZE               0x20000UL       /* 128 KB: one whole sector */
#define SLOT_HEADER_SIZE        0x0200UL        /* 512 bytes */

#define SLOT_A_ADDR             0x08020000UL
#define SLOT_B_ADDR             0x08040000UL

#define SLOT_A_FW_ADDR          (SLOT_A_ADDR + SLOT_HEADER_SIZE)
#define SLOT_B_FW_ADDR          (SLOT_B_ADDR + SLOT_HEADER_SIZE)

#define SLOT_FW_MAX_SIZE        (SLOT_SIZE - SLOT_HEADER_SIZE)

#define FLASH_END_ADDR          0x08080000UL

#endif /* FLASH_LAYOUT_H */
