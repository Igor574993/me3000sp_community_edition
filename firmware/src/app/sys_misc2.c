/* SD log flush, factory block, FatFs time stamp and TIMER1 setup. */
#include <stdint.h>
#include <time.h>
#include "lpc17xx_timer.h"
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/sys_flags.h"
#include "me3k/fs.h"
#include "me3k/os.h"

/* 0x496AC - a log record is pending (g_sysFlags.b1.logPending): write it (EventCsv_Snapshot); on
 * failure set g_sysFlags.b1.logFailed, else clear both flags and CsvLine_Clear */
void LogPending_Flush(void)
{
	if (g_sysFlags.b1.logPending) {
		if (EventCsv_Snapshot()) {
			OS_ENTER_CRITICAL();
			SYSF_B1_SET(SYSF_B1_LOG_FAILED, 1);   /* CE_MODIFIED: locked */
			OS_EXIT_CRITICAL();
		} else {
			OS_ENTER_CRITICAL();
			SysFlags_Write(1, SYSF_B1_LOG_PENDING | SYSF_B1_LOG_FAILED, 0);   /* CE_MODIFIED: locked, both in one */
			OS_EXIT_CRITICAL();
			CsvLine_Clear();
		}
	}
}

/* 0x427F8 - default for the FC 0x38 block: length 2, data 0C 38, rest 0; saved at 0xB00 */
void Fc38Block_Default(void)
{
	g_watchedEventCount = 2;
	g_watchedEventCodes[0] = EVENT_HW_BAT_OCP;
	g_watchedEventCodes[1] = 0x38;
	MemFill(&g_watchedEventCodes[2], 0, WATCHED_EVENTS_MAX - 2);
	Eeprom_Write(&g_watchedEventCount, EE_WATCHED_COUNT, 1);
	Eeprom_Write(&g_watchedEventCount, EE_WATCHED_COUNT + EE_MIRROR, 1);
	Eeprom_Write(g_watchedEventCodes, EE_WATCHED_CODES, WATCHED_EVENTS_MAX);
	Eeprom_Write(g_watchedEventCodes, EE_WATCHED_CODES + EE_MIRROR, WATCHED_EVENTS_MAX);
}

/* 0x568F4 - FatFs time stamp from the BCD clock */
uint32_t get_fattime(void)
{
	uint32_t t = 0;
	/* CE_MODIFIED (bug of the original fixed): FAT keeps seconds / 2 in bits 0..4. The original put
	 * the seconds there unhalved: from 32 s on, bit 5 set the lowest bit of the minutes, and 30 or
	 * 31 s gave 60 or 62 s, a time Windows does not show. Original: | BcdToBin2(g_clockBcd.sec) */
	t = ((uint32_t)(BcdToBin2(g_clockBcd.year) + 20) << 25)
	    | (BcdToBin2(g_clockBcd.month) << 21)
	    | (BcdToBin2(g_clockBcd.day) << 16)
	    | (BcdToBin2(g_clockBcd.hour) << 11)
	    | (BcdToBin2(g_clockBcd.min) << 5)
	    | (BcdToBin2(g_clockBcd.sec) >> 1);
	return t;
}

/* 0x57F68 - TIMER1: 1 MHz tick (prescale 24), match 0 every 10000 ticks, interrupt + reset */
void Timer1_Setup(void)
{
	TIM_TIMERCFG_Type t;
	TIM_MATCHCFG_Type m;
	t.PrescaleOption = TIM_PRESCALE_TICKVAL;
	t.PrescaleValue = 24;
	TIM_Init(LPC_TIM1, TIM_TIMER_MODE, &t);
	m.MatchChannel = 0;
	m.IntOnMatch = TRUE;
	m.ResetOnMatch = TRUE;
	m.ExtMatchOutputType = TIM_EXTMATCH_NOTHING;
	m.MatchValue = 10000;
	TIM_ConfigMatch(LPC_TIM1, &m);
	NVIC_SetPriorityEnable(TIMER1_IRQn, 17);
	TIM_Cmd(LPC_TIM1, ENABLE);
}

