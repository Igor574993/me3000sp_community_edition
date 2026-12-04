/* Application functions 0x1C420..0x1C67F: resets of counters / records and their EEPROM copies
 * (called from the factory-default list EeSig_WriteDefaults and Energy_ClearAll). */
#include <stdint.h>
#include <string.h>   /* memset (armcc: implicit declaration, as in the original) */
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/os.h"
#include "me3k/modbus.h"
#include "LPC17xx.h"

/* 0x1C420 */
void ClrProdLog_Clear(void)
{
	memset(&g_clrProdLog, 0, 11);
	Eeprom_Fill(0x107D, 0x41, 0);
	ClrProdLog_Save();
}

/* 0x1C444 */
void Energy_ClearMonth(void)
{
	uint8_t buf[0x40] = {0};
	uint8_t i;
	for (i = 0; i < 31; i++)
		g_energyDaily[i] = 0;
	likely_g_pvEnergyMonthBase = 0;
	Eeprom_Write(buf, 0xD0, 0x3E);
	Eeprom_Write(buf, 0xD0 + 0x4000, 0x3E);
}

void likely_PvEnergyTotal_Clear(void)
{
	likely_g_pvEnergyTotal = 0;
	likely_PvEnergyTotal_Save();
}

void likely_PvEnergyTotalBase_Clear(void)
{
	likely_g_pvEnergyTotalBase = 0;
	likely_PvEnergyTotalBase_Save();
}

void maybe_PvEnergyTodaySaved_Clear(void)
{
	maybe_g_pvEnergyTodaySaved = 0;
	Eeprom_Fill(0x197, 4, 0);
	Eeprom_Fill(0x197 + 0x4000, 4, 0);
}

/* 0x1C4DC - load the record at EEPROM 0x107D; reset it when invalid */
void ClrProdLog_Load(void)
{
	uint16_t a;
	Eeprom_Read(&g_clrProdLog, 0x107D, 5);
	a = ClrProdLog_Addr(0x1082);
	Eeprom_Read((uint8_t *)&g_clrProdLog + 5, a, 6);
	if (g_clrProdLog.head >= 10)
		ClrProdLog_Clear();
	else if (ByteSum_Plus1(&g_clrProdLog.head, 10) != g_clrProdLog.sum)
		ClrProdLog_Clear();
}

/* 0x1C52C */
void Energy_ClearYear(void)
{
	uint8_t buf[0x30] = {0};
	unsigned int i;
	for (i = 0; i < 12; i++)
		g_energyMonthly[i] = 0;
	likely_g_pvEnergyMonthBase = 0;
	likely_g_pvEnergyYearBase = 0;
	Eeprom_Write(buf, 0x10E, 0x30);
	Eeprom_Write(buf, 0x10E + 0x4000, 0x30);
}

/* 0x1C57C */
void ChargeTime_Clear(void)
{
	g_chargeTime.sec = 0;
	g_chargeTime.min = 0;
	g_chargeTime.hours = 0;
	ChargeTime_Save();
}

/* 0x1C594 */
void EnergyDate_SetToday(void)
{
	g_runClock.b[4] = 0;
	g_runClock.b[3] = 0;
	g_runClock.b[2] = 0;
	g_runClock.b[1] = g_clockBcd.day;
	g_runClock.b[0] = g_clockBcd.month;
	RunClock_Save();
}

/* 0x1C5BC */
void Energy_ClearToday(void)
{
	uint8_t buf[0x30] = {0};
	uint8_t i;
	for (i = 0; i < 24; i++)
		g_energyHourly[i] = 0;
	g_invStatus.pvToday = 0;
	likely_g_pvEnergyHoursSum = 0;
	maybe_PvEnergyTodaySaved_Clear();
	Eeprom_Write(buf, 0xA0, 0x30);
	Eeprom_Write(buf, 0xA0 + 0x4000, 0x30);
}

/* 0x1C610 */
void Energy_ClearYears(void)
{
	uint8_t buf[0x51] = {0};
	unsigned int i;
	for (i = 0; i < 20; i++)
		g_energyYearly[i] = 0;
	g_yearRecIdx = 0;
	Eeprom_Write(buf, 0x13E, 0x51);
	Eeprom_Write(buf, 0x13E + 0x4000, 0x51);
}

/* 0x1C658 */
void RunCounters_ClearAll(void)
{
	EnergyDate_SetToday();
	ChargeTime_Clear();
	RunTime_Clear();
	LastDateStamp_Default();
}

