/* EEPROM loaders, a buffered file read and the 4-minute idle jump to the bootloader. */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u8 b[0x228]; } FIL_t;
extern int f_read(FIL_t *fp, void *buf, u32 btr, u32 *br);
extern u8 Eeprom_Read(void *dst, u16 addr, u16 len);
extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern void MemCopy16(u8 *dst, const u8 *src, u16 len);

/* 0x3E4E8 - read n bytes (FatFs may return them in pieces); 1 on error */
u8 File_ReadAll(FIL_t *fp, u8 *buf, u16 n)
{
	u32 br = 0;
	int res;
	u16 left;
	left = n;
	while (left != 0) {
		res = f_read(fp, buf, left, &br);
		if (res)
			return 1;
#ifndef __CC_ARM
		/* Bug of the original, fixed in the Community Edition: at the end of the file f_read
		 * reports success with 0 bytes and this loop never ended (a cut-off update file hung
		 * the controller). Now it is an error like any other. */
		if (br == 0)
			return 1;
#endif
		left = left - br;
	}
	return 0;
}

extern u8 g_sofarFc36Value;   /* 0x2007C0A3 */
extern void SofarFc36Value_Default(void);   /* 0x42850 */

/* 0x40C6C - EEPROM 0x27 (mirror 0x4027): values 3.. other than 0xAA -> SofarFc36Value_Default */
void Ee27_Load(void)
{
	Eeprom_Read(&g_sofarFc36Value, 0x27, 1);
	if (g_sofarFc36Value > 2 && g_sofarFc36Value != 0xAA) {
		Eeprom_Read(&g_sofarFc36Value, 0x4027, 1);
		if (g_sofarFc36Value > 2)
			SofarFc36Value_Default();
	}
}

extern u8 g_userPassword[4];
extern const u8 k_defaultUserPassword[];   /* 0x62213 */
extern u8 likely_Rec_CheckBad(u8 *p);
extern void UserPassword_Save(void);   /* 0x4FA44 */

/* 0x3A598 - user password, EEPROM 0x23 (mirror 0x4023), default k_defaultUserPassword */
void UserPassword_Load(void)
{
	Eeprom_Read(g_userPassword, 0x23, 4);
	if (likely_Rec_CheckBad(g_userPassword)) {
		Eeprom_Read(g_userPassword, 0x4023, 4);
		if (likely_Rec_CheckBad(g_userPassword)) {
			MemCopy16(g_userPassword, k_defaultUserPassword, 4);
			UserPassword_Save();
		}
	}
}

extern u8 g_productSN[14], g_oemTrina;
extern void ProductSN_Default(void);   /* 0x4B0EC */

/* 0x40D40 - product serial number, EEPROM 0x08 (mirror 0x4008); 'T...' = Trina OEM variant */
void ProductSN_Load(void)
{
	if (Eeprom_Read(g_productSN, 8, 14)) {
		if (Eeprom_Read(g_productSN, 0x4008, 14))
			ProductSN_Default();
	}
	if (g_productSN[0] == 'T')
		g_oemTrina = 1;
	else
		g_oemTrina = 0;
}

extern u8 g_runClock[4];
extern struct { u8 b[0x848]; u8 state; } g_batUpgState;   /* 0x10005474 */

/* 0x3ADD4 - save the run clock, EEPROM 0x65 / 0x4065, big-endian */
void RunClock_Save(void)
{
	u8 b[4];
	b[0] = g_runClock[3];
	b[1] = g_runClock[2];
	b[2] = g_runClock[1];
	b[3] = g_runClock[0];
	Eeprom_Write(b, 0x65, 4);
	Eeprom_Write(b, 0x4065, 4);
}

/* g_stateFlags (0x100014B0): the members this file uses. Each file declares only the bytes it
 * needs; the same members have the same names in all of them (map: docs/state_flags.md).
 *  countryUnlock  +4 bit 4  "Function To Set Country" is unlocked: set by Menu_CountryUnlock
 *                           (24 h) and CountryUnlock_Load (minutes left in EEPROM 0x71), cleared
 *                           by Task09_MinuteJobs when the minutes run out. Menu_SetCountryLocked
 *                           allows setting the country while it is set (or in the first 24 h).
 *  serviceHold    +5 bit 3  an update or a service screen runs: set by the SD card update
 *                           (ArmUpdate_Start), the battery update, the serial (XMODEM) update and
 *                           the PCC unlock password screen; cleared when they end and by
 *                           Menu_Main. While set: ILink_Exchange does not talk to the DSPs, the
 *                           daily restart and the link watchdog are held, and the password screen
 *                           accepts only the factory passwords (levels 2 and 3).
 *  rtcSyncCnt     +8        calls of Rtc_SyncEvery3 since the clock chip was last written; it
 *                           writes the chip on every third call. 0 after a good read of the chip,
 *                           3 (= write at the next call) after a failed read or a new clock.
 *  linkIdle       +0x16     quarter seconds since the last frame to the DSPs (Uart1_Send sets it
 *                           to 0); LinkWatchdog_Check restarts at 241 (60 s). */
extern struct {
	u8 b[4];
	struct { u8 f0 : 4; u8 countryUnlock : 1; u8 f5 : 3; } b4;
	struct { u8 f0 : 3; u8 serviceHold : 1; u8 f4 : 4; } b5;
	u8 b6[2];
	u8 rtcSyncCnt;          /* +0x08 */
	u8 b9[0x0D];
	u16 linkIdle;           /* +0x16 */
} g_stateFlags;   /* 0x100014B0 */
extern struct { u8 b[2]; struct { u8 f0 : 3; u8 f3 : 1; u8 f4 : 4; } b2; } g_sysFlags;
extern void JumpToImage(const u32 *vectors);

/* 0x42AC4 - Sofar's link watchdog. Called by TIMER3_IRQHandler -> Timer3_Jobs every 0.25 s;
 * Uart1_Send (every frame to the DSPs, normally once a second from Task09) sets the counter
 * linkIdle back to 0. After 241 calls (60 s) without a frame it jumps to the boot loader, which
 * starts the firmware again; nothing is saved. Held off while serviceHold is set (an update or a
 * service screen: ILink_Exchange sends nothing then). It also catches a Task09 that hangs,
 * which the daily restart of the Community Edition relies on as the last net
 * (CE_DailyRestart_Tick, gcc/port/ce_menu.c). */
