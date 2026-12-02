/* Clock set over RS485 (0x1B994): frame 88 xx 50 00 00 03 ss mm hh dd MM yy crc16, as sent
 * by Sofar's service tool. The new BCD time is checked, logged as "Calictime yy-MM-dd hh:mm:ss",
 * written to the RTC and the day/month counters are rolled over if the date changed. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct
{
	u8 sec, min, hour, wday;
	u8 day, month, year, pad;
} BcdTime_t;

typedef struct {
	struct { u8 f0 : 3; u8 rtcOk : 1; u8 f4 : 4; } b0;
	struct { u8 f0 : 3; u8 dayChanged : 1; u8 f4 : 4; } b1;
	struct { u8 f0 : 3; u8 inWizard : 1; u8 f4 : 4; } b2;
} SysFlags_t;

extern u8 Modbus_CrcMismatch(const u8 *frame, u16 len);
extern u8 BcdTime_Invalid(BcdTime_t *t);
extern void EventLog_NewRecord(void);
extern void likely_EventCsv_Add(u8 *text, u16 len);
extern void MemCopy16(u8 *dst, const u8 *src, u16 len);
extern void Clock_Set(void);
extern void Energy_ClearMonth(void);   /* 0x1C444 */
extern void Energy_ClearYear(void);   /* 0x1C52C */
extern void likely_PvEnergyTotalBase_Save(void);   /* 0x5000C */
extern void EnergyTotalBBase_Save(void);   /* 0x4FEEC */
extern void EnergyTotalCBase_Save(void);   /* 0x4FF7C */
extern void EnergyDate_SetToday(void);   /* 0x1C594 */
extern void ILink_Exchange(void);   /* 0x3EDFC */
extern void Energy_ClearToday(void);   /* 0x1C5BC */
extern void LastDateStamp_SetNow(void);   /* 0x4F958 */
extern void EventLog_StampWrite(void);

extern u8 g_clockBcd[7];     /* 0x2007C0A6 BCD clock: sec min hour wday day month year */
extern u8 g_runClock[];
extern u8 likely_g_lastDateStamp[7];   /* 0x2007C0B4 */
extern SysFlags_t g_sysFlags;
extern u32 likely_g_pvEnergyTotal, likely_g_pvEnergyTotalBase, g_energyTotalB, g_energyTotalBBase, g_energyTotalC, g_energyTotalCBase;   /* 0x2007C114 0x2007C138 0x2007C11C 0x2007C13C 0x2007C124 0x2007C140 */

/* 0x1BB24 - "Calictime yy-MM-dd hh:mm:ss" (26 characters, not terminated) */
void FormatCalibTimeText(u8 *buf, BcdTime_t t)
{
	u8 n = 0;

	buf[n++] = 'C';
	buf[n++] = 'a';
	buf[n++] = 'l';
	buf[n++] = 'i';
	buf[n++] = 'c';
	buf[n++] = 't';
	buf[n++] = 'i';
	buf[n++] = 'm';
	buf[n++] = 'e';
	buf[n++] = '0' + (t.year >> 4);
	buf[n++] = (t.year & 0xF) + '0';
	buf[n++] = '-';
	buf[n++] = '0' + (t.month >> 4);
	buf[n++] = (t.month & 0xF) + '0';
	buf[n++] = '-';
	buf[n++] = '0' + (t.day >> 4);
	buf[n++] = (t.day & 0xF) + '0';
	buf[n++] = ' ';
	buf[n++] = '0' + (t.hour >> 4);
	buf[n++] = (t.hour & 0xF) + '0';
	buf[n++] = ':';
	buf[n++] = '0' + (t.min >> 4);
	buf[n++] = (t.min & 0xF) + '0';
	buf[n++] = ':';
	buf[n++] = '0' + (t.sec >> 4);
	buf[n++] = (t.sec & 0xF) + '0';
}