/* 0x1C66C */
void CountryUnlock_Clear(void)
{
	g_countryUnlockMin = 0;
	CountryUnlock_Save();
}

/* 0x230E0 */
void ClrEventsLog_Clear(void)
{
	memset(&g_clrEventsLog, 0, 11);
	g_clrEventsLog.head = 0;
	Eeprom_Fill(0x10BE, 0x41, 0);
	ClrEventsLog_Save();
}

/* 0x2310C - load the record at EEPROM 0x10BE; reset it when invalid */
void ClrEventsLog_Load(void)
{
	uint16_t a;
	Eeprom_Read(&g_clrEventsLog, 0x10BE, 5);
	a = ClrEventsLog_Addr(0x10C3);
	Eeprom_Read((uint8_t *)&g_clrEventsLog + 5, a, 6);
	if (g_clrEventsLog.head >= 10)
		ClrEventsLog_Clear();
	else if (ByteSum_Plus1(&g_clrEventsLog.head, 10) != g_clrEventsLog.sum)
		ClrEventsLog_Clear();
}

/* 0x2315C - clear the event records (RAM and EEPROM 0x650..) */
void EventRec_Clear(void)
{
	g_dspTripFlags[0] = 0;
	g_dspTripFlags[1] = 0;
	g_dspTripFlags[2] = 0;
	g_dspTripFlags[3] = 0;
	g_dspTripFlags[4] = 0;
	g_alertsLogged = 0;
	g_armFaultsLogged = 0;
	g_bmsAlarmMask[0] = 0;
	g_bmsAlarmMask[1] = 0;
	g_bmsAlarmMask[2] = 0;
	g_bmsAlarmMask[3] = 0;
	g_bmsAlarmMask[4] = 0;
	g_eventRingHead = 0;
	MemFill(g_eventRecs, 0xFF, 800);
	Eeprom_Write(&g_eventRingHead, 0x650, 1);
	Eeprom_Write(&g_eventRingHead, 0x650 + 0x4000, 1);
	Eeprom_Fill(0x651, 1000, 0xFF);
	Eeprom_Fill(0x651 + 0x4000, 1000, 0xFF);
}

/* 0x231E0 - load the event records (100 x 8 bytes, 10-byte EEPROM slots) */
void EventRec_Load(void)
{
	uint8_t buf[10];
	uint8_t i;
	uint32_t p;
	g_dspTripFlags[0] = 0;
	g_dspTripFlags[1] = 0;
	g_dspTripFlags[2] = 0;
	g_dspTripFlags[3] = 0;
	g_dspTripFlags[4] = 0;
	g_alertsLogged = 0;
	g_armFaultsLogged = 0;
	g_bmsAlarmMask[0] = 0;
	g_bmsAlarmMask[1] = 0;
	g_bmsAlarmMask[2] = 0;
	g_bmsAlarmMask[3] = 0;
	g_bmsAlarmMask[4] = 0;
	g_invStatus.fault1.w = 0;
	g_invStatus.fault2 = 0;
	g_invStatus.fault3 = 0;
	g_invStatus.fault4 = 0;
	g_invStatus.fault5 = 0;
	g_invStatus.alerts.w = 0;
	g_invStatus.armFaults.w = 0;
	g_bms.alarms.w = 0;
	Eeprom_Read(&g_eventRingHead, 0x650, 1);
	if (g_eventRingHead >= 100)
	{
		Eeprom_Read(&g_eventRingHead, 0x650 + 0x4000, 1);
		if (g_eventRingHead >= 100)
			EventRec_Clear();
	}
	for (i = 0; i < 100; i++)
	{
		p = (uint32_t)EventRec_Addr(0x651 + i * 10);
		Eeprom_Read(buf, p, 10);
		p = (uint32_t)(EventRec_Offset(i) + g_eventRecs);
		MemCopy16((uint8_t *)p, buf, 8);
	}
}

/* 0x3A480 - checksum and save the first byte of the record */
void ClrProdLog_Save(void)
{
	g_clrProdLog.sum = ByteSum_Plus1(&g_clrProdLog.head, 10);
	Eeprom_Write(&g_clrProdLog.sum, 0x107D, 1);
}

