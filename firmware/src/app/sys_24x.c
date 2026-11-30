/* More setting defaults (0x24F54..0x2503F) and the firmware stamp writer. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern const char k_fwSignature[];   /* 0x59DCC "P01651951.1301.1325" */

/* 0x24F54 - write the 8-byte firmware signature to its three copies */
void Eeprom_WriteFwStamp(void)
{
	Eeprom_Write(k_fwSignature, 0, 8);
	Eeprom_Write(k_fwSignature, 0x3FF8, 8);
	Eeprom_Write(k_fwSignature, 0x7FF0, 8);
}

/* 0x24F80 */
void Nop_24f80(void)
{
}

typedef struct {
	u16 type;
	u8 b02[0x24];
	u8 f26;
} BmsDef_t;
extern BmsDef_t g_bms;
extern void BatType_Save(void), ModbusAddr_Save(void), Ee_Save13A0(void), CtCalib_Save(void);
extern void CtDirection_Save(void), AntiReflux_SaveAll(void), CountryCode_Save(void);

/* 0x24F84 - battery type 6 */
void BatType_Default6(void)
{
	g_bms.type = BATTYPE_DEFAULT;
	BatType_Save();
}

/* 0x24F98 - (saves with ModbusAddr_Save: firmware slip, kept as found) */
void Bms26_Default(void)
{
	g_bms.f26 = 1;
	ModbusAddr_Save();
}

extern u16 maybe_g_forceChargeState[3];   /* 0x2007C16C */

/* 0x24FAC */
void Ee13A0_Clear(void)
{
	maybe_g_forceChargeState[0] = 0;
	maybe_g_forceChargeState[1] = 0;
	maybe_g_forceChargeState[2] = 0;
	Ee_Save13A0();
}

extern u16 g_ctCalib;
extern u8 g_ctDirection;

/* 0x24FC4 */
void CtCalib_Default(void)
{
	g_ctCalib = 0;
	CtCalib_Save();
}

/* 0x24FD8 */
void CtDirection_Default(void)
{
	g_ctDirection = 0;
	CtDirection_Save();
}

extern u8 g_meterCtrl, g_antiRefluxEn, g_hardRefluxEn;
extern u16 g_antiRefluxPower, g_hardRefluxPower;

/* 0x24FEC - anti-reflux defaults: meter off, 3000 W, disabled */
void AntiReflux_Default(void)
{
	g_meterCtrl = SETTING_OFF;
	g_antiRefluxPower = 3000;
	g_antiRefluxEn = 0;
	g_hardRefluxPower = 3000;
	g_hardRefluxEn = 0;
	AntiReflux_SaveAll();
}

extern u8 g_countryCode;

/* 0x2502C */
void CountryCode_Default(void)
{
	g_countryCode = 0;
	CountryCode_Save();
}

extern u8 g_clockBcd[7];   /* 0x2007C0A6 */

/* 0x24910 - copy the BCD date/time without the week day: {sec, min, hour, mday, mon, year} */
void BcdTime_CopyNoWday(u8 *p)
{
	*p++ = g_clockBcd[0];
	*p++ = g_clockBcd[1];
	*p++ = g_clockBcd[2];
	*p++ = g_clockBcd[4];
	*p++ = g_clockBcd[5];
	*p = g_clockBcd[6];
}

extern u8 g_fc38Len;   /* 0x2007C0A4 */
extern u8 g_fc38Data[];   /* 0x10000E48 */

/* 0x24558 - 1 when v is one of the g_fc38Len listed codes */
u8 Code_InList(u8 v)
{
	u8 i;
	if (g_fc38Len == 0)
		return 0;
	for (i = 0; i < g_fc38Len; i++)
	{
		if (g_fc38Data[i] == v)
			return 1;
	}
	return 0;
}

extern int Rtc_ReadRegs(u8 *buf, u8 reg, u8 n);   /* RTC chip register read */
extern int Rtc_WriteRegs(u8 *buf, u8 reg, u8 n);   /* RTC chip register write */

