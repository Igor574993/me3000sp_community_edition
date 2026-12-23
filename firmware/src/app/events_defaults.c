/* Functions 0x24F54..: events (Event_Raise, Event_Log, the fault output), setting defaults, the RTC
 * oscillator and RAM signature, the forced-charge request, the DSP update from the SD card and the
 * firmware stamp writer. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/ce.h"
#include "me3k/clock.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/lcd.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/fs.h"
#include "LPC17xx.h"

/* 0x24F54 - write the 8-byte firmware signature to its three copies */
void Eeprom_WriteFwStamp(void)
{
	Eeprom_Write(k_fwSignature, 0, 8);
	Eeprom_Write(k_fwSignature, EE_SIGNATURE_A, 8);
	Eeprom_Write(k_fwSignature, EE_SIGNATURE_B, 8);
}

/* 0x24F80 */
void SysInfo_PageHook(void)
{
}

/* 0x24F84 - battery type 6 */
void BatType_Default(void)
{
	g_bms.type = BATTYPE_DEFAULT;
	BatType_Save();
}

/* 0x24F98 - (saves with ModbusAddr_Save: firmware slip, kept as found) */
void Bms26_Default(void)
{
	g_bms.b26 = 1;
	ModbusAddr_Save();
}

/* 0x24FAC */
void ForceChargeState_Clear(void)
{
	g_forceChargeTimers[FORCECHG_IDLE] = 0;
	g_forceChargeTimers[FORCECHG_RUN] = 0;
	g_forceChargeTimers[FORCECHG_NOTFULL] = 0;
	ForceChargeState_Save();
}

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

/* 0x2502C */
void CountryCode_Default(void)
{
	g_countryCode = COUNTRY_GERMANY_VDE4105;
	CountryCode_Save();
}

/* 0x24910 - copy the BCD date/time without the week day: {sec, min, hour, mday, mon, year} */
void BcdTime_CopyNoWday(uint8_t *p)
{
	*p++ = g_clockBcd.sec;
	*p++ = g_clockBcd.min;
	*p++ = g_clockBcd.hour;
	*p++ = g_clockBcd.day;
	*p++ = g_clockBcd.month;
	*p = g_clockBcd.year;
}

/* 0x24558 - 1 when v is one of the g_watchedEventCount listed codes */
uint8_t Event_IsWatched(uint8_t v)
{
	uint8_t i;
	if (g_watchedEventCount == 0)
		return 0;
	for (i = 0; i < g_watchedEventCount; i++)
	{
		if (g_watchedEventCodes[i] == v)
			return 1;
	}
	return 0;
}

/* 0x24E64 - clear bit 7 of RTC register 0 (start the oscillator) */
void Rtc_StartOsc(void)
{
	uint8_t v;
	if (Rtc_ReadRegs(&v, RTC0_REG_SEC, 1) == 0)
		v &= ~RTC0_SEC_STOP;
	Rtc_WriteRegs(&v, RTC0_REG_SEC, 1);
}

/* 0x24E88 - clock chip type 0 (DS1307 style): 5E C7 01 into its RAM at 0x20..0x22 and 0x63 into the
 * control register 7. The three RAM bytes are only read back to see that two reads agree
 * (Rtc_ReadClockChecked) */
void Rtc0_WriteMarker(void)
{
	uint8_t v;
	v = 0x5E;
	Rtc_WriteRegs(&v, RTC0_RAM_MARKER, 1);
	v = 0xC7;
	Rtc_WriteRegs(&v, RTC0_RAM_MARKER + 1, 1);
	v = 0x01;
	Rtc_WriteRegs(&v, RTC0_RAM_MARKER + 2, 1);
	v = 0x63;
	Rtc_WriteRegs(&v, RTC0_REG_CONTROL, 1);
}

/* 0x24EC4 - set bit 7 of RTC register 0 */
void Rtc_StopOsc(void)
{
	uint8_t v;
	if (Rtc_ReadRegs(&v, RTC0_REG_SEC, 1) == 0)
		v |= RTC0_SEC_STOP;
	Rtc_WriteRegs(&v, RTC0_REG_SEC, 1);
}

/* 0x24EE8 - clock chip type 0: 0x20 and 0x45 into registers 8 and 9 (RAM in a DS1307; never read) */
void Rtc0_WriteRam89(void)
{
	uint8_t v;
	v = 0x20;
	Rtc_WriteRegs(&v, 0x08, 1);
	v = 0x45;
	Rtc_WriteRegs(&v, 0x09, 1);
}

