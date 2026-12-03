/* Application functions 0x1C420..0x1C67F: resets of counters / records and their EEPROM copies
 * (called from the factory-default list EeSig_WriteDefaults and Energy_ClearAll). */
#include <stdint.h>
#ifndef __CC_ARM
#include <string.h>   /* memset (armcc: implicit declaration, as in the original) */
#endif

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern int Eeprom_Read(void *dst, uint32_t addr, u16 len);
extern void Eeprom_Fill(u16 addr, u16 len, u8 v);
extern u16 EeRec1082_Addr(u16 v);   /* 0x1B830 */
extern u8 ByteSum_Plus1(const u8 *p, u16 n);
extern void EeRec1695_Save(void);

typedef struct {
	u8 sum;
	u8 val;
	u8 b[9];
} Rec11_t;
extern Rec11_t g_eeRec107D;   /* 0x10001695 */

/* 0x1C420 */
void EeRec1695_Clear(void)
{
	memset(&g_eeRec107D, 0, 11);
	Eeprom_Fill(0x107D, 0x41, 0);
	EeRec1695_Save();
}

extern u16 likely_g_energyDaily[31];
extern u32 likely_g_pvEnergyMonthBase, likely_g_pvEnergyYearBase, likely_g_pvEnergyTotal, likely_g_pvEnergyTotalBase, maybe_g_pvEnergyTodaySaved;   /* 0x2007C130 0x2007C134 0x2007C114 0x2007C138 0x2007C144 */

/* 0x1C444 */
void Energy_ClearMonth(void)
{
	u8 buf[0x40] = {0};
	u8 i;
	for (i = 0; i < 31; i++)
		likely_g_energyDaily[i] = 0;
	likely_g_pvEnergyMonthBase = 0;
	Eeprom_Write(buf, 0xD0, 0x3E);
	Eeprom_Write(buf, 0xD0 + 0x4000, 0x3E);
}

extern void likely_PvEnergyTotal_Save(void), likely_PvEnergyTotalBase_Save(void);   /* 0x4FFC4 0x5000C */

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
void EeRec107D_Load(void)
{
	u16 a;
	Eeprom_Read(&g_eeRec107D, 0x107D, 5);
	a = EeRec1082_Addr(0x1082);
	Eeprom_Read((u8 *)&g_eeRec107D + 5, a, 6);
	if (g_eeRec107D.val >= 10)
		EeRec1695_Clear();
	else if (ByteSum_Plus1(&g_eeRec107D.val, 10) != g_eeRec107D.sum)
		EeRec1695_Clear();
}

extern u32 likely_g_energyMonthly[12];

/* 0x1C52C */
void Energy_ClearYear(void)
{
	u8 buf[0x30] = {0};
	unsigned int i;
	for (i = 0; i < 12; i++)
		likely_g_energyMonthly[i] = 0;
	likely_g_pvEnergyMonthBase = 0;
	likely_g_pvEnergyYearBase = 0;
	Eeprom_Write(buf, 0x10E, 0x30);
	Eeprom_Write(buf, 0x10E + 0x4000, 0x30);
}

typedef struct { u8 a, b; u16 pad; u32 c; } Rec8_t;
extern Rec8_t g_runTime69;   /* 0x2007C0C8 */
extern void RunTime69_Save(void), RunClock_Save(void);   /* 0x3AD58 */

/* 0x1C57C */
void RunTime69_Clear(void)
{
	g_runTime69.a = 0;
	g_runTime69.b = 0;
	g_runTime69.c = 0;
	RunTime69_Save();
}

extern u8 g_runClock[5];
extern u8 g_clockBcd[];   /* 0x2007C0A6 */

/* 0x1C594 */
void EnergyDate_SetToday(void)
{
	g_runClock[4] = 0;
	g_runClock[3] = 0;
	g_runClock[2] = 0;
	g_runClock[1] = g_clockBcd[4];
	g_runClock[0] = g_clockBcd[5];
	RunClock_Save();
}

extern u16 likely_g_energyHourly[24];
typedef struct {
	u16 state;
	u16 f2, f4, f6, f8, fa;
	u8 b0c[0x26];
	u16 f32;
	u8 b34[0x0E];
	u16 f42;
	u8 b44[2];
	u16 f46;
} Status14d6_t;
extern Status14d6_t g_invStatus;   /* 0x100014D6 */
extern u16 likely_g_pvEnergyHoursSum;   /* 0x2007C12C */

/* 0x1C5BC */
void Energy_ClearToday(void)
{
	u8 buf[0x30] = {0};
	u8 i;
	for (i = 0; i < 24; i++)
		likely_g_energyHourly[i] = 0;
	g_invStatus.f32 = 0;
	likely_g_pvEnergyHoursSum = 0;
	maybe_PvEnergyTodaySaved_Clear();
	Eeprom_Write(buf, 0xA0, 0x30);
	Eeprom_Write(buf, 0xA0 + 0x4000, 0x30);
}

extern u32 likely_g_energyYearly[20];
extern u8 g_yearRecIdx;   /* 0x2007C110 */

