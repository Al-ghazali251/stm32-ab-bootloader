#include "bl_log.h"
#include "port.h"

/*
 * The logger: formatting only. The characters leave through the port,
 * so this file is the same on every board.
 */

#if BL_LOG_ENABLE

void log_init(void)
{
    port_log_init();
}

void log_str(const char *s)
{
    while (*s != '\0')
    {
        if (*s == '\n')
        {
            port_log_putc('\r');                 /* terminals want CR + LF */
        }
        port_log_putc(*s);
        s++;
    }
}

void log_dec(uint32_t v)
{
    char digits[10];
    int n = 0;

    if (v == 0U)
    {
        port_log_putc('0');
        return;
    }

    while (v > 0U)                               /* collect digits, last one first */
    {
        digits[n] = (char)('0' + (v % 10U));
        n++;
        v /= 10U;
    }

    while (n > 0)                                /* print them in the right order */
    {
        n--;
        port_log_putc(digits[n]);
    }
}

void log_hex(uint32_t v)
{
    port_log_putc('0');
    port_log_putc('x');

    for (int shift = 28; shift >= 0; shift -= 4)
    {
        uint32_t nibble = (v >> shift) & 0xFU;
        port_log_putc((char)(nibble < 10U ? ('0' + nibble) : ('A' + (nibble - 10U))));
    }
}

void log_flush(void)
{
    port_log_flush();
}

#endif /* BL_LOG_ENABLE */