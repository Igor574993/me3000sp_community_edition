/* Real time clock (BCD in g_clockBcd: ss mm hh dow dd MM yy) save / set. */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/events.h"
#include "me3k/state_flags.h"

/* 0x4DD34 - save the clock to EEPROM (both copies) */
void Clock_SaveEeprom(void)
{
	g_clockMinSecEe = (g_clockBcd.min << 8) | (g_clockBcd.sec & 0xFF);
	Eeprom_Write(&g_clockMinSecEe, EE_MIN_SEC, 2);
	Eeprom_Write(g_clockBcd.b, EE_CLOCK, 7);
	Eeprom_Write(g_clockBcd.b, EE_CLOCK + EE_MIRROR, 7);
}

/* 0x4DAB8 - reset the clock to the default */
void Clock_Default(void)
{
	MemCopy16(g_clockBcd.b, (uint8_t *)k_defaultClock, 7);
	g_stateFlags.rtcSyncCnt = 3;
	if (g_rtcType == RTCTYPE_DS1307)
		Rtc_SyncEvery3();
	else if (g_rtcType == RTCTYPE_PCF8563)
	{
		Rtc1_Init();
		Rtc_SetFromClock();
	}
	Clock_SaveEeprom();
}

/* 0x4DD70 - set the clock (day of week recomputed) */
void Clock_Set(void)
{
	g_clockBcd.wday = Bcd_DayOfWeek(g_clockBcd.year, g_clockBcd.month, g_clockBcd.day);
	if (g_rtcType == RTCTYPE_DS1307)
		Rtc_WriteClock();
	else if (g_rtcType == RTCTYPE_PCF8563)
		Rtc_SetFromClock();
	SF_SET(b0, div0, 0);   /* CE_MODIFIED: SF_SET */
	SF_SET(b0, div1, 0);   /* CE_MODIFIED: SF_SET */
	SF_SET(b0, div2, 0);   /* CE_MODIFIED: SF_SET */
	Clock_SaveEeprom();
}

/* 0x4DDFC - read the clock chip */
void RtcChip_Read(void)
{
	if (g_rtcType == RTCTYPE_DS1307)
		Rtc_ReadClock();
	else if (g_rtcType == RTCTYPE_PCF8563)
		Rtc_LoadClockCall();
}

/* 0x4DDCC - save g_countryUnlockMin (little endian) to EEPROM 0x71 */
void CountryUnlock_Save(void)
{
	uint8_t b[2];
	b[0] = g_countryUnlockMin;
	b[1] = g_countryUnlockMin >> 8;
	Eeprom_Write(b, EE_COUNTRY_UNLOCK, 2);
	Eeprom_Write(b, EE_COUNTRY_UNLOCK + EE_MIRROR, 2);
}

/* 0x4D9F8 - read the clock chip at start-up; fall back to the EEPROM copies, then the default */
void Clock_LoadAtStart(void)
{
	if (g_rtcType == RTCTYPE_DS1307)
	{
		if (Rtc_ReadClockChecked() != 0)
		{
			if (BcdTime_Invalid(g_clockBcd.b))
			{
				Eeprom_Read(g_clockBcd.b, EE_CLOCK, 7);
				if (BcdTime_Invalid(g_clockBcd.b))
				{
					Eeprom_Read(g_clockBcd.b, EE_CLOCK + EE_MIRROR, 7);
					if (BcdTime_Invalid(g_clockBcd.b))
						MemCopy16(g_clockBcd.b, (uint8_t *)k_defaultClock, 7);
				}
			}
			g_clockBcd.wday = Bcd_DayOfWeek(g_clockBcd.year, g_clockBcd.month, g_clockBcd.day);
			g_stateFlags.rtcSyncCnt = 3;
			Rtc_SyncEvery3();
		}
	}
	else if (g_rtcType == RTCTYPE_PCF8563)
	{
		if (Rtc_LoadClock() == 1)
		{
			Eeprom_Read(g_clockBcd.b, EE_CLOCK, 7);
			if (BcdTime_Invalid(g_clockBcd.b))
			{
				Eeprom_Read(g_clockBcd.b, EE_CLOCK + EE_MIRROR, 7);
				if (BcdTime_Invalid(g_clockBcd.b))
					MemCopy16(g_clockBcd.b, (uint8_t *)k_defaultClock, 7);
			}
			Rtc_SetFromClock();
		}
	}
	Clock_SaveEeprom();
}