/* 0x57FBC - TIMER3: prescale 24000 (1 kHz), match 0 every 250 ticks, interrupt + reset */
void Timer3_Setup(void)
{
	TIM_TIMERCFG_Type t;
	TIM_MATCHCFG_Type m;
	t.PrescaleOption = TIM_PRESCALE_TICKVAL;
	t.PrescaleValue = 24000;
	TIM_Init(LPC_TIM3, TIM_TIMER_MODE, &t);
	m.MatchChannel = 0;
	m.IntOnMatch = TRUE;
	m.StopOnMatch = FALSE;
	m.ResetOnMatch = TRUE;
	m.ExtMatchOutputType = TIM_EXTMATCH_NOTHING;
	m.MatchValue = 250;
	TIM_ConfigMatch(LPC_TIM3, &m);
	NVIC_SetPriorityEnable(TIMER3_IRQn, 10);
	TIM_Cmd(LPC_TIM3, ENABLE);
}

typedef struct { uint16_t year, month, day; } Ymd_t;   /* a date as numbers */

/* 0x57B9C - date a before date b */
uint8_t Ymd_Less(Ymd_t a, Ymd_t b)
{
	if (a.year < b.year || (a.year == b.year && a.month < b.month) || (a.year == b.year && a.month == b.month && a.day < b.day))
		return 1;
	return 0;
}

/* 0x42E1C - read n bytes from the RTC chip (I2C 0xD0) from register reg on; 0 ok */
uint8_t Rtc_ReadRegs(uint8_t *dst, uint8_t reg, uint8_t n)
{
	uint8_t err;
	OSMutexPend(g_mtx0, 0, &err);   /* CE_MODIFIED: the EEPROM is on the same bus (original: no lock) */
	I2cRtc_Restart();
	if (I2cRtc_WriteByte(RTC0_I2C_WRITE) == 0 && I2cRtc_WriteByte(reg) == 0) {
		I2cRtc_Start();
		if (I2cRtc_WriteByte(RTC0_I2C_READ) == 0) {
			do {
				*dst++ = I2cRtc_ReadByte();
				if (n == 1)
					I2cRtc_Nack();
				else
					I2cRtc_Ack();
			} while (--n);
			I2cRtc_Stop();
			OSMutexPost(g_mtx0);   /* CE_MODIFIED */
			return 0;
		}
	}
	I2cRtc_Stop();
	OSMutexPost(g_mtx0);   /* CE_MODIFIED */
	return 1;
}

/* 0x57F08 - TIMER0: prescale 24000 (1 kHz), match 0 every 20 ticks, interrupt + reset */
void Timer0_Setup(void)
{
	TIM_TIMERCFG_Type t;
	TIM_MATCHCFG_Type m;
	t.PrescaleOption = TIM_PRESCALE_TICKVAL;
	t.PrescaleValue = 24000;
	TIM_Init(LPC_TIM0, TIM_TIMER_MODE, &t);
	m.MatchChannel = 0;
	m.IntOnMatch = TRUE;
	m.StopOnMatch = FALSE;
	m.ResetOnMatch = TRUE;
	m.ExtMatchOutputType = TIM_EXTMATCH_NOTHING;
	m.MatchValue = 20;
	TIM_ConfigMatch(LPC_TIM0, &m);
	NVIC_SetPriorityEnable(TIMER0_IRQn, 9);
	TIM_Cmd(LPC_TIM0, ENABLE);
}

/* 0x401D0 - load the daily values of this month up to today (EEPROM 0xD0 + 2 * day) */
void Energy_LoadDaily(void)
{
	uint8_t b[2];
	uint32_t i;
	uint8_t day;
	day = BcdToBin(g_clockBcd.day);
	if (day <= 31) {
		for (i = 0; i < day; i++) {
			if (Eeprom_Read(b, EE_ENERGY_DAILY + i * 2, 2) && Eeprom_Read(b, EE_ENERGY_DAILY + i * 2 + EE_MIRROR, 2))
				break;
			g_energyDaily[i] = (b[1] << 8) | b[0];
		}
	}
}