/* 0x1C610 */
void Energy_ClearYears(void)
{
	u8 buf[0x51] = {0};
	unsigned int i;
	for (i = 0; i < 20; i++)
		likely_g_energyYearly[i] = 0;
	g_yearRecIdx = 0;
	Eeprom_Write(buf, 0x13E, 0x51);
	Eeprom_Write(buf, 0x13E + 0x4000, 0x51);
}

extern void RunTime_Clear(void), Ee57_Default(void);   /* 0x1C408 */

/* 0x1C658 */
void RunCounters_ClearAll(void)
{
	EnergyDate_SetToday();
	RunTime69_Clear();
	RunTime_Clear();
	Ee57_Default();
}

extern u16 g_countryUnlockMin;   /* 0x2007C0D8 */
extern void CountryUnlock_Save(void);   /* 0x4DDCC */

/* 0x1C66C */
void CountryUnlock_Clear(void)
{
	g_countryUnlockMin = 0;
	CountryUnlock_Save();
}

typedef struct {
	u8 sum;
	u8 val;
	u8 b[9];
} Rec11b_t;
extern Rec11b_t g_eeRec10BE;   /* 0x100016A0 */
extern u16 EeRec10C3_Addr(u16 v);   /* 0x1B85C */
extern void EeRec10BE_Save(void);   /* 0x3A4A4 */

/* 0x230E0 */
void EeRec10BE_Clear(void)
{
	memset(&g_eeRec10BE, 0, 11);
	g_eeRec10BE.val = 0;
	Eeprom_Fill(0x10BE, 0x41, 0);
	EeRec10BE_Save();
}

/* 0x2310C - load the record at EEPROM 0x10BE; reset it when invalid */
void EeRec10BE_Load(void)
{
	u16 a;
	Eeprom_Read(&g_eeRec10BE, 0x10BE, 5);
	a = EeRec10C3_Addr(0x10C3);
	Eeprom_Read((u8 *)&g_eeRec10BE + 5, a, 6);
	if (g_eeRec10BE.val >= 10)
		EeRec10BE_Clear();
	else if (ByteSum_Plus1(&g_eeRec10BE.val, 10) != g_eeRec10BE.sum)
		EeRec10BE_Clear();
}

extern u16 g_dspTripFlags[5], g_bmsAlarmMask[5];   /* 0x100015EC 0x100014CC */
extern u16 g_eventMask168, g_eventMask16A;   /* 0x2007C168 0x2007C16A */
extern u8 g_eventRingHead;   /* 0x2007C35C */
extern u8 g_eventRecs[];   /* 0x10000FCC */
extern void MemFill(u8 *p, u8 v, u16 n);
extern int EventRec_Offset(u8 x);   /* 0x1B8B4 */
extern u16 EventRec_Addr(u16 v);   /* 0x1B888 */
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);

/* 0x2315C - clear the event records (RAM and EEPROM 0x650..) */
void EventRec_Clear(void)
{
	g_dspTripFlags[0] = 0;
	g_dspTripFlags[1] = 0;
	g_dspTripFlags[2] = 0;
	g_dspTripFlags[3] = 0;
	g_dspTripFlags[4] = 0;
	g_eventMask168 = 0;
	g_eventMask16A = 0;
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

typedef struct { u8 b[0x2A]; u16 f2a; } Bms2a_t;
extern Bms2a_t g_bms;

/* 0x231E0 - load the event records (100 x 8 bytes, 10-byte EEPROM slots) */
void EventRec_Load(void)
{
	u8 buf[10];
	u8 i;
	uint32_t p;
	g_dspTripFlags[0] = 0;
	g_dspTripFlags[1] = 0;
	g_dspTripFlags[2] = 0;
	g_dspTripFlags[3] = 0;
	g_dspTripFlags[4] = 0;
	g_eventMask168 = 0;
	g_eventMask16A = 0;
	g_bmsAlarmMask[0] = 0;
	g_bmsAlarmMask[1] = 0;
	g_bmsAlarmMask[2] = 0;
	g_bmsAlarmMask[3] = 0;
	g_bmsAlarmMask[4] = 0;
	g_invStatus.f2 = 0;
	g_invStatus.f4 = 0;
	g_invStatus.f6 = 0;
	g_invStatus.f8 = 0;
	g_invStatus.fa = 0;
	g_invStatus.f42 = 0;
	g_invStatus.f46 = 0;
	g_bms.f2a = 0;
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
		MemCopy16((u8 *)p, buf, 8);
	}
}
extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern u8 Bcd_IncN(u8 *p, u8 n);
extern void BcdTime_CopyNoWday(u8 *p);

/* 0x3A480 - checksum and save the first byte of the record */
void EeRec1695_Save(void)
{
	g_eeRec107D.sum = ByteSum_Plus1(&g_eeRec107D.val, 10);
	Eeprom_Write(&g_eeRec107D.sum, 0x107D, 1);
}

