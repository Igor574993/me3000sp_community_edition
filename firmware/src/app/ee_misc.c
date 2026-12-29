/* EEPROM loaders, a buffered file read and the 4-minute idle jump to the bootloader.
 * CE_MODIFIED (whole file): the original's __nop() fillers are left out (one cycle each, no timing role).
 */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/ce.h"
#include "me3k/clock.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/os.h"
#include "me3k/fs.h"
#include "me3k/hw.h"
#include "LPC17xx.h"

/* 0x3E4E8 - read n bytes (FatFs may return them in pieces); 1 on error */
uint8_t File_ReadAll(FIL_t *fp, uint8_t *buf, uint16_t n)
{
	uint32_t br = 0;
	int res;
	uint16_t left;
	left = n;
	while (left != 0) {
		res = f_read(fp, buf, left, &br);
		if (res)
			return 1;
		/* CE_MODIFIED (bug of the original fixed): at the end of the file f_read
		 * reports success with 0 bytes and this loop never ended (a cut-off update file hung
		 * the controller). Now it is an error like any other. */
		if (br == 0)
			return 1;
		left = left - br;
	}
	return 0;
}

/* 0x40C6C - EEPROM 0x27 (mirror 0x4027): values 3.. other than 0xAA -> SofarFc36Value_Default */
void SofarFc36Value_Load(void)
{
	Eeprom_Read(&g_sofarFc36Value, EE_FC36, 1);
	if (g_sofarFc36Value > 2 && g_sofarFc36Value != 0xAA) {
		Eeprom_Read(&g_sofarFc36Value, EE_FC36 + EE_MIRROR, 1);
		if (g_sofarFc36Value > 2)
			SofarFc36Value_Default();
	}
}

/* 0x3A598 - user password, EEPROM 0x23 (mirror 0x4023), default k_defaultUserPassword */
void UserPassword_Load(void)
{
	Eeprom_Read(g_userPassword, EE_USER_PASSWORD, 4);
	if (Rec_CheckBad(g_userPassword)) {
		Eeprom_Read(g_userPassword, EE_USER_PASSWORD + EE_MIRROR, 4);
		if (Rec_CheckBad(g_userPassword)) {
			MemCopy16(g_userPassword, k_defaultUserPassword, 4);
			UserPassword_Save();
		}
	}
}

/* 0x40D40 - product serial number, EEPROM 0x08 (mirror 0x4008); 'T...' = Trina OEM variant */
void ProductSN_Load(void)
{
	if (Eeprom_Read(g_productSN, EE_SERIAL, 14)) {
		if (Eeprom_Read(g_productSN, EE_SERIAL + EE_MIRROR, 14))
			ProductSN_Default();
	}
	if (g_productSN[0] == SERIAL_TRINA)
		g_oemTrina = 1;
	else
		g_oemTrina = 0;
}

/* 0x3ADD4 - save the run clock, EEPROM 0x65 / 0x4065, big-endian */
void RunClock_Save(void)
{
	uint8_t b[4];
	b[0] = g_runClock.b[3];
	b[1] = g_runClock.b[2];
	b[2] = g_runClock.b[1];
	b[3] = g_runClock.b[0];
	Eeprom_Write(b, EE_RUN_CLOCK, 4);
	Eeprom_Write(b, EE_RUN_CLOCK + EE_MIRROR, 4);
}

/* g_stateFlags (0x100014B0, me3k/state_flags.h): the members this file uses (all of them:
 * docs/state_flags.md).
 *  countryUnlock  +4 bit 4  "Function To Set Country" is unlocked: set by Menu_CountryUnlock
 *                           (24 h) and CountryUnlock_Load (minutes left in EEPROM 0x71), cleared
 *                           by Task09_MinuteJobs when the minutes run out. Menu_SetCountryLocked
 *                           allows setting the country while it is set (or in the first 24 h).
 *  serviceHold    +5 bit 3  an SD card update runs: set by the SD card update
 *                           (ArmUpdate_Start) and the battery update; cleared when they end (the
 *                           serial update clears it too), by the menu time-out and by
 *                           Menu_Main. While set: ILink_Exchange does not talk to the DSPs, the
 *                           daily restart and the link watchdog are held, and the password screen
 *                           accepts only the factory passwords (levels 2 and 3).
 *  rtcSyncCnt     +8        calls of Rtc_SyncEvery3 since the clock chip was last written; it
 *                           writes the chip on every third call. 0 after a good read of the chip,
 *                           3 (= write at the next call) after a failed read or a new clock.
 *  linkIdle       +0x16     quarter seconds since the last frame to the DSPs (Uart1_Send sets it
 *                           to 0); LinkWatchdog_Check restarts at 241 (60 s). */

/* 0x42AC4 - Sofar's link watchdog. Called by TIMER3_IRQHandler -> Timer3_Jobs every 0.25 s;
 * Uart1_Send (every frame to the DSPs, normally once a second from Task09) sets the counter
 * linkIdle back to 0. After 241 calls (60 s) without a frame it jumps to the boot loader, which
 * starts the firmware again; nothing is saved. Held off while serviceHold is set (an SD card
 * update: ILink_Exchange sends nothing then). It also catches a Task09 that hangs,
 * which the daily restart of the Community Edition relies on as the last net
 * (CE_DailyRestart_Tick, gcc/port/ce_menu.c). */