/* 0x24E64 - clear bit 7 of RTC register 0 (start the oscillator) */
void Rtc_StartOsc(void)
{
	u8 v;
	if (Rtc_ReadRegs(&v, 0, 1) == 0)
		v &= 0x7F;
	Rtc_WriteRegs(&v, 0, 1);
}

/* 0x24E88 */
void maybe_Rtc_WriteSignature(void)
{
	u8 v;
	v = 0x5E;
	Rtc_WriteRegs(&v, 0x20, 1);
	v = 0xC7;
	Rtc_WriteRegs(&v, 0x21, 1);
	v = 0x01;
	Rtc_WriteRegs(&v, 0x22, 1);
	v = 0x63;
	Rtc_WriteRegs(&v, 0x07, 1);
}

/* 0x24EC4 - set bit 7 of RTC register 0 */
void Rtc_StopOsc(void)
{
	u8 v;
	if (Rtc_ReadRegs(&v, 0, 1) == 0)
		v |= 0x80;
	Rtc_WriteRegs(&v, 0, 1);
}

/* 0x24EE8 */
void maybe_Rtc_WriteCtrl89(void)
{
	u8 v;
	v = 0x20;
	Rtc_WriteRegs(&v, 0x08, 1);
	v = 0x45;
	Rtc_WriteRegs(&v, 0x09, 1);
}
typedef struct { u8 b[7]; } BcdTime7_t;
#define g_time7 (*(BcdTime7_t *)&g_clockBcd)
extern u8 EventLog_Add(u8 *rec);

/* 0x232A8 - log an event: {code, year, mon, mday, wday, hour, min, sec, 0x55, 0xAA} */
u8 Event_Log(u8 code)
{
	struct { u8 code; BcdTime7_t t; u8 x[4]; } e;   /* 12-byte event record */
	u8 out[10];
	e.code = code;
	e.t = g_time7;
	out[0] = e.code;
	out[1] = e.t.b[6];
	out[2] = e.t.b[5];
	out[3] = e.t.b[4];
	out[4] = e.t.b[3];
	out[5] = e.t.b[2];
	out[6] = e.t.b[1];
	out[7] = e.t.b[0];
	out[8] = 0x55;
	out[9] = 0xAA;
	EventLog_Add(out);
	return 1;
}
typedef struct {
	volatile uint32_t FIODIR;
	uint32_t RESERVED0[3];
	volatile uint32_t FIOMASK;
	volatile uint32_t FIOPIN;
	volatile uint32_t FIOSET;
	volatile uint32_t FIOCLR;
} GPIO_T;
#define GPIO2 ((GPIO_T *)0x2009C040)
extern void Uart1_Setup(void);
extern u8 DspUpg_Start(const char *name);
extern const char k_txtDspM[], k_txtDspS[];   /* 0x62D74 0x62D79 "FDSPM", "FDSPS" (DSP firmware file tags) */

/* 0x246E8 - update the master ('M') or slave ('S') DSP; P2.10 selects the slave */
u8 Dsp_Update(u8 which)
{
	u8 r = 1;
	if (which == 'M')
	{
		Uart1_Setup();
		GPIO2->FIOCLR |= 1 << 10;
		r = DspUpg_Start(k_txtDspM);
	}
	else if (which == 'S')
	{
		Uart1_Setup();
		GPIO2->FIOSET |= 1 << 10;
		r = DspUpg_Start(k_txtDspS);
	}
	else
		GPIO2->FIOSET |= 1 << 10;
	return r;
}
extern u16 g_forceChargeTime[4];
extern u16 g_forceChargeStart, g_forceChargeEnd;   /* 0x2007C23C 0x2007C23E force charge start / end as BCD hhmm */
extern u8 BinToBcd(u8 v);                /* binary -> BCD */

