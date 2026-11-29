/* Internal link (UART1, to the DSPs) frame transmit: 55 AA 01 len day cmd ... sum16. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

typedef struct os_event OS_EVENT;
extern void OSSemSet(OS_EVENT *pevent, u16 cnt, u8 *err);
extern OS_EVENT *g_semInternalLinkRx;

typedef struct {
	volatile uint32_t FIODIR;
	uint32_t RESERVED0[3];
	volatile uint32_t FIOMASK;
	volatile uint32_t FIOPIN;
	volatile uint32_t FIOSET;
	volatile uint32_t FIOCLR;
} GPIO_T;
#define GPIO2 ((GPIO_T *)0x2009C040)
#define LPC_UART1 ((void *)0x40010000)

typedef struct {
	struct { u8 f0 : 5; u8 abort : 1; u8 f6 : 2; } b1;
} LinkFlags1_t;
extern struct { u8 b0; struct { u8 f0 : 5; u8 abort : 1; u8 f6 : 2; } b1; } g_sysFlags;

extern void Uart1_FlushRx(void);   /* 0x42AB4 */
extern u8 BcdToBin(u8 b);
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);
extern u16 ByteSum(const u8 *p, u16 n);
extern int Uart1_Send(void *uart, u8 *buf, u16 n);
extern u8 g_ilinkTx[];      /* tx frame */
extern u8 g_clockBcd[7];     /* 0x2007C0A6 BCD clock */
extern u8 g_ilinkSendErrs;        /* 0x2007C1F8 consecutive errors */

/* 0x5062C - send command 0xB2 <sub> <data> to the master DSP; 0 = sent, 0xFF = UART error */
u8 InternalLink_SendFrame(u8 sub, u8 *data, u8 len)
{
	u8 err;
	uint32_t sum;
	u8 n;
	g_sysFlags.b1.abort = 0;
	GPIO2->FIOSET |= 1 << 10;
	Uart1_FlushRx();
	g_ilinkTx[0] = 0x55;
	g_ilinkTx[1] = 0xAA;
	g_ilinkTx[2] = 1;
	g_ilinkTx[3] = len + 3;
	g_ilinkTx[4] = BcdToBin(g_clockBcd[4]);
	g_ilinkTx[5] = 0xB2;
	g_ilinkTx[6] = sub;
	MemCopy16(&g_ilinkTx[7], data, len);
	len = len + 3;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	n = Uart1_Send(LPC_UART1, g_ilinkTx, len);
	if (n != len)
		return 0xFF;
	g_sysFlags.b1.abort = 1;
	g_ilinkSendErrs = 0;
	return g_ilinkSendErrs;
}

/* 0x5055C: clone of InternalLink_SendFrame (tools/clonegen.py) */
extern u8 g_ilinkSendErrs2;        /* 0x2007C1F9 consecutive errors */
u8 ILink_SendFrame2(u8 sub, u8 *data, u8 len)
{
	u8 err;
	uint32_t sum;
	u8 n;
	g_sysFlags.b1.abort = 0;
	GPIO2->FIOSET |= 1 << 10;
	Uart1_FlushRx();
	g_ilinkTx[0] = 0x55;
	g_ilinkTx[1] = 0xAA;
	g_ilinkTx[2] = 1;
	g_ilinkTx[3] = len + 3;
	g_ilinkTx[4] = BcdToBin(g_clockBcd[4]);
	g_ilinkTx[5] = 0xB2;
	g_ilinkTx[6] = sub;
	MemCopy16(&g_ilinkTx[7], data, len);
	len = len + 3;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	n = Uart1_Send(LPC_UART1, g_ilinkTx, len);
	if (n != len)
		return 0xFF;
	g_sysFlags.b1.abort = 1;
	g_ilinkSendErrs2 = 0;
	return g_ilinkSendErrs2;
}
