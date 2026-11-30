/* Internal link (UART1, to the DSPs) requests with a fixed 6-byte answer:
 *   send   55 AA 01 len+2 day cmd <data...> sum16
 *   answer 01 n cmd ... with sum16 over the frame, and a 0x55 (ack) byte at [3].
 * Each pend on g_semInternalLinkRx waits up to 100 ticks; a timeout or a bad answer counts an
 * error in a per-request counter: after 3 errors the counter is cleared, the link is marked
 * done (g_sysFlags.b1.done = 1) and 0xFF is returned, else the counter value is returned (the
 * caller, LINK_LOCKED in ilink_locked.c, retries). 0 = acknowledged. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct os_event OS_EVENT;
extern void OSSemSet(OS_EVENT *pevent, u16 cnt, u8 *err);
extern void OSSemPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern OS_EVENT *g_semInternalLinkRx;

typedef struct {
	volatile u32 r[0x58 / 4];
	volatile u32 FIO2SET;                /* +0x58 (P2 FIOSET) */
} GpioAll_T;
#define GPIO ((GpioAll_T *)0x2009C000)
#define LPC_UART1 ((void *)0x40010000)

extern struct {
	struct { u8 f0 : 2; u8 rxok : 1; u8 f3 : 2; u8 linkOk : 1; u8 f6 : 2; } b0;
	struct { u8 f0 : 5; u8 done : 1; u8 f6 : 2; } b1;
} g_sysFlags;

extern void Uart1_FlushRx(void);   /* 0x42AB4 */
extern u8 BcdToBin(u8 b);
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);
extern u16 ByteSum(const u8 *p, u16 n);
extern int Uart1_Send(void *uart, u8 *buf, u16 n);
extern int Uart1_Read(void *uart, u8 *buf, u8 n);   /* 0x4E8E4 */
extern u8 g_ilinkTx[];      /* tx frame */
extern u8 g_ilinkRx[];      /* rx frame */
extern u8 g_clockBcd[7];     /* 0x2007C0A6 BCD clock */

#define ILINK_REQ(name, CMD, RXCMD, LEN, cnt) \
extern u8 cnt; \
u8 name(u8 *data) \
{ \
	u8 err; \
	u8 len; \
	u32 sum; \
	u8 i; \
	u16 tmo; \
	g_sysFlags.b1.done = 0; \
	GPIO->FIO2SET |= 1 << 10; \
	tmo = 100; \
	Uart1_FlushRx(); \
	len = (LEN); \
	g_ilinkTx[0] = 0x55; \
	g_ilinkTx[1] = 0xAA; \
	g_ilinkTx[2] = 1; \
	g_ilinkTx[3] = len + 2; \
	g_ilinkTx[4] = BcdToBin(g_clockBcd[4]); \
	g_ilinkTx[5] = (CMD); \
	MemCopy16(&g_ilinkTx[6], data, len); \
	len = len + 2; \
	sum = ByteSum(&g_ilinkTx[2], len + 2); \
	g_ilinkTx[4 + len] = sum; \
	g_ilinkTx[5 + len] = sum >> 8; \
	len = len + 6; \
	OSSemSet(g_semInternalLinkRx, 0, &err); \
	Uart1_Send(LPC_UART1, g_ilinkTx, len); \
	for (i = 0; i < 6; i++) { \
		OSSemPend(g_semInternalLinkRx, tmo, &err); \
		if (err == OS_TIMEOUT) { \
			g_sysFlags.b0.rxok = 0; \
			cnt++; \
			if (cnt >= 3) { \
				cnt = 0; \
				g_sysFlags.b1.done = 1; \
				return 0xFF; \
			} \
			return cnt; \
		} \
	} \
	g_sysFlags.b0.rxok = 1; \
	Uart1_Read(LPC_UART1, g_ilinkRx, 6); \
	if (g_ilinkRx[0] != 1 || g_ilinkRx[2] != (RXCMD)) { \
		cnt++; \
		if (cnt >= 3) { \
			cnt = 0; \
			g_sysFlags.b1.done = 1; \
			return 0xFF; \
		} \
		return cnt; \
	} \
	if (g_ilinkRx[1] != 2) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= 3) { \
			cnt = 0; \
			g_sysFlags.b1.done = 1; \
			return 0xFF; \
		} \
		return cnt; \
	} \
	len = g_ilinkRx[1]; \
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8); \
	if (ByteSum(g_ilinkRx, len + 2) != sum) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= 3) { \
			g_sysFlags.b1.done = 1; \
			cnt = 0; \
			return 0xFF; \
		} \
		return cnt; \
	} \
	if (g_ilinkRx[3] != 0x55) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= 3) { \
			g_sysFlags.b1.done = 1; \
			cnt = 0; \
			return 0xFF; \
		} \
		return cnt; \
	} \
	g_sysFlags.b1.done = 1; \
	cnt = 0; \
	return cnt; \
}