void LinkWatchdog_Check(void)
{
	if (g_stateFlags.b5.serviceHold)
		return;
	g_stateFlags.linkIdle++;
	if (g_stateFlags.linkIdle > 240) {
		g_stateFlags.linkIdle = 0;
		g_sysFlags.b2.f3 = 0;
		JumpToImage(0);
	}
}

extern void SoftDelay(u16 n);

/* 0x51078 - wait (2-unit steps) until the updater state g_batUpgState+0x848 becomes 2;
 * 0 = it did, 1 = timeout */
u8 BatUpg_WaitAnswer(u32 tmo)
{
	u32 i = 0;
	u8 r = 1;
	while (1) {
		SoftDelay(2);
		i++;
		if (tmo <= i * 2) {
			r = 1;
			break;
		}
		if (g_batUpgState.state == 2) {
			r = 0;
			break;
		}
	}
	g_batUpgState.state = 0;
	return r;
}

/* 0x58AF4 - 8 hex digits of v ('0' + nibble, no A-F) into s[0..7], s[8] = 0 */
void Hex8_ToText(u32 v, char *s)
{
	int8_t i = 0;
	u32 x = v;
	char *p = s;
	__nop();
	for (; i < 9; i++)
		p[i] = 0;
	for (i = 0; i < 8; i++)
		p[7 - i] = ((x >> (i * 4)) & 0xF) + '0';
}

/* 0x403D0 - run clock, EEPROM 0x65 (mirror 0x4065), big-endian */
void RunClock_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x65, 4) && Eeprom_Read(b, 0x4065, 4))
		return;
	g_runClock[3] = b[0];
	g_runClock[2] = b[1];
	g_runClock[1] = b[2];
	g_runClock[0] = b[3];
}

/* 0x50A64 - lowest set bit of *mask (24 bits): clear it and return its number (1..24) + 24 * k;
 * 0 when none */
u16 BitMask_PopLowest(u8 k, u32 *mask)
{
	u16 n = 0;
	u32 m = 0;
	u8 i = 0;
	m = *mask;
	__nop();
	for (; i < 24; i++) {
		n++;
		if (m & 1) {
			*mask &= ~(1 << (n - 1));
			n = n + k * 24;
			return n;
		}
		m >>= 1;
	}
	return 0;
}

/* 0x593DE - CRC-16/CCITT (poly 0x1021, init 0) */
u16 Crc16Ccitt(const u8 *p, u32 n)
{
	u16 crc = 0;
	u8 i;
	while (n--) {
		crc ^= *p++ << 8;
		for (i = 0; i < 8; i++) {
			if (crc & 0x8000)
				crc = (crc << 1) ^ 0x1021;
			else
				crc = crc << 1;
		}
	}
	return crc;
}

extern void I2cRtc_Restart(void), I2cRtc_Stop(void);
extern u8 I2cRtc_WriteByte(u8 b);

/* 0x42F14 - write n bytes to the RTC chip (I2C 0xD0) from register reg on; 0 ok */
u8 Rtc_WriteRegs(u8 *src, u8 reg, u8 n)
{
	I2cRtc_Restart();
	if (I2cRtc_WriteByte(0xD0) == 0 && I2cRtc_WriteByte(reg) == 0) {
		do {
			if (I2cRtc_WriteByte(*src++))
				break;
		} while (--n);
		I2cRtc_Stop();
		return 0;
	}
	I2cRtc_Stop();
	return 1;
}

extern u16 likely_g_energyHourly[24];
extern u16 g_peakShave[2];
extern void PeakShave_Default(void);   /* 0x25350 */

/* 0x5009C - save the 24 hourly values, EEPROM 0xA0 + 2 * hour */
void likely_Energy_SaveHourly(void)
{
	u8 b[2];
	u8 i;
	for (i = 0; i < 24; i++) {
		b[0] = likely_g_energyHourly[i];
		b[1] = (unsigned)likely_g_energyHourly[i] >> 8;
		Eeprom_Write(b, 0xA0 + i * 2, 2);
		Eeprom_Write(b, 0xA0 + i * 2 + 0x4000, 2);
	}
}

/* 0x40DC4 - peak shaving thresholds, EEPROM 0x130D (mirror 0x530D), both <= 2500 */
void PeakShave_Load(void)
{
	Eeprom_Read(g_peakShave, 0x130D, 4);
	if (g_peakShave[0] > 2500 || g_peakShave[1] > 2500) {
		Eeprom_Read(g_peakShave, 0x530D, 4);
		if (g_peakShave[0] > 2500 || g_peakShave[1] > 2500)
			PeakShave_Default();
	}
}

/* 0x56B2A - 4-digit binary to BCD */
void BinToBcd16(u16 *dst, const u16 *src)
{
	union { u16 h; u32 w; } v = { 0 };
	v.h = *src;
	u8 n = 4;
	u8 sh = 0;
	union { u16 h; u32 w; } r = { 0 };
	while (n--) {
		r.w |= (v.w % 10) << sh;
		v.w = v.w / 10;
		sh += 4;
	}
	*dst = r.h;
}

extern u16 g_sofarFc47Value;   /* 0x2007C0F6 */
extern void Ee_Default2E(void);
extern u16 g_countryUnlockMin;   /* 0x2007C0D8 */
extern u8 g_fc38Len;   /* 0x2007C0A4 */
extern u8 g_fc38Data[100];   /* 0x10000E48 */
extern void Fc38Block_Default(void);
extern u16 g_forceChargeStart, g_forceChargeEnd;   /* 0x2007C23C 0x2007C23E */
extern struct { u16 a; u16 pad; u16 b; } g_forceChargeTimeEe;   /* 0x2007C26E */
extern u8 ForceCharge_WindowLong(void);

/* 0x3FFCC - u16 at EEPROM 0x2E (mirror 0x402E): <= 500 or 0xAAAA (both unreadable -> 0xAAAA) */
void Ee_Load2E(void)
{
	u8 b[2];
	if (Eeprom_Read(b, 0x2E, 2) && Eeprom_Read(b, 0x402E, 2)) {
		g_sofarFc47Value = 0xAAAA;
		return;
	}
	g_sofarFc47Value = (b[1] << 8) | b[0];
	if (g_sofarFc47Value > 500 && g_sofarFc47Value != 0xAAAA)
		Ee_Default2E();
}

