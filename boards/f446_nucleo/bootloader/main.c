/*
 * Bootloader main for the Nucleo-F446RE.
 * Same behaviour as the Blue Pill bootloader; only the pins differ:
 *   LD2 (PA5)  : 3 quick blinks = the bootloader ran; error code blinks if nothing boots
 *   B1  (PC13) : HOLD while pressing RESET = pretend "a new image arrived in the other slot"
 *   log        : USART2 / ST-LINK virtual COM port, 115200 8N1
 */
#include "stm32f4xx.h"
#include "board_f446.h"
#include "bl_boot.h"
#include "bl_bootinfo.h"
#include "bl_log.h"
#include "boot_info.h"
#include "port.h"

int main(void)
{
    board_init();
    board_led_init();
    board_button_init();

    log_init();
    log_str("\nBL: start (Nucleo-F446RE)\n");

    /* WHY did the chip restart? The reset flags are in RCC->CSR. */
    {
        uint32_t csr = RCC->CSR;

        log_str("BL: reset cause:");
        if (csr & RCC_CSR_WDGRSTF)  { log_str(" WATCHDOG"); }
        if (csr & RCC_CSR_SFTRSTF)  { log_str(" software"); }
        if (csr & RCC_CSR_PORRSTF)  { log_str(" power-on"); }
        if (csr & RCC_CSR_PINRSTF)  { log_str(" pin"); }
        log_str("\n");

        RCC->CSR |= RCC_CSR_RMVF;           /* clear the flags for the next reset */
    }

    /* 3 quick blinks = the bootloader ran */
    for (int i = 0; i < 6; i++)
    {
        board_led_toggle();
        port_delay_ms(100);
    }
    board_led_set(0);

    /* ---- TEST HARNESS: hold B1 while the board starts ----
     * pretends "a new image just arrived in the OTHER slot":
     * the notebook becomes  TRIAL, other slot, BOOT_TRIALS_DEFAULT trials.
     * Hold B1 from before the reset until the 3 blinks end, then LET GO,
     * or the next reset arms it again. */
    if (board_button_pressed())
    {
        boot_info_t bi;

        bootinfo_load(&bi);
        bi.boot_slot   = (bi.boot_slot == BOOT_SLOT_A) ? BOOT_SLOT_B : BOOT_SLOT_A;
        bi.state       = BOOT_STATE_TRIAL;
        bi.trials_left = BOOT_TRIALS_DEFAULT;
        bootinfo_save(&bi);

        log_str("BL: B1 held, arming TRIAL on slot ");
        log_str(bi.boot_slot == BOOT_SLOT_A ? "A" : "B");
        log_str(" with ");
        log_dec(BOOT_TRIALS_DEFAULT);
        log_str(" trials\n");
    }

    /* Returns ONLY if no slot could be booted */
    int err = boot_run();

    while (1)
    {
        /* Blink LD2 'err' times (slow), pause, repeat.
         * 1 = no magic, 2 = header version, 3 = header CRC, 4 = link address,
         * 5 = size, 6 = firmware CRC, 7 = jump returned */
        for (int i = 0; i < err * 2; i++)
        {
            board_led_toggle();
            port_delay_ms(300);
        }
        board_led_set(0);
        port_delay_ms(1500);
    }
}
