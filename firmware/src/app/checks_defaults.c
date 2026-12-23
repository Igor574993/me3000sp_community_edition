/* Application functions 0x1BC80..0x1C00F: EEPROM signature check / factory defaults, BCD range
 * checks, work-mode check, auto test start. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/autotest.h"
#include "me3k/battery.h"
#include "me3k/ce.h"
#include "me3k/clock.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/lcd.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/system.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/os.h"

/* 0x1BC80 - count the leading valid records (first byte < 200) */
void Records_CountValid(void)
{
	uint8_t err;
	uint8_t i;
	OSMutexPend(g_mtx3, 0, &err);
	g_eventRecCount = 0;
	for (i = 0; i < EVENTREC_COUNT; i++)
	{
		if (g_eventRecs[EventRec_Offset(i)] < 200)
			g_eventRecCount++;
		else
			break;
	}
	OSMutexPost(g_mtx3);
}

/* 0x1BCFC - 1 when a byte is not valid BCD */
uint8_t Bcd_IsInvalid(uint8_t b)
{
	if ((b & 0x0F) >= 10 || (b & 0xF0) >= 0xA0)
		return 1;
	else
		return 0;
}

/* 0x1BCD4 - 1 when any of n bytes is not valid BCD */
uint8_t Bcd_AnyInvalid(const uint8_t *p, uint16_t n)
{
	if (n == 0)
		return 0;
	do
	{
		if (Bcd_IsInvalid(*p++))
			return 1;
	} while (--n);
	return 0;   /* armcc -O0 ends here with the loop counter (0) in r0; spelled out for other compilers */
}

/* 0x1BD48 */
uint8_t WorkMode_Allowed(uint8_t mode)
{
	uint8_t r = 0;
	uint8_t i;
	if (mode == WORKMODE_AUTO)
	{
	}
	else if (mode == WORKMODE_TIME_OF_USE)
	{
		r = 1;
		for (i = 0; i < 4; i++)
		{
			if (g_touSchedule[i].enable != 0)
				r = 0;
		}
	}
	else if (mode == WORKMODE_TIMING)
	{
		if (!CE_Timing_Ok(1))   /* CE_MODIFIED: the values written over Modbus, else the saved ones (original: Timing_CheckWindows, the editor's digits) */
			r = 1;
	}
	else if (mode != WORKMODE_PASSIVE)
	{
		r = 1;
		return 1;
	}
	return r;
}

/* 0x1BE64 - 1 when the 8-byte signature at EEPROM addr is not "P0165195" */
uint8_t EeSig_Bad(uint16_t addr)
{
	MemFill(g_rtcReadBuf, 0, 8);
	Eeprom_Read(g_rtcReadBuf, addr, 8);
	if (MemCmp(g_rtcReadBuf, k_fwSignature, 8) == 0)
		return 0;
	return 1;
}

/* 0x1BD94 - no valid signature in any of the three copies: write all defaults */
void EeSig_WriteDefaults(void)
{
	if (EeSig_Bad(0) && EeSig_Bad(EE_SIGNATURE_A) && EeSig_Bad(EE_SIGNATURE_B))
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
		ClrProdLog_Clear();
		ClrEventsLog_Clear();
		SofarFc36Value_Default();
		Fc38Block_Default();
		ModbusAddr_Default();
		Rs485Cfg_Default();
		CountryCode_Default();
		Language_Default();
		SofarFc44Value_Default();
		SofarFc46Value_Default();
		SofarFc47Value_Default();
		Bms26_Default();
		BatType_Default();
		AhChoice_Default();
		WizardDone_Default();
		EpsMode_Default();
		PfTime_Default();
		QvTime_Default();
		LogicIf_Default();
		DailyRestartDone_Default();
		CtpvScale_Default();
		PeakShave_Default();
		CtDirection_Default();
		Cmd104Value_Default();
		ForceChargeState_Clear();
		CtCalib_Default();
		EnergyCalib_Default();
		ForceChargeEn_Default();
		AntiReflux_Default();
		ForceChargeDue_Default();
		Pcc_SaveAll();
	}
}

/* 0x1BE98 - 1 when one of the first three big-endian uint16_t values is above 1 */
uint8_t Words_AnyAbove1(const uint8_t *p)
{
	uint16_t a, b, c, d;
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
uint8_t Bcd_IsLeapYear(uint8_t x)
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

/* 0x1BF14 - start the auto test: DSP parameter 0x30 with the limits set to 0x0A00 */
int AutoTest_Start(void)
{
	uint8_t buf[32] = {0};
	int r;
	uint8_t i;
	if (g_invStatus.state == INVSTATE_CHARGE || g_invStatus.state == INVSTATE_DISCHARGE)
		return 0;
	SF_SET(b6, autotest, 1);   /* CE_MODIFIED: SF_SET */
	ILink_Exchange();
	r = DspParam_Read(DSPPARAM_START, g_autoTestDspParams);
	if (r)
	{
		r = DspParam_Read(DSPPARAM_START, g_autoTestDspParams);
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
	r = DspParam_Write(DSPPARAM_START, buf);
	if (r)
	{
		r = DspParam_Write(DSPPARAM_START, buf);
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

/* 0x24B90 - days in a month (BCD); in this file because it keeps r2/r3 over the call */
uint8_t Bcd_DaysInMonth(uint8_t year, uint8_t mon)
{
	if (mon == 2)
	{
		if (Bcd_IsLeapYear(year))
			return 0x29;
		return 0x28;
	}
	return k_bcdDaysInMonth[mon];
}