/* 0x23A60 - clear the Modbus info registers (0x200..0x237) but keep 0x218..0x21B */
#include <stdint.h>
#include "me3k/dsplink.h"
#include "me3k/modbus.h"
#include "me3k/util.h"

void MbInfoRegs_Clear(void)
{
	uint16_t a = g_mbInfoRegs[0x218 - 0x200];
	uint16_t b = g_mbInfoRegs[0x219 - 0x200];
	uint16_t c = g_mbInfoRegs[0x21A - 0x200];
	uint16_t d = g_mbInfoRegs[0x21B - 0x200];
	MemFill(g_mbInfoRegs, 0, 0x70);
	g_mbInfoRegs[0x218 - 0x200] = a;
	g_mbInfoRegs[0x219 - 0x200] = b;
	g_mbInfoRegs[0x21A - 0x200] = c;
	g_mbInfoRegs[0x21B - 0x200] = d;
}

/* 0x23F08 - read DSP parameter 0x39 and keep its first word (big-endian) in g_dspParam39 */
uint8_t DspParam39_Read(void)
{
	uint8_t b[2];
	uint8_t i;
	uint8_t r;

	r = DspParam_Read(0x39, g_dspParamBuf);
	if (r == 0) {
		for (i = 0; i < 1; i++) {
			b[1] = g_dspParamBuf[i * 2];
			b[0] = g_dspParamBuf[1 + i * 2];
			MemCopy16(&g_dspParam39, b, 2);
		}
	}
	return r;
}
