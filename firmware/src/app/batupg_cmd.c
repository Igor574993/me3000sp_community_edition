/* 0x50E20 - BMS firmware updater: send the 8 data bytes d with CAN id command 0x7FD */
#include <stdint.h>
#include <string.h>

#define u8  uint8_t
#define u32 uint32_t
#define u16 uint16_t

typedef struct
{
	uint32_t id;
	uint8_t  dataA[4];
	uint8_t  unk8[2];
	uint8_t  dataB[4];
	uint8_t  len;
	uint8_t  format;
	uint8_t  type;
} CanMsg_t;

typedef struct LPC_CAN_TypeDef LPC_CAN_TypeDef;
#define LPC_CAN2 ((LPC_CAN_TypeDef *)0x40048000)
extern uint32_t CAN_SendMsg(LPC_CAN_TypeDef *CANx, CanMsg_t *msg);

extern struct { CanMsg_t txMsg; } g_bmsOps;
typedef union { u32 w; struct { u32 b0 : 5; u32 b5 : 3; u32 b8 : 5; u32 b13 : 3; u32 cmd : 11; u32 b27 : 2; u32 b29 : 3; } f; } BatUpgId_t;
extern struct {
	u16 w0;              /* +0x000 */
	u16 blocks;          /* +0x002 */
	u16 block;           /* +0x004 */
	u16 blockSize;       /* +0x006 */
	u8  buf[0x840];      /* +0x008 */
	u8  state;           /* +0x848 */
	u8  b849;            /* +0x849 */
	u8  verCheck;        /* +0x84A */
	u8  modules;         /* +0x84B */
	u8  b84c[4];
	u8 *ptr;             /* +0x850 */
	u8  b854[4];
	u8  b858;            /* +0x858 */
	u8  b859[3];
	BatUpgId_t id;       /* +0x85C */
	u16 x860;            /* +0x860 */
} g_batUpgState;   /* 0x10005474 */

u8 BatUpg_SendCmd7FD(u32 *d)
{
	u8 r = 0;
	g_batUpgState.id.f.cmd = 0x7FD;
	g_bmsOps.txMsg.id = g_batUpgState.id.w;
	g_bmsOps.txMsg.format = 1;
	g_bmsOps.txMsg.type = 0;
	g_bmsOps.txMsg.len = 8;
	memcpy(g_bmsOps.txMsg.dataA, &d[0], 4);
	memcpy(g_bmsOps.txMsg.dataB, &d[1], 4);
	CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
	return r;
}

extern u32 g_bmsFileSize;               /* 0x2007C364 file size */
extern u8 BatUpg_WaitAnswer(u32 tmo);
extern void SoftDelay(uint16_t n);

/* 0x50D58 - set up the update: id fields, 1 KiB blocks, block count from the file size */
u8 BatUpg_Setup(u8 a, u8 b, uint16_t c, u8 d, u8 e)
{
	u32 size = 0;
	g_batUpgState.b849 = e;
	g_batUpgState.w0 = c;
	g_batUpgState.b858 = b;
	g_batUpgState.blockSize = 0x400;
	g_batUpgState.ptr = g_batUpgState.buf;
	g_batUpgState.block = g_batUpgState.modules = 0;
	size = g_bmsFileSize;
	g_batUpgState.id.f.b8 = d;
	g_batUpgState.id.f.b13 = a;
	g_batUpgState.id.f.b27 = 0;
	g_batUpgState.id.f.b0 = 1;
	g_batUpgState.id.f.b5 = 2;
	g_batUpgState.id.f.cmd = 0x7FB;
	g_batUpgState.blockSize = 0x400;
	g_batUpgState.blocks = size % g_batUpgState.blockSize ? size / g_batUpgState.blockSize + 1 : size / g_batUpgState.blockSize;
	return 0;
}