/* 0x40C10 - the FC 0x38 block: length at EEPROM 0xB00 (<= 100), data at 0xB01 */
void Fc38Block_Load(void)
{
	Eeprom_Read(&g_fc38Len, 0xB00, 1);
	if (g_fc38Len > 100) {
		Eeprom_Read(&g_fc38Len, 0x4B00, 1);
		if (g_fc38Len > 100)
			Fc38Block_Default();
	}
	if (Eeprom_Read(g_fc38Data, 0xB01, g_fc38Len)) {
		if (Eeprom_Read(g_fc38Data, 0x4B01, g_fc38Len))
			Fc38Block_Default();
	}
}

/* 0x40EE4 - u16 at EEPROM 0x71 (mirror 0x4071); nonzero sets g_stateFlags +4 bit 4 */
void CountryUnlock_Load(void)
{
	u8 b[2];
	if (Eeprom_Read(b, 0x71, 2) && Eeprom_Read(b, 0x4071, 2))
		return;
	g_countryUnlockMin = (b[1] << 8) | b[0];
	if (g_countryUnlockMin)
		g_stateFlags.b4.countryUnlock = 1;
	else
		g_stateFlags.b4.countryUnlock = 0;
}

/* 0x4F8F8 - when ForceCharge_WindowLong allows it, save g_forceChargeStart / 23e at EEPROM 0x2020 / 0x2022;
 * 1 = not saved */
u8 ForceChargeTime_Save(void)
{
	u8 r = 0;
	if (ForceCharge_WindowLong()) {
		g_forceChargeTimeEe.a = g_forceChargeStart;
		g_forceChargeTimeEe.b = g_forceChargeEnd;
		Eeprom_Write(&g_forceChargeTimeEe.a, 0x2020, 2);
		Eeprom_Write(&g_forceChargeTimeEe.a, 0x6020, 2);
		Eeprom_Write(&g_forceChargeTimeEe.b, 0x2022, 2);
		Eeprom_Write(&g_forceChargeTimeEe.b, 0x6022, 2);
	} else {
		r = 1;
	}
	return r;
}

extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
typedef struct { u8 sec, min, hour, wday, day, month, year, pad; } BcdTime8_t;
extern u8 BcdTime_Invalid(void *t);
extern u8 Bcd_DayOfWeek(u8 year, u8 month, u8 day);
extern void maybe_Rtc_Init(void);   /* 0x579AE */
extern void OSTimeDlyHMSM(u8 h, u8 m, u8 s, u16 ms);

typedef struct { u32 total; u32 v[7]; u32 date; u32 sum; } EnergyBlk_t;
extern struct { u32 a[10]; EnergyBlk_t b1; EnergyBlk_t b2; EnergyBlk_t b3; } g_energyStats;
extern u32 SumWords(const u32 *p, int8_t n);
extern void Energy_ClearMonth(void);   /* 0x1C444 */

/* 0x3A324 - start a new block 1 (EEPROM 0x2228): zero, date stamp, checksum, save */
void EnergyStats_ResetBlk1(void)
{
	g_energyStats.b1.total = 0;
	g_energyStats.b1.v[0] = 0;
	g_energyStats.b1.v[1] = 0;
	g_energyStats.b1.v[2] = 0;
	g_energyStats.b1.v[3] = 0;
	g_energyStats.b1.v[4] = 0;
	g_energyStats.b1.v[5] = 0;
	g_energyStats.b1.v[6] = 0;
	g_energyStats.b1.date = (g_clockBcd[6] << 24) | (g_clockBcd[5] << 16) | (g_clockBcd[3] << 8) | g_clockBcd[4];
	g_energyStats.b1.sum = SumWords(&g_energyStats.b1.total, 9);
	Eeprom_Write(&g_energyStats.b1, 0x2228, 0x28);
	Eeprom_Write(&g_energyStats.b1, 0x6228, 0x28);
}

/* 0x39B7C - the same for block 2 (EEPROM 0x2250), after Energy_ClearMonth */
void EnergyStats_ResetBlk2(void)
{
	Energy_ClearMonth();
	g_energyStats.b2.total = 0;
	g_energyStats.b2.v[0] = 0;
	g_energyStats.b2.v[1] = 0;
	g_energyStats.b2.v[2] = 0;
	g_energyStats.b2.v[3] = 0;
	g_energyStats.b2.v[4] = 0;
	g_energyStats.b2.v[5] = 0;
	g_energyStats.b2.v[6] = 0;
	g_energyStats.b2.date = (g_clockBcd[6] << 24) | (g_clockBcd[5] << 16) | (g_clockBcd[3] << 8) | g_clockBcd[4];
	g_energyStats.b2.sum = SumWords(&g_energyStats.b2.total, 9);
	Eeprom_Write(&g_energyStats.b2, 0x2250, 0x28);
	Eeprom_Write(&g_energyStats.b2, 0x6250, 0x28);
}

extern u16 g_ctpvScale;
extern void CtpvScale_Save(void);

/* 0x400EC - CT/PV scale, EEPROM 0x130B (mirror 0x530B), 100..500, default 100 */
void CtpvScale_Load(void)
{
	u8 b[2];
	Eeprom_Read(b, 0x130B, 2);
	g_ctpvScale = (b[1] << 8) | b[0];
	if (g_ctpvScale < 100 || g_ctpvScale > 500) {
		Eeprom_Read(b, 0x530B, 2);
		g_ctpvScale = (b[1] << 8) | b[0];
		if (g_ctpvScale < 100 || g_ctpvScale > 500) {
			g_ctpvScale = 100;
			CtpvScale_Save();
		}
	}
}

extern u16 Modbus_CRC16(u8 *buf, u8 len);
typedef struct os_event OS_EVENT;
extern void OSSemSet(OS_EVENT *pevent, u16 cnt, u8 *err);
extern OS_EVENT *g_semTask07;
extern void Uart3_Send(void *uart, u8 *buf, u16 n);

