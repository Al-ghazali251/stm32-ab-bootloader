#ifndef APP_BOOT_H
#define APP_BOOT_H

#include <stdint.h>

/* Call ONCE after the serial port (USART1) is initialised.
 * Prints which slot this app is and what the notebook says, then STARTS the
 * watchdog. From that moment on the chip resets itself unless the app keeps
 * feeding the watchdog (app_delay does that for you). */
void app_boot_init(void);

/* Call on EVERY pass of the main loop.
 * After CONFIRM_AFTER_MS of healthy running, if the notebook says THIS slot is on
 * trial, it is rewritten as CONFIRMED. It does this once, then does nothing. */
void app_boot_task(void);

/* Like HAL_Delay(), but it feeds the watchdog every 100 ms while it waits.
 * Use this instead of HAL_Delay() in the main loop. */
void app_delay(uint32_t ms);

#endif /* APP_BOOT_H */