void LinkWatchdog_Check(void)
{
	if (g_stateFlags.b5.serviceHold)
		return;
	g_stateFlags.linkIdle++;
	if (g_stateFlags.linkIdle > 240) {
		g_stateFlags.linkIdle = 0;
		g_sysFlags.b2.inWizard = 0;
		CE_RESTART_NOTE(CE_RR_LINK);   /* CE_MODIFIED: "Last restart" (me3k/ce.h) */
		JumpToImage(0);
	}
}

/* 0x51078 - wait (2-unit steps) until the updater state g_batUpgState+0x848 becomes 2;
 * 0 = it did, 1 = timeout */
uint8_t BatUpg_WaitAnswer(uint32_t tmo)
{
	uint32_t i = 0;
	uint8_t r = 1;
	while (1) {
		SoftDelay(2);
		i++;
		if (tmo <= i * 2) {
			r = 1;
			break;
		}
		if (g_batUpgState.state == BATUPG_ANSWERED) {
			r = 0;
			break;
		}
	}
	g_batUpgState.state = BATUPG_IDLE;
	return r;
}

/* 0x58AF4 - 8 hex digits of v ('0' + nibble, no A-F) into s[0..7], s[8] = 0 */
void Hex8_ToText(uint32_t v, char *s)
{
	int8_t i = 0;
	uint32_t x = v;
	char *p = s;
	for (; i < 9; i++)
		p[i] = 0;
	for (i = 0; i < 8; i++)
		p[7 - i] = ((x >> (i * 4)) & 0xF) + '0';
}

/* 0x403D0 - run clock, EEPROM 0x65 (mirror 0x4065), big-endian */
void RunClock_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, EE_RUN_CLOCK, 4) && Eeprom_Read(b, EE_RUN_CLOCK + EE_MIRROR, 4))
		return;
	g_runClock.b[3] = b[0];
	g_runClock.b[2] = b[1];
	g_runClock.b[1] = b[2];
	g_runClock.b[0] = b[3];
}

/* 0x50A64 - lowest set bit of *mask (24 bits): clear it and return its number (1..24) + 24 * k;
 * 0 when none */