/* the same request without data bytes: len = 2 is the frame's length byte */
#define ILINK_REQ0(name, CMD, RXCMD, cnt) \
extern u8 cnt; \
u8 name(void) \
{ \
	u8 err; \
	u8 len; \
	u32 sum; \
	u8 i; \
	u16 tmo; \
	g_sysFlags.b1.done = 0; \
	GPIO->FIO2SET |= 1 << 10; \
	tmo = 100; \
	Uart1_FlushRx(); \
	len = 2; \
	g_ilinkTx[0] = 0x55; \
	g_ilinkTx[1] = 0xAA; \
	g_ilinkTx[2] = 1; \
	g_ilinkTx[3] = len; \
	g_ilinkTx[4] = BcdToBin(g_clockBcd[4]); \
	g_ilinkTx[5] = (CMD); \
	sum = ByteSum(&g_ilinkTx[2], len + 2); \
	g_ilinkTx[4 + len] = sum; \
	g_ilinkTx[5 + len] = sum >> 8; \
	len = len + 6; \
	OSSemSet(g_semInternalLinkRx, 0, &err); \
	Uart1_Send(LPC_UART1, g_ilinkTx, len); \
	for (i = 0; i < 6; i++) { \
		OSSemPend(g_semInternalLinkRx, tmo, &err); \
		if (err == OS_TIMEOUT) { \
			g_sysFlags.b0.rxok = 0; \
			cnt++; \
			if (cnt >= 3) { \
				cnt = 0; \
				g_sysFlags.b1.done = 1; \
				return 0xFF; \
			} \
			return cnt; \
		} \
	} \
	g_sysFlags.b0.rxok = 1; \
	Uart1_Read(LPC_UART1, g_ilinkRx, 6); \
	if (g_ilinkRx[0] != 1 || g_ilinkRx[2] != (RXCMD)) { \
		cnt++; \
		if (cnt >= 3) { \
			cnt = 0; \
			g_sysFlags.b1.done = 1; \
			return 0xFF; \
		} \
		return cnt; \
	} \
	if (g_ilinkRx[1] != 2) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= 3) { \
			cnt = 0; \
			g_sysFlags.b1.done = 1; \
			return 0xFF; \
		} \
		return cnt; \
	} \
	len = g_ilinkRx[1]; \
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8); \
	if (ByteSum(g_ilinkRx, len + 2) != sum) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= 3) { \
			g_sysFlags.b1.done = 1; \
			cnt = 0; \
			return 0xFF; \
		} \
		return cnt; \
	} \
	if (g_ilinkRx[3] != 0x55) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= 3) { \
			g_sysFlags.b1.done = 1; \
			cnt = 0; \
			return 0xFF; \
		} \
		return cnt; \
	} \
	g_sysFlags.b1.done = 1; \
	cnt = 0; \
	return cnt; \
}

/* 0x1A650 - command 0x81, 2 data bytes */
ILINK_REQ(ILink_Req81, 0x81, 0x81, 2, g_ilinkReq81Errs)
/* 0x3CB34 - command 0x84, but the answer is checked for 0x83 (as found) */
ILINK_REQ(ILink_Req84, 0x84, 0x83, 2, g_ilinkReq84Errs)
/* 0x3CD74 - command 0x82 */
ILINK_REQ(ILink_Req82, 0x82, 0x82, 2, g_ilinkReq82Errs)
/* 0x3CFB4 - command 0x83 */
ILINK_REQ(ILink_Req83, 0x83, 0x83, 2, g_ilinkReq83Errs)
/* 0x42864 - command 0x80, 1 data byte */
ILINK_REQ(ILink_Req80, 0x80, 0x80, 1, g_ilinkReq80Errs)