/* 0x232A8 - log an event: {code, year, mon, mday, wday, hour, min, sec, 0x55, 0xAA} */
uint8_t Event_Log(uint8_t code)
{
	struct { uint8_t code; BcdClock_t t; uint8_t x[4]; } e;   /* 12-byte event record */
	uint8_t out[10];
	e.code = code;
	e.t = g_clockBcd;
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

/* 0x246E8 - update the master ('M') or slave ('S') DSP; P2.10 selects the slave */
uint8_t Dsp_Update(uint8_t which)
{
	uint8_t r = 1;
	if (which == 'M')
	{
		Uart1_Setup();
		LPC_GPIO2->FIOCLR = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
		r = DspUpg_Start(k_txtDspM);
	}
	else if (which == 'S')
	{
		Uart1_Setup();
		LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
		r = DspUpg_Start(k_txtDspS);
	}
	else
		LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	return r;
}

/* 0x2486C - 1 when the force-charge window (start..end, may wrap midnight) is >= 3 hours */
uint8_t ForceCharge_WindowLong(void)
{
	uint8_t t[4];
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

/* 0x24748 - force charge request (battery types 1 and 4) */
void ForceCharge_Request(void)
{
	int now = (g_clockBcd.hour << 8) | (g_clockBcd.min & 0xFF);   /* BCD hhmm */
	g_forceChargeStart = g_forceChargeTimeEe.start;
	g_forceChargeEnd = g_forceChargeTimeEe.end;
	if (g_bms.type == BATTYPE_GENERAL || g_bms.type == BATTYPE_PYLON)
	{
		if (g_invStatus.soc < 95)
		{
			if (g_invStatus.battV > 400)
				g_forceChargeTimers[FORCECHG_NOTFULL]++;
			if (g_forceChargeTimers[FORCECHG_NOTFULL] >= FORCECHG_NOTFULL_MAX)
			{
				g_forceChargeTimers[FORCECHG_NOTFULL] = FORCECHG_NOTFULL_MAX;
				g_forceChargeDue = 1;
			}
		}
		else
			g_forceChargeTimers[FORCECHG_NOTFULL] = 0;
		if (((g_forceChargeEnd > g_forceChargeStart && now <= g_forceChargeEnd && now >= g_forceChargeStart)
			|| (g_forceChargeEnd <= g_forceChargeStart && (now <= g_forceChargeEnd || now >= g_forceChargeStart)))
			&& g_forceChargeEn == SETTING_ON && g_forceChargeDue)
			g_forceChargeActive = 1;
		else
			g_forceChargeActive = 0;
	}
	else
	{
		g_forceChargeTimers[FORCECHG_NOTFULL] = 0;
		g_forceChargeDue = 0;
		g_forceChargeActive = 0;
	}
	g_forceChargeReqNew = g_forceChargeDue;
	if (g_forceChargeReqOld != g_forceChargeReqNew)
		ForceChargeDue_Save();
	g_forceChargeReqOld = g_forceChargeReqNew;
}
#include <stdio.h>
#include "me3k/hw.h"

typedef struct {
	uint8_t r0[3];
	Bits8_t fault1Hi;          /* +0x03 */
	uint8_t r4;
	Bits8_t fault2Hi;          /* +0x05 */
	uint8_t r6[4];
	Bits8_t fault5Lo;          /* +0x0A */
	uint8_t r0b[0x3B];
	uint8_t armFaults;         /* +0x46 bit 7 = armFaults.sdFault: no SD logging */
} InvFaultBytes_t;
/* A byte view of g_invStatus (me3k/inv_status.h) for single fault bits: +0x03 is the high byte of
 * fault1 (reg 0x201), +0x05 of fault2, +0x0A the low byte of fault5; bit N of a fault register is
 * fault ID N + 1 (docs/rs485-modbus.md). FaultOut_Update tests the overcurrent faults: fault1Hi.b2 / b3 /
 * b6 = IDs 11 HwBuckBoostOCP, 12 HwBatOCP, 15 HwAcOCP; fault2Hi.b2 / b4 / b5 / b6 = 27 BatOCP,
 * 29 SwOCPInstant, 30 BuckOCP, 31 AcRmsOCP; fault5Lo.b2 / b5 = 67 unrecoverBatOCP, 70
 * unrecoverOCPInstant. */
#define g_st (*(InvFaultBytes_t *)&g_invStatus)

/* 0x243D4 - event code raised (on) or cleared: event list, active list and SD log line */
uint8_t Event_Raise(uint8_t code, uint8_t on, uint8_t x, const char *name)
{
	uint8_t n;
	uint8_t r = 0;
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
				if (!((unsigned)g_st.armFaults >> 7))
					EventCsv_Add(buf, n);
			}
			else
				r = 1;
		}
		g_activeEventCodes[g_activeEvents.count] = code;
		if (g_activeEvents.count < ACTIVE_EVENTS_MAX - 1)
			g_activeEvents.count++;
		if (Event_IsWatched(code))
			SF_SET(b4, f3, 1);   /* CE_MODIFIED: SF_SET */
	}
	else
	{
		if (!((unsigned)g_st.armFaults >> 7) && x)
		{
			n = snprintf(buf, 40, "exit_%s", name);
			if (n > 40)
				n = 40;
			EventCsv_Add(buf, n);
		}
	}
	return r;
}