/* 0x3DECC - Modbus master: send "read holding registers" (FC 3) on RS485 (UART3) */
void Rs485_SendReadRegs(u8 addr, u16 reg, u8 *buf, u16 n)
{
	u8 err;
	u8 len = 0;
	unsigned int crc;
	buf[len++] = addr;
	buf[len++] = 3;
	buf[len++] = (unsigned)reg >> 8;
	buf[len++] = reg;
	buf[len++] = (unsigned)n >> 8;
	buf[len++] = n;
	crc = Modbus_CRC16(buf, len);
	buf[len++] = crc >> 8;
	buf[len++] = crc;
	OSSemSet(g_semTask07, 0, &err);
	Uart3_Send((void *)0x4009C000, buf, len);
}

extern u8 BcdToBin(u8 b);
extern u32 likely_g_energyMonthly[12];
extern u16 likely_g_pvEnergyHoursSum;   /* 0x2007C12C */

/* 0x4030C - load the monthly values of this year up to this month (EEPROM 0x10E + 4 * m) */
void likely_Energy_LoadMonthly(void)
{
	u8 b[4];
	u32 i;
	u8 month;
	month = BcdToBin(g_clockBcd[5]);
	if (month > 0 && month <= 12) {
		for (i = 0; i < month; i++) {
			if (Eeprom_Read(b, 0x10E + i * 4, 4) && Eeprom_Read(b, 0x10E + i * 4 + 0x4000, 4))
				break;
			likely_g_energyMonthly[i] = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
		}
	}
}

/* 0x40410 - load the hourly values of today up to this hour (EEPROM 0xA0 + 2 * h);
 * likely_g_pvEnergyHoursSum = sum of the hours already passed */
void likely_Energy_LoadHourly(void)
{
	u8 b[2];
	u32 i;
	u8 hour;
	likely_g_pvEnergyHoursSum = 0;
	hour = BcdToBin(g_clockBcd[2]);
	if (hour < 24) {
		for (i = 0; i <= hour; i++) {
			if (Eeprom_Read(b, 0xA0 + i * 2, 2) && Eeprom_Read(b, 0xA0 + i * 2 + 0x4000, 2))
				break;
			likely_g_energyHourly[i] = (b[1] << 8) | b[0];
			if (i < hour)
				likely_g_pvEnergyHoursSum += likely_g_energyHourly[i];
		}
	}
}

extern u8 g_eventRingHead;   /* 0x2007C35C */
extern u8 g_eventRecs[];   /* 0x10000FCC */
extern u8 EventRec_Offset(u8 i);   /* 0x1B8B4 */
extern u16 EventRec_Addr(u16 addr);   /* 0x1B888 */

/* 0x49CEC - add an event record (8 bytes to the RAM list, 10 bytes to the EEPROM ring at the
 * position EventRec_Addr maps 0x651 to); g_eventRingHead = ring index 99..0 */
void EventLog_Add(u8 *rec)
{
	if (g_eventRingHead)
		g_eventRingHead--;
	else
		g_eventRingHead = 99;
	{
		u8 *p = g_eventRecs + EventRec_Offset(0);
		MemCopy16(p, rec, 8);
	}
	Eeprom_Write(&g_eventRingHead, 0x650, 1);
	Eeprom_Write(&g_eventRingHead, 0x4650, 1);
	{
		u16 a;
		a = EventRec_Addr(0x651);
		Eeprom_Write(rec, a, 10);
		a = EventRec_Addr(0x651) + 0x4000;
		Eeprom_Write(rec, a, 10);
	}
}

extern struct { union { u16 w0; struct { u8 b0, b1; } b; } u0; struct { u8 f0 : 1; u8 f1 : 1; u8 f2 : 6; } b2; u8 b3[9]; int16_t x0c; u16 x0e; int16_t x10; u8 b12[0xC]; u16 x1e; } g_invStatus;   /* 0x100014D6 */
extern u8 g_bmsUpdateRunning;   /* 0x1000041F */
extern struct { u16 w0, w2, w4, w6, w8, wA, wC; } g_batUpgStatus;   /* 0x10005462 */
extern struct { u8 b[0x36]; u8 b36; } g_bms;
extern u8 g_batUpgBmsVer;   /* 0x2007C360 */
extern void BatUpg_SetVersionWord(u8 hi);   /* 0x57DC4 */
extern void BatUpg_Setup(u8 a, u8 b, u16 c, u8 d, u8 e);
extern int BatUpg_Begin(void);   /* 0x50D38 */

/* 0x56514 - start the BMS firmware update unless the battery is in a state where it must not
 * (both values < 1800, flag +2 bit 1 set and +0x1E <= 500: returns 1) */
u8 BatUpg_Start(void)
{
	int r = 1;
	if (g_invStatus.x0c < 1800 && g_invStatus.x10 < 1800 && g_invStatus.b2.f1
	    && g_invStatus.x1e <= 500)
		return 1;
	g_bmsUpdateRunning = 1;
	g_batUpgStatus.wA = 0;
	g_batUpgStatus.wC = 0;
	g_batUpgStatus.wA = g_bms.b36;
	g_batUpgBmsVer = g_bms.b36;
	BatUpg_SetVersionWord(0);
	BatUpg_Setup(0, 0x24, 0x4530, 0x1F, g_bms.b36);
	r = BatUpg_Begin();
	return r;
}

extern u16 g_dspModelIdx;   /* 0x2007C100 */
extern const u8 k_fwVersion[];           /* 0x59DE0 "V360" */
extern u8 g_versionEe16[4], g_versionDigits[8];   /* 0x2007C108 0x2007C102 */

/* 0x417AC - device info block (32 bytes) */
void DeviceInfo_Fill(u8 *d)
{
	d[0] = g_dspModelIdx >> 8;
	d[1] = g_dspModelIdx;
	MemCopy16(d + 2, g_productSN, 14);
	d[0x10] = k_fwVersion[0];
	d[0x11] = k_fwVersion[1];
	d[0x12] = k_fwVersion[2];
	d[0x13] = k_fwVersion[3];
	d[0x14] = g_versionEe16[0];
	d[0x15] = g_versionEe16[1];
	d[0x16] = g_versionEe16[2];
	d[0x17] = g_versionEe16[3];
	d[0x18] = g_versionDigits[4];
	d[0x19] = g_versionDigits[5];
	d[0x1A] = g_versionDigits[6];
	d[0x1B] = g_versionDigits[7];
	d[0x1C] = g_versionDigits[0];
	d[0x1D] = g_versionDigits[1];
	d[0x1E] = g_versionDigits[2];
	d[0x1F] = g_versionDigits[3];
}

