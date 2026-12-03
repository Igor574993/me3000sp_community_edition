/* Countdown timers ticked from the timer interrupt (timer_irq.c) and an LCD helper. */
#include <stdint.h>
#include "me3k/battery.h"
#include "me3k/lcd.h"
#include "me3k/modbus.h"

#define u8 uint8_t

extern u8 g_rs485RxTimeout, g_rs485RxState;
extern u8 g_uart0RxTimeout, g_uart0RxState;   /* 0x2007C1FD 0x2007C1FE */

/* 0x3CA8C - RS485 receive timeout: back to the idle state when it runs out */
void Rs485_RxTimeoutTick(void)
{
	if (g_rs485RxTimeout) {
		g_rs485RxTimeout--;
		if (g_rs485RxTimeout == 0)
			g_rs485RxState = 0;
	}
}

/* 0x4FC40 - the same for the second port (g_uart0RxTimeout / g_uart0RxState) */
void Port2_RxTimeoutTick(void)
{
	if (g_uart0RxTimeout) {
		g_uart0RxTimeout--;
		if (g_uart0RxTimeout == 0)
			g_uart0RxState = 0;
	}
}

/* 0x1D1BC - fill text row `row` (30 columns) with glyph 13 */
void LCD_FillRow13(u8 row)
{
	u8 i;
	for (i = 0; i < 30; i++)
		LCD_PutGlyph(i, row, 13);
}