/* 0x2486C - 1 when the force-charge window (start..end, may wrap midnight) is >= 3 hours */
u8 ForceCharge_WindowLong(void)
{
	u8 t[4];
	t[0] = g_forceChargeTime[0];
	t[1] = g_forceChargeTime[1];
	t[2] = g_forceChargeTime[2];
	t[3] = g_forceChargeTime[3];
	g_forceChargeStart = (BinToBcd(t[0]) << 8) | BinToBcd(t[1]);
	g_forceChargeEnd = (BinToBcd(t[2]) << 8) | BinToBcd(t[3]);
	if (g_forceChargeEnd >= g_forceChargeStart)
	{
		if (g_forceChargeEnd - g_forceChargeStart >= 0x300)
			return 1;
		else
			return 0;
	}
	else
	{
		if (0x2400 - g_forceChargeStart + g_forceChargeEnd >= 0x300)
			return 1;
		else
			return 0;
	}
}

typedef struct { u16 start; u16 f2; u16 end; } TimeWin_t;
extern TimeWin_t g_forceChargeTimeEe;   /* 0x2007C26E */
typedef struct {
	u8 b0[0x56];
	u16 f56;          /* +0x56 */
	u16 f58;          /* +0x58 SOC */
} Status14d6_t;
extern Status14d6_t g_invStatus;   /* 0x100014D6 */
extern u16 maybe_g_forceChargeState[3];   /* 0x2007C16C */
extern u8 g_forceChargeDue, g_forceChargeEn, g_forceChargeActive, g_forceChargeReqNew, g_forceChargeReqOld;   /* 0x2007C17E 0x2007C18E 0x2007C1B8 0x2007C1B9 */
extern void Ee_Save13BC(void);

/* 0x24748 - force charge request (battery types 1 and 4) */
void ForceCharge_Request(void)
{
	int now = (g_clockBcd[2] << 8) | (g_clockBcd[1] & 0xFF);   /* BCD hhmm */
	g_forceChargeStart = g_forceChargeTimeEe.start;
	g_forceChargeEnd = g_forceChargeTimeEe.end;
	if (g_bms.type == BATTYPE_GENERAL || g_bms.type == BATTYPE_PYLON)
	{
		if (g_invStatus.f58 < 95)
		{
			if (g_invStatus.f56 > 400)
				maybe_g_forceChargeState[2]++;
			if (maybe_g_forceChargeState[2] >= 43200)
			{
				maybe_g_forceChargeState[2] = 43200;
				g_forceChargeDue = 1;
			}
		}
		else
			maybe_g_forceChargeState[2] = 0;
		if (((g_forceChargeEnd > g_forceChargeStart && now <= g_forceChargeEnd && now >= g_forceChargeStart)
			|| (g_forceChargeEnd <= g_forceChargeStart && (now <= g_forceChargeEnd || now >= g_forceChargeStart)))
			&& g_forceChargeEn == SETTING_ON && g_forceChargeDue)
			g_forceChargeActive = 1;
		else
			g_forceChargeActive = 0;
	}
	else
	{
		maybe_g_forceChargeState[2] = 0;
		g_forceChargeDue = 0;
		g_forceChargeActive = 0;
	}
	g_forceChargeReqNew = g_forceChargeDue;
	if (g_forceChargeReqOld != g_forceChargeReqNew)
		Ee_Save13BC();
	g_forceChargeReqOld = g_forceChargeReqNew;
}
#include <stdio.h>

