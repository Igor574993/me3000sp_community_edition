/* 0x234FC - UART0 receive: assemble a frame byte by byte (address 01 or 88, function, 4 header
 * bytes, then a length given by the function code); a complete frame goes to Uart0_HandleFrame */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern u8 g_uart0RxTimeout;        /* 0x2007C1FD receive timeout */
extern u8 g_uart0RxState;        /* 0x2007C1FE receive state */
extern u8 g_uart0TxLen;        /* 0x2007C1FC data length after the header */
extern u8 g_uart0RxIdx;        /* 0x2007C1FB data bytes received */
extern u8 g_uart0ActivityTimer;   /* 0x2007C188 */
extern u8 g_uart0RxBuf[];      /* 0x2007E708 frame */
extern u8 Uart0_GetByte(u8 *b);
extern void Uart0_HandleFrame(void);   /* 0x4FC68 */

void Uart0_RxFrame(void)
{
	u8 b;
	u16 n;
	u8 r;

	while (1) {
		r = Uart0_GetByte(&b);
		if (r == 0) {
		g_uart0RxTimeout = 50;
		switch (g_uart0RxState) {
		case 0:
			if (b == 1 || b == MODBUS_ADDR_SOFAR) {
				g_uart0RxBuf[0] = b;
				g_uart0RxState++;
			}
			break;
		case 1:
			g_uart0RxBuf[1] = b;
			g_uart0RxState++;
			break;
		case 2:
			g_uart0RxBuf[2] = b;
			g_uart0RxState++;
			break;
		case 3:
			g_uart0RxBuf[3] = b;
			g_uart0RxState++;
			break;
		case 4:
			g_uart0RxBuf[4] = b;
			g_uart0RxState++;
			break;
		case 5:
			g_uart0RxBuf[5] = b;
			if (g_uart0RxBuf[1] == 2) {
				g_uart0TxLen = 8;
			} else if (g_uart0RxBuf[1] == 0x13 || g_uart0RxBuf[1] == 0x21 || g_uart0RxBuf[1] == 7) {
				n = g_uart0RxBuf[4];
				n <<= 8;
				n |= g_uart0RxBuf[5];
				g_uart0TxLen = 2 * n + 2;
			} else if (g_uart0RxBuf[1] == 0x51) {
				n = g_uart0RxBuf[4];
				n <<= 8;
				n |= g_uart0RxBuf[5];
				g_uart0TxLen = n + 2;
			} else if (g_uart0RxBuf[1] == 0x38) {
				g_uart0TxLen = g_uart0RxBuf[4] + 1;
			} else if (g_uart0RxBuf[1] == 0x60) {
				g_uart0TxLen = 3;
			} else if (g_uart0RxBuf[1] == 0x10) {
				n = g_uart0RxBuf[4];
				n <<= 8;
				n |= g_uart0RxBuf[5];
				if (n)
					g_uart0TxLen = 2 * n + 3;
				else
					g_uart0TxLen = 2 * n + 2;
			} else {
				g_uart0TxLen = 2;
			}
			if (g_uart0TxLen > 120) {
				g_uart0TxLen = g_uart0RxState = g_uart0RxTimeout = 0;
				return;
			}
			g_uart0RxIdx = 0;
			g_uart0RxState++;
			break;
		case 6:
			g_uart0RxBuf[6 + g_uart0RxIdx] = b;
			g_uart0RxIdx++;
			if (g_uart0RxIdx >= g_uart0TxLen) {
				Uart0_HandleFrame();
				g_uart0RxTimeout = g_uart0RxState = 0;
				g_uart0ActivityTimer = 30;
			}
			break;
		default:
			g_uart0RxTimeout = g_uart0RxState = 0;
			break;
		}
		} else {
			break;
		}
	}
}

extern u8 g_rs485RxTimeout, g_rs485RxState, g_modbusAddr;
extern u8 g_rs485ReplyLen, g_rs485RxIdx, g_rs485ActivityTimer;   /* 0x10000002 0x10000003 0x2007C189 */
extern u8 g_rs485RxBuf[];
extern u8 Uart3_GetByte(u8 *b);
extern u8 Rs485_HandleFrame(void);

/* 0x3C87C - RS485 (UART3) receive: the same frame assembly for our Modbus address, 0x88 or the
 * broadcast address 0; a complete frame goes to Rs485_HandleFrame */
void Rs485_RxFrame(void)
{
	u8 b;
	u16 n;
	u8 r;

	while (1) {
		r = Uart3_GetByte(&b);
		if (r == 0) {
		g_rs485RxTimeout = 50;
		switch (g_rs485RxState) {
		case 0:
			if (b == g_modbusAddr || b == MODBUS_ADDR_SOFAR || b == MODBUS_ADDR_BROADCAST) {
				g_rs485RxBuf[0] = b;
				g_rs485RxState++;
			}
			break;
		case 1:
			g_rs485RxBuf[1] = b;
			g_rs485RxState++;
			break;
		case 2:
			g_rs485RxBuf[2] = b;
			g_rs485RxState++;
			break;
		case 3:
			g_rs485RxBuf[3] = b;
			g_rs485RxState++;
			break;
		case 4:
			g_rs485RxBuf[4] = b;
			g_rs485RxState++;
			break;
		case 5:
			g_rs485RxBuf[5] = b;
			if (g_rs485RxBuf[1] == 2) {
				g_rs485ReplyLen = 8;
			} else if (g_rs485RxBuf[1] == 0x13 || g_rs485RxBuf[1] == 0x21 || g_rs485RxBuf[1] == 7) {
				n = g_rs485RxBuf[4];
				n <<= 8;
				n |= g_rs485RxBuf[5];
				g_rs485ReplyLen = 2 * n + 2;
			} else if (g_rs485RxBuf[1] == 0x51) {
				g_rs485ReplyLen = b + 2;
			} else if (g_rs485RxBuf[1] == 0x38) {
				g_rs485ReplyLen = g_rs485RxBuf[4] + 1;
			} else if (g_rs485RxBuf[1] == 0x60) {
				g_rs485ReplyLen = 3;
			} else if (g_rs485RxBuf[1] == 0x41) {
				g_rs485ReplyLen = 4;
			} else if (g_rs485RxBuf[1] == 0x10) {
				n = g_rs485RxBuf[4];
				n <<= 8;
				n |= g_rs485RxBuf[5];
				if (n)
					g_rs485ReplyLen = 2 * n + 3;
				else
					g_rs485ReplyLen = 2 * n + 2;
			} else {
				g_rs485ReplyLen = 2;
			}
			if (g_rs485ReplyLen > 120) {
				g_rs485ReplyLen = g_rs485RxTimeout = g_rs485RxState = 0;
				return;
			}
			g_rs485RxIdx = 0;
			g_rs485RxState++;
			break;
		case 6:
			g_rs485RxBuf[6 + g_rs485RxIdx] = b;
			g_rs485RxIdx++;
			if (g_rs485RxIdx >= g_rs485ReplyLen) {
				Rs485_HandleFrame();
				g_rs485RxTimeout = g_rs485RxState = 0;
				g_rs485ActivityTimer = 30;
			}
			break;
		default:
			g_rs485RxTimeout = g_rs485RxState = 0;
			break;
		}
		} else {
			break;
		}
	}
}
