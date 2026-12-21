/*
 * Application main for the Nucleo-F446RE (runs after the bootloader jumps to it).
 * The same source is built twice, once per slot:
 *   -DSLOT_A -> slow even blink (1 s on, 1 s off)
 *   -DSLOT_B -> double flash, then a 1 s pause
 * LD2 (PA5) is active high.
 */
#include "stm32f4xx.h"
#include "board_f446.h"
#include "bl_log.h"
#include "app_boot.h"
#include "app_hmi.h"

int main(void)
{
    board_init();
    board_led_init();
    log_init();

    app_boot_init();          /* prints slot + notebook state, then starts the watchdog */
    hmi_init();               /* start the link to the Nextion screen */
    app_set_idle_hook(hmi_task);   /* app_delay() now reads the screen every 10 ms */

    while (1)
    {
        app_boot_task();      /* after ~5 s of healthy running: confirm this slot if on trial */

#if defined(SLOT_A)
        board_led_set(1);
        app_delay(1000);
        board_led_set(0);
        app_delay(1000);
#elif defined(SLOT_B)
        for (int i = 0; i < 2; i++)
        {
            board_led_set(1);
            app_delay(80);
            board_led_set(0);
            app_delay(120);
        }
        app_delay(1000);
#else
        board_led_toggle();
        app_delay(500);
#endif
    }
}
