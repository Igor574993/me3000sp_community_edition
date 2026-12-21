/* 0x23D7C: read the battery parameter block from the DSP (parameter 0x3B, 19 big-endian uint16_t)
 * into g_bms and derive the battery type from the brand table. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/util.h"
#include "me3k/bms.h"

uint8_t BatParams_FromDsp(uint8_t keep)
{
	uint8_t i, j;
	uint8_t r;
	uint16_t oldType;
	uint16_t a, b, c;
	uint8_t buf[0x40];
	uint8_t t[2];
	a = g_bms.bmsCapacity;
	b = g_bms.maxChargeV;
	c = g_bms.minDischargeV;
	r = DspParam_Read(DSPPARAM_BATTERY, buf);
	if (r == 0)
	{
		oldType = g_bms.type;
		for (i = 0; i < 19; i++)
		{
			t[1] = buf[i * 2];
			t[0] = buf[1 + i * 2];
			MemCopy16((uint8_t *)&g_bms + i * 2, t, 2);
		}
		g_bms.x24 = g_bms.type;
		g_bms.type = BATTYPE_PYLON;
		for (j = 0; j < BATTYPE_COUNT; j++)
		{
			if (k_batTypes[j].code == g_bms.x24)
			{
				g_bms.type = j;
				break;
			}
		}
		BatType_Save();
		if (g_bms.type != oldType || g_bms.type != BATTYPE_GENERAL)
		{
			Uart2_Setup();
			BmsCan_Init();
		}
	}
	g_bms.bmsCapacity = a;
	if (!keep)
	{
		g_bms.maxChargeV = b;
		g_bms.minDischargeV = c;
	}
	return r;
}