/* 0x1B994 */
u8 Modbus_Fn02_Handler(const u8 *rx)
{
	BcdTime_t t = {0};
	u8 buf[32];
	u8 r;

	if (Modbus_CrcMismatch(rx, 12))
		return 0;
	if (rx[0] != MODBUS_ADDR_SOFAR)
		return 0;
	if (rx[2] != 0x50 || rx[3] != 0)
		return 0;
	if (rx[4] != 0)
		return 0;
	if (rx[5] != 3)
		return 0;
	t.sec = rx[6];
	t.min = rx[7];
	t.hour = rx[8];
	t.day = rx[9];
	t.month = rx[10];
	t.year = rx[11];
	if (BcdTime_Invalid(&t))
		return 0;
	EventLog_NewRecord();
	FormatCalibTimeText(buf, t);
	likely_EventCsv_Add(buf, 26);
	MemCopy16(g_clockBcd, rx + 6, 3);
	MemCopy16(&g_clockBcd[4], rx + 9, 3);
	Clock_Set();
	if (g_runClock[0] != g_clockBcd[5])
		Energy_ClearMonth();
	if (likely_g_lastDateStamp[6] != g_clockBcd[6])
		Energy_ClearYear();
	if (g_runClock[0] != g_clockBcd[5] || g_runClock[1] != g_clockBcd[4]) {
		if (g_runClock[1] == g_clockBcd[4])
			g_sysFlags.b1.dayChanged = 1;
		likely_g_pvEnergyTotalBase = likely_g_pvEnergyTotal;
		likely_PvEnergyTotalBase_Save();
		g_energyTotalBBase = g_energyTotalB;
		EnergyTotalBBase_Save();
		g_energyTotalCBase = g_energyTotalC;
		EnergyTotalCBase_Save();
		EnergyDate_SetToday();
		ILink_Exchange();
		Energy_ClearToday();
	}
	if (g_sysFlags.b0.rtcOk) {
		if (likely_g_lastDateStamp[4] != g_clockBcd[4] || likely_g_lastDateStamp[5] != g_clockBcd[5]
		    || likely_g_lastDateStamp[6] != g_clockBcd[6])
			LastDateStamp_SetNow();
	}
	EventLog_StampWrite();
	r = 0;
	return r;
}

typedef struct { u8 b[7]; } Clock7_t;
typedef struct { u32 total; u32 v[7]; u32 date; u32 sum; } EnergyBlk_t;
extern Clock7_t g_clockSaved;
extern struct { u32 a[10]; EnergyBlk_t b1, b2, b3; } g_energyStats;
extern volatile u8 g_menuSel;
extern u8 Bcd_DayOfWeek(u8 year, u8 month, u8 day);
extern void MemFill(void *p, u8 v, u16 n);
extern void DateEdit_Draw(void), Msg_SetDisabled(void), Msg_SetOk(void), EnergyStats_StampAll(void);
extern void likely_SetupWizard_Next(void);

/* 0x2CD48 - OK in the date/time editor: next digit, after the last one check and set the clock
 * (logged like the RS485 clock set), clear the energy blocks of a changed year / month and roll
 * the counters over; inside the setup wizard go to the next step */
void DateEdit_Ok(void)
{
	u8 txt[32];
	u8 old[8];
	BcdTime_t t;

	if (g_menuSel != 11) {
		g_menuSel++;
		DateEdit_Draw();
	} else {
		g_clockSaved.b[3] = Bcd_DayOfWeek(g_clockSaved.b[6], g_clockSaved.b[5], g_clockSaved.b[4]);
		if (BcdTime_Invalid((BcdTime_t *)&g_clockSaved)) {
			Msg_SetDisabled();
		} else {
			g_menuSel = 0;
			MemCopy16(old, g_clockBcd, 7);
			*(Clock7_t *)&t = g_clockSaved;
			FormatCalibTimeText(txt, t);
			likely_EventCsv_Add(txt, 26);
			EventLog_NewRecord();
			MemCopy16(g_clockBcd, g_clockSaved.b, 7);
			Clock_Set();
			if (old[6] != g_clockBcd[6]) {
				MemFill(&g_energyStats.b3, 0, 32);
				MemFill(&g_energyStats.b2, 0, 32);
			}
			if (old[5] != g_clockBcd[5])
				MemFill(&g_energyStats.b2, 0, 32);
			EnergyStats_StampAll();
			if (g_runClock[0] != g_clockBcd[5])
				Energy_ClearMonth();
			if (likely_g_lastDateStamp[6] != g_clockBcd[6])
				Energy_ClearYear();
			if (g_runClock[0] != g_clockBcd[5] || g_runClock[1] != g_clockBcd[4]) {
				if (g_runClock[1] == g_clockBcd[4])
					g_sysFlags.b1.dayChanged = 1;
				likely_g_pvEnergyTotalBase = likely_g_pvEnergyTotal;
				likely_PvEnergyTotalBase_Save();
				g_energyTotalBBase = g_energyTotalB;
				EnergyTotalBBase_Save();
				g_energyTotalCBase = g_energyTotalC;
				EnergyTotalCBase_Save();
				EnergyDate_SetToday();
				ILink_Exchange();
				Energy_ClearToday();
			}
			if (g_sysFlags.b0.rtcOk) {
				if (likely_g_lastDateStamp[4] != g_clockBcd[4] || likely_g_lastDateStamp[5] != g_clockBcd[5]
				    || likely_g_lastDateStamp[6] != g_clockBcd[6])
					LastDateStamp_SetNow();
			}
			EventLog_StampWrite();
			if (g_sysFlags.b2.inWizard)
				likely_SetupWizard_Next();
			else
				Msg_SetOk();
		}
	}
}
