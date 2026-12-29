/* Small helpers (various places).
 * CE_MODIFIED (whole file): the original's __nop() fillers are left out (one cycle each, no timing role).
 */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/clock.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/state_flags.h"
#include "me3k/hw.h"
#include "me3k/os.h"
#include "me3k/bms.h"
#include "LPC17xx.h"

/* 0x42E74 - write the BCD clock g_clockBcd to the RTC (registers 0..6) */
void Rtc_WriteClock(void)
{
	Rtc_WriteRegs(g_clockBcd.b, RTC0_REG_SEC, 7);
}

/* 0x3A60C */
void EnergyMode_Passive(void)
{
	if (EnergyMode_0())
		return;
	EnergyMode_PassiveApply();
}

/* 0x3A5D8 - 1 when Bcd_AnyInvalid(p, 4) reports a problem */
uint8_t Rec_CheckBad(uint8_t *p)
{
	if (Bcd_AnyInvalid(p, 4))
		return 1;
	return 0;
}

/* 0x57ACA - sum of n 32-bit words */
uint32_t SumWords(const void *words, int8_t n)
{
	const uint32_t *p = words;
	uint32_t s = 0;
	while (n--)
		s += *p++;
	return s;
}

/* 0x56B10 - 0..99 to BCD */
uint8_t BinToBcd(int v)
{
	return v % 10 + (v / 10 << 4);
}

/* 0x57190 - b ** n */
uint32_t PowU32(uint32_t b, uint8_t n)
{
	uint32_t r = b;
	if (n == 0)
		return 1;
	while (--n)
		r *= b;
	return r;
}

/* 0x3D318 - the defaults of the selected battery type: 18 words of k_batTypes[type].s to the
 * settings from +0x02 (capacity ...) */
void BatType_CopyName(void)
{
	MemCopyHalf(&g_batteryTypeSetting.h[1], k_batTypes[g_batteryTypeSetting.type].s, 18);
}

/* 0x3A4C8 - checksum of the 16 bytes after g_eventLogState, saved at EEPROM 0x1000 */
void EventLogState_Save(void)
{
	g_eventLogState.sum = ByteSum_Plus1(&g_eventLogState.count, 16);
	Eeprom_Write(&g_eventLogState.sum, EE_EVENT_LOG, 1);
}

/* 0x427D4 - new year: shift the yearly values up by one */
void Energy_ShiftYears(void)
{
	uint8_t i;
	for (i = 19; i >= 1; i--)
		g_energyYearly[i] = g_energyYearly[i - 1];
	g_energyYearly[0] = 0;
}

/* 0x50D38 */
int BatUpg_Begin(void)
{
	uint8_t r = 1;
	BatUpg_SetStatus(0);
	r = BatUpg_SendStart(800, 10);
	if (r)
		return r;
	return r;
}

/* 0x3CB0C - collect bytes from Uart3_GetByte until it reports none; returns the count */
uint8_t Rs485_CollectRx(uint8_t *dst)
{
	uint8_t b;
	uint8_t n = 0;
	while (1) {
		if (Uart3_GetByte(&b) == 0) {
			dst[n] = b;
			n++;
		} else {
			break;
		}
	}
	return n;
}

/* 0x500E8 - write DSP parameter block 0x30, one retry; 0 ok, -1 failed */
int DspParam30_Write(uint8_t *p)
{
	uint8_t r;
	r = DspParam_Write(DSPPARAM_START, p);
	if (r) {
		r = DspParam_Write(DSPPARAM_START, p);
		if (r)
			return -1;
	}
	return 0;
}

/* 0x3E47C - read the 6-byte record idx (1-based) at EEPROM 0x10C3 + 6 * (idx - 1) */
void ClrEventsLog_Read(uint8_t idx, uint8_t *dst)
{
	uint16_t a;
	a = ClrEventsLog_Addr(EE_CLREVENTS_RECS + (idx - 1) * 6);
	Eeprom_Read(dst, a, 6);
}

/* 0x3D2E4 - select battery type t (< 7) and copy its name */
uint8_t BatType_Set(uint16_t t)
{
	if (t >= BATTYPE_COUNT)
		return 1;
	g_batteryTypeSetting.type = t;
	MemCopyHalf(&g_batteryTypeSetting.h[1], k_batTypes[g_batteryTypeSetting.type].s, 18);
	return 0;
}

