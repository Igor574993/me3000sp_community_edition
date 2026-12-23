/* 0x23A60 - clear the Modbus info registers (0x200..0x237) but keep 0x218..0x21B */
#include <stdint.h>
#include "me3k/dsplink.h"
#include "me3k/modbus.h"
#include "me3k/util.h"

void MbInfoRegs_Clear(void)
{
	uint16_t a = INFO_REG(INFOREG_PV_TODAY);
	uint16_t b = INFO_REG(INFOREG_SOLD_TODAY);
	uint16_t c = INFO_REG(INFOREG_BOUGHT_TODAY);
	uint16_t d = INFO_REG(INFOREG_LOAD_TODAY);
	MemFill(g_mbInfoRegs, 0, (INFOREG_INNER_TEMP - INFOREG_FIRST) * 2);
	INFO_REG(INFOREG_PV_TODAY) = a;
	INFO_REG(INFOREG_SOLD_TODAY) = b;
	INFO_REG(INFOREG_BOUGHT_TODAY) = c;
	INFO_REG(INFOREG_LOAD_TODAY) = d;
}

/* 0x23F08 - read DSP parameter 0x39 and keep its first word (big-endian) in g_dspParam39 */
uint8_t DspParam39_Read(void)
{
	uint8_t b[2];
	uint8_t i;
	uint8_t r;
	uint8_t buf[DSPPARAM_SIZE_LONG];   /* CE_MODIFIED: an own buffer, see BatSet_SendToDsp (original: g_dspParamBuf) */

	r = DspParam_Read(0x39, buf);
	if (r == 0) {
		for (i = 0; i < 1; i++) {
			b[1] = buf[i * 2];
			b[0] = buf[1 + i * 2];
			MemCopy16(&g_dspParam39, b, 2);
		}
	}
	return r;
}