/* 0x49A1C - count an event: BCD counter +1, ring index, time stamp, save */
void ClrProdLog_Add(void)
{
	uint16_t a;
	Bcd_IncN(&g_clrProdLog.b[0], 3);
	if (g_clrProdLog.head)
		g_clrProdLog.head--;
	else
		g_clrProdLog.head = 9;
	Eeprom_Write(&g_clrProdLog.head, 0x107E, 4);
	BcdTime_CopyNoWday(&g_clrProdLog.b[3]);
	a = ClrProdLog_Addr(0x1082);
	Eeprom_Write(&g_clrProdLog.b[3], a, 6);
	ClrProdLog_Save();
}

/* 0x3A4A4: clone of ClrProdLog_Save (tools/clonegen.py) */
void ClrEventsLog_Save(void)
{
	g_clrEventsLog.sum = ByteSum_Plus1(&g_clrEventsLog.head, 10);
	Eeprom_Write(&g_clrEventsLog.sum, 0x10be, 1);
}

/* 0x49C8C: clone of ClrProdLog_Add (tools/clonegen.py) */
void ClrEventsLog_Add(void)
{
	uint16_t a;
	Bcd_IncN(&g_clrEventsLog.b[0], 3);
	if (g_clrEventsLog.head)
		g_clrEventsLog.head--;
	else
		g_clrEventsLog.head = 9;
	Eeprom_Write(&g_clrEventsLog.head, 0x10bf, 4);
	BcdTime_CopyNoWday(&g_clrEventsLog.b[3]);
	a = ClrEventsLog_Addr(0x10c3);
	Eeprom_Write(&g_clrEventsLog.b[3], a, 6);
	ClrEventsLog_Save();
}


/* 0x23324 - log a new event record when any fault/alarm word changed since the last one */
/* NO BIN MATCH, SAME EFFECT (EventLog_CheckChange): same size; operand load order in the compare chain differs (same comparisons) */
void EventLog_CheckChange(void)
{
	uint8_t err;
	OSMutexPend(g_mtx3, 0, &err);
	if (g_stateFlags.b4.eventPage) {
		LPC_GPIO2->FIOCLR = 8;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
		FaultOut_Update(1);
	} else if (g_dspFlagsFA.epsOut) {
		FaultOut_Update(0);
	} else {
		FaultOut_Update(1);
	}
	if (g_dspParam39Logged != g_dspParam39.w) {
		if (g_dspParam39.b[0] & 0x80)
			g_armFaultsLogged &= 0xFF5F;
		else
			g_armFaultsLogged |= 0xA0;
		g_dspParam39Logged = g_dspParam39.w;
	}
	if (g_dspTripFlags[0] != g_invStatus.fault1.w || g_dspTripFlags[1] != g_invStatus.fault2
		|| g_dspTripFlags[2] != g_invStatus.fault3 || g_dspTripFlags[3] != g_invStatus.fault4
		|| g_dspTripFlags[4] != g_invStatus.fault5 || g_alertsLogged != g_invStatus.alerts.w
		|| g_armFaultsLogged != g_invStatus.armFaults.w || g_bmsAlarmMask[0] != g_bms.alarms.w
		|| g_bmsAlarmMask[1] != g_mbInfoRegs[0x23E - 0x200] || g_bmsAlarmMask[2] != g_mbInfoRegs[0x23F - 0x200]
		|| g_bmsAlarmMask[3] != g_mbInfoRegs[0x240 - 0x200] || g_bmsAlarmMask[4] != g_mbInfoRegs[0x241 - 0x200]) {
		if (Event_ScanAll()) {
			g_dspTripFlags[0] = g_invStatus.fault1.w;
			g_dspTripFlags[1] = g_invStatus.fault2;
			g_dspTripFlags[2] = g_invStatus.fault3;
			g_dspTripFlags[3] = g_invStatus.fault4;
			g_dspTripFlags[4] = g_invStatus.fault5;
			g_alertsLogged = g_invStatus.alerts.w;
			g_armFaultsLogged = g_invStatus.armFaults.w;
			g_bmsAlarmMask[0] = g_bms.alarms.w;
			g_bmsAlarmMask[1] = g_mbInfoRegs[0x23E - 0x200];
			g_bmsAlarmMask[2] = g_mbInfoRegs[0x23F - 0x200];
			g_bmsAlarmMask[3] = g_mbInfoRegs[0x240 - 0x200];
			g_bmsAlarmMask[4] = g_mbInfoRegs[0x241 - 0x200];
		}
		if (g_stateFlags.b4.eventPage)
			g_sysFlags.b2.redraw = 1;
	}
	OSMutexPost(g_mtx3);
}
