/* Sofar application code: UART2 receive flush (ring buffer layout as in uart2.c). */
#include <stdint.h>
#include "me3k/battery.h"
#include "me3k/dsplink.h"

typedef struct
{
	uint32_t idx0;          /* +0x00 */
	uint32_t idx1;          /* +0x04 */
	uint32_t rxHead;        /* +0x08 */
	uint32_t rxTail;        /* +0x0C */
	uint8_t  buf0[256];     /* +0x10  0x2007F108 */
	uint8_t  buf1[256];     /* +0x110 0x2007F208 */
} UartRing_t;

extern UartRing_t g_uart2Ring;  /* 0x2007F0F8 */

/* 0x00042AA4 - drop everything received on UART2 */
void Uart2_FlushRx(void)
{
	g_uart2Ring.rxHead = 0;
	g_uart2Ring.rxTail = 0;
}

/* 0x42AB4: clone of Uart2_FlushRx (tools/clonegen.py) */
extern UartRing_t g_uart1Ring;  /* 0x2007E188 0x2007F0F8 */
void Uart1_FlushRx(void)
{
	g_uart1Ring.rxHead = 0;
	g_uart1Ring.rxTail = 0;
}
