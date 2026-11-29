/* 0x4F72C - DSP update: send data (len bytes) as Intel-HEX records over UART1 (32 data bytes
 * each, extended-address record on a 64 K wrap, EOF record when mode 1 was given), 4 tries per
 * record. 0 = done, 7 = no answer, 4 = finished by the EOF record */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern u8 g_dspUpgState;      /* 0x2007C379: 1 = send EOF, 2 = EOF sent */
extern u32 g_dspUpgAddr;      /* 0x2007C374 */
extern u8 g_dspUpgExtSent;    /* 0x2007C378 */
extern u8 g_dspUpgPacket[];   /* 0x100053BC */
extern void WDT_Feed(void);
extern void MemCopy(void *dst, const void *src, unsigned n);
extern int MemAllEqual(const u8 *p, u16 n, u8 v);
extern u32 Uart1_Send(void *uart, u8 *buf, u8 n);
extern u8 DspUpg_RxAnswer(void);

u8 DspUpg_SendHex(const u8 *data, u32 len, u8 mode)
{
	u32 n;
	u32 left;
	u16 sum;
	u8 tries = 0;
	u8 i;

	left = len;
	if (mode == 1) {
		g_dspUpgState = 1;
	} else if (mode == 2) {
		g_dspUpgAddr = 0x3E8000;
		g_dspUpgState = g_dspUpgExtSent = 0;
	}
	while (g_dspUpgState != 2) {
		WDT_Feed();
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
			g_dspUpgPacket[2] = (u16)g_dspUpgAddr >> 8;
			g_dspUpgPacket[3] = (u8)g_dspUpgAddr;
			g_dspUpgPacket[4] = 0;
			MemCopy(g_dspUpgPacket + 5, data + (len - left), n);
			left -= n;
			g_dspUpgAddr += 16;
			if ((u16)g_dspUpgAddr < 16)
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
			Uart1_Send((void *)0x40010000, g_dspUpgPacket, n + 6);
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

typedef struct OS_EVENT OS_EVENT;
extern u8 g_dspUpgRx[];
extern OS_EVENT *g_semInternalLinkRx;
extern const u8 k_dspUpgEof[6];      /* 0x62E32: ':' 00 00 00 ... */
extern u16 ByteSum(const u8 *p, u16 n);   /* 16-bit sum: the high byte is sent too */
extern void DelayLoop(unsigned int n);   /* 0x1D0CE */
extern void OSSemPend(OS_EVENT *pevent, u32 timeout, u8 *err);
extern void MemCopy16(void *dst, const void *src, u16 n);

/* 0x4F630 - start a DSP update: 55 AA 01 07 0D 90 + 5 bytes id + sum16, 3 tries; then send the
 * id record and the closing record. 0 = accepted, 2 = no answer, 4 = refused */
/* NO BIN MATCH, SAME EFFECT (DspUpg_Start): id / sum registers swapped and the original has a redundant uxtb before buf[11] = sum; other size */
u8 DspUpg_Start(const u8 *id)
{
	u8 err;
	u8 buf[16];
	u8 tries = 0;
	u8 r = 0;
	u16 sum;
	u32 tmo;
#ifndef __CC_ARM
	tmo = 0;    /* never set: in the original it is r8, untouched since the task started (0 = wait
	             * for the answer without a timeout) */
#endif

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
	Uart1_Send((void *)0x40010000, buf, 13);
	while (tries < 3) {
		r = DspUpg_RxAnswer();
		if (r == 1) {
			tries = 3;
			break;
		}
		WDT_Feed();
		tries++;
		if (tries >= 3)
			return 2;
		Uart1_Send((void *)0x40010000, buf, 13);
	}
	__nop();
	tries = 0;
	if (g_dspUpgRx[1] != 2)
		return 4;
	DelayLoop(100);
	Uart1_Send((void *)0x40010000, (u8 *)id, 5);
	OSSemPend(g_semInternalLinkRx, tmo, &err);
	if (DspUpg_RxAnswer() == 0)
		return 4;
	if (g_dspUpgRx[1] != 1 && g_dspUpgRx[1] != 2)
		return 4;
	DelayLoop(10000);
	Uart1_Send((void *)0x40010000, (u8 *)k_dspUpgEof, 6);
	if (DspUpg_RxAnswer() == 0)
		return 4;
	return 0;
}