/* 0x3D370 - EEPROM 0x13A0 (mirror 0x53A0): three uint16_t limits 2880 / 30 / 43200 */
void ForceChargeState_Load(void)
{
	Eeprom_Read(g_forceChargeTimers, EE_FORCE_CHG_TIMERS, 6);
	if (g_forceChargeTimers[FORCECHG_IDLE] > 2880 || g_forceChargeTimers[FORCECHG_RUN] > 30 || g_forceChargeTimers[FORCECHG_NOTFULL] > FORCECHG_NOTFULL_MAX) {
		Eeprom_Read(g_forceChargeTimers, EE_FORCE_CHG_TIMERS + EE_MIRROR, 6);
		if (g_forceChargeTimers[FORCECHG_IDLE] > 2880 || g_forceChargeTimers[FORCECHG_RUN] > 30 || g_forceChargeTimers[FORCECHG_NOTFULL] > FORCECHG_NOTFULL_MAX)
			ForceChargeState_Clear();
	}
}

/* 0x491C0 - mount the SD card and open the log folder (two tries); g_sysFlags.b0.sdOk = ok */
int Sd_Mount(void)
{
	int res;
	res = f_mount(&g_sdFatFs, "0:/", 0);
	if (res)
		return res;
	res = f_opendir(&g_sdDir, g_sdRootPath);
	if (res) {
		res = f_opendir(&g_sdDir, g_sdRootPath);
		if (res) {
			SYSF_B0_SET(SYSF_B0_SD_OK, 0);   /* CE_MODIFIED: locked */
			return res;
		}
		SYSF_B0_SET(SYSF_B0_SD_OK, 1);   /* CE_MODIFIED: locked */
	}
	SYSF_B0_SET(SYSF_B0_SD_OK, 1);   /* CE_MODIFIED: locked */
	return res;
}

/* 0x57AE4 - days from date a to date b ((year, month, day) triples); 0 when b < a */
uint16_t Days_Between(Ymd_t a, Ymd_t b)
{
	uint16_t n = 0;
	if (Ymd_Less(b, a))
		return 0;
	do {
		uint8_t leap = a.year % 4 == 0 ? 1 : 0;
		do {
			if (a.year == b.year && a.month == b.month) {
				n = n + (b.day - a.day);
				return n;
			}
			n = n + (k_daysInMonth[leap][a.month] + 1 - a.day);
			a.day = 1;
			if (a.month == 12) {
				a.month = 1;
				break;
			}
			a.month++;
		} while (1);
		a.year++;
	} while (1);
}

/* 0x4B778 - the BCD clock as a time_t (mktime) */
time_t Clock_ToTimeT(void)
{
	struct tm t;
	uint8_t d[12];
	BcdClock_t c;
	time_t r;
	c = g_clockBcd;
	d[0] = c.year >> 4;
	d[1] = c.year & 0xF;
	t.tm_year = 2000 + d[0] * 10 + d[1] - 1900;
	d[2] = c.month >> 4;
	d[3] = c.month & 0xF;
	t.tm_mon = d[3] + d[2] * 10 - 1;
	d[4] = c.day >> 4;
	d[5] = c.day & 0xF;
	t.tm_mday = d[5] + d[4] * 10;
	d[6] = c.hour >> 4;
	d[7] = c.hour & 0xF;
	t.tm_hour = d[7] + d[6] * 10;
	d[8] = c.min >> 4;
	d[9] = c.min & 0xF;
	t.tm_min = d[9] + d[8] * 10;
	d[10] = c.sec >> 4;
	d[11] = c.sec & 0xF;
	t.tm_sec = d[11] + d[10] * 10;
	r = mktime(&t);
	return r;
}
