/* Real time clock (BCD in g_clockBcd: ss mm hh dow dd MM yy) save / set. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern const u8 k_defaultClock[7];        /* 0x5A324 default clock */
extern u16 g_clockMinSecEe;   /* 0x2007C09E */
extern u16 g_countryUnlockMin;   /* 0x2007C0D8 */
extern u8 g_rtcType;              /* 0x2007C187 RTC chip type: 0 or 1 */
extern struct { u8 div0 : 1; u8 div1 : 1; u8 div2 : 1; u8 f3 : 5; u8 b1[7]; u8 rtcSyncCnt; } g_stateFlags;   /* 0x100014B0 */
extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);
extern u8 Bcd_DayOfWeek(u8 yy, u8 mm, u8 dd);
extern void Rtc_SyncEvery3(void), maybe_Rtc_Init(void), Rtc_SetFromClock(void), Rtc_WriteClock(void);   /* 0x579BC 0x579AE */
extern void Rtc_ReadClock(void), Rtc_LoadClockCall(void);   /* 0x57A7A */

/* 0x4DD34 - save the clock to EEPROM (both copies) */
void Clock_SaveEeprom(void)
{
	g_clockMinSecEe = (g_clockBcd[1] << 8) | (g_clockBcd[0] & 0xFF);
	Eeprom_Write(&g_clockMinSecEe, 0x7FFC, 2);
	Eeprom_Write(g_clockBcd, 0x50, 7);
	Eeprom_Write(g_clockBcd, 0x4050, 7);
}

/* 0x4DAB8 - reset the clock to the default */
void Clock_Default(void)
{
	MemCopy16(g_clockBcd, (uint8_t *)k_defaultClock, 7);
	g_stateFlags.rtcSyncCnt = 3;
	if (g_rtcType == 0)
		Rtc_SyncEvery3();
	else if (g_rtcType == 1)
	{
		maybe_Rtc_Init();
		Rtc_SetFromClock();
	}
	Clock_SaveEeprom();
}

/* 0x4DD70 - set the clock (day of week recomputed) */
void Clock_Set(void)
{
	g_clockBcd[3] = Bcd_DayOfWeek(g_clockBcd[6], g_clockBcd[5], g_clockBcd[4]);
	if (g_rtcType == 0)
		Rtc_WriteClock();
	else if (g_rtcType == 1)
		Rtc_SetFromClock();
	g_stateFlags.div0 = 0;
	g_stateFlags.div1 = 0;
	g_stateFlags.div2 = 0;
	Clock_SaveEeprom();
}

/* 0x4DDFC - read the clock chip */
void RtcChip_Read(void)
{
	if (g_rtcType == 0)
		Rtc_ReadClock();
	else if (g_rtcType == 1)
		Rtc_LoadClockCall();
}

/* 0x4DDCC - save g_countryUnlockMin (little endian) to EEPROM 0x71 */
void CountryUnlock_Save(void)
{
	u8 b[2];
	b[0] = g_countryUnlockMin;
	b[1] = g_countryUnlockMin >> 8;
	Eeprom_Write(b, 0x71, 2);
	Eeprom_Write(b, 0x4071, 2);
}
extern int Rtc_ReadClockChecked(void), Rtc_LoadClock(void);
extern int BcdTime_Invalid(const u8 *clk);   /* nonzero = invalid clock */
extern int Eeprom_Read(void *dst, u16 addr, u16 len);

/* 0x4D9F8 - read the clock chip at start-up; fall back to the EEPROM copies, then the default */
void Clock_LoadAtStart(void)
{
	if (g_rtcType == 0)
	{
		if (Rtc_ReadClockChecked() != 0)
		{
			if (BcdTime_Invalid(g_clockBcd))
			{
				Eeprom_Read(g_clockBcd, 0x50, 7);
				if (BcdTime_Invalid(g_clockBcd))
				{
					Eeprom_Read(g_clockBcd, 0x4050, 7);
					if (BcdTime_Invalid(g_clockBcd))
						MemCopy16(g_clockBcd, (uint8_t *)k_defaultClock, 7);
				}
			}
			g_clockBcd[3] = Bcd_DayOfWeek(g_clockBcd[6], g_clockBcd[5], g_clockBcd[4]);
			g_stateFlags.rtcSyncCnt = 3;
			Rtc_SyncEvery3();
		}
	}
	else if (g_rtcType == 1)
	{
		if (Rtc_LoadClock() == 1)
		{
			Eeprom_Read(g_clockBcd, 0x50, 7);
			if (BcdTime_Invalid(g_clockBcd))
			{
				Eeprom_Read(g_clockBcd, 0x4050, 7);
				if (BcdTime_Invalid(g_clockBcd))
					MemCopy16(g_clockBcd, (uint8_t *)k_defaultClock, 7);
			}
			Rtc_SetFromClock();
		}
	}
	Clock_SaveEeprom();
}