/* 0x1C680 - command 0x50, no data */
ILINK_REQ0(ILink_Req50, 0x50, 0x50, g_ilinkReq50Errs)
/* 0x42B08 - command 0x40, no data */
ILINK_REQ0(ILink_Req40, 0x40, 0x40, g_ilinkReq40Errs)

extern u8 g_ilinkReadErrs;   /* 0x2007C1EE */
extern u16 g_dspParam39;   /* 0x2007C18C */

/* 0x40F9C - read DSP parameter id (command 0x60): 64 data bytes for 0x36/0x37/0x3A/0x3B, else
 * 32 (0x39: 2 bytes, also kept in g_dspParam39) into dst; error counting as above */
u8 ILink_ReadParam(u8 id, u8 *dst)
{
	u8 err;
	u8 len;
	u32 sum;
	u8 i;
	u16 tmo;
	g_sysFlags.b1.done = 0;
	GPIO->FIO2SET |= 1 << 10;
	tmo = 100;
	Uart1_FlushRx();
	len = 3;
	g_ilinkTx[0] = 0x55;
	g_ilinkTx[1] = 0xAA;
	g_ilinkTx[2] = 1;
	g_ilinkTx[3] = len;
	g_ilinkTx[4] = BcdToBin(g_clockBcd[4]);
	g_ilinkTx[5] = 0x60;
	g_ilinkTx[6] = id;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	Uart1_Send(LPC_UART1, g_ilinkTx, len);
	if (id == 0x3A || id == 0x36 || id == 0x3B || id == 0x37)
		len = 0x42;
	else
		len = 0x24;
	for (i = 0; i < len + 4; i++) {
		OSSemPend(g_semInternalLinkRx, tmo, &err);
		if (err == OS_TIMEOUT) {
			g_sysFlags.b0.rxok = 0;
			g_ilinkReadErrs++;
			if (g_ilinkReadErrs >= 3) {
				g_ilinkReadErrs = 0;
				g_sysFlags.b1.done = 1;
				return 0xFF;
			}
			return g_ilinkReadErrs;
		}
	}
	g_sysFlags.b0.rxok = 1;
	Uart1_Read(LPC_UART1, g_ilinkRx, len + 4);
	if (g_ilinkRx[0] != 1 || g_ilinkRx[2] != 0x60 || g_ilinkRx[3] != id) {
		g_ilinkReadErrs++;
		if (g_ilinkReadErrs >= 3) {
			g_ilinkReadErrs = 0;
			g_sysFlags.b1.done = 1;
			return 0xFF;
		}
		return g_ilinkReadErrs;
	}
	if (g_ilinkRx[1] != len) {
		Uart1_FlushRx();
		g_ilinkReadErrs++;
		if (g_ilinkReadErrs >= 3) {
			g_ilinkReadErrs = 0;
			g_sysFlags.b1.done = 1;
			return 0xFF;
		}
		return g_ilinkReadErrs;
	}
	len = g_ilinkRx[1];
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8);
	if (ByteSum(g_ilinkRx, len + 2) != sum) {
		Uart1_FlushRx();
		g_ilinkReadErrs++;
		if (g_ilinkReadErrs >= 3) {
			g_sysFlags.b1.done = 1;
			g_ilinkReadErrs = 0;
			return 0xFF;
		}
		return g_ilinkReadErrs;
	}
	if (id == 0x3A || id == 0x36 || id == 0x3B || id == 0x37) {
		MemCopy16(dst, &g_ilinkRx[4], 0x40);
	} else if (id == 0x39) {
		g_dspParam39 = g_ilinkRx[5] | (g_ilinkRx[4] << 8);
		MemCopy16(dst, &g_ilinkRx[4], 2);
	} else {
		MemCopy16(dst, &g_ilinkRx[4], 0x20);
	}
	g_sysFlags.b1.done = 1;
	g_ilinkReadErrs = 0;
	return g_ilinkReadErrs;
}

extern u8 g_ilinkWriteErrs;   /* 0x2007C1EF */