/* 0x50E74 - announce a block (number, size, CRC) with command 0x7FC and wait for the answer */
u8 BatUpg_SendBlockHdr(uint16_t crc, u32 tmo)
{
	struct { u8 a, b; uint16_t block, size, crc; } h;
	u8 r = 1;
	h.a = 0;
	h.b = 0;
	h.block = g_batUpgState.block;
	h.size = g_batUpgState.blockSize;
	h.crc = crc;
	g_batUpgState.id.f.cmd = 0x7FC;
	g_bmsOps.txMsg.id = g_batUpgState.id.w;
	g_bmsOps.txMsg.format = 1;
	g_bmsOps.txMsg.type = 0;
	g_bmsOps.txMsg.len = 8;
	g_bmsOps.txMsg.dataA[0] = h.a;
	g_bmsOps.txMsg.dataA[1] = h.b;
	g_bmsOps.txMsg.dataA[2] = h.block;
	g_bmsOps.txMsg.dataA[3] = (unsigned)h.block >> 8;
	g_bmsOps.txMsg.dataB[0] = h.size;
	g_bmsOps.txMsg.dataB[1] = (unsigned)h.size >> 8;
	g_bmsOps.txMsg.dataB[2] = h.crc;
	g_bmsOps.txMsg.dataB[3] = (unsigned)h.crc >> 8;
	CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
	g_batUpgState.state = 1;
	r = BatUpg_WaitAnswer(tmo);
	if (r == 0)
		return r;
	if (r == 1)
		SoftDelay(800);
	return r;
}

/* 0x50F48 - announce the update (command 0x7FB: last block number, block size); retries n times,
 * a timeout (1) waits 800 */
u8 BatUpg_SendStart(u32 tmo, u8 n)
{
	struct { u8 a, b; uint16_t c, last, size; } h;
	u8 r = 1;
	u8 i = 0;
	h.a = 0;
	h.b = g_batUpgState.b858;
	h.c = g_batUpgState.w0;
	h.last = g_batUpgState.blocks - 1;
	h.size = g_batUpgState.blockSize;
	g_batUpgState.id.f.cmd = 0x7FB;
	g_batUpgState.id.f.b8 = 0x1F;
	g_bmsOps.txMsg.id = g_batUpgState.id.w;
	g_bmsOps.txMsg.format = 1;
	g_bmsOps.txMsg.type = 0;
	g_bmsOps.txMsg.len = 8;
	g_bmsOps.txMsg.dataA[0] = h.a;
	g_bmsOps.txMsg.dataA[1] = h.b;
	g_bmsOps.txMsg.dataA[2] = h.c;
	g_bmsOps.txMsg.dataA[3] = (unsigned)h.c >> 8;
	g_bmsOps.txMsg.dataB[0] = h.last;
	g_bmsOps.txMsg.dataB[1] = (unsigned)h.last >> 8;
	g_bmsOps.txMsg.dataB[2] = h.size;
	g_bmsOps.txMsg.dataB[3] = (unsigned)h.size >> 8;
	__nop();
	for (; i < n; i++) {
		CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
		g_batUpgState.state = 1;
		r = BatUpg_WaitAnswer(tmo);
		if (r == 0 && (i > 5 || n <= 1))
			break;
		if (r == 0)
			break;
		if (r == 1)
			SoftDelay(800);
	}
	return r;
}

extern u8 g_bmsUpdModule;   /* 0x2007C36B */

/* 0x56410 - command 0x7FF (start = 3 / end = 2 of module a), n tries */
u8 BatUpg_SendCmd7FF(u8 a, u32 tmo, u8 n)
{
	struct { u8 a, b; uint16_t c; u8 d, e; } h;
	u8 r = 1;
	u8 i = 0;
	g_bmsUpdModule = 0;
	h.a = 0;
	h.b = g_batUpgState.b858;
	h.c = g_batUpgState.w0;
	if (a == 0)
		h.d = 3;
	else
		h.d = 2;
	h.e = a;
	for (i = 0; i < n; i++) {
		g_batUpgState.id.f.b8 = 0x1F;
		g_batUpgState.id.f.cmd = 0x7FF;
		g_bmsOps.txMsg.id = g_batUpgState.id.w;
		g_bmsOps.txMsg.format = 1;
		g_bmsOps.txMsg.type = 0;
		g_bmsOps.txMsg.len = 8;
		g_bmsOps.txMsg.dataA[0] = h.a;
		g_bmsOps.txMsg.dataA[1] = h.b;
		g_bmsOps.txMsg.dataA[2] = h.c;
		g_bmsOps.txMsg.dataA[3] = (unsigned)h.c >> 8;
		g_bmsOps.txMsg.dataB[0] = h.d;
		g_bmsOps.txMsg.dataB[1] = h.e;
		g_bmsOps.txMsg.dataB[3] = g_bmsOps.txMsg.dataB[2] = 0;
		CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
		g_batUpgState.state = 1;
		r = BatUpg_WaitAnswer(tmo);
		if (r == 0)
			return r;
		SoftDelay(2);
	}
	return r;
}

