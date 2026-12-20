#ifndef BOARD_F446_H
#define BOARD_F446_H

#include <stdint.h>

/* Things only THIS board has (not part of the chip-free port.h contract). */

/* Start the 1 ms SysTick tick. Call once at the very start of main(). */
void board_init(void);

/* LD2, the green LED, PA5 (active high) */
void board_led_init(void);
void board_led_set(int on);
void board_led_toggle(void);

/* B1, the blue USER button, PC13 (reads 0 while pressed) */
void board_button_init(void);
int  board_button_pressed(void);

#endif