extern u8 Rtc_ClearReg20(void), Rtc_ClearReg0(void);   /* 0x57A8E 0x57A82 */
extern u8 Rtc_WriteReg(u8 val, u8 reg);

/* 0x579CC - set the RTC time from a BCD time (sec min hour wday day month year) */
u8 Rtc_SetTime(u8 *t)
{
	if (Rtc_ClearReg20())
		return 1;
	if (Rtc_WriteReg(t[0], 2))
		return 1;
	if (Rtc_WriteReg(t[1], 3))
		return 1;
	if (Rtc_WriteReg(t[2], 4))
		return 1;
	if (Rtc_WriteReg(t[4], 5))
		return 1;
	if (Rtc_WriteReg(t[3], 6))
		return 1;
	if (Rtc_WriteReg(t[5], 7))
		return 1;
	if (Rtc_WriteReg(t[6], 8))
		return 1;
	if (Rtc_ClearReg0())
		return 1;
	return 0;
}

extern u8 g_rtcReadBuf[14];   /* 0x10000E28 */
extern void MemFill(void *p, u8 v, u16 n);
extern u8 Rtc_ReadRegs(u8 *dst, u8 reg, u8 n);
extern u8 MemCmp(const u8 *a, const u8 *b, u16 n);
extern u8 BcdTime_Invalid(void *t);
extern u8 Bcd_DayOfWeek(u8 year, u8 month, u8 day);
extern void Rtc_SyncEvery3(void);

/* 0x42E88 - read the RTC until two reads agree (10 tries); a valid time goes to the BCD clock */
u8 Rtc_ReadClock(void)
{
	u8 n;
	MemFill(g_rtcReadBuf, 0, 14);
	Rtc_ReadRegs(g_rtcReadBuf, 0, 7);
	n = 10;
	do {
		Rtc_ReadRegs(g_rtcReadBuf + 7, 0, 7);
		if (MemCmp(g_rtcReadBuf, g_rtcReadBuf + 7, 7)) {
			MemCopy16(g_rtcReadBuf, g_rtcReadBuf + 7, 7);
		} else {
			if (BcdTime_Invalid(g_rtcReadBuf) == 0) {
				MemCopy16(g_clockBcd, g_rtcReadBuf, 7);
				g_clockBcd[3] = Bcd_DayOfWeek(g_clockBcd[6], g_clockBcd[5], g_clockBcd[4]);
				return g_stateFlags.rtcSyncCnt = 0;
			}
			break;
		}
	} while (--n);
	Rtc_SyncEvery3();
	/* no return value on this path in the original either (r0 = whatever Rtc_SyncEvery3 left);
	 * the only caller (rtc_clock.c) ignores the result */
#ifndef __CC_ARM
	return 1;
#endif
}

extern int16_t g_ctCalib;
extern void CtCalib_Save(void);

/* 0x3D3D0 - CT calibration, EEPROM 0x13B1 (mirror 0x53B1), -500..500, default 0 */
void CtCalib_Load(void)
{
	u8 b[2];
	b[0] = g_ctCalib;
	b[1] = (unsigned)g_ctCalib >> 8;
	Eeprom_Read(b, 0x13B1, 2);
	g_ctCalib = (b[1] << 8) | b[0];
	if (g_ctCalib > 500 || g_ctCalib < -500) {
		Eeprom_Read(b, 0x53B1, 2);
		g_ctCalib = (b[1] << 8) | b[0];
		if (g_ctCalib > 500 || g_ctCalib < -500) {
			g_ctCalib = 0;
			CtCalib_Save();
		}
	}
}

extern u32 likely_g_energyYearly[20];
extern u8 g_yearRecIdx;                 /* 0x2007C110 number of years stored */
extern u16 YearRec_Addr(u16 addr);   /* 0x1B8D4 */

/* 0x40490 - load the 20 yearly values (EEPROM 0x13F + 4 * y, through YearRec_Addr) */
void likely_Energy_LoadYearly(void)
{
	u8 b[4];
	u8 i;
	u16 a;
	Eeprom_Read(&g_yearRecIdx, 0x13E, 1);
	if (g_yearRecIdx >= 20) {
		Eeprom_Read(&g_yearRecIdx, 0x413E, 1);
		if (g_yearRecIdx >= 20)
			return;
	}
	for (i = 0; i < 20; i++) {
		a = YearRec_Addr(4 * i + 0x13F);
		if (Eeprom_Read(b, a, 4)) {
			a = YearRec_Addr(4 * i + 0x13F) + 0x4000;
			if (Eeprom_Read(b, a, 4))
				return;
		}
		likely_g_energyYearly[i] = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
	}
}

extern u8 g_rs485Cfg[12];
extern void Ee33_DefaultAll(void);   /* 0x25318 */

/* 0x40CA8 - RS485 settings, EEPROM 0x1380 (mirror 0x5380): valid marker 0xA5 at [8] and a
 * known baud rate */
void Rs485Cfg_Load(void)
{
	Eeprom_Read(g_rs485Cfg, 0x1380, 12);
	if (g_rs485Cfg[8] != 0xA5 || (*(u32 *)g_rs485Cfg != 9600 && *(u32 *)g_rs485Cfg != 19200
	    && *(u32 *)g_rs485Cfg != 38400 && *(u32 *)g_rs485Cfg != 57600 && *(u32 *)g_rs485Cfg != 115200)) {
		Eeprom_Read(g_rs485Cfg, 0x5380, 12);
		if (g_rs485Cfg[8] != 0xA5 || (*(u32 *)g_rs485Cfg != 9600 && *(u32 *)g_rs485Cfg != 19200
		    && *(u32 *)g_rs485Cfg != 38400 && *(u32 *)g_rs485Cfg != 57600 && *(u32 *)g_rs485Cfg != 115200))
			Ee33_DefaultAll();
	}
}

extern u16 g_antiRefluxPower, g_hardRefluxPower;
extern u8 g_antiRefluxEn, g_hardRefluxEn, g_meterCtrl;

