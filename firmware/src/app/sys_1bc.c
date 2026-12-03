/* Application functions 0x1BC80..0x1C00F: EEPROM signature check / factory defaults, BCD range
 * checks, work-mode check, auto test start. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

typedef struct os_event OS_EVENT;
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern void OSTimeDlyHMSM(u8 hours, u8 minutes, u8 seconds, u16 milli);
extern OS_EVENT *g_mtx3;

extern int Eeprom_Read(void *dst, u16 addr, u16 len);
extern void MemFill(u8 *p, u8 v, u16 n);
extern int MemCmp(const void *a, const void *b, u16 n);
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);
extern u8 DspParam_Read(u8 id, u8 *buf);
extern u8 DspParam_Write(u8 id, u8 *buf);
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);

extern int EventRec_Offset(u8 x);   /* 0x1B8B4 */
extern u8 g_eventRecCount;   /* 0x100003FC */
extern u8 g_eventRecs[];   /* 0x10000FCC */

/* 0x1BC80 - count the leading valid records (first byte < 200) */
void Records_CountValid(void)
{
	u8 err;
	u8 i;
	OSMutexPend(g_mtx3, 0, &err);
	g_eventRecCount = 0;
	for (i = 0; i < 100; i++)
	{
		if (g_eventRecs[EventRec_Offset(i)] < 200)
			g_eventRecCount++;
		else
			break;
	}
	OSMutexPost(g_mtx3);
}

/* 0x1BCFC - 1 when a byte is not valid BCD */
u8 Bcd_IsInvalid(u8 b)
{
	if ((b & 0x0F) >= 10 || (b & 0xF0) >= 0xA0)
		return 1;
	else
		return 0;
}

/* 0x1BCD4 - 1 when any of n bytes is not valid BCD */
u8 Bcd_AnyInvalid(const u8 *p, u16 n)
{
	if (n == 0)
		return 0;
	do
	{
		if (Bcd_IsInvalid(*p++))
			return 1;
	} while (--n);
#ifndef __CC_ARM
	return 0;   /* armcc -O0 ends here with the loop counter (0) in r0; spelled out for other compilers */
#endif
}

typedef struct {
	u16 start;
	u8 rest[34];
} TouRec_t;
extern TouRec_t g_touSchedule[4];
extern u8 maybe_Timing_CheckWindows(void);

/* 0x1BD48 */
u8 WorkMode_Allowed(u8 mode)
{
	u8 r = 0;
	u8 i;
	if (mode == 0)
	{
	}
	else if (mode == 1)
	{
		r = 1;
		for (i = 0; i < 4; i++)
		{
			if (g_touSchedule[i].start != 0)
				r = 0;
		}
	}
	else if (mode == 2)
	{
		if (maybe_Timing_CheckWindows() == 0)
			r = 1;
	}
	else if (mode != 3)
	{
		r = 1;
		return 1;
	}
	return r;
}

extern u8 g_rtcReadBuf[8];   /* 0x10000E28 */
extern const char k_fwSignature[];   /* 0x59DCC "P01651951.1301.1325" (firmware signature) */
extern const char k_txtStartAutoTest[];   /* 0x6365F "Start AutoTest..." */

/* 0x1BE64 - 1 when the 8-byte signature at EEPROM addr is not "P0165195" */
u8 EeSig_Bad(u16 addr)
{
	MemFill(g_rtcReadBuf, 0, 8);
	Eeprom_Read(g_rtcReadBuf, addr, 8);
	if (MemCmp(g_rtcReadBuf, k_fwSignature, 8) == 0)
		return 0;
	return 1;
}

extern void Eeprom_WriteFwStamp(void), ProductSN_Default(void), Ee16_Default(void), Clock_Default(void);   /* 0x4B0EC 0x256A4 */
extern void UserPassword_Default(void), RunCounters_ClearAll(void), CountryUnlock_Clear(void), Energy_ClearAll(void);   /* 0x3A5F0 0x1C66C 0x1C658 0x1C3AC */
extern void EnergyStats_ClearAll(void), EventRec_Clear(void), EventLog_Clear(void), EeRec1695_Clear(void);   /* 0x1C420 */
extern void EeRec10BE_Clear(void), SofarFc36Value_Default(void), Fc38Block_Default(void), ModbusAddr_Default(void);   /* 0x230E0 0x42850 */
extern void Ee33_DefaultAll(void), CountryCode_Default(void), Language_Default(void), Ee_Default2A(void);   /* 0x2502C 0x25318 */
extern void Ee_Default2B(void), Ee_Default2E(void), Bms26_Default(void), BatType_Default6(void);   /* 0x24F98 */
extern void Bms34_Default(void), Ee_Default33(void), EpsMode_Default(void), PfTime_Default(void);   /* 0x221C4 */
extern void QvTime_Default(void), LogicIf_Default(void), Ee_Default130A(void), CtpvScale_Default(void);
extern void PeakShave_Default(void), CtDirection_Default(void), Cmd104Value_Default(void), Ee13A0_Clear(void);   /* 0x24FD8 0x25350 0x24FAC */
extern void CtCalib_Default(void), EnergyCalib_Default(void), ForceChargeEn_Default(void), AntiReflux_Default(void);   /* 0x24FC4 */
extern void Ee_Default13A0(void), Pcc_SaveAll(void);

