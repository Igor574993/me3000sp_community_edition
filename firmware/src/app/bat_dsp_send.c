/* Battery parameters to the DSP (command 0x3B). */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern struct { u16 h[0x22]; } g_batteryTypeSetting;   /* BatSet_t, 0x44 bytes */
extern struct { u16 h[0x22]; } g_bms;
extern u8 g_dspParamBuf[];
extern struct { u8 b[2]; struct { u8 f0 : 2; u8 f2 : 1; u8 f3 : 5; } b2; } g_stateFlags;   /* 0x100014B0 */
extern u8 g_unk_2007c21f;
extern u8 DspParam_Write(u8 id, u8 *buf);
extern void MemCopy(void *dst, const void *src, u16 n);
extern void Bms_SetCurrentLimits(uint16_t chg, uint16_t dischg);
extern void BatType_Save(void), Uart2_Setup(void), BmsCan_Init(void);

/* 0x28E40 - send the edited battery settings (big-endian words) to the DSP, up to 6 tries; on success
 * make them current and restart the BMS link. Returns 0 on success. */
u8 BatSet_SendToDsp(void)
{
	u8 r = 1;
	u8 j = 0;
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
		r = DspParam_Write(0x3B, g_dspParamBuf);
		if (r == 0)
			break;
	}
	if (r == 0)
	{
		MemCopy(&g_bms, &g_batteryTypeSetting, 0x44);
		Bms_SetCurrentLimits(g_bms.h[4], g_bms.h[7]);
		BatType_Save();
		g_stateFlags.b2.f2 = 0;
		Uart2_Setup();
		BmsCan_Init();
		g_unk_2007c21f = 1;
	}
	return r;
}