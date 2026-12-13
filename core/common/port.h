#ifndef PORT_H
#define PORT_H

#include <stdint.h>

/*
 * The port: everything the shared code needs from the hardware.
 *
 * The code in core/ never touches a chip register. When it needs the hardware
 * it calls one of the functions below. Each board supplies its own version of
 * them (boards/<board>/port/port_<chip>.c).
 *
 * To support a new chip you write these functions. The rules in core/ stay the same.
 */

/* ---- Flash ---------------------------------------------------------------- */

/* Erase every flash page (or sector) that overlaps the bytes [addr, addr + len).
 * Returns 0 on success, non-zero on failure.
 *
 * Careful: on a chip with big sectors, this also erases the rest of those sectors. */
int port_flash_erase(uint32_t addr, uint32_t len);

/* Program len bytes from data into flash starting at addr.
 * The area must have been erased first.
 * Returns 0 on success, non-zero on failure. */
int port_flash_write(uint32_t addr, const void *data, uint32_t len);

/* ---- Serial log output ---------------------------------------------------- */

/* Set up the log serial port (transmit only). Used by the bootloader.
 * The application sets up its own serial port, so it does not call this. */
void port_log_init(void);

/* Send one character. Waits until the serial port can accept it. */
void port_log_putc(char c);

/* Wait until the last character has really left the chip. */
void port_log_flush(void);

/* ---- Starting the application --------------------------------------------- */

/* Is this value a believable initial stack pointer? That means it points into
 * RAM. The very top of RAM counts, because stacks start there and grow down. */
int port_ram_contains(uint32_t addr);

/* Start the firmware whose vector table is at fw_addr: stop SysTick, point the
 * vector table at it, load its stack pointer and call its reset handler.
 * Does not return. The caller must have checked the image already. */
void port_start_app(uint32_t fw_addr);

/* ---- Time ----------------------------------------------------------------- */

/* Milliseconds since power-up. */
uint32_t port_tick_ms(void);

/* Wait for ms milliseconds. Does NOT feed the watchdog. */
void port_delay_ms(uint32_t ms);

/* ---- Watchdog ------------------------------------------------------------- */

/* Start the hardware watchdog. If port_wdt_feed() is not called within about
 * timeout_ms, the chip resets. Once started it cannot be stopped. */
void port_wdt_start(uint32_t timeout_ms);

/* Tell the watchdog "I am alive". */
void port_wdt_feed(void);

#endif /* PORT_H */