/* 0x50110 - write DSP parameter id (command 0x06): 64 data bytes for 0x36/0x37/0x3A/0x3B, else
 * 32; acknowledged with 0x55 at [4]; error counting as above */
u8 ILink_WriteParam(u8 id, u8 *src)
{
	u8 err;
	u8 len;
	u32 sum;
	u8 i;
	u8 n;
	u16 tmo;
	g_sysFlags.b1.done = 0;
	GPIO->FIO2SET |= 1 << 10;
	tmo = 50;
	Uart1_FlushRx();
	if (id == 0x3A || id == 0x36 || id == 0x3B || id == 0x37)
		len = 0x40;
	else
		len = 0x20;
	g_ilinkTx[0] = 0x55;
	g_ilinkTx[1] = 0xAA;
	g_ilinkTx[2] = 1;
	g_ilinkTx[3] = len + 3;
	g_ilinkTx[4] = BcdToBin(g_clockBcd[4]);
	g_ilinkTx[5] = 6;
	g_ilinkTx[6] = id;
	MemCopy16(&g_ilinkTx[7], src, len);
	len = len + 3;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	n = Uart1_Send(LPC_UART1, g_ilinkTx, len);
	if (n != len)
		return 0xFF;
	for (i = 0; i < 7; i++) {
		OSSemPend(g_semInternalLinkRx, tmo, &err);
		if (err == OS_TIMEOUT) {
			g_sysFlags.b0.rxok = 0;
			g_ilinkWriteErrs++;
			if (g_ilinkWriteErrs >= 3) {
				g_ilinkWriteErrs = 0;
				g_sysFlags.b1.done = 1;
				return 0xFF;
			}
			return g_ilinkWriteErrs;
		}
	}
	g_sysFlags.b0.rxok = 1;
	n = Uart1_Read(LPC_UART1, g_ilinkRx, 7);
	if (n != 7)
		return 0xFF;
	if (g_ilinkRx[0] != 1 || g_ilinkRx[2] != 6 || g_ilinkRx[3] != id) {
		g_ilinkWriteErrs++;
		if (g_ilinkWriteErrs >= 3) {
			g_ilinkWriteErrs = 0;
			g_sysFlags.b1.done = 1;
			return 0xFF;
		}
		return g_ilinkWriteErrs;
	}
	if (g_ilinkRx[1] != 3) {
		Uart1_FlushRx();
		g_ilinkWriteErrs++;
		if (g_ilinkWriteErrs >= 3) {
			g_ilinkWriteErrs = 0;
			g_sysFlags.b1.done = 1;
			return 0xFF;
		}
		return g_ilinkWriteErrs;
	}
	len = g_ilinkRx[1];
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8);
	if (ByteSum(g_ilinkRx, len + 2) != sum) {
		Uart1_FlushRx();
		g_ilinkWriteErrs++;
		if (g_ilinkWriteErrs >= 3) {
			g_sysFlags.b1.done = 1;
			g_ilinkWriteErrs = 0;
			return 0xFF;
		}
		return g_ilinkWriteErrs;
	}
	if (g_ilinkRx[4] != 0x55) {
		Uart1_FlushRx();
		g_ilinkWriteErrs++;
		if (g_ilinkWriteErrs >= 3) {
			g_sysFlags.b1.done = 1;
			g_ilinkWriteErrs = 0;
			return 0xFF;
		}
		return g_ilinkWriteErrs;
	}
	g_sysFlags.b1.done = 1;
	g_ilinkWriteErrs = 0;
	return g_ilinkWriteErrs;
}

typedef struct {
	volatile u32 r0[0x54 / 4];
	volatile u32 FIO2PIN;                /* +0x54 */
	volatile u32 FIO2SET;                /* +0x58 */
} GpioP2_T;
#define GPIOP2 ((GpioP2_T *)0x2009C000)
extern u8 g_canStarted, g_countryCode, g_ctDirection;
extern struct { u8 b[0x44]; u8 b44; u8 b45; struct { u8 f0 : 3; u8 serialOk : 1; u8 f4 : 4; } b46; } g_invStatus;   /* 0x100014D6 */
extern u16 g_dspModelIdx;   /* 0x2007C100 */
extern u32 maybe_g_energyPending[8];   /* 0x100052CC */
extern u8 g_versionDigits[8];   /* 0x2007C108 */
extern const u8 k_fwVersion[4];   /* 0x59DE0 */
extern int MemCmp(const void *a, const void *b, unsigned n);
extern void maybe_BatType_FromDsp(u8 a), DspParam39_Read(void);   /* 0x23D7C */

