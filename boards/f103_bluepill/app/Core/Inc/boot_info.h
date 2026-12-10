#ifndef BOOT_INFO_H
#define BOOT_INFO_H

#include <stdint.h>

/* Boot info = the device's memory across resets and power cuts.
 * It lives in two 1 KB flash pages (BOOT_INFO_PAGE0_ADDR / PAGE1_ADDR).
 * Each page holds ONE record. New records go into the page that is NOT
 * the newest, with seq + 1, so one valid copy always survives a power cut.
 * At boot: read both pages, ignore any with a bad CRC, trust the higher seq.
 * All fields are 32-bit, little-endian. */

#define BOOT_INFO_MAGIC         0x42494E46UL    /* "BINF" */

/* boot_slot */
#define BOOT_SLOT_A             0U
#define BOOT_SLOT_B             1U

/* state */
#define BOOT_STATE_CONFIRMED    0U   /* boot_slot is trusted                       */
#define BOOT_STATE_TRIAL        1U   /* boot_slot is a NEW image on probation      */

/* How many boot attempts a new image gets before we roll back */
#define BOOT_TRIALS_DEFAULT     3U

typedef struct
{
    uint32_t magic;         /* +0x00  BOOT_INFO_MAGIC                          */
    uint32_t seq;           /* +0x04  sequence number: the larger one is newer */
    uint32_t boot_slot;     /* +0x08  BOOT_SLOT_A or BOOT_SLOT_B               */
    uint32_t state;         /* +0x0C  BOOT_STATE_CONFIRMED or BOOT_STATE_TRIAL */
    uint32_t trials_left;   /* +0x10  attempts left while in TRIAL             */
    uint32_t record_crc;    /* +0x14  CRC-32 of the five words above           */
} boot_info_t;              /* 24 bytes */

/* record_crc covers everything before it: the first 20 bytes */
#define BOOT_INFO_CRC_BYTES     20U

#endif /* BOOT_INFO_H */