typedef struct { u8 b0 : 1, b1 : 1, b2 : 1, b3 : 1, b4 : 1, b5 : 1, b6 : 1, b7 : 1; } Bits8_t;
typedef struct {
	u8 b0[3];
	Bits8_t f3;         /* +0x03 */
	u8 b4;
	Bits8_t f5;         /* +0x05 */
	u8 b6[4];
	Bits8_t fa;         /* +0x0A */
	u8 b0b[0x3B];
	u8 f46;             /* +0x46 bit 7: SD logging off */
} Status14d6c_t;
#define g_st (*(Status14d6c_t *)&g_invStatus)
typedef struct { u8 b0[4]; Bits8_t f4; } Flags14b0b_t;
extern Flags14b0b_t g_stateFlags;   /* 0x100014B0 */
typedef struct { u8 b0; u8 count; } EvtCount_t;
extern EvtCount_t maybe_g_activeEvents;   /* 0x2007C358 */
extern u8 g_activeEventCodes[];   /* 0x1000147C */
extern u8 Code_InList(u8 v);
extern void likely_EventCsv_Add(const char *s, u8 n);

/* 0x243D4 - event code raised (on) or cleared: event list, active list and SD log line */
u8 Event_Raise(u8 code, u8 on, u8 x, const char *name)
{
	u8 n;
	u8 r = 0;
	char buf[40];
	if (on)
	{
		if (x == 0)
		{
			if (Event_Log(code))
			{
				n = snprintf(buf, 40, "%s_", name);
				if (n > 40)
					n = 40;
				if (!((unsigned)g_st.f46 >> 7))
					likely_EventCsv_Add(buf, n);
			}
			else
				r = 1;
		}
		g_activeEventCodes[maybe_g_activeEvents.count] = code;
		if (maybe_g_activeEvents.count < 49)
			maybe_g_activeEvents.count++;
		if (Code_InList(code))
			g_stateFlags.f4.b3 = 1;
	}
	else
	{
		if (!((unsigned)g_st.f46 >> 7) && x)
		{
			n = snprintf(buf, 40, "exit_%s", name);
			if (n > 40)
				n = 40;
			likely_EventCsv_Add(buf, n);
		}
	}
	return r;
}

extern u8 g_faultOutTimer;   /* 0x2007C35D */

/* 0x244A0 - fault output P2.3: on while one of the faults is active (after 30 s off) */
void FaultOut_Update(u8 reset)
{
	if (reset)
		g_faultOutTimer = 30;
	if (g_st.f3.b6 || g_st.f3.b2 || g_st.f3.b3 || g_st.f5.b5 || g_st.f5.b6 || g_st.f5.b4
		|| g_st.f5.b2 || g_st.fa.b5 || g_st.fa.b2)
	{
		g_faultOutTimer++;
		if (g_faultOutTimer < 30)
			GPIO2->FIOSET |= 1 << 3;
		else
		{
			GPIO2->FIOCLR |= 1 << 3;
			g_faultOutTimer = 30;
		}
	}
	else
	{
		GPIO2->FIOCLR |= 1 << 3;
		g_faultOutTimer = 0;
	}
}
extern void Sd_Mount(void);
extern u8 DspUpg_SendFile(const char *tag, const char *path, u8 bin);   /* 0x4F274 */
extern const char k_pathDspMHex[], k_pathDspMBin[], k_pathDspSHex[], k_pathDspSBin[];   /* 0x62D7E 0x62DB2 0x62D98 0x62DCC DSPM/DSPS .hex/.bin paths */
extern const char *g_txtUpdateDsp1Fail[], *g_txtUpdateDsp1Ok[], *g_txtUpdateDsp2Fail[], *g_txtUpdateDsp2Ok[];   /* 0x2007DA20 0x2007DA70 0x2007D9F8 0x2007DA48 */
extern u8 g_language;
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void LCD_DrawTextAligned(u8 mode, u8 col, u8 row, const char *s, u8 inv);
extern void SoftDelay(u16 n);

#ifndef __CC_ARM
/* Community Edition: an update package without DSP files is the normal case (the community
 * update holds only the ARM image). The original then shows "Update DSP1 Fail!(3)" and
 * "Update DSP2 Fail!(3)", which reads like an error. When neither the .hex nor the .bin of a
 * DSP is on the card, say that it was skipped; every real failure keeps its message and
 * number (3 then means: the file is there but could not be read). */
