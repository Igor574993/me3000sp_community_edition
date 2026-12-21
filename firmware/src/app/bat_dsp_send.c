/* Battery parameters to the DSP (command 0x3B). */
#include <stdint.h>
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/state_flags.h"
#include "me3k/bms.h"
#include "me3k/util.h"

/* 0x28E40 - send the edited battery settings (big-endian words) to the DSP, up to 6 tries; on success
 * make them current and restart the BMS link. Returns 0 on success. */
uint8_t BatSet_SendToDsp(void)
{
	uint8_t r = 1;
	uint8_t j = 0;
	g_dspParamBuf[0] = g_batteryTypeSetting.h[0x12] >> 8;
	g_dspParamBuf[1] = g_batteryTypeSetting.h[0x12];
	g_dspParamBuf[2] = g_batteryTypeSetting.h[1] >> 8;
	g_dspParamBuf[3] = g_batteryTypeSetting.h[1];
	g_dspParamBuf[4] = g_batteryTypeSetting.h[2] >> 8;
	g_dspParamBuf[5] = g_batteryTypeSetting.h[2];
	g_dspParamBuf[6] = g_batteryTypeSetting.h[3] >> 8;
	g_dspParamBuf[7] = g_batteryTypeSetting.h[3];
	g_dspParamBuf[8] = g_batteryTypeSetting.h[4] >> 8;
	g_dspParamBuf[9] = g_batteryTypeSetting.h[4];
	g_dspParamBuf[10] = g_batteryTypeSetting.h[5] >> 8;
	g_dspParamBuf[11] = g_batteryTypeSetting.h[5];
	g_dspParamBuf[12] = g_batteryTypeSetting.h[6] >> 8;
	g_dspParamBuf[13] = g_batteryTypeSetting.h[6];
	g_dspParamBuf[14] = g_batteryTypeSetting.h[7] >> 8;
	g_dspParamBuf[15] = g_batteryTypeSetting.h[7];
	g_dspParamBuf[16] = g_batteryTypeSetting.h[8] >> 8;
	g_dspParamBuf[17] = g_batteryTypeSetting.h[8];
	g_dspParamBuf[18] = g_batteryTypeSetting.h[9] >> 8;
	g_dspParamBuf[19] = g_batteryTypeSetting.h[9];
	g_dspParamBuf[20] = g_batteryTypeSetting.h[10] >> 8;
	g_dspParamBuf[21] = g_batteryTypeSetting.h[10];
	g_dspParamBuf[22] = g_batteryTypeSetting.h[11] >> 8;
	g_dspParamBuf[23] = g_batteryTypeSetting.h[11];
	g_dspParamBuf[24] = g_batteryTypeSetting.h[12] >> 8;
	g_dspParamBuf[25] = g_batteryTypeSetting.h[12];
	g_dspParamBuf[26] = g_batteryTypeSetting.h[13] >> 8;
	g_dspParamBuf[27] = g_batteryTypeSetting.h[13];
	g_dspParamBuf[28] = g_batteryTypeSetting.h[14] >> 8;
	g_dspParamBuf[29] = g_batteryTypeSetting.h[14];
	g_dspParamBuf[30] = g_batteryTypeSetting.h[15] >> 8;
	g_dspParamBuf[31] = g_batteryTypeSetting.h[15];
	g_dspParamBuf[32] = g_batteryTypeSetting.h[16] >> 8;
	g_dspParamBuf[33] = g_batteryTypeSetting.h[16];
	g_dspParamBuf[34] = g_batteryTypeSetting.h[17] >> 8;
	g_dspParamBuf[35] = g_batteryTypeSetting.h[17];
	g_dspParamBuf[36] = g_batteryTypeSetting.h[18] >> 8;
	g_dspParamBuf[37] = g_batteryTypeSetting.h[18];
	g_dspParamBuf[0x26] = 0;
	g_dspParamBuf[0x27] = 0;
	g_dspParamBuf[0x28] = 0;
	g_dspParamBuf[0x29] = 0;
	for (; j < 6; j++)
	{
		r = DspParam_Write(DSPPARAM_BATTERY, g_dspParamBuf);
		if (r == 0)
			break;
	}
	if (r == 0)
	{
		MemCopy(&g_bms, &g_batteryTypeSetting, sizeof(Bms_t));
		Bms_SetCurrentLimits(g_bms.maxChargeA, g_bms.maxDischargeA);
		BatType_Save();
		SF_SET(b2, f2, 0);   /* CE_MODIFIED: SF_SET */
		Uart2_Setup();
		BmsCan_Init();
		g_batTypeApplied = 1;
	}
	return r;
}