/* 0x49A1C - count an event: BCD counter +1, ring index, time stamp, save */
void EventCount_Add(void)
{
	u16 a;
	Bcd_IncN(&g_eeRec107D.b[0], 3);
	if (g_eeRec107D.val)
		g_eeRec107D.val--;
	else
		g_eeRec107D.val = 9;
	Eeprom_Write(&g_eeRec107D.val, 0x107E, 4);
	BcdTime_CopyNoWday(&g_eeRec107D.b[3]);
	a = EeRec1082_Addr(0x1082);
	Eeprom_Write(&g_eeRec107D.b[3], a, 6);
	EeRec1695_Save();
}


/* 0x3A4A4: clone of EeRec1695_Save (tools/clonegen.py) */
void EeRec10BE_Save(void)
{
	g_eeRec10BE.sum = ByteSum_Plus1(&g_eeRec10BE.val, 10);
	Eeprom_Write(&g_eeRec10BE.sum, 0x10be, 1);
}

/* 0x49C8C: clone of EventCount_Add (tools/clonegen.py) */
void EeRec10BE_Count(void)
{
	u16 a;
	Bcd_IncN(&g_eeRec10BE.b[0], 3);
	if (g_eeRec10BE.val)
		g_eeRec10BE.val--;
	else
		g_eeRec10BE.val = 9;
	Eeprom_Write(&g_eeRec10BE.val, 0x10bf, 4);
	BcdTime_CopyNoWday(&g_eeRec10BE.b[3]);
	a = EeRec10C3_Addr(0x10c3);
	Eeprom_Write(&g_eeRec10BE.b[3], a, 6);
	EeRec10BE_Save();
}

typedef struct OS_EVENT OS_EVENT;
extern OS_EVENT *g_mtx3;
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern struct { u8 b[4]; struct { u8 f0 : 2; u8 eventPage : 1; u8 f3 : 5; } b4; } g_stateFlags;   /* 0x100014B0 */
extern struct { u8 f0 : 5; u8 epsOut : 1; u8 f6 : 2; } g_dspFlagsFA;   /* 0x2007C0FA */
extern u16 g_dspParam39Logged;   /* 0x2007C35E */
extern union { u16 w; u8 b[2]; } g_dspParam39;   /* 0x2007C18C */
extern u16 g_mbInfoRegs[];
extern struct { u8 b0, b1; struct { u8 f0 : 7; u8 evt : 1; } b2; } g_sysFlags;
extern void FaultOut_Update(u8 on);
extern int likely_Event_ScanAll(void);
#define LPC_GPIO2_FIOCLR (*(volatile u32 *)0x2009C05C)

/* 0x23324 - log a new event record when any fault/alarm word changed since the last one */
/* NO BIN MATCH, SAME EFFECT (likely_EventLog_CheckChange): same size; operand load order in the compare chain differs (same comparisons) */
void likely_EventLog_CheckChange(void)
{
	u8 err;
	OSMutexPend(g_mtx3, 0, &err);
	if (g_stateFlags.b4.eventPage) {
		LPC_GPIO2_FIOCLR |= 8;
		FaultOut_Update(1);
	} else if (g_dspFlagsFA.epsOut) {
		FaultOut_Update(0);
	} else {
		FaultOut_Update(1);
	}
	if (g_dspParam39Logged != g_dspParam39.w) {
		if (g_dspParam39.b[0] & 0x80)
			g_eventMask16A &= 0xFF5F;
		else
			g_eventMask16A |= 0xA0;
		g_dspParam39Logged = g_dspParam39.w;
	}
	if (g_dspTripFlags[0] != g_invStatus.f2 || g_dspTripFlags[1] != g_invStatus.f4
		|| g_dspTripFlags[2] != g_invStatus.f6 || g_dspTripFlags[3] != g_invStatus.f8
		|| g_dspTripFlags[4] != g_invStatus.fa || g_eventMask168 != g_invStatus.f42
		|| g_eventMask16A != g_invStatus.f46 || g_bmsAlarmMask[0] != g_bms.f2a
		|| g_bmsAlarmMask[1] != g_mbInfoRegs[0x3E] || g_bmsAlarmMask[2] != g_mbInfoRegs[0x3F]
		|| g_bmsAlarmMask[3] != g_mbInfoRegs[0x40] || g_bmsAlarmMask[4] != g_mbInfoRegs[0x41]) {
		if (likely_Event_ScanAll()) {
			g_dspTripFlags[0] = g_invStatus.f2;
			g_dspTripFlags[1] = g_invStatus.f4;
			g_dspTripFlags[2] = g_invStatus.f6;
			g_dspTripFlags[3] = g_invStatus.f8;
			g_dspTripFlags[4] = g_invStatus.fa;
			g_eventMask168 = g_invStatus.f42;
			g_eventMask16A = g_invStatus.f46;
			g_bmsAlarmMask[0] = g_bms.f2a;
			g_bmsAlarmMask[1] = g_mbInfoRegs[0x3E];
			g_bmsAlarmMask[2] = g_mbInfoRegs[0x3F];
			g_bmsAlarmMask[3] = g_mbInfoRegs[0x40];
			g_bmsAlarmMask[4] = g_mbInfoRegs[0x41];
		}
		if (g_stateFlags.b4.eventPage)
			g_sysFlags.b2.evt = 1;
	}
	OSMutexPost(g_mtx3);
}
