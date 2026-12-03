/* Sofar application code: UART2 receive flush (ring buffer layout as in uart2.c). */
#include <stdint.h>
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/hw.h"



/* 0x00042AA4 - drop everything received on UART2 */
void Uart2_FlushRx(void)
{
	g_uart2Ring.rx_head = 0;
	g_uart2Ring.rx_tail = 0;
}

/* 0x42AB4: clone of Uart2_FlushRx (tools/clonegen.py) */
void Uart1_FlushRx(void)
{
	g_uart1Ring.rx_head = 0;
	g_uart1Ring.rx_tail = 0;
}