/* 0x49968 - save the anti-reflux (export limit) settings, EEPROM 0x1301..0x1307 (+0x4000) */
void AntiReflux_SaveAll(void)
{
	u8 a[2];
	u8 h[2];
	a[0] = g_antiRefluxPower;
	a[1] = g_antiRefluxPower >> 8;
	h[0] = g_hardRefluxPower;
	h[1] = g_hardRefluxPower >> 8;
	Eeprom_Write(a, 0x1301, 2);
	Eeprom_Write(a, 0x5301, 2);
	Eeprom_Write(&g_antiRefluxEn, 0x1303, 1);
	Eeprom_Write(&g_antiRefluxEn, 0x5303, 1);
	Eeprom_Write(h, 0x1304, 2);
	Eeprom_Write(h, 0x5304, 2);
	Eeprom_Write(&g_hardRefluxEn, 0x1306, 1);
	Eeprom_Write(&g_hardRefluxEn, 0x5306, 1);
	Eeprom_Write(&g_meterCtrl, 0x1307, 1);
	Eeprom_Write(&g_meterCtrl, 0x5307, 1);
}

typedef struct { u8 sec, min, hour, wday, day, month, year; } BcdTime7_t;
extern void I2cRtc_Ack(void), I2cRtc_Nack(void), I2cRtc_Start(void);
extern u8 I2cRtc_ReadByte(void);

/* 0x57904 - read the time from the RTC chip at I2C 0xA2 (PCF8563 layout, registers 2..8) */
void Pcf8563_ReadTime(BcdTime7_t *out)
{
	BcdTime7_t t;
	I2cRtc_Restart();
	if (I2cRtc_WriteByte(0xA2) == 0 && I2cRtc_WriteByte(2) == 0) {
		I2cRtc_Start();
		if (I2cRtc_WriteByte(0xA3) == 0) {
			t.sec = I2cRtc_ReadByte() & 0x7F;
			I2cRtc_Ack();
			t.min = I2cRtc_ReadByte() & 0x7F;
			I2cRtc_Ack();
			t.hour = I2cRtc_ReadByte() & 0x3F;
			I2cRtc_Ack();
			t.day = I2cRtc_ReadByte() & 0x3F;
			I2cRtc_Ack();
			t.wday = I2cRtc_ReadByte() & 7;
			I2cRtc_Ack();
			t.month = I2cRtc_ReadByte() & 0x1F;
			I2cRtc_Ack();
			t.year = I2cRtc_ReadByte();
			I2cRtc_Nack();
			I2cRtc_Stop();
		}
	}
	*out = t;
}

extern void maybe_Rtc_WriteCtrl89(void), maybe_Rtc_WriteSignature(void);   /* 0x24EE8 0x24E88 */

extern u16 g_dailyRestartTicks;   /* 0x2007C1B4 */
extern u8 g_dailyRestartDone, g_armUpdateFlag;   /* 0x2007C152 0x2007C0A2 */
#ifndef __CC_ARM
extern int CE_DailyRestart_Tick(void);       /* gcc/port/ce_menu.c */
extern void CE_DailyRestart_Request(void);
#endif

extern void Ee_Save130A(void), Ee_Save13A0(void);

/* 0x3AC5C - Sofar's daily restart of the controller. Called by TIMER3_IRQHandler -> Timer3_Jobs
 * every 0.25 s, it evaluates every 600th call (150 s): outside 00:00..00:04, once per day
 * (g_dailyRestartDone, EEPROM 0x130A), the first time the inverter state is 0 Wait, 6 Fault or
 * 7 Permanent fault, it saves the done flag and the force-charge state (EEPROM 0x13A0), writes
 * 0x55 to EEPROM 0x2000 (the normal value: no update) and jumps to the boot loader, which starts
 * the firmware again. Inside 00:00..00:04 the done flag is re-armed. Held off while serviceHold
 * is set (an update or a service screen). Seen on an inverter: a restart at 05:17, in Wait at the top of a
 * charge.
 *
 * Community Edition (GCC build): the decision above is unchanged, the work is not done here.
 * Sofar's version has two faults:
 *  - The energy counters are not saved. The controller saves them every 10 minutes (minute x5,
 *    Task09_MinuteJobs), so up to 10 minutes of its copy are lost at every daily restart.
 *  - It writes the EEPROM inside an interrupt. The EEPROM routines guard the bit-banged bus with
 *    the mutex g_mtx0, but OSMutexPend returns at once in an interrupt (OS_ERR_PEND_ISR), so
 *    these writes can run into a task's EEPROM write that is under way - and the jump then
 *    abandons that task's write halfway.
 * So here the interrupt only opens a request (CE_DailyRestart_Request), and the once-a-second
 * task does the saving with the mutex (CE_DailyRestart_Task, gcc/port/ce_menu.c): the energy
 * counters, then DailyRestart_SaveFlags below. The jump itself stays in this interrupt, as in
 * the original (CE_DailyRestart_Tick): JumpToImage is only "SP = vectors[0], PC = vectors[1]",
 * and the boot loader has only ever been entered from handler mode. If the task has not
 * finished within 40 s, the interrupt does exactly what the original does here. */
void DailyRestart_Check(void)
{
#ifndef __CC_ARM
	if (CE_DailyRestart_Tick())   /* a request is open: served there (jump, time-out, cancel) */
		return;
#endif
	if (g_stateFlags.b5.serviceHold)
		return;
	g_dailyRestartTicks++;
	if (g_dailyRestartTicks < 600)
		return;
	g_dailyRestartTicks = 0;
	if (g_clockBcd[2] != 0 || g_clockBcd[1] >= 5) {
		if (g_dailyRestartDone == 0) {
			if (g_invStatus.u0.w0 == 0 || g_invStatus.u0.w0 == 6 || g_invStatus.u0.w0 == 7) {
#ifndef __CC_ARM
				CE_DailyRestart_Request();   /* Community Edition: a task saves first, see above */
#else
				g_dailyRestartDone = 1;
				Ee_Save130A();
				Ee_Save13A0();
				Eeprom_Read(&g_armUpdateFlag, 0x2000, 1);
				if (g_armUpdateFlag != 0x55) {
					g_armUpdateFlag = 0x55;
					Eeprom_Write(&g_armUpdateFlag, 0x2000, 1);
					Eeprom_Write(&g_armUpdateFlag, 0x6000, 1);
				}
				JumpToImage(0);
#endif
			}
		}
	} else {
		if (g_dailyRestartDone) {
			g_dailyRestartDone = 0;
			Ee_Save130A();
		}
	}
}

