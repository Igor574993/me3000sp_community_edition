/* Ring-buffer receive (NXP uart_interrupt example "UARTReceive" for one byte), one per UART:
 * 0 = got a byte, 2 = buffer empty. */
#include "lpc17xx_uart.h"
#include "me3k/dsplink.h"
#include "me3k/modbus.h"
#include "me3k/util.h"

#define UART_RING_BUFSIZE 256
#define __BUF_MASK (UART_RING_BUFSIZE-1)
#define __BUF_IS_EMPTY(head, tail) ((head&__BUF_MASK)==(tail&__BUF_MASK))
#define __BUF_INCR(bufidx)	(bufidx=(bufidx+1)&__BUF_MASK)

typedef struct
{
    __IO uint32_t tx_head;
    __IO uint32_t tx_tail;
    __IO uint32_t rx_head;
    __IO uint32_t rx_tail;
    __IO uint8_t  tx[UART_RING_BUFSIZE];
    __IO uint8_t  rx[UART_RING_BUFSIZE];
} UART_RING_BUFFER_T;

extern UART_RING_BUFFER_T g_uart1Ring;    /* 0x2007E188 UART1 */
extern UART_RING_BUFFER_T g_uart3Ring;    /* 0x10004E98 UART3 */
extern UART_RING_BUFFER_T g_uart0Ring;    /* 0x2007E4F8 UART0 */

#define RING_GETC(name, UARTx, rb) \
uint8_t name(uint8_t *c) \
{ \
	UART_IntConfig((LPC_UART_TypeDef *)UARTx, UART_INTCFG_RBR, DISABLE); \
	if (!__BUF_IS_EMPTY(rb.rx_head, rb.rx_tail)) { \
		*c = rb.rx[rb.rx_tail]; \
		__BUF_INCR(rb.rx_tail); \
		UART_IntConfig((LPC_UART_TypeDef *)UARTx, UART_INTCFG_RBR, ENABLE); \
		return 0; \
	} \
	UART_IntConfig((LPC_UART_TypeDef *)UARTx, UART_INTCFG_RBR, ENABLE); \
	return 2; \
}

/* 0x40B58 */
RING_GETC(Uart1_GetByte, LPC_UART1, g_uart1Ring)
/* 0x40BB4 */
RING_GETC(Uart3_GetByte, LPC_UART3, g_uart3Ring)
/* 0x40F40 */
RING_GETC(Uart0_GetByte, LPC_UART0, g_uart0Ring)


/* 0x5938C - frame check: CRC-16/CCITT (big-endian after the data) or an 8-bit sum; 1 = ok */
uint8_t FrameCheck(uint8_t crcMode, uint8_t *p, uint32_t n)
{
	if (crcMode) {
		uint16_t crc;
		uint16_t rx;
		crc = Crc16Ccitt(p, n);
		rx = (p[n] << 8) + p[n + 1];
		if (crc == rx)
			return 1;
	} else {
		uint8_t sum = 0;
		uint32_t i;
		for (i = 0; i < n; i++)
			sum += p[i];
		if (p[n] == sum)
			return 1;
	}
	return 0;
}
