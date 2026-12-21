/* Countdown timers ticked from the timer interrupt (timer_irq.c) and an LCD helper. */
#include <stdint.h>
#include "me3k/battery.h"
#include "me3k/ce.h"   /* CE_MODIFIED: RS485 statistics */
#include "me3k/lcd.h"
#include "me3k/modbus.h"

/* 0x3CA8C - RS485 receive timeout: back to the idle state when it runs out */
void Rs485_RxTimeoutTick(void)
{
	if (g_rs485RxTimeout) {
		g_rs485RxTimeout--;
		if (g_rs485RxTimeout == 0) {
			if (g_rs485RxState)
				CE_Rs485_Timeout();   /* CE_MODIFIED (added): a frame cut short, RS485 statistics */
			g_rs485RxState = MBRX_ADDR;
		}
	}
}

/* 0x4FC40 - the same for the second port (g_uart0RxTimeout / g_uart0RxState) */
void Uart0_RxTimeoutTick(void)
{
	if (g_uart0RxTimeout) {
		g_uart0RxTimeout--;
		if (g_uart0RxTimeout == 0)
			g_uart0RxState = MBRX_ADDR;
	}
}

/* 0x1D1BC - fill text row `row` (30 columns) with glyph 13 */
void LCD_FillRow13(uint8_t row)
{
	uint8_t i;
	for (i = 0; i < 30; i++)
		LCD_PutGlyph(i, row, GLYPH_BLANK);
}