#ifndef __CC_ARM
/* Community Edition: the parts of DailyRestart_Check that the task and the time-out path of
 * CE_DailyRestart_Tick share (gcc/port/ce_menu.c), so both do exactly Sofar's steps. */

/* the state test of the decision: 0 Wait, 6 Fault, 7 Permanent fault */
int DailyRestart_StateOk(void)
{
	return g_invStatus.u0.w0 == 0 || g_invStatus.u0.w0 == 6 || g_invStatus.u0.w0 == 7;
}

/* serviceHold: an update or a service screen runs; an update restarts by itself (the original
 * returns at once while it is set) */
int DailyRestart_Held(void)
{
	return g_stateFlags.b5.serviceHold;
}

/* Sofar's EEPROM writes before the jump: done for today, the force-charge state, the 0x2000 mark */
void DailyRestart_SaveFlags(void)
{
	g_dailyRestartDone = 1;
	Ee_Save130A();
	Ee_Save13A0();
	Eeprom_Read(&g_armUpdateFlag, 0x2000, 1);
	if (g_armUpdateFlag != 0x55) {
		g_armUpdateFlag = 0x55;
		Eeprom_Write(&g_armUpdateFlag, 0x2000, 1);
		Eeprom_Write(&g_armUpdateFlag, 0x6000, 1);
	}
}
#endif

extern void EeRing_StepBack(void), likely_Energy_ShiftYears(void), Energy_ClearYear(void);   /* 0x1C52C */

/* 0x3A394 - after the year shift: start new blocks 2 (EEPROM 0x2250) and 3 (0x2278) */
void maybe_EnergyStats_NewYear(void)
{
	EeRing_StepBack();
	likely_Energy_ShiftYears();
	Energy_ClearYear();
	g_energyStats.b2.total = 0;
	g_energyStats.b2.v[0] = 0;
	g_energyStats.b2.v[1] = 0;
	g_energyStats.b2.v[2] = 0;
	g_energyStats.b2.v[3] = 0;
	g_energyStats.b2.v[4] = 0;
	g_energyStats.b2.v[5] = 0;
	g_energyStats.b2.v[6] = 0;
	g_energyStats.b2.date = (g_clockBcd[6] << 24) | (g_clockBcd[5] << 16) | (g_clockBcd[3] << 8) | g_clockBcd[4];
	g_energyStats.b2.sum = SumWords(&g_energyStats.b2.total, 9);
	Eeprom_Write(&g_energyStats.b2, 0x2250, 0x28);
	Eeprom_Write(&g_energyStats.b2, 0x6250, 0x28);
	g_energyStats.b3.total = 0;
	g_energyStats.b3.v[0] = 0;
	g_energyStats.b3.v[1] = 0;
	g_energyStats.b3.v[2] = 0;
	g_energyStats.b3.v[3] = 0;
	g_energyStats.b3.v[4] = 0;
	g_energyStats.b3.v[5] = 0;
	g_energyStats.b3.v[6] = 0;
	g_energyStats.b3.date = (g_clockBcd[6] << 24) | (g_clockBcd[5] << 16) | (g_clockBcd[3] << 8) | g_clockBcd[4];
	g_energyStats.b3.sum = SumWords(&g_energyStats.b3.total, 9);
	Eeprom_Write(&g_energyStats.b3, 0x2278, 0x28);
	Eeprom_Write(&g_energyStats.b3, 0x6278, 0x28);
}

extern u8 g_energyCalib[8];
extern void EnergyCalib_Default(void);

/* 0x3DF90 - load the energy calibration (EEPROM 0x13B3, backup 0x53B3); entries 0 and 7 must be
 * in 50..150 (percent), else load the defaults */
void EnergyCalib_Load(void)
{
	Eeprom_Read(g_energyCalib, 0x13B3, 8);
	if (g_energyCalib[0] < 50 || g_energyCalib[0] > 150 || g_energyCalib[7] < 50 || g_energyCalib[7] > 150) {
		Eeprom_Read(g_energyCalib, 0x53B3, 8);
		if (g_energyCalib[0] < 50 || g_energyCalib[0] > 150 || g_energyCalib[7] < 50 || g_energyCalib[7] > 150)
			EnergyCalib_Default();
	}
}

extern void AntiReflux_Default(void);

/* 0x3D49C - load the anti-reflux settings (EEPROM 0x1301..0x1307, backup +0x4000); bad values
 * load the defaults (AntiReflux_Default).
 *
 * Meter Control (g_meterCtrl) decides who uses the RS485 port:
 *   SETTING_OFF (0xAA)  no external meter: the inverter is the Modbus slave and answers a logger,
 *                       a computer, Home Assistant (Task07_Rs485 -> Rs485_RxFrame)
 *   SETTING_ON  (0x55)  the inverter is the master and asks an external meter (Meter_PollStep)
 *   anything else       nobody uses it: RS485 is silent
 *
 * What changed between Sofar's V3.40 and V3.60, and why RS485 stopped working after that update:
 *
 *                       V3.40                               V3.60 (original code)
 *   stored at           0x1300, backup 0x5300               0x1307, backup 0x5307; the old place
 *   (2.90, 3.00 too)                                        is neither read nor taken over
 *   main copy invalid   if (v != 0x55 && v != 0xAA)         if (v != 0x55 || v != 0xAA), always
 *                         read the backup                     true: always reads the backup
 *   backup invalid      loads the defaults (off) and        if (Eeprom_Read(..) && (.. || ..)):
 *                         saves them                          Eeprom_Read returns 0 when it
 *                                                             worked, so a backup that was read
 *                                                             is never checked
 *   at run time         a task sets the byte to 0xAA        nothing: what was loaded stays
 *                         about every 80 ticks, whatever
 *                         is stored, except for country
 *                         2 (Australia) and 27 (New
 *                         Zealand)
 *
 * So up to V3.40 RS485 could not be lost outside those two countries. An inverter updated from
 * V3.40 or older has never written 0x1307 / 0x5307, both read 0xFF, and the original V3.60 code
 * ends with g_meterCtrl = 0xFF: no slave, no meter, over every restart. That is the normal case
 * after an update, not a damaged EEPROM. (Opening Meter Control in the menu and pressing OK on
 * "Disable" writes both copies and cures it in the original too; the menu shows "Disable" for
 * 0xFF as well.) The Community Edition up to 1.1 has the original code.
 *
 * Fixed in the Community Edition: the main copy if it is valid, else the backup if it is valid,
 * else off. For an updated inverter it is the last step that counts: "&&" in place of "||" alone
 * would still leave 0xFF. Three things are on purpose:
 *   - The old place 0x1300 is not read. Outside Australia and New Zealand an "on" stored there had
 *     no effect in V3.40; taking it over would silence RS485 on an inverter where it works today.
 *   - No AntiReflux_Default: it would also switch off the export limit.
 *   - Nothing is written: a failed read of the EEPROM must not overwrite a good setting. */