extern u8 g_bmsUpdateRunning;                 /* 0x1000041F BMS update running */
typedef struct { u8 a, b; uint16_t c; u8 d; u8 pad[3]; u32 e; } BatUpgAns_t;

/* 0x510B8 - CAN receive while a BMS update runs: track the highest module that answered 0x7FC,
 * take the answers to 0x7FB (block count from the BMS block size), 0x7FC, 0x7FE (status record)
 * and 0x7FF; state 1 -> 2 = answered */
void BatUpg_RxMsg(CanMsg_t msg)
{
	u8 n = 0;
	BatUpgId_t id;
	id.w = msg.id;
	if (g_bmsUpdateRunning == 1) {
		n = msg.id;
		if (g_batUpgState.modules < n && ((msg.id >> 16) & 0xFFF) == 0x7FC)
			g_batUpgState.modules = n;
		switch (id.f.cmd) {
		case 0x7FB:
			if (msg.dataA[0] == 1 && msg.dataA[1] == 1 && g_batUpgState.state == 1) {
				int sz = 0;
				sz = msg.dataB[2] | msg.dataB[3] << 8;
				if (g_batUpgState.blockSize > sz) {
					g_batUpgState.blocks = g_bmsFileSize % g_batUpgState.blockSize ? g_bmsFileSize / g_batUpgState.blockSize + 1 : g_bmsFileSize / g_batUpgState.blockSize;
					g_batUpgState.blocks++;
				} else {
					g_batUpgState.state = 2;
				}
			}
			break;
		case 0x7FC:
			if (msg.dataA[0] == 1 && msg.dataA[1] == 1 && g_batUpgState.state == 1)
				g_batUpgState.state = 2;
			break;
		case 0x7FE:
			if (msg.dataA[0] == 1 && g_batUpgState.state == 1) {
				g_bmsUpdModule = id.f.b0;
				((BatUpgAns_t *)g_batUpgState.ptr)->a = msg.dataA[0];
				((BatUpgAns_t *)g_batUpgState.ptr)->b = msg.dataA[1];
				((BatUpgAns_t *)g_batUpgState.ptr)->c = msg.dataA[2] | msg.dataA[3] << 8;
				((BatUpgAns_t *)g_batUpgState.ptr)->d = msg.dataB[0];
				((BatUpgAns_t *)g_batUpgState.ptr)->e = msg.dataB[3] << 16 | msg.dataB[2] << 8 | msg.dataB[1];
				g_batUpgState.state = 2;
			}
			break;
		case 0x7FF:
			if (msg.dataA[0] == 1 && g_batUpgState.state == 1)
				g_batUpgState.state = 2;
			break;
		default:
			break;
		}
		msg.id = 0;
	}
}


typedef struct FIL_s FIL_t;
extern int f_lseek(FIL_t *fp, u32 ofs);
extern int f_close(FIL_t *fp);
extern u8 File_ReadAll(FIL_t *fp, u8 *buf, u16 n);
extern unsigned short CRC16_CCITT(unsigned char *p, unsigned int n);
extern unsigned short CRC16_CCITT_Seed(unsigned char *p, unsigned int n, unsigned short seed);

/* 0x50C88 - BMS updater: read the current block from the file, send its header (CRC) and then
 * the data in 8-byte CAN frames; 1 = failed */