uint16_t BitMask_PopLowest(uint8_t k, uint32_t *mask)
{
	uint16_t n = 0;
	uint32_t m = 0;
	uint8_t i = 0;
	m = *mask;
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
uint16_t Crc16Ccitt(const uint8_t *p, uint32_t n)
{
	uint16_t crc = 0;
	uint8_t i;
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

/* 0x42F14 - write n bytes to the RTC chip (I2C 0xD0) from register reg on; 0 ok */
uint8_t Rtc_WriteRegs(uint8_t *src, uint8_t reg, uint8_t n)
{
	uint8_t err;
	OSMutexPend(g_mtx0, 0, &err);   /* CE_MODIFIED: the EEPROM is on the same bus (original: no lock) */
	I2cRtc_Restart();
	if (I2cRtc_WriteByte(RTC0_I2C_WRITE) == 0 && I2cRtc_WriteByte(reg) == 0) {
		do {
			if (I2cRtc_WriteByte(*src++))
				break;
		} while (--n);
		I2cRtc_Stop();
		OSMutexPost(g_mtx0);   /* CE_MODIFIED */
		return 0;
	}
	I2cRtc_Stop();
	OSMutexPost(g_mtx0);   /* CE_MODIFIED */
	return 1;
}

/* 0x5009C - save the 24 hourly values, EEPROM 0xA0 + 2 * hour */
void Energy_SaveHourly(void)
{
	uint8_t b[2];
	uint8_t i;
	for (i = 0; i < 24; i++) {
		b[0] = g_energyHourly[i];
		b[1] = (unsigned)g_energyHourly[i] >> 8;
		Eeprom_Write(b, EE_ENERGY_HOURLY + i * 2, 2);
		Eeprom_Write(b, EE_ENERGY_HOURLY + i * 2 + EE_MIRROR, 2);
	}
}

/* 0x40DC4 - peak shaving thresholds, EEPROM 0x130D (mirror 0x530D), both <= 2500 */
void PeakShave_Load(void)
{
	Eeprom_Read(&g_peakShave, EE_PEAK_SHAVE, 4);
	if (g_peakShave.chargeThresh > 2500 || g_peakShave.dischargeThresh > 2500) {
		Eeprom_Read(&g_peakShave, EE_PEAK_SHAVE + EE_MIRROR, 4);
		if (g_peakShave.chargeThresh > 2500 || g_peakShave.dischargeThresh > 2500)
			PeakShave_Default();
	}
}

/* 0x56B2A - 4-digit binary to BCD */
void BinToBcd16(void *dst, const void *src)   /* both point to a uint16_t */
{
	union { uint16_t h; uint32_t w; } v = { 0 };
	v.h = *(const uint16_t *)src;
	uint8_t n = 4;
	uint8_t sh = 0;
	union { uint16_t h; uint32_t w; } r = { 0 };
	while (n--) {
		r.w |= (v.w % 10) << sh;
		v.w = v.w / 10;
		sh += 4;
	}
	*(uint16_t *)dst = r.h;
}

/* 0x3FFCC - uint16_t at EEPROM 0x2E (mirror 0x402E): <= 500 or 0xAAAA (both unreadable -> 0xAAAA) */
void SofarFc47Value_Load(void)
{
	uint8_t b[2];
	if (Eeprom_Read(b, EE_FC47, 2) && Eeprom_Read(b, EE_FC47 + EE_MIRROR, 2)) {
		g_sofarFc47Value = 0xAAAA;
		return;
	}
	g_sofarFc47Value = (b[1] << 8) | b[0];
	if (g_sofarFc47Value > 500 && g_sofarFc47Value != 0xAAAA)
		SofarFc47Value_Default();
}

/* 0x40C10 - the FC 0x38 block: length at EEPROM 0xB00 (<= 100), data at 0xB01 */
void Fc38Block_Load(void)
{
	Eeprom_Read(&g_watchedEventCount, EE_WATCHED_COUNT, 1);
	if (g_watchedEventCount > WATCHED_EVENTS_MAX) {
		Eeprom_Read(&g_watchedEventCount, EE_WATCHED_COUNT + EE_MIRROR, 1);
		if (g_watchedEventCount > WATCHED_EVENTS_MAX)
			Fc38Block_Default();
	}
	if (Eeprom_Read(g_watchedEventCodes, EE_WATCHED_CODES, g_watchedEventCount)) {
		if (Eeprom_Read(g_watchedEventCodes, EE_WATCHED_CODES + EE_MIRROR, g_watchedEventCount))
			Fc38Block_Default();
	}
}

/* 0x40EE4 - uint16_t at EEPROM 0x71 (mirror 0x4071); nonzero sets g_stateFlags +4 bit 4 */
void CountryUnlock_Load(void)
{
	uint8_t b[2];
	if (Eeprom_Read(b, EE_COUNTRY_UNLOCK, 2) && Eeprom_Read(b, EE_COUNTRY_UNLOCK + EE_MIRROR, 2))
		return;
	g_countryUnlockMin = (b[1] << 8) | b[0];
	if (g_countryUnlockMin)
		SF_SET(b4, countryUnlock, 1);   /* CE_MODIFIED: SF_SET */
	else
		SF_SET(b4, countryUnlock, 0);   /* CE_MODIFIED: SF_SET */
}

/* 0x4F8F8 - when ForceCharge_WindowLong allows it, save g_forceChargeStart / 23e at EEPROM 0x2020 / 0x2022;
 * 1 = not saved */
uint8_t ForceChargeTime_Save(void)
{
	uint8_t r = 0;
	if (ForceCharge_WindowLong()) {
		g_forceChargeTimeEe.start = g_forceChargeStart;
		g_forceChargeTimeEe.end = g_forceChargeEnd;
		Eeprom_Write(&g_forceChargeTimeEe.start, EE_FORCE_CHG_START, 2);
		Eeprom_Write(&g_forceChargeTimeEe.start, EE_FORCE_CHG_START + EE_MIRROR, 2);
		Eeprom_Write(&g_forceChargeTimeEe.end, EE_FORCE_CHG_END, 2);
		Eeprom_Write(&g_forceChargeTimeEe.end, EE_FORCE_CHG_END + EE_MIRROR, 2);
	} else {
		r = 1;
	}
	return r;
}


/* 0x3A324 - start a new block 1 (EEPROM 0x2228): zero, date stamp, checksum, save */
void EnergyStats_ResetBlk1(void)
{
	g_energyStats[ENERGYREC_WEEK].v[0] = 0;
	g_energyStats[ENERGYREC_WEEK].v[1] = 0;
	g_energyStats[ENERGYREC_WEEK].v[2] = 0;
	g_energyStats[ENERGYREC_WEEK].v[3] = 0;
	g_energyStats[ENERGYREC_WEEK].v[4] = 0;
	g_energyStats[ENERGYREC_WEEK].v[5] = 0;
	g_energyStats[ENERGYREC_WEEK].v[6] = 0;
	g_energyStats[ENERGYREC_WEEK].v[7] = 0;
	g_energyStats[ENERGYREC_WEEK].date = (g_clockBcd.year << 24) | (g_clockBcd.month << 16) | (g_clockBcd.wday << 8) | g_clockBcd.day;
	g_energyStats[ENERGYREC_WEEK].sum = SumWords(&g_energyStats[ENERGYREC_WEEK].v[0], 9);
	Eeprom_Write(&g_energyStats[ENERGYREC_WEEK], EE_ENERGY_REC(ENERGYREC_WEEK), EE_ENERGY_REC_SIZE);
	Eeprom_Write(&g_energyStats[ENERGYREC_WEEK], EE_ENERGY_REC(ENERGYREC_WEEK) + EE_MIRROR, EE_ENERGY_REC_SIZE);
}

/* 0x39B7C - the same for block 2 (EEPROM 0x2250), after Energy_ClearMonth */
void EnergyStats_ResetBlk2(void)
{
	Energy_ClearMonth();
	g_energyStats[ENERGYREC_MONTH].v[0] = 0;
	g_energyStats[ENERGYREC_MONTH].v[1] = 0;
	g_energyStats[ENERGYREC_MONTH].v[2] = 0;
	g_energyStats[ENERGYREC_MONTH].v[3] = 0;
	g_energyStats[ENERGYREC_MONTH].v[4] = 0;
	g_energyStats[ENERGYREC_MONTH].v[5] = 0;
	g_energyStats[ENERGYREC_MONTH].v[6] = 0;
	g_energyStats[ENERGYREC_MONTH].v[7] = 0;
	g_energyStats[ENERGYREC_MONTH].date = (g_clockBcd.year << 24) | (g_clockBcd.month << 16) | (g_clockBcd.wday << 8) | g_clockBcd.day;
	g_energyStats[ENERGYREC_MONTH].sum = SumWords(&g_energyStats[ENERGYREC_MONTH].v[0], 9);
	Eeprom_Write(&g_energyStats[ENERGYREC_MONTH], EE_ENERGY_REC(ENERGYREC_MONTH), EE_ENERGY_REC_SIZE);
	Eeprom_Write(&g_energyStats[ENERGYREC_MONTH], EE_ENERGY_REC(ENERGYREC_MONTH) + EE_MIRROR, EE_ENERGY_REC_SIZE);
}

/* 0x400EC - CT/PV scale, EEPROM 0x130B (mirror 0x530B), 100..500, default 100 */
void CtpvScale_Load(void)
{
	uint8_t b[2];
	Eeprom_Read(b, EE_CTPV_SCALE, 2);
	g_ctpvScale = (b[1] << 8) | b[0];
	if (g_ctpvScale < 100 || g_ctpvScale > 500) {
		Eeprom_Read(b, EE_CTPV_SCALE + EE_MIRROR, 2);
		g_ctpvScale = (b[1] << 8) | b[0];
		if (g_ctpvScale < 100 || g_ctpvScale > 500) {
			g_ctpvScale = 100;
			CtpvScale_Save();
		}
	}
}

/* 0x3DECC - Modbus master: send "read holding registers" (FC 3) on RS485 (UART3) */
void Rs485_SendReadRegs(uint8_t addr, uint16_t reg, uint8_t *buf, uint8_t n)
{
	uint8_t err;
	uint8_t len = 0;
	unsigned int crc;
	buf[len++] = addr;
	buf[len++] = MBFN_READ_REGS;
	buf[len++] = (unsigned)reg >> 8;
	buf[len++] = reg;
	buf[len++] = (unsigned)n >> 8;
	buf[len++] = n;
	crc = Modbus_CRC16(buf, len);
	buf[len++] = crc >> 8;
	buf[len++] = crc;
	OSSemSet(g_semTask07, 0, &err);
	Uart3_Send((LPC_UART_TypeDef *)LPC_UART3, buf, len);
}

/* 0x4030C - load the monthly values of this year up to this month (EEPROM 0x10E + 4 * m) */
void Energy_LoadMonthly(void)
{
	uint8_t b[4];
	uint32_t i;
	uint8_t month;
	month = BcdToBin(g_clockBcd.month);
	if (month > 0 && month <= 12) {
		for (i = 0; i < month; i++) {
			if (Eeprom_Read(b, EE_ENERGY_MONTHLY + i * 4, 4) && Eeprom_Read(b, EE_ENERGY_MONTHLY + i * 4 + EE_MIRROR, 4))
				break;
			g_energyMonthly[i] = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
		}
	}
}

/* 0x40410 - load the hourly values of today up to this hour (EEPROM 0xA0 + 2 * h);
 * g_pvEnergyHoursSum = sum of the hours already passed */
void Energy_LoadHourly(void)
{
	uint8_t b[2];
	uint32_t i;
	uint8_t hour;
	g_pvEnergyHoursSum = 0;
	hour = BcdToBin(g_clockBcd.hour);
	if (hour < 24) {
		for (i = 0; i <= hour; i++) {
			if (Eeprom_Read(b, EE_ENERGY_HOURLY + i * 2, 2) && Eeprom_Read(b, EE_ENERGY_HOURLY + i * 2 + EE_MIRROR, 2))
				break;
			g_energyHourly[i] = (b[1] << 8) | b[0];
			if (i < hour)
				g_pvEnergyHoursSum += g_energyHourly[i];
		}
	}
}

/* 0x49CEC - add an event record (8 bytes to the RAM list, 10 bytes to the EEPROM ring at the
 * position EventRec_Addr maps 0x651 to); g_eventRingHead = ring index 99..0 */
void EventLog_Add(uint8_t *rec)
{
	if (g_eventRingHead)
		g_eventRingHead--;
	else
		g_eventRingHead = EVENTREC_COUNT - 1;
	{
		uint8_t *p = g_eventRecs + EventRec_Offset(0);
		MemCopy16(p, rec, EVENTREC_SIZE);
	}
	Eeprom_Write(&g_eventRingHead, EE_EVENT_RING_HEAD, 1);
	Eeprom_Write(&g_eventRingHead, EE_EVENT_RING_HEAD + EE_MIRROR, 1);
	{
		uint16_t a;
		a = EventRec_Addr(EE_EVENT_RING);
		Eeprom_Write(rec, a, EVENTREC_EE_SIZE);
		a = EventRec_Addr(EE_EVENT_RING) + EE_MIRROR;
		Eeprom_Write(rec, a, EVENTREC_EE_SIZE);
	}
}

/* 0x56514 - start the BMS firmware update unless the battery is in a state where it must not
 * (both values < 1800, flag +2 bit 1 set and +0x1E <= 500: returns 1) */
uint8_t BatUpg_Start(void)
{
	int r = 1;
	if (g_invStatus.x0c < 1800 && g_invStatus.x10 < 1800 && g_invStatus.fault1.f1
	    && g_invStatus.gridV <= 500)
		return 1;
	g_bmsUpdateRunning = 1;
	g_batUpgStatus.wA = 0;
	g_batUpgStatus.wC = 0;
	g_batUpgStatus.wA = g_bms.modules;
	g_batUpgBmsVer = g_bms.modules;
	BatUpg_SetVersionWord(0);
	BatUpg_Setup(0, 0x24, 0x4530, BATUPG_NODE_ALL, g_bms.modules);
	r = BatUpg_Begin();
	return r;
}

/* 0x417AC - device info block (32 bytes) */
void DeviceInfo_Fill(uint8_t *d)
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

/* 0x579CC - set the RTC time from a BCD time (sec min hour wday day month year) */
uint8_t Rtc_SetTime(uint8_t *t)
{
	if (Rtc_ClearReg20())
		return 1;
	if (Rtc_WriteReg(t[0], RTC1_REG_SEC))
		return 1;
	if (Rtc_WriteReg(t[1], RTC1_REG_MIN))
		return 1;
	if (Rtc_WriteReg(t[2], RTC1_REG_HOUR))
		return 1;
	if (Rtc_WriteReg(t[4], RTC1_REG_DAY))
		return 1;
	if (Rtc_WriteReg(t[3], RTC1_REG_WDAY))
		return 1;
	if (Rtc_WriteReg(t[5], RTC1_REG_MONTH))
		return 1;
	if (Rtc_WriteReg(t[6], RTC1_REG_YEAR))
		return 1;
	if (Rtc_ClearReg0())
		return 1;
	return 0;
}

/* 0x42E88 - read the RTC until two reads agree (10 tries); a valid time goes to the BCD clock */
uint8_t Rtc_ReadClock(void)
{
	uint8_t n;
	MemFill(g_rtcReadBuf, 0, 14);
	Rtc_ReadRegs(g_rtcReadBuf, RTC0_REG_SEC, 7);
	n = 10;
	do {
		Rtc_ReadRegs(g_rtcReadBuf + 7, RTC0_REG_SEC, 7);
		if (MemCmp(g_rtcReadBuf, g_rtcReadBuf + 7, 7)) {
			MemCopy16(g_rtcReadBuf, g_rtcReadBuf + 7, 7);
		} else {
			if (BcdTime_Invalid(g_rtcReadBuf) == 0) {
				MemCopy16(g_clockBcd.b, g_rtcReadBuf, 7);
				g_clockBcd.wday = Bcd_DayOfWeek(g_clockBcd.year, g_clockBcd.month, g_clockBcd.day);
				return g_stateFlags.rtcSyncCnt = 0;
			}
			break;
		}
	} while (--n);
	Rtc_SyncEvery3();
	/* no return value on this path in the original either (r0 = whatever Rtc_SyncEvery3 left);
	 * the only caller (rtc_clock.c) ignores the result */
	return 1;
}

/* 0x3D3D0 - CT calibration, EEPROM 0x13B1 (mirror 0x53B1), -500..500, default 0 */
void CtCalib_Load(void)
{
	uint8_t b[2];
	b[0] = g_ctCalib;
	b[1] = (unsigned)g_ctCalib >> 8;
	Eeprom_Read(b, EE_CT_CALIB, 2);
	g_ctCalib = (b[1] << 8) | b[0];
	if (g_ctCalib > 500 || g_ctCalib < -500) {
		Eeprom_Read(b, EE_CT_CALIB + EE_MIRROR, 2);
		g_ctCalib = (b[1] << 8) | b[0];
		if (g_ctCalib > 500 || g_ctCalib < -500) {
			g_ctCalib = 0;
			CtCalib_Save();
		}
	}
}

/* 0x40490 - load the 20 yearly values (EEPROM 0x13F + 4 * y, through YearRec_Addr) */
void Energy_LoadYearly(void)
{
	uint8_t b[4];
	uint8_t i;
	uint16_t a;
	Eeprom_Read(&g_yearRecIdx, EE_YEAR_INDEX, 1);
	if (g_yearRecIdx >= 20) {
		Eeprom_Read(&g_yearRecIdx, EE_YEAR_INDEX + EE_MIRROR, 1);
		if (g_yearRecIdx >= 20)
			return;
	}
	for (i = 0; i < 20; i++) {
		a = YearRec_Addr(4 * i + EE_YEAR_RECS);
		if (Eeprom_Read(b, a, 4)) {
			a = YearRec_Addr(4 * i + EE_YEAR_RECS) + EE_MIRROR;
			if (Eeprom_Read(b, a, 4))
				return;
		}
		g_energyYearly[i] = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
	}
}

/* 0x40CA8 - RS485 settings, EEPROM 0x1380 (mirror 0x5380): valid marker 0xA5 at [8] and a
 * known baud rate */
void Rs485Cfg_Load(void)
{
	Eeprom_Read(&g_rs485Cfg, EE_RS485_CFG, 12);
	if (g_rs485Cfg.valid != RS485CFG_VALID || (g_rs485Cfg.baud != 9600 && g_rs485Cfg.baud != 19200
	    && g_rs485Cfg.baud != 38400 && g_rs485Cfg.baud != 57600 && g_rs485Cfg.baud != 115200)) {
		Eeprom_Read(&g_rs485Cfg, EE_RS485_CFG + EE_MIRROR, 12);
		if (g_rs485Cfg.valid != RS485CFG_VALID || (g_rs485Cfg.baud != 9600 && g_rs485Cfg.baud != 19200
		    && g_rs485Cfg.baud != 38400 && g_rs485Cfg.baud != 57600 && g_rs485Cfg.baud != 115200))
			Rs485Cfg_Default();
	}
}

/* 0x49968 - save the anti-reflux (export limit) settings, EEPROM 0x1301..0x1307 (+0x4000) */
void AntiReflux_SaveAll(void)
{
	uint8_t a[2];
	uint8_t h[2];
	a[0] = g_antiRefluxPower;
	a[1] = g_antiRefluxPower >> 8;
	h[0] = g_hardRefluxPower;
	h[1] = g_hardRefluxPower >> 8;
	Eeprom_Write(a, EE_REFLUX_POWER, 2);
	Eeprom_Write(a, EE_REFLUX_POWER + EE_MIRROR, 2);
	Eeprom_Write(&g_antiRefluxEn, EE_REFLUX_EN, 1);
	Eeprom_Write(&g_antiRefluxEn, EE_REFLUX_EN + EE_MIRROR, 1);
	Eeprom_Write(h, EE_HARD_REFLUX_POWER, 2);
	Eeprom_Write(h, EE_HARD_REFLUX_POWER + EE_MIRROR, 2);
	Eeprom_Write(&g_hardRefluxEn, EE_HARD_REFLUX_EN, 1);
	Eeprom_Write(&g_hardRefluxEn, EE_HARD_REFLUX_EN + EE_MIRROR, 1);
	Eeprom_Write(&g_meterCtrl, EE_METER_CTRL, 1);
	Eeprom_Write(&g_meterCtrl, EE_METER_CTRL + EE_MIRROR, 1);
}


/* 0x57904 - read the time from the RTC chip at I2C 0xA2 (PCF8563 layout, registers 2..8) */
void Pcf8563_ReadTime(BcdClock_t *out)
{
	BcdClock_t t;
	uint8_t err;
	OSMutexPend(g_mtx0, 0, &err);   /* CE_MODIFIED: the EEPROM is on the same bus (original: no lock) */
	I2cRtc_Restart();
	if (I2cRtc_WriteByte(RTC1_I2C_WRITE) == 0 && I2cRtc_WriteByte(RTC1_REG_SEC) == 0) {
		I2cRtc_Start();
		if (I2cRtc_WriteByte(RTC1_I2C_READ) == 0) {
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
	OSMutexPost(g_mtx0);   /* CE_MODIFIED */
	*out = t;
}

/* 0x3AC5C - Sofar's daily restart of the controller. Called by TIMER3_IRQHandler -> Timer3_Jobs
 * every 0.25 s, it evaluates every 600th call (150 s): outside 00:00..00:04, once per day
 * (g_dailyRestartDone, EEPROM 0x130A), the first time the inverter state is 0 Wait, 6 Fault or
 * 7 Permanent fault, it saves the done flag and the force-charge state (EEPROM 0x13A0), writes
 * 0x55 to EEPROM 0x2000 (the normal value: no update) and jumps to the boot loader, which starts
 * the firmware again. Inside 00:00..00:04 the done flag is re-armed. Held off while serviceHold
 * is set (an SD card update). Seen on an inverter: a restart at 05:17, in Wait at the top of a
 * charge.
 *
 * CE_MODIFIED: the decision above is unchanged, the work is not done here.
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
 * and the boot loader has only ever been entered from handler mode. The interrupt also has
 * the last word: when the task is ready it tests once more (no update, still Wait / Fault) and
 * jumps, or refuses, so the restart cannot cut into an update that started meanwhile. If the
 * task has not finished within 40 s, the interrupt does what the original does here.
 * The re-arming of the done flag in 00:00..00:04 is likewise only noted here and written by
 * the task (CE_DailyRestart_SaveDoneLater). */
void DailyRestart_Check(void)
{
	if (CE_DailyRestart_Tick())   /* CE_MODIFIED: a request is open: served there (jump, refusal, time-out, cancel) */
		return;
	if (g_stateFlags.b5.serviceHold)
		return;
	g_dailyRestartTicks++;
	if (g_dailyRestartTicks < 600)
		return;
	g_dailyRestartTicks = 0;
	if (g_clockBcd.hour != 0 || g_clockBcd.min >= 5) {
		if (g_dailyRestartDone == 0) {
			if (g_invStatus.state == INVSTATE_STANDBY || g_invStatus.state == INVSTATE_FAULT || g_invStatus.state == INVSTATE_PERMANENT) {
				/* CE_MODIFIED: a task saves first, see above. The original did it all here:
				 *   g_dailyRestartDone = 1; DailyRestartDone_Save(); ForceChargeState_Save();
				 *   read EEPROM 0x2000 and, unless it is 0x55, write 0x55 there and to 0x6000;
				 *   JumpToImage(0);
				 * The same steps are in DailyRestart_SaveFlags and CE_DailyRestart_Tick now. */
				CE_DailyRestart_Request();
			}
		}
	} else {
		if (g_dailyRestartDone) {
			g_dailyRestartDone = 0;
			CE_DailyRestart_SaveDoneLater();   /* CE_MODIFIED: the task writes it, see above (original: DailyRestartDone_Save() here) */
		}
	}
}

/* CE_MODIFIED (added): the parts of DailyRestart_Check that the task and the time-out path of
 * CE_DailyRestart_Tick share (gcc/port/ce_menu.c), so both do exactly Sofar's steps. */

/* the state test of the decision: 0 Wait, 6 Fault, 7 Permanent fault */
int DailyRestart_StateOk(void)
{
	return g_invStatus.state == INVSTATE_STANDBY || g_invStatus.state == INVSTATE_FAULT || g_invStatus.state == INVSTATE_PERMANENT;
}

/* serviceHold: an SD card update runs; an update restarts by itself (the original
 * returns at once while it is set) */
int DailyRestart_Held(void)
{
	return g_stateFlags.b5.serviceHold || CE_RestartHeld();   /* CE_MODIFIED: nor after a low cell has stopped EPS, while its block holds, nor while the battery current is brought to 0 A before an update or reboot, nor during a Wi-Fi module read (original: serviceHold only) */
}

/* Sofar's EEPROM writes before the jump: done for today, the force-charge state, the 0x2000 mark */
void DailyRestart_SaveFlags(void)
{
	g_dailyRestartDone = 1;
	DailyRestartDone_Save();
	ForceChargeState_Save();
	CE_UpdMark_Daily();   /* CE_MODIFIED: the 0x2000 mark back to 0x55 without undoing an update started meanwhile (original: read into g_armUpdateFlag, 0x55 written when it was not) */
}

/* 0x3A394 - after the year shift: start new blocks 2 (EEPROM 0x2250) and 3 (0x2278) */
void EnergyStats_NewYear(void)
{
	EeRing_StepBack();
	Energy_ShiftYears();
	Energy_ClearYear();
	g_energyStats[ENERGYREC_MONTH].v[0] = 0;
	g_energyStats[ENERGYREC_MONTH].v[1] = 0;
	g_energyStats[ENERGYREC_MONTH].v[2] = 0;
	g_energyStats[ENERGYREC_MONTH].v[3] = 0;
	g_energyStats[ENERGYREC_MONTH].v[4] = 0;
	g_energyStats[ENERGYREC_MONTH].v[5] = 0;
	g_energyStats[ENERGYREC_MONTH].v[6] = 0;
	g_energyStats[ENERGYREC_MONTH].v[7] = 0;
	g_energyStats[ENERGYREC_MONTH].date = (g_clockBcd.year << 24) | (g_clockBcd.month << 16) | (g_clockBcd.wday << 8) | g_clockBcd.day;
	g_energyStats[ENERGYREC_MONTH].sum = SumWords(&g_energyStats[ENERGYREC_MONTH].v[0], 9);
	Eeprom_Write(&g_energyStats[ENERGYREC_MONTH], EE_ENERGY_REC(ENERGYREC_MONTH), EE_ENERGY_REC_SIZE);
	Eeprom_Write(&g_energyStats[ENERGYREC_MONTH], EE_ENERGY_REC(ENERGYREC_MONTH) + EE_MIRROR, EE_ENERGY_REC_SIZE);
	g_energyStats[ENERGYREC_YEAR].v[0] = 0;
	g_energyStats[ENERGYREC_YEAR].v[1] = 0;
	g_energyStats[ENERGYREC_YEAR].v[2] = 0;
	g_energyStats[ENERGYREC_YEAR].v[3] = 0;
	g_energyStats[ENERGYREC_YEAR].v[4] = 0;
	g_energyStats[ENERGYREC_YEAR].v[5] = 0;
	g_energyStats[ENERGYREC_YEAR].v[6] = 0;
	g_energyStats[ENERGYREC_YEAR].v[7] = 0;
	g_energyStats[ENERGYREC_YEAR].date = (g_clockBcd.year << 24) | (g_clockBcd.month << 16) | (g_clockBcd.wday << 8) | g_clockBcd.day;
	g_energyStats[ENERGYREC_YEAR].sum = SumWords(&g_energyStats[ENERGYREC_YEAR].v[0], 9);
	Eeprom_Write(&g_energyStats[ENERGYREC_YEAR], EE_ENERGY_REC(ENERGYREC_YEAR), EE_ENERGY_REC_SIZE);
	Eeprom_Write(&g_energyStats[ENERGYREC_YEAR], EE_ENERGY_REC(ENERGYREC_YEAR) + EE_MIRROR, EE_ENERGY_REC_SIZE);
}

/* 0x3DF90 - load the energy calibration (EEPROM 0x13B3, backup 0x53B3); entries 0 and 7 must be
 * in 50..150 (percent), else load the defaults */
void EnergyCalib_Load(void)
{
	Eeprom_Read(g_energyCalib, EE_ENERGY_CALIB, 8);
	if (g_energyCalib[0] < ENERGY_CALIB_MIN || g_energyCalib[0] > ENERGY_CALIB_MAX || g_energyCalib[7] < ENERGY_CALIB_MIN || g_energyCalib[7] > ENERGY_CALIB_MAX) {
		Eeprom_Read(g_energyCalib, EE_ENERGY_CALIB + EE_MIRROR, 8);
		if (g_energyCalib[0] < ENERGY_CALIB_MIN || g_energyCalib[0] > ENERGY_CALIB_MAX || g_energyCalib[7] < ENERGY_CALIB_MIN || g_energyCalib[7] > ENERGY_CALIB_MAX)
			EnergyCalib_Default();
	}
}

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
 * CE_MODIFIED (bug of the original fixed): the main copy if it is valid, else the backup if it is valid,
 * else off. For an updated inverter it is the last step that counts: "&&" in place of "||" alone
 * would still leave 0xFF. Three things are on purpose:
 *   - The old place 0x1300 is not read. Outside Australia and New Zealand an "on" stored there had
 *     no effect in V3.40; taking it over would silence RS485 on an inverter where it works today.
 *   - No AntiReflux_Default: it would also switch off the export limit.
 *   - Nothing is written: a failed read of the EEPROM must not overwrite a good setting. */
void AntiReflux_Load(void)
{
	uint8_t a[2];
	uint8_t h[2];
	Eeprom_Read(&g_meterCtrl, EE_METER_CTRL, 1);
	if (g_meterCtrl != SETTING_ON && g_meterCtrl != SETTING_OFF) {   /* && : it was || in V3.60, always true */
		Eeprom_Read(&g_meterCtrl, EE_METER_CTRL + EE_MIRROR, 1);
		if (g_meterCtrl != SETTING_ON && g_meterCtrl != SETTING_OFF)
			g_meterCtrl = SETTING_OFF;   /* both invalid (updated from V3.40: FF FF): the slave runs */
	}
	Eeprom_Read(&g_antiRefluxEn, EE_REFLUX_EN, 1);
	if (g_antiRefluxEn > 1) {
		Eeprom_Read(&g_antiRefluxEn, EE_REFLUX_EN + EE_MIRROR, 1);
		if (g_antiRefluxEn > 1) {
			g_antiRefluxEn = 0;
			AntiReflux_Default();
		}
	}
	if (Eeprom_Read(a, EE_REFLUX_POWER, 2) && Eeprom_Read(a, EE_REFLUX_POWER + EE_MIRROR, 2)) {
		AntiReflux_Default();
		return;
	}
	Eeprom_Read(&g_hardRefluxEn, EE_HARD_REFLUX_EN, 1);
	if (g_hardRefluxEn > 1) {
		Eeprom_Read(&g_hardRefluxEn, EE_HARD_REFLUX_EN + EE_MIRROR, 1);
		if (g_hardRefluxEn > 1) {
			g_hardRefluxEn = 0;
			AntiReflux_Default();
		}
	}
	if (Eeprom_Read(h, EE_HARD_REFLUX_POWER, 2) && Eeprom_Read(h, EE_HARD_REFLUX_POWER + EE_MIRROR, 2)) {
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
uint8_t Rtc_ReadClockChecked(void)
{
	uint8_t n;
	MemFill(g_rtcReadBuf, 0, 14);
	Rtc_ReadRegs(g_rtcReadBuf, RTC0_RAM_MARKER, 3);
	Rtc_ReadRegs(g_rtcReadBuf + 3, RTC0_RAM_MARKER, 3);
	if (MemCmp(g_rtcReadBuf, g_rtcReadBuf + 3, 3) == 0) {
		Rtc_ReadRegs(g_rtcReadBuf, RTC0_REG_SEC, 7);
		n = 10;
		do {
			Rtc_ReadRegs(g_rtcReadBuf + 7, RTC0_REG_SEC, 7);
			if (MemCmp(g_rtcReadBuf, g_rtcReadBuf + 7, 7)) {
				MemCopy16(g_rtcReadBuf, g_rtcReadBuf + 7, 7);
			} else {
				if (BcdTime_Invalid(g_rtcReadBuf) == 0) {
					MemCopy16(g_clockBcd.b, g_rtcReadBuf, 7);
					g_clockBcd.wday = Bcd_DayOfWeek(g_clockBcd.year, g_clockBcd.month, g_clockBcd.day);
					g_stateFlags.rtcSyncCnt = 0;
					Rtc0_WriteRam89();
					Rtc0_WriteMarker();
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
uint8_t Rtc_LoadClock(void)
{
	BcdTime_t t2;
	BcdTime_t t;
	uint8_t i = 0;
	while (i++ < 3) {
		Pcf8563_ReadTime((BcdClock_t *)&t);
		t2 = t;
		if (BcdTime_Invalid(&t2) == 0) {
			MemCopy16(g_clockBcd.b, (uint8_t *)&t2, 7);
			g_clockBcd.wday = Bcd_DayOfWeek(g_clockBcd.year, g_clockBcd.month, g_clockBcd.day);
			return g_stateFlags.rtcSyncCnt = 0;
		}
		Rtc1_Init();
		OSTimeDlyHMSM(0, 0, 0, 10);
	}
	g_stateFlags.rtcSyncCnt = 3;
	return 1;
}

