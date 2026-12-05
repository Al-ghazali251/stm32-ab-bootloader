/*
 * bl_boo.c
 *
 *  Created on: Nov 28, 2026
 *      Author: DELL
 */


#include "main.h"
#include "bl_boot.h"
#include "bl_bootinfo.h"
#include "bl_slot.h"
#include "bl_jump.h"
#include "bl_log.h"
#include "boot_info.h"
#include "flash_layout.h"

/* Letter for log messages */
#define SLOT_NAME(s)   (((s) == BOOT_SLOT_A) ? "A" : "B")

/* Start address of a slot (where its 512-byte header begins) */
static uint32_t slot_addr(uint32_t slot)
{
    return (slot == BOOT_SLOT_A) ? SLOT_A_ADDR : SLOT_B_ADDR;
}

/* The other slot */
static uint32_t other_slot(uint32_t slot)
{
    return (slot == BOOT_SLOT_A) ? BOOT_SLOT_B : BOOT_SLOT_A;
}

int boot_run(void)
{
    boot_info_t bi;
    int found;
    int err_first;
    int err_alt;
    uint32_t alt;

    /* Newest valid record. A brand new board gives: slot A, CONFIRMED, 0 trials. */
    found = bootinfo_load(&bi);

    log_str(found ? "BL: boot info found\n" : "BL: no boot info, default slot A\n");
    log_str("BL: seq=");   log_dec(bi.seq);
    log_str(" slot=");     log_str(SLOT_NAME(bi.boot_slot));
    log_str(bi.state == BOOT_STATE_TRIAL ? " TRIAL trials=" : " CONFIRMED trials=");
    log_dec(bi.trials_left);
    log_str("\n");

    /* ---- Rules 3 and 4: a slot on probation ---- */
    if (bi.state == BOOT_STATE_TRIAL)
    {
        if (bi.trials_left == 0U)
        {
            /* Rule 4: out of trials -> roll back to the other slot */
            bi.boot_slot   = other_slot(bi.boot_slot);
            bi.state       = BOOT_STATE_CONFIRMED;
            bi.trials_left = 0U;
            bootinfo_save(&bi);
            log_str("BL: trials used up, rollback to slot ");
            log_str(SLOT_NAME(bi.boot_slot));
            log_str("\n");
        }
        else
        {
            /* Rule 3: pay for this attempt BEFORE making it.
             * If the new image crashes instantly, the count is already down. */
            bi.trials_left--;
            bootinfo_save(&bi);
            log_str("BL: trial attempt, left after this one: ");
            log_dec(bi.trials_left);
            log_str("\n");
        }
    }

    /* ---- Step 5: verify the chosen slot, then jump ---- */
    err_first = slot_verify(slot_addr(bi.boot_slot));
    log_str("BL: verify slot ");
    log_str(SLOT_NAME(bi.boot_slot));
    log_str(" -> ");
    log_dec((uint32_t)err_first);
    log_str("\n");

    if (err_first == 0)
    {
        log_str("BL: jump to slot ");
        log_str(SLOT_NAME(bi.boot_slot));
        log_str("\n");
        log_flush();                    /* let the last characters leave before we jump */
        JumpToSlot(slot_addr(bi.boot_slot) + SLOT_HEADER_SIZE);
        err_first = 7;                  /* verified, but the jump still returned */
    }

    /* ---- Step 6: the chosen slot is bad, try the other one ---- */
    alt = other_slot(bi.boot_slot);
    log_str("BL: slot ");
    log_str(SLOT_NAME(bi.boot_slot));
    log_str(" bad, trying slot ");
    log_str(SLOT_NAME(alt));
    log_str("\n");

    err_alt = slot_verify(slot_addr(alt));
    log_str("BL: verify slot ");
    log_str(SLOT_NAME(alt));
    log_str(" -> ");
    log_dec((uint32_t)err_alt);
    log_str("\n");

    if (err_alt == 0)
    {
        bi.boot_slot   = alt;
        bi.state       = BOOT_STATE_CONFIRMED;
        bi.trials_left = 0U;
        bootinfo_save(&bi);             /* remember that we switched */
        log_str("BL: saved: slot ");
        log_str(SLOT_NAME(alt));
        log_str(" CONFIRMED\nBL: jump to slot ");
        log_str(SLOT_NAME(alt));
        log_str("\n");
        log_flush();
        JumpToSlot(slot_addr(alt) + SLOT_HEADER_SIZE);
    }

    /* ---- Step 7: nothing could be booted ---- */
    log_str("BL: no bootable slot, error ");
    log_dec((uint32_t)err_first);
    log_str("\n");
    return err_first;
}
