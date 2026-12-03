/* Small helpers (various places). */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern void Rtc_WriteRegs(void *p, u8 v, u16 n);
extern u8 EnergyMode_0(void);
extern void EnergyMode_PassiveApply(void);
extern u8 Bcd_AnyInvalid(u8 *p, u8 n);

/* 0x42E74 - write the BCD clock g_clockBcd to the RTC (registers 0..6) */
void Rtc_WriteClock(void)
{
	Rtc_WriteRegs(g_clockBcd, 0, 7);
}

/* 0x3A60C */
void EnergyMode_Passive(void)
{
	if (EnergyMode_0())
		return;
	EnergyMode_PassiveApply();
}

/* 0x3A5D8 - 1 when Bcd_AnyInvalid(p, 4) reports a problem */
u8 likely_Rec_CheckBad(u8 *p)
{
	if (Bcd_AnyInvalid(p, 4))
		return 1;
	return 0;
}

/* 0x57ACA - sum of n 32-bit words */
u32 SumWords(const u32 *p, int8_t n)
{
	u32 s = 0;
	while (n--)
		s += *p++;
	return s;
}

/* 0x56B10 - 0..99 to BCD */
u8 BinToBcd(int v)
{
	return v % 10 + (v / 10 << 4);
}

/* 0x57190 - b ** n */
u32 PowU32(u32 b, u8 n)
{
	u32 r = b;
	if (n == 0)
		return 1;
	while (--n)
		r *= b;
	return r;
}

typedef struct { char s[36]; } BatTypeText_t;
extern const BatTypeText_t k_batTypes[];   /* 0x62E8C */
extern struct { u16 type; char name[18]; } g_batteryTypeSetting;
extern void MemCopyHalf(char *dst, const char *src, u16 n);

/* 0x3D318 - copy the name text of the selected battery type */
void BatType_CopyName(void)
{
	MemCopyHalf(g_batteryTypeSetting.name, k_batTypes[g_batteryTypeSetting.type].s, 18);
}

extern struct { u8 sum; u8 b[16]; } g_eventLogState;   /* 0x10001684 */
extern u8 ByteSum_Plus1(u8 *p, u8 n);
extern void Eeprom_Write(const void *src, u16 addr, u16 len);

/* 0x3A4C8 - checksum of the 16 bytes after g_eventLogState, saved at EEPROM 0x1000 */
void EeRec1684_Save(void)
{
	g_eventLogState.sum = ByteSum_Plus1(g_eventLogState.b, 16);
	Eeprom_Write(&g_eventLogState.sum, 0x1000, 1);
}

extern u32 likely_g_energyYearly[20];
extern void BatUpg_SetStatus(u32 v);   /* 0x51058 */
extern u8 BatUpg_SendStart(u16 a, u8 b);
extern u8 Uart3_GetByte(u8 *b);
extern u8 DspParam_Write(u8 id, u8 *buf);
extern u16 EeRec10C3_Addr(u16 addr);   /* 0x1B85C */
extern void Eeprom_Read(void *dst, u16 addr, u16 len);

/* 0x427D4 - new year: shift the yearly values up by one */
void likely_Energy_ShiftYears(void)
{
	u8 i;
	for (i = 19; i >= 1; i--)
		likely_g_energyYearly[i] = likely_g_energyYearly[i - 1];
	likely_g_energyYearly[0] = 0;
}

/* 0x50D38 */
u8 BatUpg_Begin(void)
{
	u8 r = 1;
	BatUpg_SetStatus(0);
	r = BatUpg_SendStart(800, 10);
	if (r)
		return r;
	return r;
}