typedef struct { u8 b[0x118]; } FILINFO_t;
extern int f_stat(const char *path, FILINFO_t *fno);

extern int CE_Update_SkipDsp(void);   /* gcc/port/ce_menu.c: this update leaves the DSPs alone */

/* 1 when neither file of a DSP is on the card, and also when the user chose to skip the DSP
 * update (Community Edition to Community Edition, DSPs already on the right version): the
 * files are then treated as absent, so that this is the same path as a card without them. */
static int Dsp_NoFileOnCard(const char *hex, const char *bin)
{
	FILINFO_t fno;

	if (CE_Update_SkipDsp())
		return 1;
	return f_stat(hex, &fno) != 0 && f_stat(bin, &fno) != 0;
}

/* 1 when a file for at least one DSP is on the card: a DSP update will follow */
int Dsp_AnyFileOnCard(void)
{
	Sd_Mount();
	return !Dsp_NoFileOnCard(k_pathDspMHex, k_pathDspMBin) || !Dsp_NoFileOnCard(k_pathDspSHex, k_pathDspSBin);
}

/* 1 when the last Dsp_UpdateBothFromSd ended with a failure line for a DSP (a missing file is
 * not one). Only read for the note on the update screen; the update does not depend on it. */
static u8 s_dspUpdateFailed;

int Dsp_UpdateFailed(void)
{
	return s_dspUpdateFailed;
}
#endif

/* 0x2458C - update both DSPs from the SD card (.hex, else .bin) and show the results */
void Dsp_UpdateBothFromSd(void)
{
	u8 r = 0;
#ifndef __CC_ARM
	u8 row = 2;   /* Community Edition: one row higher than the original, as in DspUpg_SendFile */
#else
	u8 row = 3;
#endif
	char buf[40];
	Uart1_Setup();
	GPIO2->FIOCLR |= 1 << 10;
	Sd_Mount();
#ifndef __CC_ARM
	s_dspUpdateFailed = 0;
	if (Dsp_NoFileOnCard(k_pathDspMHex, k_pathDspMBin))
	{
		LCD_DrawText(0, row, "                           ", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, CE_Update_SkipDsp() ? "DSP1 skipped (up to date)" : "DSP1 skipped (no file)", 0);
	}
	else
	{
#endif
	r = DspUpg_SendFile(k_txtDspM, k_pathDspMHex, 0);
	if (r == DSPUPG_ERR_FILE)
		r = DspUpg_SendFile(k_txtDspM, k_pathDspMBin, 1);
	LCD_DrawText(0, row, "                           ", 0);
	if (r)
	{
		sprintf(buf, "%s(%1d)", g_txtUpdateDsp1Fail[g_language], r);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, buf, 0);
#ifndef __CC_ARM
		s_dspUpdateFailed = 1;
#endif
	}
	else
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtUpdateDsp1Ok[g_language], 0);
#ifndef __CC_ARM
	}
#endif
	row++;
	SoftDelay(100);
	GPIO2->FIOSET |= 1 << 10;
#ifndef __CC_ARM
	if (Dsp_NoFileOnCard(k_pathDspSHex, k_pathDspSBin))
	{
		LCD_DrawText(0, row, "                           ", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, CE_Update_SkipDsp() ? "DSP2 skipped (up to date)" : "DSP2 skipped (no file)", 0);
		return;
	}
#endif
	r = DspUpg_SendFile(k_txtDspS, k_pathDspSHex, 0);
	if (r == DSPUPG_ERR_FILE)
		r = DspUpg_SendFile(k_txtDspS, k_pathDspSBin, 1);
	LCD_DrawText(0, row, "                           ", 0);
	if (r)
	{
		sprintf(buf, "%s(%1d)", g_txtUpdateDsp2Fail[g_language], r);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, buf, 0);
#ifndef __CC_ARM
		s_dspUpdateFailed = 1;
#endif
	}
	else
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtUpdateDsp2Ok[g_language], 0);
}