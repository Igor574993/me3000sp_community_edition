/* 0x23A60 - clear the Modbus info registers (0x200..0x237) but keep 0x218..0x21B */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern u16 g_mbInfoRegs[];
extern void MemFill(void *p, u8 v, u16 n);
extern u8 g_dspParamBuf[];
extern u8 g_dspParam39[2];   /* 0x2007C18C */
extern u8 DspParam_Read(u8 id, u8 *buf);
extern void MemCopy16(u8 *dst, const u8 *src, u16 len);

void MbInfoRegs_Clear(void)
{
	u16 a = g_mbInfoRegs[0x18];
	u16 b = g_mbInfoRegs[0x19];
	u16 c = g_mbInfoRegs[0x1A];
	u16 d = g_mbInfoRegs[0x1B];
	MemFill(g_mbInfoRegs, 0, 0x70);
	g_mbInfoRegs[0x18] = a;
	g_mbInfoRegs[0x19] = b;
	g_mbInfoRegs[0x1A] = c;
	g_mbInfoRegs[0x1B] = d;
}

/* 0x23F08 - read DSP parameter 0x39 and keep its first word (big-endian) in g_dspParam39 */
u8 DspParam39_Read(void)
{
	u8 b[2];
	u8 i;
	u8 r;

	r = DspParam_Read(0x39, g_dspParamBuf);
	if (r == 0) {
		for (i = 0; i < 1; i++) {
			b[1] = g_dspParamBuf[i * 2];
			b[0] = g_dspParamBuf[1 + i * 2];
			MemCopy16(g_dspParam39, b, 2);
		}
	}
	return r;
}