/* 0x3CB0C - collect bytes from Uart3_GetByte until it reports none; returns the count */
u8 Rs485_CollectRx(u8 *dst)
{
	u8 b;
	u8 n = 0;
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
int DspParam30_Write(u8 *p)
{
	u8 r;
	r = DspParam_Write(0x30, p);
	if (r) {
		r = DspParam_Write(0x30, p);
		if (r)
			return -1;
	}
	return 0;
}

/* 0x3E47C - read the 6-byte record idx (1-based) at EEPROM 0x10C3 + 6 * (idx - 1) */
void EeRec10C3_Read(u8 idx, u8 *dst)
{
	u16 a;
	a = EeRec10C3_Addr(0x10C3 + (idx - 1) * 6);
	Eeprom_Read(dst, a, 6);
}

extern struct { u8 b[8]; u8 rtcSyncCnt; } g_stateFlags;   /* 0x100014B0 */
extern void maybe_Rtc_WriteCtrl89(void), maybe_Rtc_WriteSignature(void);   /* 0x24EE8 0x24E88 */
extern u8 g_productSN[], g_versionEe16[4];   /* 0x2007C102 */
extern void MemCopy16(u8 *dst, const u8 *src, u16 len);
extern void ProductSN_Save(void), Ee16_Save(void);   /* 0x256C0 0x4B130 */
extern u8 g_hexText[], g_dspUpgPacket[];   /* 0x100053EE 0x100053BC */
extern u8 Uart0_GetByte(u8 *p);
extern void Uart0_Send(void *uart, u8 *buf, u32 n);
extern void Rtc_SetTime(u8 *clk);
extern u8 likely_g_lastDateStamp[7];   /* 0x2007C0B4 */
extern u8 BcdTime_Invalid(u8 *t);
extern void Ee57_Default(void);
extern void I2cRtc_Restart(void), I2cRtc_Stop(void);
extern u8 I2cRtc_WriteByte(u8 b);
extern u8 g_countryValid;

/* 0x3D2E4 - select battery type t (< 7) and copy its name */
u8 BatType_Set(u16 t)
{
	if (t >= 7)
		return 1;
	g_batteryTypeSetting.type = t;
	MemCopyHalf(g_batteryTypeSetting.name, k_batTypes[g_batteryTypeSetting.type].s, 18);
	return 0;
}

/* 0x42DE8 - every third call: maybe_Rtc_WriteCtrl89, maybe_Rtc_WriteSignature and write the clock to the RTC */
void Rtc_SyncEvery3(void)
{
	if (++g_stateFlags.rtcSyncCnt >= 3) {
		g_stateFlags.rtcSyncCnt = 0;
		maybe_Rtc_WriteCtrl89();
		maybe_Rtc_WriteSignature();
		Rtc_WriteRegs(g_clockBcd, 0, 7);
	}
}

/* 0x504AC - Sofar FC 0x21 data: product serial number (14) and 4 bytes to g_versionEe16 */
void Sofar_Fn21_Data(u8 *d)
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
void HexPairs_ToBytes(u8 dst, u8 src, u8 n)
{
	u8 i = 0;
	__nop();
	for (; i < n; i++) {
		g_dspUpgPacket[dst] = (g_hexText[src] << 4) + g_hexText[src + 1];
		dst++;
		src += 2;
	}
}

/* 0x59462 */
u8 Xm_GetByte(u8 *p)
{
	if (Uart0_GetByte(p))
		return 0;
	return 1;
}

/* 0x59438 - up to n + 1 tries of Xm_GetByte */
u8 Xm_InByte(u32 n, u8 *p)
{
	u32 i = 1;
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
	u8 b;
	while (Xm_InByte(1000, &b) == 1)
		break;
}

/* 0x59478 - one byte to UART0 */
void Uart0_PutByte(u8 c)
{
	Uart0_Send((void *)0x4000C000, &c, 1);
}

/* 0x5948C */
void Xm_OutByte(u8 c)
{
	Uart0_PutByte(c);
}

/* 0x579BC */
void Rtc_SetFromClock(void)
{
	Rtc_SetTime(g_clockBcd);
}

/* 0x3D33C - load the 7-byte BCD time stamp at EEPROM 0x57 (mirror 0x4057); both bad -> default */
void Ee57Stamp_Load(void)
{
	Eeprom_Read(likely_g_lastDateStamp, 0x57, 7);
	if (BcdTime_Invalid(likely_g_lastDateStamp)) {
		Eeprom_Read(likely_g_lastDateStamp, 0x4057, 7);
		if (BcdTime_Invalid(likely_g_lastDateStamp))
			Ee57_Default();
	}
}

/* 0x57A9A - write register reg of the RTC chip (I2C address 0xA2); 0 ok */
u8 Rtc_WriteReg(u8 val, u8 reg)
{
	I2cRtc_Restart();
	if (I2cRtc_WriteByte(0xA2) == 0 && I2cRtc_WriteByte(reg) == 0) {
		I2cRtc_WriteByte(val);
		I2cRtc_Stop();
		return 0;
	}
	I2cRtc_Stop();
	return 1;
}

/* 0x56B74 - 1 when the country-valid marker (EEPROM 0x37 / 0x4037) is 0xA5 */
u8 CountryValid_Load(void)
{
	Eeprom_Read(&g_countryValid, 0x37, 1);
	if (g_countryValid != 0xA5) {
		Eeprom_Read(&g_countryValid, 0x4037, 1);
		if (g_countryValid != 0xA5)
			return 0;
		else
			return 1;
	} else {
		return 1;
	}
}
