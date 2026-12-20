/* 0x4F72C - DSP update: send data (len bytes) as Intel-HEX records over UART1 (32 data bytes
 * each, extended-address record on a 64 K wrap, EOF record when mode 1 was given), 4 tries per
 * record. 0 = done, 7 = no answer, 4 = finished by the EOF record
 * CE_MODIFIED (whole file): the original's __nop() fillers are left out (one cycle each, no timing role). */
#include <stdint.h>
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/util.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "LPC17xx.h"

uint8_t DspUpg_SendHex(const uint8_t *data, uint32_t len, uint8_t mode)
{
	uint32_t n;
	uint32_t left;
	uint16_t sum;
	uint8_t tries = 0;
	uint8_t i;

	left = len;
	if (mode == 1) {
		g_dspUpgState = 1;
	} else if (mode == 2) {
		g_dspUpgAddr = 0x3E8000;
		g_dspUpgState = g_dspUpgExtSent = 0;
	}
	while (g_dspUpgState != 2) {
		CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
		if (g_dspUpgState == 1) {
			g_dspUpgState = 2;
			n = 0;
			g_dspUpgPacket[0] = ':';
			g_dspUpgPacket[1] = n;
			g_dspUpgPacket[2] = 0;
			g_dspUpgPacket[3] = 0;
			g_dspUpgPacket[4] = 1;
		} else if (g_dspUpgExtSent == 0) {
			g_dspUpgExtSent = 1;
			n = 2;
			g_dspUpgPacket[0] = ':';
			g_dspUpgPacket[1] = n;
			g_dspUpgPacket[2] = 0;
			g_dspUpgPacket[3] = 0;
			g_dspUpgPacket[4] = 4;
			g_dspUpgPacket[5] = g_dspUpgAddr >> 24;
			g_dspUpgPacket[6] = g_dspUpgAddr >> 16;
		} else {
			if (left < 32)
				n = left;
			else
				n = 32;
			g_dspUpgPacket[0] = ':';
			g_dspUpgPacket[1] = n;
			g_dspUpgPacket[2] = (uint16_t)g_dspUpgAddr >> 8;
			g_dspUpgPacket[3] = (uint8_t)g_dspUpgAddr;
			g_dspUpgPacket[4] = 0;
			MemCopy(g_dspUpgPacket + 5, data + (len - left), n);
			left -= n;
			g_dspUpgAddr += 16;
			if ((uint16_t)g_dspUpgAddr < 16)
				g_dspUpgExtSent = 0;
			if (MemAllEqual(g_dspUpgPacket + 5, n, 0xFF)) {
				if (left == 0)
					return 0;
				continue;
			}
		}
		sum = 0;
		for (i = 1; i < n + 5; i++)
			sum += g_dspUpgPacket[i];
		sum = ~sum;
		sum = sum + 1;
		g_dspUpgPacket[n + 5] = sum;
		while (tries <= 3) {
			Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_dspUpgPacket, n + 6);
			if (DspUpg_RxAnswer()) {
				tries = 0;
				if (g_dspUpgState == 2) {
					left = 0;
					g_dspUpgAddr = 0x3E8000;
					g_dspUpgState = g_dspUpgExtSent = 0;
					return 0;
				}
				if (left == 0)
					return 0;
				break;
			}
			tries++;
			if (tries > 3) {
				g_dspUpgAddr = 0x3E8000;
				g_dspUpgState = g_dspUpgExtSent = 0;
				return 7;
			}
		}
	}
	g_dspUpgAddr = 0x3E8000;
	g_dspUpgState = g_dspUpgExtSent = 0;
	return 4;
}

/* 0x4F630 - start a DSP update: 55 AA 01 07 0D 90 + 5 bytes id + sum16, 3 tries; then send the
 * id record and the closing record. 0 = accepted, 2 = no answer, 4 = refused */
/* NO BIN MATCH, SAME EFFECT (DspUpg_Start): id / sum registers swapped and the original has a redundant uxtb before buf[11] = sum; other size */
uint8_t DspUpg_Start(const uint8_t *id)
{
	uint8_t err;
	uint8_t buf[16];
	uint8_t tries = 0;
	uint8_t r = 0;
	uint16_t sum;
	uint32_t tmo;
	tmo = 0;    /* never set: in the original it is r8, untouched since the task started (0 = wait
	             * for the answer without a timeout) */

	buf[0] = 0x55;
	buf[1] = 0xAA;
	buf[2] = 1;
	buf[3] = 7;
	buf[4] = 0x0D;
	buf[5] = 0x90;
	MemCopy16(buf + 6, id, 5);
	sum = ByteSum(buf + 2, 9);
	buf[11] = sum;
	buf[12] = sum >> 8;
	Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, buf, 13);
	while (tries < 3) {
		r = DspUpg_RxAnswer();
		if (r == 1) {
			tries = 3;
			break;
		}
		CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
		tries++;
		if (tries >= 3)
			return 2;
		Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, buf, 13);
	}
	/* CE_MODIFIED: the original's tries = 0 here is left out (a dead store: tries is not read again) */
	if (g_dspUpgRx[1] != 2)
		return 4;
	DelayLoop(100);
	Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, (uint8_t *)id, 5);
	OSSemPend(g_semInternalLinkRx, tmo, &err);
	if (DspUpg_RxAnswer() == 0)
		return 4;
	if (g_dspUpgRx[1] != 1 && g_dspUpgRx[1] != 2)
		return 4;
	DelayLoop(10000);
	Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, (uint8_t *)k_dspUpgEof, 6);
	if (DspUpg_RxAnswer() == 0)
		return 4;
	return 0;
}