u8 likely_BatUpg_SendBlock(FIL_t *f)
{
	u8 r = 1;
	u16 crc = 0;
	u32 i = 0;
	u8 rd;

	f_lseek(f, g_batUpgState.block * g_batUpgState.blockSize);
	rd = File_ReadAll(f, &g_batUpgState.buf[0x40], g_batUpgState.blockSize);
	if (rd == 1) {
		f_close(f);
		return r;
	}
	crc = CRC16_CCITT(&g_batUpgState.buf[0x40], g_batUpgState.blockSize);
	g_batUpgState.x860 = CRC16_CCITT_Seed(&g_batUpgState.buf[0x40], g_batUpgState.blockSize, g_batUpgState.x860);
	r = BatUpg_SendBlockHdr(crc, 200);
	if (r)
		return r;
	SoftDelay(20);
	for (i = 0; i < g_batUpgState.blockSize / 8; i++) {
		r = BatUpg_SendCmd7FD((u32 *)(&g_batUpgState.buf[0x40] + i * 8));
		if (r == 1)
			return r;
		SoftDelay(4);
	}
	return r;
}

extern u16 BitMask_PopLowest(u8 k, u32 *mask);

/* 0x50AA8 - after the blocks were sent: ask every module (command 0x7FE) for its missing-block
 * mask and resend those blocks, up to rounds times; 0 = all modules complete */
/* NO BIN MATCH, SAME EFFECT (BatUpg_ResendMissing): 4 bytes larger than the original; register allocation of the locals differs (the original keeps r in a stack slot) */
int BatUpg_ResendMissing(void *fp, u32 tmo, u8 rounds)
{
	volatile int r = 1;
	u8 tries = 0;
	u8 round = 0;
	u8 i = 0;
	struct { u8 a, b; uint16_t c, d, e; } h = {0};
	int blk = 0;
	u8 wait = 0;
	u8 mod = 1;

	g_bmsUpdModule = 0;
	h.a = 0;
	h.c = g_batUpgState.w0;
	h.b = g_batUpgState.b858;
	h.d = g_batUpgState.x860;
	h.e = 0xAA;
	__nop();
	for (; round < rounds; round++) {
		mod = 1;
		wait = 0;
		for (i = 0; i < g_batUpgState.modules; i++) {
			g_batUpgState.id.f.b8 = i + 1;
			g_batUpgState.id.f.cmd = 0x7FE;
			g_bmsOps.txMsg.id = g_batUpgState.id.w;
			g_bmsOps.txMsg.format = 1;
			g_bmsOps.txMsg.type = 0;
			g_bmsOps.txMsg.len = 8;
			g_bmsOps.txMsg.dataA[0] = h.a;
			g_bmsOps.txMsg.dataA[1] = h.b;
			g_bmsOps.txMsg.dataA[2] = h.c;
			g_bmsOps.txMsg.dataA[3] = (unsigned)h.c >> 8;
			g_bmsOps.txMsg.dataB[0] = h.d;
			g_bmsOps.txMsg.dataB[1] = (unsigned)h.d >> 8;
			g_bmsOps.txMsg.dataB[2] = h.e;
			g_bmsOps.txMsg.dataB[3] = (unsigned)h.e >> 8;
			for (;;) {
				CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
				g_batUpgState.state = 1;
				r = BatUpg_WaitAnswer(tmo);
				if (r == 0) {
					if (((BatUpgAns_t *)g_batUpgState.ptr)->d == 0 && ((BatUpgAns_t *)g_batUpgState.ptr)->e == 0
						&& ((BatUpgAns_t *)g_batUpgState.ptr)->b == 0) {
						if (mod == g_bmsUpdModule) {
							if (g_batUpgState.modules == mod)
								return 0;
							mod++;
							break;
						}
						if (++wait > 100) {
							wait = 0;
							break;
						}
					} else {
						__nop(); for (;;) { blk = BitMask_PopLowest(((BatUpgAns_t *)g_batUpgState.ptr)->d, &((BatUpgAns_t *)g_batUpgState.ptr)->e); if (blk == 0 || g_batUpgState.blocks < blk) break; g_batUpgState.block = blk - 1; likely_BatUpg_SendBlock(fp); }
						r = 0;
						break;
					}
				} else {
					if (tries > 3) {
						tries = 0;
						break;
					}
					tries++;
				}
			}
			__nop();
		}
	}
	return r;
}
