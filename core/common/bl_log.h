#ifndef BL_LOG_H
#define BL_LOG_H

#include <stdint.h>

/* ----------------------------------------------------------------------
 * Tiny transmit-only logger: USART1, PA9 (TX), 115200 baud, 8N1.
 * Set BL_LOG_ENABLE to 0 to remove ALL logging from the build:
 * the calls disappear and the flash they used is given back.
 * ---------------------------------------------------------------------- */
#define BL_LOG_ENABLE   1

#if BL_LOG_ENABLE

void log_init(void);                 /* set up PA9 + USART1 (TX only)        */
void log_str(const char *s);         /* print text ('\n' becomes "\r\n")     */
void log_dec(uint32_t v);            /* print a number in decimal            */
void log_hex(uint32_t v);            /* print a number as 0x........         */
void log_flush(void);                /* wait until the last byte has left    */

#else

#define log_init()      ((void)0)
#define log_str(s)      ((void)0)
#define log_dec(v)      ((void)0)
#define log_hex(v)      ((void)0)
#define log_flush()     ((void)0)

#endif

#endif /* BL_LOG_H */
