/* UART0 receive timeout: Task09 ticks it (Timeout_Tick); every received frame clears the count
 * (Timeout_Clear, from Uart0_IntTransmit); after 600 ticks without one, UART0 is set up again. */
#include <stdint.h>
#include "me3k/modbus.h"
#include "me3k/util.h"

/* 0x50900 */
void Uart0Timeout_Nop(void)
{
}

/* 0x50902 */
void Uart0Timeout_Reinit(void)
{
	Uart0_Setup();
}

/* 0x58EC0 */
void Timeout_Tick(Timeout_t *t)
{
	if (t->enabled) {
		t->count++;
		if (t->count >= 600) {
			t->count = 0;
			t->onTimeout();
			t->onTimeout2();
		}
	}
}

/* 0x58EE4 */
void Timeout_Clear(Timeout_t *t)
{
	t->count = 0;
}

/* 0x58EEA */
void Timeout_Enable(Timeout_t *t)
{
	t->enabled = 1;
}

/* 0x58EF0 */
void Uart0Timeout_Init(void)
{
	g_uart0Timeout.enabled = 0;
	g_uart0Timeout.count = 0;
	g_uart0Timeout.onTimeout = Uart0Timeout_Reinit;
	g_uart0Timeout.onTimeout2 = Uart0Timeout_Nop;
}
