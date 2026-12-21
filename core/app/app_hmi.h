#ifndef APP_HMI_H
#define APP_HMI_H

#include <stdint.h>

/* Talks to the Nextion touch screen. Chip-free: all bytes go through port.h.
 *
 * STEP 2: once a second the app fills in the status page (state, slot versions,
 * trials left, confirm progress) and the memory page (bootloader, slot A, slot B and
 * RAM use, each as "used / total KB" plus a bar). It also shows every touch event the
 * screen sends as one line in the log. */

/* Call once, after log_init(). */
void hmi_init(void);

/* Call often (app_delay does it every 10 ms). Never waits for the screen. */
void hmi_task(void);

#endif /* APP_HMI_H */
