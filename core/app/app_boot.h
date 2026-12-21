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

/* Register a function that app_delay() calls every 10 ms while it waits
 * (for example hmi_task, so the screen is read often). Pass 0 to remove it. */
void app_set_idle_hook(void (*fn)(void));

/* Like HAL_Delay(), but it feeds the watchdog every 10 ms while it waits.
 * Use this instead of HAL_Delay() in the main loop. */
void app_delay(uint32_t ms);

/* Which slot is this build? 0 = A, 1 = B, -1 = unknown (old plain build). */
int app_boot_my_slot(void);

/* How far the 5-second "am I healthy" wait has got: 0..100. */
uint32_t app_boot_progress_pct(void);

#endif /* APP_BOOT_H */
