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
	/* CE_MODIFIED: an own buffer (original: g_dspParamBuf, shared with three functions that read other tables). While
	 * this task waited for the link, another task's answer could replace the block, and that table was sent as the
	 * battery parameters. The bytes after the block are always 0 now (original: what the last long table left). */
	uint8_t buf[DSPPARAM_SIZE_LONG] = {0};

	buf[0] = g_batteryTypeSetting.h[0x12] >> 8;
	buf[1] = g_batteryTypeSetting.h[0x12];
	buf[2] = g_batteryTypeSetting.h[1] >> 8;
	buf[3] = g_batteryTypeSetting.h[1];
	buf[4] = g_batteryTypeSetting.h[2] >> 8;
	buf[5] = g_batteryTypeSetting.h[2];
	buf[6] = g_batteryTypeSetting.h[3] >> 8;
	buf[7] = g_batteryTypeSetting.h[3];
	buf[8] = g_batteryTypeSetting.h[4] >> 8;
	buf[9] = g_batteryTypeSetting.h[4];
	buf[10] = g_batteryTypeSetting.h[5] >> 8;
	buf[11] = g_batteryTypeSetting.h[5];
	buf[12] = g_batteryTypeSetting.h[6] >> 8;
	buf[13] = g_batteryTypeSetting.h[6];
	buf[14] = g_batteryTypeSetting.h[7] >> 8;
	buf[15] = g_batteryTypeSetting.h[7];
	buf[16] = g_batteryTypeSetting.h[8] >> 8;
	buf[17] = g_batteryTypeSetting.h[8];
	buf[18] = g_batteryTypeSetting.h[9] >> 8;
	buf[19] = g_batteryTypeSetting.h[9];
	buf[20] = g_batteryTypeSetting.h[10] >> 8;
	buf[21] = g_batteryTypeSetting.h[10];
	buf[22] = g_batteryTypeSetting.h[11] >> 8;
	buf[23] = g_batteryTypeSetting.h[11];
	buf[24] = g_batteryTypeSetting.h[12] >> 8;
	buf[25] = g_batteryTypeSetting.h[12];
	buf[26] = g_batteryTypeSetting.h[13] >> 8;
	buf[27] = g_batteryTypeSetting.h[13];
	buf[28] = g_batteryTypeSetting.h[14] >> 8;
	buf[29] = g_batteryTypeSetting.h[14];
	buf[30] = g_batteryTypeSetting.h[15] >> 8;
	buf[31] = g_batteryTypeSetting.h[15];
	buf[32] = g_batteryTypeSetting.h[16] >> 8;
	buf[33] = g_batteryTypeSetting.h[16];
	buf[34] = g_batteryTypeSetting.h[17] >> 8;
	buf[35] = g_batteryTypeSetting.h[17];
	buf[36] = g_batteryTypeSetting.h[18] >> 8;
	buf[37] = g_batteryTypeSetting.h[18];
	buf[0x26] = 0;
	buf[0x27] = 0;
	buf[0x28] = 0;
	buf[0x29] = 0;
	for (; j < 6; j++)
	{
		r = DspParam_Write(DSPPARAM_BATTERY, buf);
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