#define BE32(p, i) ((p)[i] << 24 | (p)[(i) + 1] << 16 | (p)[(i) + 2] << 8 | (p)[(i) + 3])

/* 0x4ADBC - DSP link hello (command 0x10: country, +0x44, CT direction) while the DSP ready pin
 * P2.11 is high and the link is not up yet; the 0x2B-byte answer brings the link up (0x55) or
 * refuses (0x66) and carries the DSP versions / serial */
void likely_ILink_Hello(void)
{
	u8 err;
	u8 len;
	u32 sum;
	u8 i;
	u16 tmo;

	if (!(GPIOP2->FIO2PIN & 0x800)) {
		g_sysFlags.b0.linkOk = 0;
		g_canStarted = 0;
		return;
	}
	if (g_sysFlags.b0.linkOk)
		return;
	tmo = 80;
	Uart1_FlushRx();
	GPIOP2->FIO2SET |= 1 << 10;
	len = 5;
	g_ilinkTx[0] = 0x55;
	g_ilinkTx[1] = 0xAA;
	g_ilinkTx[2] = 1;
	g_ilinkTx[3] = len;
	g_ilinkTx[4] = BcdToBin(g_clockBcd[4]);
	g_ilinkTx[5] = 0x10;
	g_ilinkTx[6] = g_countryCode;
	g_ilinkTx[7] = g_invStatus.b44;
	g_ilinkTx[8] = g_ctDirection;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	Uart1_Send(LPC_UART1, g_ilinkTx, len);
	for (len = 0; len < 0x2F; len++) {
		OSSemPend(g_semInternalLinkRx, tmo, &err);
		if (err == OS_TIMEOUT) {
			g_sysFlags.b0.rxok = 0;
			return;
		}
	}
	g_sysFlags.b0.rxok = 1;
	Uart1_Read(LPC_UART1, g_ilinkRx, 0x2F);
	if (g_ilinkRx[0] != 1 || g_ilinkRx[1] != 0x2B)
		return;
	len = g_ilinkRx[1];
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8);
	if (ByteSum(g_ilinkRx, len + 2) != sum) {
		Uart1_FlushRx();
		return;
	}
	if (g_ilinkRx[0x2C] == 0x55) {
		g_sysFlags.b0.linkOk = 1;
	} else if (g_ilinkRx[0x2C] == 0x66) {
		g_sysFlags.b0.linkOk = 0;
		g_canStarted = 0;
		return;
	}
	g_dspModelIdx = g_ilinkRx[3] & 0x7F;
	if (g_dspModelIdx > 4)
		g_dspModelIdx = 4;
	i = 12;
	maybe_g_energyPending[0] = BE32(g_ilinkRx, i);
	i += 4;
	maybe_g_energyPending[1] = BE32(g_ilinkRx, i);
	i += 4;
	maybe_g_energyPending[2] = BE32(g_ilinkRx, i);
	i += 4;
	maybe_g_energyPending[3] = BE32(g_ilinkRx, i);
	i += 4;
	maybe_g_energyPending[4] = BE32(g_ilinkRx, i);
	i += 4;
	maybe_g_energyPending[5] = BE32(g_ilinkRx, i);
	i += 4;
	maybe_g_energyPending[6] = BE32(g_ilinkRx, i);
	i += 4;
	maybe_g_energyPending[7] = BE32(g_ilinkRx, i);
	i += 4;
	MemCopy16(g_versionDigits, &g_ilinkRx[4], 8);
	if (MemCmp(k_fwVersion, &g_ilinkRx[4], 4) == 0 && MemCmp(k_fwVersion, &g_ilinkRx[8], 4) == 0)
		g_invStatus.b46.serialOk = 0;
	else if (g_sysFlags.b0.linkOk)
		g_invStatus.b46.serialOk = 1;
	maybe_BatType_FromDsp(1);
	DspParam39_Read();
}