void AntiReflux_Load(void)
{
	u8 a[2];
	u8 h[2];
	Eeprom_Read(&g_meterCtrl, 0x1307, 1);
	if (g_meterCtrl != SETTING_ON && g_meterCtrl != SETTING_OFF) {   /* && : it was || in V3.60, always true */
		Eeprom_Read(&g_meterCtrl, 0x5307, 1);
		if (g_meterCtrl != SETTING_ON && g_meterCtrl != SETTING_OFF)
			g_meterCtrl = SETTING_OFF;   /* both invalid (updated from V3.40: FF FF): the slave runs */
	}
	Eeprom_Read(&g_antiRefluxEn, 0x1303, 1);
	if (g_antiRefluxEn > 1) {
		Eeprom_Read(&g_antiRefluxEn, 0x5303, 1);
		if (g_antiRefluxEn > 1) {
			g_antiRefluxEn = 0;
			AntiReflux_Default();
		}
	}
	if (Eeprom_Read(a, 0x1301, 2) && Eeprom_Read(a, 0x5301, 2)) {
		AntiReflux_Default();
		return;
	}
	Eeprom_Read(&g_hardRefluxEn, 0x1306, 1);
	if (g_hardRefluxEn > 1) {
		Eeprom_Read(&g_hardRefluxEn, 0x5306, 1);
		if (g_hardRefluxEn > 1) {
			g_hardRefluxEn = 0;
			AntiReflux_Default();
		}
	}
	if (Eeprom_Read(h, 0x1304, 2) && Eeprom_Read(h, 0x5304, 2)) {
		AntiReflux_Default();
		return;
	}
	g_antiRefluxPower = a[0] | a[1] << 8;
	if (g_antiRefluxPower > 3000) {
		g_antiRefluxPower = 3000;
		AntiReflux_SaveAll();
	}
	g_hardRefluxPower = h[0] | h[1] << 8;
	if (g_hardRefluxPower > 3000) {
		g_hardRefluxPower = 3000;
		AntiReflux_SaveAll();
	}
}

/* 0x42D30 - read the RTC registers 0x20..0x22 twice; when they agree read the time until two
 * reads agree (10 tries) into the BCD clock; 0 = ok */
/* NOT 1:1 (Rtc_ReadClockChecked): 3 bytes: the store of 0 to g_stateFlags +8 uses movs r1,#0 / ldr r0 / strb r1,[r0] instead of movs r0,#0 / ldr r1 / strb r0,[r1]; the next calls are void(void) and the function then sets r0 = 0 for its return (tools/deadregs.py SAFE) */
u8 Rtc_ReadClockChecked(void)
{
	u8 n;
	MemFill(g_rtcReadBuf, 0, 14);
	Rtc_ReadRegs(g_rtcReadBuf, 0x20, 3);
	Rtc_ReadRegs(g_rtcReadBuf + 3, 0x20, 3);
	if (MemCmp(g_rtcReadBuf, g_rtcReadBuf + 3, 3) == 0) {
		Rtc_ReadRegs(g_rtcReadBuf, 0, 7);
		n = 10;
		do {
			Rtc_ReadRegs(g_rtcReadBuf + 7, 0, 7);
			if (MemCmp(g_rtcReadBuf, g_rtcReadBuf + 7, 7)) {
				MemCopy16(g_rtcReadBuf, g_rtcReadBuf + 7, 7);
			} else {
				if (BcdTime_Invalid(g_rtcReadBuf) == 0) {
					MemCopy16(g_clockBcd, g_rtcReadBuf, 7);
					g_clockBcd[3] = Bcd_DayOfWeek(g_clockBcd[6], g_clockBcd[5], g_clockBcd[4]);
					g_stateFlags.rtcSyncCnt = 0;
					maybe_Rtc_WriteCtrl89();
					maybe_Rtc_WriteSignature();
					return 0;
				}
				break;
			}
		} while (--n);
	}
	return 1;
}

/* 0x5788C - read the RTC (3 tries, 10 ms apart) into the BCD clock; weekday recomputed.
 * rtcSyncCnt = 0 after a good read; 3 when all tries failed, so that the next Rtc_SyncEvery3
 * writes the clock back to the chip */
/* NOT 1:1 (Rtc_LoadClock): 3 bytes: on the fail path the constant 3 goes to g_stateFlags +8 via movs r1,#3 / ldr r0 / strb r1,[r0] instead of movs r0,#3 / ldr r1 / strb r0,[r1]; the next instruction sets r0 = 1 and the return reads only r0 (tools/deadregs.py SAFE) */
u8 Rtc_LoadClock(void)
{
	BcdTime8_t t2;
	BcdTime8_t t;
	u8 i = 0;
	while (i++ < 3) {
		Pcf8563_ReadTime((BcdTime7_t *)&t);
		t2 = t;
		if (BcdTime_Invalid(&t2) == 0) {
			MemCopy16(g_clockBcd, (u8 *)&t2, 7);
			g_clockBcd[3] = Bcd_DayOfWeek(g_clockBcd[6], g_clockBcd[5], g_clockBcd[4]);
			return g_stateFlags.rtcSyncCnt = 0;
		}
		maybe_Rtc_Init();
		OSTimeDlyHMSM(0, 0, 0, 10);
	}
	g_stateFlags.rtcSyncCnt = 3;
	return 1;
}