/* 0x42DE8 - every third call: Rtc0_WriteRam89, Rtc0_WriteMarker and write the clock to the RTC */
void Rtc_SyncEvery3(void)
{
	if (++g_stateFlags.rtcSyncCnt >= 3) {
		g_stateFlags.rtcSyncCnt = 0;
		Rtc0_WriteRam89();
		Rtc0_WriteMarker();
		Rtc_WriteRegs(g_clockBcd.b, RTC0_REG_SEC, 7);
	}
}

/* 0x504AC - Sofar FC 0x21 data: product serial number (14) and 4 bytes to g_versionEe16 */
void Sofar_Fn21_StoreSerial(uint8_t *d)
{
	MemCopy16(g_productSN, d + 2, 14);
	g_versionEe16[0] = d[0x14];
	g_versionEe16[1] = d[0x15];
	g_versionEe16[2] = d[0x16];
	g_versionEe16[3] = d[0x17];
	ProductSN_Save();
	Ee16_Save();
}

/* 0x570D4 - n hex nibble pairs of g_hexText[src..] into bytes of g_dspUpgPacket[dst..] */
void HexPairs_ToBytes(uint8_t dst, uint8_t src, uint8_t n)
{
	uint8_t i = 0;
	for (; i < n; i++) {
		g_dspUpgPacket[dst] = (g_hexText[src] << 4) + g_hexText[src + 1];
		dst++;
		src += 2;
	}
}

/* 0x59462 */
uint8_t Xm_GetByte(uint8_t *p)
{
	if (Uart0_GetByte(p))
		return 0;
	return 1;
}

/* 0x59438 - up to n + 1 tries of Xm_GetByte */
uint8_t Xm_InByte(uint32_t n, uint8_t *p)
{
	uint32_t i = 1;
	while (i) {
		if (Xm_GetByte(p) == 1)
			return 1;
		if (i++ > n)
			break;
	}
	return 0;
}

/* 0x59420 */
void Xm_FlushInput(void)
{
	uint8_t b;
	while (Xm_InByte(1000, &b) == 1)
		break;
}

/* 0x59478 - one byte to UART0 */
void Uart0_PutByte(uint8_t c)
{
	Uart0_Send((LPC_UART_TypeDef *)LPC_UART0, &c, 1);
}

/* 0x5948C */
void Xm_OutByte(uint8_t c)
{
	Uart0_PutByte(c);
}

/* 0x579BC */
void Rtc_SetFromClock(void)
{
	Rtc_SetTime(g_clockBcd.b);
}

/* 0x3D33C - load the 7-byte BCD time stamp at EEPROM 0x57 (mirror 0x4057); both bad -> default */
void LastDateStamp_Load(void)
{
	Eeprom_Read(g_lastDateStamp, EE_DATE_STAMP, 7);
	if (BcdTime_Invalid(g_lastDateStamp)) {
		Eeprom_Read(g_lastDateStamp, EE_DATE_STAMP + EE_MIRROR, 7);
		if (BcdTime_Invalid(g_lastDateStamp))
			LastDateStamp_Default();
	}
}

/* 0x57A9A - write register reg of the RTC chip (I2C address 0xA2); 0 ok */
uint8_t Rtc_WriteReg(uint8_t val, uint8_t reg)
{
	uint8_t err;
	OSMutexPend(g_mtx0, 0, &err);   /* CE_MODIFIED: the EEPROM is on the same bus (original: no lock) */
	I2cRtc_Restart();
	if (I2cRtc_WriteByte(RTC1_I2C_WRITE) == 0 && I2cRtc_WriteByte(reg) == 0) {
		I2cRtc_WriteByte(val);
		I2cRtc_Stop();
		OSMutexPost(g_mtx0);   /* CE_MODIFIED */
		return 0;
	}
	I2cRtc_Stop();
	OSMutexPost(g_mtx0);   /* CE_MODIFIED */
	return 1;
}

/* 0x56B74 - 1 when the country-valid marker (EEPROM 0x37 / 0x4037) is 0xA5 */
uint8_t CountryValid_Load(void)
{
	Eeprom_Read(&g_countryValid, EE_COUNTRY_VALID, 1);
	if (g_countryValid != COUNTRY_VALID) {
		Eeprom_Read(&g_countryValid, EE_COUNTRY_VALID + EE_MIRROR, 1);
		if (g_countryValid != COUNTRY_VALID)
			return 0;
		else
			return 1;
	} else {
		return 1;
	}
}