/* 0x244A0 - fault output P2.3: on while one of the faults is active (after 30 s off) */
void FaultOut_Update(uint8_t reset)
{
	if (reset)
		g_faultOutTimer = FAULTOUT_ON_S;
	if (g_st.fault1Hi.b6 || g_st.fault1Hi.b2 || g_st.fault1Hi.b3 || g_st.fault2Hi.b5 || g_st.fault2Hi.b6 || g_st.fault2Hi.b4
		|| g_st.fault2Hi.b2 || g_st.fault5Lo.b5 || g_st.fault5Lo.b2)
	{
		g_faultOutTimer++;
		if (g_faultOutTimer < FAULTOUT_ON_S)
			LPC_GPIO2->FIOSET = P2_FAULT_OUT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
		else
		{
			LPC_GPIO2->FIOCLR = P2_FAULT_OUT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
			g_faultOutTimer = FAULTOUT_ON_S;
		}
	}
	else
	{
		LPC_GPIO2->FIOCLR = P2_FAULT_OUT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
		g_faultOutTimer = 0;
	}
}

/* CE_MODIFIED (added): an update package without DSP files is the normal case (the community
 * update holds only the ARM image). The original then shows "Update DSP1 Fail!(3)" and
 * "Update DSP2 Fail!(3)", which reads like an error. When neither the .hex nor the .bin of a
 * DSP is on the card, say that it was skipped; every real failure keeps its message and
 * number (3 then means: the file is there but could not be read). */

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
static uint8_t s_dspUpdateFailed;

int Dsp_UpdateFailed(void)
{
	return s_dspUpdateFailed;
}

/* 0x2458C - update both DSPs from the SD card (.hex, else .bin) and show the results */
void Dsp_UpdateBothFromSd(void)
{
	uint8_t r = 0;
	uint8_t row = 2;   /* CE_MODIFIED: one row higher than the original (3), as in DspUpg_SendFile */
	char buf[56];   /* CE_MODIFIED: 40 in the original, 42 needed in Ukrainian */
	Uart1_Setup();
	LPC_GPIO2->FIOCLR = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	Sd_Mount();
	/* CE_MODIFIED: "DSP1 skipped" in place of a failure message when its file is not on the card or
	 * the user skips the DSPs; the else branch is the original */
	s_dspUpdateFailed = 0;
	if (Dsp_NoFileOnCard(k_pathDspMHex, k_pathDspMBin))
	{
		LCD_DrawText(0, row, "                           ", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, CE_Update_SkipDsp() ? "DSP1 skipped (up to date)" : "DSP1 skipped (no file)", 0);
	}
	else
	{
	r = DspUpg_SendFile(k_txtDspM, k_pathDspMHex, 0);
	if (r == DSPUPG_ERR_FILE)
		r = DspUpg_SendFile(k_txtDspM, k_pathDspMBin, 1);
	LCD_DrawText(0, row, "                           ", 0);
	if (r)
	{
		sprintf(buf, "%s(%1d)", g_txtUpdateDsp1Fail[g_language], r);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, buf, 0);
		s_dspUpdateFailed = 1;   /* CE_MODIFIED: remembered for the note after the update (Dsp_UpdateFailed) */
	}
	else
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtUpdateDsp1Ok[g_language], 0);
	}   /* CE_MODIFIED: the end of the else above */
	row++;
	SoftDelay(100);
	LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	if (Dsp_NoFileOnCard(k_pathDspSHex, k_pathDspSBin))   /* CE_MODIFIED: the same for DSP2 */
	{
		LCD_DrawText(0, row, "                           ", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, CE_Update_SkipDsp() ? "DSP2 skipped (up to date)" : "DSP2 skipped (no file)", 0);
		return;
	}
	/* CE_MODIFIED: clear the receive buffer before DSP2. With .bin files DspUpg_SendFile does not
	 * read DSP1's answer to its last record; that answer (3A 02 00 C4, seen on an inverter) was
	 * taken for DSP2's reply to the start, and the transfer ran one answer behind until a record
	 * was lost: "Update DSP2 Fail!(8)", the next run usually fine. Nothing has been sent to DSP2
	 * yet, so only stale bytes go; the bytes sent to the DSPs are unchanged. */
	SoftDelay(20);
	Uart1_FlushRx();
	r = DspUpg_SendFile(k_txtDspS, k_pathDspSHex, 0);
	if (r == DSPUPG_ERR_FILE)
		r = DspUpg_SendFile(k_txtDspS, k_pathDspSBin, 1);
	LCD_DrawText(0, row, "                           ", 0);
	if (r)
	{
		sprintf(buf, "%s(%1d)", g_txtUpdateDsp2Fail[g_language], r);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, buf, 0);
		s_dspUpdateFailed = 1;   /* CE_MODIFIED: remembered for the note after the update (Dsp_UpdateFailed) */
	}
	else
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtUpdateDsp2Ok[g_language], 0);
}