/* 0x1BD94 - no valid signature in any of the three copies: write all defaults */
void EeSig_WriteDefaults(void)
{
	if (EeSig_Bad(0) && EeSig_Bad(0x3FF8) && EeSig_Bad(0x7FF0))
	{
		Eeprom_WriteFwStamp();
		ProductSN_Default();
		Ee16_Default();
		Clock_Default();
		UserPassword_Default();
		RunCounters_ClearAll();
		CountryUnlock_Clear();
		Energy_ClearAll();
		EnergyStats_ClearAll();
		EventRec_Clear();
		EventLog_Clear();
		EeRec1695_Clear();
		EeRec10BE_Clear();
		SofarFc36Value_Default();
		Fc38Block_Default();
		ModbusAddr_Default();
		Ee33_DefaultAll();
		CountryCode_Default();
		Language_Default();
		Ee_Default2A();
		Ee_Default2B();
		Ee_Default2E();
		Bms26_Default();
		BatType_Default6();
		Bms34_Default();
		Ee_Default33();
		EpsMode_Default();
		PfTime_Default();
		QvTime_Default();
		LogicIf_Default();
		Ee_Default130A();
		CtpvScale_Default();
		PeakShave_Default();
		CtDirection_Default();
		Cmd104Value_Default();
		Ee13A0_Clear();
		CtCalib_Default();
		EnergyCalib_Default();
		ForceChargeEn_Default();
		AntiReflux_Default();
		Ee_Default13A0();
		Pcc_SaveAll();
	}
}

/* 0x1BE98 - 1 when one of the first three big-endian u16 values is above 1 */
u8 likely_Words_AnyAbove1(const u8 *p)
{
	u16 a, b, c, d;
	a = p[0]; a <<= 8; a |= p[1];
	b = p[2]; b <<= 8; b |= p[3];
	c = p[4]; c <<= 8; c |= p[5];
	d = p[6]; d <<= 8; d |= p[7];
	if (a > 1)
		return 1;
	if (b > 1)
		return 1;
	if (c > 1)
		return 1;
	return 0;
}

/* 0x1BEF0 */
u8 Bcd_IsLeapYear(u8 x)
{
	if (x & 0x10)
	{
		if ((x & 3) == 2)
			return 1;
	}
	else
	{
		if ((x & 3) == 0)
			return 1;
	}
	return 0;
}

typedef struct {
	u16 state;
} Status14d6_t;
extern Status14d6_t g_invStatus;   /* 0x100014D6 */
typedef struct {
	u8 b[6];
	struct { u8 f0 : 6; u8 autotest : 1; u8 autotestBegin1 : 1; } b6;
} Flags14b0_t;
extern Flags14b0_t g_stateFlags;   /* 0x100014B0 */
extern u8 g_autoTestDspParams[32];   /* 0x10000E08 */
extern void ILink_Exchange(void), AutoTest_RunKeys(void);   /* 0x3EDFC 0x25BF0 */
extern void DspParam30_Write(u8 *buf);

/* 0x1BF14 - start the auto test: DSP parameter 0x30 with the limits set to 0x0A00 */
int AutoTest_Start(void)
{
	u8 buf[32] = {0};
	int r;
	u8 i;
	if (g_invStatus.state == INVSTATE_CHARGE || g_invStatus.state == INVSTATE_DISCHARGE)
		return 0;
	g_stateFlags.b6.autotest = 1;
	ILink_Exchange();
	r = DspParam_Read(0x30, g_autoTestDspParams);
	if (r)
	{
		r = DspParam_Read(0x30, g_autoTestDspParams);
		if (r)
		{
			AutoTest_RunKeys();
			return -1;
		}
	}
	MemCopy16(buf, g_autoTestDspParams, 0x20);
	buf[0] = 0;
	buf[1] = 10;
	buf[4] = 0;
	buf[5] = 10;
	r = DspParam_Write(0x30, buf);
	if (r)
	{
		r = DspParam_Write(0x30, buf);
		if (r)
		{
			AutoTest_RunKeys();
			return -1;
		}
	}
	LCD_DrawText(0, 0, k_txtStartAutoTest, 0);
	for (i = 0; i < 40; i++)
	{
		OSTimeDlyHMSM(0, 0, 1, 0);
		if (g_invStatus.state == INVSTATE_CHARGE || g_invStatus.state == INVSTATE_DISCHARGE)
		{
			MemCopy16(buf, g_autoTestDspParams, 0x20);
			DspParam30_Write(buf);
			return 0;
		}
	}
	MemCopy16(buf, g_autoTestDspParams, 0x20);
	DspParam30_Write(buf);
	return -1;
}

extern const u8 k_bcdDaysInMonth[];   /* 0x5A0FE days per month (BCD), [1..12] */

/* 0x24B90 - days in a month (BCD); in this file because it keeps r2/r3 over the call */
u8 Bcd_DaysInMonth(u8 year, u8 mon)
{
	if (mon == 2)
	{
		if (Bcd_IsLeapYear(year))
			return 0x29;
		return 0x28;
	}
	return k_bcdDaysInMonth[mon];
}