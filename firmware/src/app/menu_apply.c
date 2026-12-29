/* Apply handlers of the setting editors (0x2BA64..0x2D0FF, partly): take g_numEdit.value, check
 * it, store it into the setting, save, show the result, reinstall the screen's keys.
 * docs\settings.md has the setting <-> RAM <-> EEPROM table. */
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/bms.h"
#include "me3k/ce.h"
#include "me3k/clock.h"
#define g_touEditDigitsU8 ((uint8_t *)g_touEditDigits)   /* g_touEditDigits as unsigned digits (me3k/ui.h
                                                            * declares them int8_t, the digit editor's view) */

/* Battery Capacity 1..999 Ah */
void Bat_ApplyCapacity(void)
{
	uint8_t row, col;

	col = 10;
	row = 3;
	uint16_t v;

	if (!NumEdit_Step(col, row, NUMEDIT_OK, "Ah")) {
		v = g_numEdit.value;
		if (v < 1000) {
			g_batteryTypeSetting.capacity = v;
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		/* CE_MODIFIED: Back closes the message like OK (Sofar: Back did nothing) */
		g_menu[0].ok = g_menu[0].back = Menu_BackToSettingsList;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* Max Discharge(A) x0.01, max 70.00 */
void Bat_ApplyMaxDischargeA(void)
{
	uint8_t row = 3;
	uint16_t v;

	if (!NumEdit_Step(10, row, NUMEDIT_OK, "A")) {
		v = g_numEdit.value;
		if (v <= 7000) {
			g_batteryTypeSetting.maxDischargeA = v;
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		/* CE_MODIFIED: Back closes the message like OK (Sofar: Back did nothing) */
		g_menu[0].ok = g_menu[0].back = BatMaxDischargeA_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* Set ForceCharge Enable: option 0 = off (0xAA), 1 = on (0x55) */
void ForceCharge_ApplyEnable(void)
{
	g_forceChargeEn = g_numEdit.value ? SETTING_ON : SETTING_OFF;
	ForceChargeEn_Save();
	Msg_SetOk();
	/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
	g_menu[0].ok = g_menu[0].back = ForceChargeEn_Back;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
}

/* CTpv Scale Factor */
void Ctpv_ApplyScale(void)
{
	g_ctpvScale = g_numEdit.value;
	CtpvScale_Save();
	g_menuSel = 0;
	g_menu[0].ok = g_menu[0].back = Menu_Back;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
	Msg_SetOk();
}

/* battery-parameter apply with an upper limit / a range (same code in the original, per field) */
#define BAT_APPLY_MAX(name, unit, hi, field, next) \
void name(void) \
{ \
	uint8_t row = 3; \
	uint16_t v; \
	if (!NumEdit_Step(10, row, NUMEDIT_OK, unit)) { \
		v = g_numEdit.value; \
		if (v <= (hi)) { \
			g_batteryTypeSetting.field = v; \
			Msg_SetOk(); \
		} else { \
			Msg_SetDisabled(); \
		} \
		g_menuSel = 0; \
		/* CE_MODIFIED: Back closes the message like OK (Sofar: Back did nothing) */ \
		g_menu[0].ok = g_menu[0].back = next; \
		g_menu[0].down = g_menu[0].up = Menu_Nop; \
	} \
}

#define BAT_APPLY_RANGE(name, unit, lo, hi, field, next) \
void name(void) \
{ \
	uint8_t row = 3; \
	uint16_t v; \
	if (!NumEdit_Step(10, row, NUMEDIT_OK, unit)) { \
		v = g_numEdit.value; \
		if (v >= (lo) && v <= (hi)) { \
			g_batteryTypeSetting.field = v; \
			Msg_SetOk(); \
		} else { \
			Msg_SetDisabled(); \
		} \
		g_menuSel = 0; \
		/* CE_MODIFIED: Back closes the message like OK (Sofar: Back did nothing) */ \
		g_menu[0].ok = g_menu[0].back = next; \
		g_menu[0].down = g_menu[0].up = Menu_Nop; \
	} \
}

BAT_APPLY_MAX(Bat_ApplyOverVProt, "V", 593, overVProt, BatOverVProt_Back)          /* Over(V)Protection <= 59.3 V */
BAT_APPLY_MAX(Bat_ApplyMaxChargeA, "A", 6500, maxChargeA, BatMaxChargeA_Back)        /* Max Charge(A) <= 65.00 A */
BAT_APPLY_RANGE(Bat_ApplyEmptyV, "V", 4250, 5400, emptyV, BatEmptyV_Back)    /* Empty Discharged(V) 42.50..54.00 */
BAT_APPLY_RANGE(Bat_ApplyFullV, "V", 4701, 5890, fullV, BatFullV_Back)     /* Full Charged(V) 47.01..58.90 */

#define BAT_KNOWN_TYPE(t) ((t) == BATTYPE_AMASS || (t) == BATTYPE_PYLON || (t) == BATTYPE_ALPHA || (t) == BATTYPE_LG || (t) == BATTYPE_GENERAL || (t) == BATTYPE_DOWELL)

/* Max Charge(V) <= 58.9 V (both branches are the same in the original) */
void Bat_ApplyMaxChargeV(void)
{
	uint8_t row = 3;
	uint16_t v;

	if (!NumEdit_Step(10, row, NUMEDIT_OK, "V")) {
		v = g_numEdit.value;
		if (BAT_KNOWN_TYPE(g_batteryTypeSetting.type)) {
			if (v <= 589) {
				g_batteryTypeSetting.maxChargeV = v;
				Msg_SetOk();
			} else {
				Msg_SetDisabled();
			}
			g_menuSel = 0;
			/* CE_MODIFIED: Back closes the message like OK (Sofar: Back did nothing) */
			g_menu[0].ok = g_menu[0].back = BatMaxChargeV_Back;
			g_menu[0].down = g_menu[0].up = Menu_Nop;
		} else {
			if (v <= 589) {
				g_batteryTypeSetting.maxChargeV = v;
				Msg_SetOk();
			} else {
				Msg_SetDisabled();
			}
			g_menuSel = 0;
			/* CE_MODIFIED: Back closes the message like OK (Sofar: Back did nothing) */
			g_menu[0].ok = g_menu[0].back = BatMaxChargeV_Back;
			g_menu[0].down = g_menu[0].up = Menu_Nop;
		}
	}
}

/* Min Discharge(V): 47.0..52.0 V for known types, else 43.5..54.0 V */
void Bat_ApplyMinDischargeV(void)
{
	uint8_t row = 3;
	uint16_t v;

	if (!NumEdit_Step(10, row, NUMEDIT_OK, "V")) {
		v = g_numEdit.value;
		if (BAT_KNOWN_TYPE(g_batteryTypeSetting.type)) {
			if (v >= 470 && v <= 520) {
				g_batteryTypeSetting.minDischargeV = v;
				Msg_SetOk();
			} else {
				Msg_SetDisabled();
			}
		} else {
			if (v > 434 && v <= 540) {
				g_batteryTypeSetting.minDischargeV = v;
				Msg_SetOk();
			} else {
				Msg_SetDisabled();
			}
		}
		g_menuSel = 0;
		/* CE_MODIFIED: Back closes the message like OK (Sofar: Back did nothing) */
		g_menu[0].ok = g_menu[0].back = BatMinDischargeV_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* Low(V)Protection: 46.0..54.0 V for known types, else 42.5..54.0 V */
void Bat_ApplyLowVProt(void)
{
	uint16_t v;
	uint16_t lo, hi;
	uint8_t row = 3;

	if (!NumEdit_Step(10, row, NUMEDIT_OK, "V")) {
		v = g_numEdit.value;
		if (BAT_KNOWN_TYPE(g_batteryTypeSetting.type)) {
			lo = 460;
			hi = 540;
		} else {
			lo = 425;
			hi = 540;
		}
		if (v >= lo && v <= hi) {
			g_batteryTypeSetting.lowVProt = v;
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		/* CE_MODIFIED: Back closes the message like OK (Sofar: Back did nothing) */
		g_menu[0].ok = g_menu[0].back = BatLowVProt_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* export limits to the DSP (internal link command 3): power big-endian, AA AA = limit off */
#define ANTIREFLUX_SEND(buf) \
	if (!g_antiRefluxEn) { \
		buf[1] = buf[0] = 0xAA; \
	} else { \
		buf[0] = g_antiRefluxPower >> 8; \
		buf[1] = g_antiRefluxPower; \
	} \
	if (!g_hardRefluxEn) { \
		buf[3] = buf[2] = 0xAA; \
	} else { \
		buf[2] = g_hardRefluxPower >> 8; \
		buf[3] = g_hardRefluxPower; \
	} \
	InternalLink_SendLocked(DSPVARS_ANTI_REFLUX, buf, 4); \
	AntiReflux_SaveAll(); \
	Msg_SetOk(); \
	g_menu[0].ok = g_menu[0].back = Menu_Back; \
	g_menu[0].up = g_menu[0].down = Menu_Nop

/* Anti Reflux Control on/off */
void AntiReflux_ApplyEnable(void)
{
	uint8_t buf[4];

	g_antiRefluxEn = g_numEdit.value;
	ANTIREFLUX_SEND(buf);
}

/* Reflux Power */
void AntiReflux_ApplyPower(void)
{
	uint8_t buf[4];

	g_antiRefluxPower = g_numEdit.value;
	ANTIREFLUX_SEND(buf);
}

/* Hard Anti Reflux Control on/off */
void AntiReflux_ApplyHardEnable(void)
{
	uint8_t buf[4];

	g_hardRefluxEn = g_numEdit.value;
	ANTIREFLUX_SEND(buf);
}

/* Hard Reflux Power */
void AntiReflux_ApplyHardPower(void)
{
	uint8_t buf[4];

	g_hardRefluxPower = g_numEdit.value;
	ANTIREFLUX_SEND(buf);
}

/* ---- PCC limitation scheme (g_pccCfg) ---- */

#define PCC_DONE() \
	g_menu[0].ok = g_menu[0].back = Menu_Back; \
	g_menu[0].up = g_menu[0].down = Menu_Nop

/* Device type */
void Pcc_ApplyDeviceType(void)
{
	if (g_pccCfg.flags.locked || g_pccCfg.state == PCCSTATE_LOW_POWER) {
		Msg_SetDisabled();
	} else {
		if (g_numEdit.value == 1)
			g_pccCfg.deviceType = 1;
		else
			g_pccCfg.deviceType = 0;
		Pcc_SaveDeviceType();
		Msg_SetOk();
	}
	PCC_DONE();
}

/* Lock flag bit cleared */
void Pcc_ApplyLockFlagClear(void)
{
	if (g_numEdit.value == 1) {
		if (!g_pccCfg.deviceType) {
			g_pccCfg.lockClearReq = 1;
			Msg_SetOk();
		} else if (g_pccCfg.deviceType == 1 && !g_pccCfg.f0f) {
			g_pccCfg.lockClearReq = 1;
			Msg_SetOk();
		} else {
			g_pccCfg.lockClearReq = 0;
			Msg_SetDisabled();
		}
	} else {
		g_pccCfg.lockClearReq = 0;
		Msg_SetDisabled();
	}
	PCC_DONE();
}

/* Reset flag bit */
void Pcc_ApplyResetFlag(void)
{
	if (g_numEdit.value == 1 && g_pccCfg.state == PCCSTATE_LOW_POWER && !g_pccCfg.flags.locked && !g_pccCfg.f0f &&
	    !g_pccCfg.deviceType) {
		if (g_pccCfg.resetCount >= 3 && g_pccCfg.flags.lockEn) {
			g_pccCfg.flags.byte |= PCCFL_LOCKED;
			Msg_SetDisabled();
		} else {
			g_pccCfg.resetReq = 1;
			g_pccCfg.flags.byte |= PCCFL_RESET;
			Msg_SetOk();
		}
	} else {
		g_pccCfg.resetReq = 0;
		Msg_SetDisabled();
	}
	PCC_DONE();
}

/* PCC Limit bit */
void Pcc_ApplyLimitBit(void)
{
	if (!g_pccCfg.flags.locked) {
		if (g_numEdit.value == 1)
			g_pccCfg.flags.byte |= PCCFL_LIMIT_ON;
		else
			g_pccCfg.flags.byte &= ~PCCFL_LIMIT_ON;
		g_pccCfg.changed = 1;
		Pcc_SaveFlags();
		Msg_SetOk();
	} else {
		Msg_SetDisabled();
	}
	PCC_DONE();
}

/* Lock enable bit */
void Pcc_ApplyLockEnable(void)
{
	if (g_pccCfg.flags.locked || g_pccCfg.state == PCCSTATE_LOW_POWER) {
		Msg_SetDisabled();
	} else {
		if (g_numEdit.value == 1)
			g_pccCfg.flags.byte |= PCCFL_LOCK_EN;
		else
			g_pccCfg.flags.byte &= ~PCCFL_LOCK_EN;
		Pcc_SaveFlags();
		Msg_SetOk();
	}
	PCC_DONE();
}

/* Settings -> Auto Test: open the autotest screen */
void Menu_Settings_OkAutoTest(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_AutoTest();
}

/* Baudrate editor Up/Down */
void Comm_BaudUpDown(void)
{
	uint8_t row = 3;

	switch (g_key) {
	case KEY_UP: NumEdit_StepOption(9, row + 1, NUMEDIT_UP, (const char *)g_txtBaud); break;
	case KEY_DOWN: NumEdit_StepOption(9, row + 1, NUMEDIT_DOWN, (const char *)g_txtBaud); break;
	default: break;
	}
}

/* Work Mode Set -> Auto Mode */
void WorkMode_ApplyAuto(void)
{
	g_menuSel = 0;
	if (!WorkMode_Set(WORKMODE_AUTO))
		Msg_SetOk();
	else
		Msg_SetDisabled();
	g_menu[0].ok = g_menu[0].back = Menu_WorkMode;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
}

void TimingEdit_Next(void)
{
	g_menuSel++;
	TouEdit_DrawRows();
}

/* Work Mode Set -> Timing Mode. CE_MODIFIED: not reached (OK of Sofar's editor, TimingEdit_Open, which has no caller);
 * WorkMode_Set(2) no longer takes the values from that editor's digits */
void WorkMode_ApplyTiming(void)
{
	g_menuSel = 0;
	if (!WorkMode_Set(WORKMODE_TIMING))
		Msg_SetOk();
	else
		Msg_SetDisabled();
	/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
	g_menu[0].ok = g_menu[0].back = WorkModeTiming_Back;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
}

/* Work Mode Set -> Time-of-use Mode */
void WorkMode_ApplyTou(void)
{
	g_menuSel = 0;
	g_menu[0].ok = g_menu[0].back = Menu_WorkMode;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	if (!WorkMode_Set(WORKMODE_TIME_OF_USE))
		Msg_SetOk();
	else
		Menu_WorkMode();
}

/* CT Direction: tell the DSP (internal link command 1), then save */
void CtDir_Apply(void)
{
	uint32_t v = (uint8_t)g_numEdit.value;

	g_uiPeriodicFn = 0;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	if (!InternalLink_SendLocked(DSPVARS_CT_DIRECTION, (uint8_t *)&v, 1)) {
		g_ctDirection = g_numEdit.value;
		CtDirection_Save();
		Msg_SetOk();
	} else {
		Msg_SetDisabled();
	}
	g_menu[0].ok = g_menu[0].back = Menu_CtDirection;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
}

/* Set EPS Changeover Time 1..600 */
void EpsChangeover_Apply(void)
{
	uint8_t row = 3;
	uint16_t v;

	if (!NumEdit_Step(12, row + 1, NUMEDIT_OK, "s")) {
		v = g_numEdit.value;
		if (v > 0 && v <= 600) {
			g_epsChangeoverTime = v;
			EpsChangeoverTime_Save();
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
		g_menu[0].ok = g_menu[0].back = EpsChangeover_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* battery screen: remember the selected line, back to the brand screen for the access level */
void Bat_RememberLine(void)
{
	*(uint16_t *)((uint8_t *)&g_batteryTypeSetting + 0x34) = g_menuSel;
	NAV_POP_SEL();
	if (g_accessLevel == ACCESS_USER)
		Menu_BatteryParamList();
	else
		Menu_BatteryParamListFull();
}

/* PF Time Setting: OK moves to the next of 4 digits; on the last one assemble and check <= 1000 */
void PfTime_Apply(void)
{
	uint16_t v;

	if (g_menuSel <= 2) {
		g_menuSel++;
	} else {
		v = g_digitEdit[0] * 1000; v = v + g_digitEdit[1] * 100; v = v + g_digitEdit[2] * 10; v = v + g_digitEdit[3];
		if (v <= 1000) {
			g_pfTime = v;
			PfTime_Save();
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
		g_menu[0].ok = g_menu[0].back = PfTime_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* QV Time Setting: 2 BCD digits, <= 30 */
void QvTime_Apply(void)
{
	uint8_t v;

	if (g_menuSel == 0) {
		g_menuSel = 1;
	} else {
		v = g_digitEdit2[0]; v = (uint8_t)(v << 4); v |= g_digitEdit2[1];
		v = BcdToBin(v);
		if (v <= 30) {
			g_qvTime = v;
			QvTime_Save();
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
		g_menu[0].ok = g_menu[0].back = QvTime_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* Control 81.S1: read DSP parameter 0x32, set byte 1, write it back */
void Control81S1_Apply(void)
{
	uint8_t r = 0xFF;
	uint8_t buf[DSPPARAM_SIZE_LONG];   /* CE_MODIFIED: an own buffer, see BatSet_SendToDsp (original: g_dspParamBuf) */

	r = DspParam_Read(DSPPARAM_FREQ, buf);
	if (r) {
		Msg_SetDisabled();
		return;
	}
	buf[1] = g_ctrl81S1;
	r = DspParam_Write(DSPPARAM_FREQ, buf);
	if (r) {
		Msg_SetDisabled();
		return;
	}
	Msg_SetOk();
	g_menuSel = 0;
	/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
	g_menu[0].ok = g_menu[0].back = Control81S1_Back;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
}

/* Peak Shaving Mode: Charge Threshold (line 0), then Discharge Threshold; then switch to mode 4 */
void PeakShave_Apply(void)
{
	if (g_menuSel == 0) {
		g_peakShave.chargeThresh = g_numEdit.value;
		g_menuSel = 1;
		g_numEdit.value = g_peakShave.dischargeThresh;
		g_numEdit.row += 3;
		NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.unit);
	} else {
		g_peakShave.dischargeThresh = g_numEdit.value;
		if (!PeakShave_SendToDsp(1)) {
			WorkMode_Set(WORKMODE_PEAK_SHAVING);
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		g_menu[0].ok = g_menu[0].back = Menu_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* Set ForceChargeTime: 4 fields edited in turn, then saved */
void ForceChargeTime_Apply(void)
{
	g_forceChargeTime[g_menuSel] = g_numEdit.value;
	if (g_menuSel < 3) {
		g_menuSel++;
		g_numEdit.max = g_forceChargeTimeEdit[g_menuSel].max;
		g_numEdit.min = g_forceChargeTimeEdit[g_menuSel].min;
		g_numEdit.col = g_forceChargeTimeEdit[g_menuSel].col;
		g_numEdit.row = g_forceChargeTimeEdit[g_menuSel].row;
		g_numEdit.dec = 0;
		g_numEdit.value = g_forceChargeTime[g_menuSel];
		g_numEdit.unit = g_forceChargeTimeEdit[g_menuSel].unit;
		NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.unit);
	} else {
		if (!ForceChargeTime_Save())
			Msg_SetOk();
		else
			Msg_SetDisabled();
		/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
		g_menu[3].back = ForceChargeTime_Back2;
		g_menu[3].ok = ForceChargeTime_Back2;
		g_menu[3].up = Menu_Nop;
		g_menu[3].down = Menu_Nop;
	}
}

/* 0x300A0: clone of Menu_Settings_OkAutoTest (tools/clonegen.py) */
void Settings_OkEpsMode(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_TwoLineSettings();
}

/* 0x31664: clone of Menu_Settings_OkAutoTest (tools/clonegen.py) */
void Settings_OkWorkMode(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_WorkMode();
}

/* 0x33FB0: clone of Menu_Settings_OkAutoTest (tools/clonegen.py) */
void Settings_OkCommunication(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_Communication();
}

/* 0x3447C: clone of Comm_BaudUpDown (tools/clonegen.py) */
void CommParity_UpDown(void)
{
	uint8_t row = 3;

	switch (g_key) {
	case KEY_UP: NumEdit_StepOption(9, row + 1, NUMEDIT_UP, (const char *)g_txtParity); break;
	case KEY_DOWN: NumEdit_StepOption(9, row + 1, NUMEDIT_DOWN, (const char *)g_txtParity); break;
	default: break;
	}
}

/* 0x2950C - force charge time editor Back/step: previous field, or leave */
void ForceChargeTime_Back(void)
{
	if (NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_BACK, g_numEdit.unit) == 0)
	{
		if (g_menuSel > 0)
		{
			g_menuSel--;
			g_numEdit.max = g_forceChargeTimeEdit[g_menuSel].max;
			g_numEdit.min = g_forceChargeTimeEdit[g_menuSel].min;
			g_numEdit.col = g_forceChargeTimeEdit[g_menuSel].col;
			g_numEdit.row = g_forceChargeTimeEdit[g_menuSel].row;
			g_numEdit.dec = 0;
			g_numEdit.value = g_forceChargeTime[g_menuSel];
			g_numEdit.unit = g_forceChargeTimeEdit[g_menuSel].unit;
			NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.unit);
		}
		else
		{
			NAV_POP_SEL();
			Menu_BatteryParamListFull();
		}
	}
}

/* 0x29B08 - open the TOU slot editor on slot 0 (copied to g_touEditRec) */
void TouEdit_Open(void)
{
	uint8_t i;
	g_menuSel = 0;
	g_touEditIdx = 0;
	for (i = 0; i < 19; i++)
	{
		g_menu[i].back = TouEdit_Back;
		g_menu[i].ok = TouEdit_Ok;
		g_menu[i].down = g_menu[i].up = TouEdit_UpDown;
	}
	MemCopy16(g_touEditRec.b, g_touSchedule[g_touEditIdx].b, 36);
	TouEdit_DrawPage(1);
}

/* 0x29A0C - TOU slot editor Back: save the slot (field 0) or step back one field */
void TouEdit_Back(void)
{
	uint8_t done;
	if (g_menuSel == 0)
	{
		MemCopy16(g_touSchedule[g_touEditIdx].b, g_touEditRec.b, 36);
		WorkMode_ApplyTou();
	}
	else
	{
		if (k_touEditFields[g_menuSel].unit)
			done = NumEdit_Step(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, NUMEDIT_BACK, k_touEditFields[g_menuSel].unit) == 0;
		else
			done = NumEdit_StepOption(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, NUMEDIT_BACK, g_txtTouOptions[g_menuSel][g_language]) == 0;
		if (done)
		{
			g_touEditRec.h[g_menuSel - 1] = (uint16_t)g_numEdit.value;
			g_menuSel--;
			TouEdit_DrawPage(0);
		}
	}
}
#define TOU_STEP(mode) \
	if (k_touEditFields[g_menuSel].unit) \
		NumEdit_Step(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, mode, k_touEditFields[g_menuSel].unit); \
	else \
		NumEdit_StepOption(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, mode, g_txtTouOptions[g_menuSel][g_language]);

/* 0x2935C - TOU slot editor Up/Down; on field 0 it switches between the slots */
void TouEdit_UpDown(void)
{
	if (g_key == KEY_UP)
	{
		TOU_STEP(NUMEDIT_UP)
	}
	else if (g_key == KEY_DOWN)
	{
		TOU_STEP(NUMEDIT_DOWN)
	}
	if (g_menuSel == 0 && g_numEdit.value != g_touEditIdx)
	{
		MemCopy16(g_touSchedule[g_touEditIdx].b, g_touEditRec.b, 36);
		g_touEditIdx = g_numEdit.value;
		MemCopy16(g_touEditRec.b, g_touSchedule[g_touEditIdx].b, 36);
		TouEdit_DrawPage(1);
	}
}

#define TOU_DIGIT(k, c) \
	if ((k) == g_menuSel) \
		LCD_PutGlyphInv(g_timingCfg[i].col + (c), g_timingCfg[i].row, g_touEditDigitsU8[k]); \
	else \
		LCD_PutGlyph(g_timingCfg[i].col + (c), g_timingCfg[i].row, g_touEditDigitsU8[k]);

/* 0x29170 - draw the TOU editor digit rows: "hh:mm" time rows or 4-digit value rows */
void TouEdit_DrawRows(void)
{
	uint8_t i, j;
	for (i = 0; i < 6; i++)
	{
		if (g_timingCfg[i].kind != 0)
		{
			for (j = 0; j < 2; j++)
			{
				TOU_DIGIT(j + i * 4, j)
			}
			for (j = 4; j < 6; j++)
			{
				TOU_DIGIT(j + i * 4 - 2, j)
			}
			LCD_PutGlyph(g_timingCfg[i].col + 2, g_timingCfg[i].row, GLYPH_LOWER_H);
			LCD_PutGlyph(g_timingCfg[i].col + 3, g_timingCfg[i].row, GLYPH_BLANK);
			LCD_PutGlyph(g_timingCfg[i].col + 6, g_timingCfg[i].row, GLYPH_LOWER_M);
		}
		else
		{
			for (j = 0; j < 4; j++)
			{
				TOU_DIGIT(j + i * 4, j)
			}
			LCD_PutGlyph(g_timingCfg[i].col + 4, g_timingCfg[i].row, GLYPH_W);
		}
	}
}
int Tou_RuleInactive(BcdClock_t now);         /* 0 = the TOU rule is not active now */

#define TOU_FIELD(i, mode) \
	if (k_touEditFields[i].unit) \
		NumEdit_Step(k_touEditFields[i].b1, k_touEditFields[i].b0, mode, k_touEditFields[i].unit); \
	else \
		NumEdit_StepOption(k_touEditFields[i].b1, k_touEditFields[i].b0, mode, g_txtTouOptions[i][g_language]);

/* 0x289F4 - TOU slot editor: draw the page (redraw) and the selected field */
void TouEdit_DrawPage(uint8_t redraw)
{
	uint8_t i;
	if (redraw)
	{
		LCD_Clear();
		LCD_DrawText(0, 0, g_txtWorkMode[1][g_language], 0);
		LCD_FillPixelRow(0x10, 0xFF);
		LCD_DrawText(0, 1, g_txtUpdate[2][g_language], 0);
		LCD_FillPixelRow(0x21, 0xFF);
		LCD_DrawText(0, 2, g_txtUpdate[3][g_language], 0);
		LCD_FillPixelRow(0x43, 0xFF);
		LCD_DrawText(0, 4, g_txtUpdate[4][g_language], 0);
		LCD_FillPixelRow(0x65, 0xFF);
		LCD_DrawText(0, 6, g_txtUpdate[5][g_language], 0);
		for (i = 1; i < 19; i++)
		{
			g_numEdit.max = k_touEditFields[i].max;
			g_numEdit.min = k_touEditFields[i].min;
			g_numEdit.dec = 0;
			g_numEdit.value = g_touEditRec.h[i - 1];
			TOU_FIELD(i, NUMEDIT_SHOW)
		}
	}
	if (Tou_RuleInactive(g_clockBcd) == 0)
		LCD_DrawText(25, 1, "*", 0);
	else
		LCD_DrawText(25, 1, " ", 0);
	g_numEdit.max = k_touEditFields[g_menuSel].max;
	g_numEdit.min = k_touEditFields[g_menuSel].min;
	g_numEdit.dec = 0;
	if (g_menuSel)
		g_numEdit.value = g_touEditRec.h[g_menuSel - 1];
	else
		g_numEdit.value = g_touEditIdx;
	TOU_FIELD(g_menuSel, NUMEDIT_OPEN)
}

/* 0x2961C - timing editor: split the 6 values into digits (BCD times, decimal for every third) and draw */
void TimingEdit_Open(void)
{
	uint8_t i, j;
	for (i = 0; i < 6; i++)
	{
		if (i % 3 == 2)
		{
			((int8_t *)g_touEditDigitsU8)[i * 4] = (int8_t)(g_timingCfg[i].val % 10000 / 1000);
			((int8_t *)g_touEditDigitsU8)[i * 4 + 1] = (int8_t)(g_timingCfg[i].val % 1000 / 100);
			((int8_t *)g_touEditDigitsU8)[i * 4 + 2] = (int8_t)(g_timingCfg[i].val % 100 / 10);
			((int8_t *)g_touEditDigitsU8)[i * 4 + 3] = (int8_t)(g_timingCfg[i].val % 10);
		}
		else
		{
			g_touEditDigitsU8[i * 4] = ((g_timingCfg[i].val >> 8) & 0xF0) >> 4;
			g_touEditDigitsU8[i * 4 + 1] = (g_timingCfg[i].val >> 8) & 0x0F;
			g_touEditDigitsU8[i * 4 + 2] = (g_timingCfg[i].val >> 4) & 0x0F;
			g_touEditDigitsU8[i * 4 + 3] = g_timingCfg[i].val & 0x0F;
		}
	}
	g_menuSel = 0;
	g_menu[0].back = WorkModeTiming_Back;
	g_menu[0].ok = TimingEdit_Next;
	g_menu[0].down = g_menu[0].up = TimeDigitEdit_Key;
	for (j = 1; j < 24; j++)
	{
		g_menu[j].back = TimingEdit_Back;
		g_menu[j].ok = TimingEdit_Next;
		g_menu[j].down = g_menu[j].up = TimeDigitEdit_Key;
	}
	g_menu[23].ok = WorkMode_ApplyTiming;
	LCD_Clear();
	for (i = 0; i < 6; i++)
	{
		LCD_DrawText(k_timingLabels[i].col, k_timingLabels[i].row, k_timingLabels[i].text[g_language], 0);
		if (g_timingCfg[i].kind != 0)
		{
			for (j = 0; j < 2; j++)
			{
				TOU_DIGIT(j + i * 4, j)
			}
			for (j = 4; j < 6; j++)
			{
				TOU_DIGIT(j + i * 4 - 2, j)
			}
			LCD_PutGlyph(g_timingCfg[i].col + 2, g_timingCfg[i].row, GLYPH_LOWER_H);
			LCD_PutGlyph(g_timingCfg[i].col + 3, g_timingCfg[i].row, GLYPH_BLANK);
			LCD_PutGlyph(g_timingCfg[i].col + 6, g_timingCfg[i].row, GLYPH_LOWER_M);
		}
		else
		{
			for (j = 0; j < 4; j++)
			{
				TOU_DIGIT(j + i * 4, j)
			}
			LCD_PutGlyph(g_timingCfg[i].col + 4, g_timingCfg[i].row, GLYPH_W);
		}
	}
}
/* 0x2CBD4 - TOU slot editor OK: store the field and go to the next one (wraps after 18) */
void TouEdit_Ok(void)
{
	uint8_t done;
	if (k_touEditFields[g_menuSel].unit)
		done = NumEdit_Step(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, NUMEDIT_OK, k_touEditFields[g_menuSel].unit) == 0;
	else
		done = NumEdit_StepOption(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, NUMEDIT_OK, g_txtTouOptions[g_menuSel][g_language]) == 0;
	if (done)
	{
		if (g_menuSel == 0)
			g_touEditIdx = g_numEdit.value;
		else
			g_touEditRec.h[g_menuSel - 1] = (uint16_t)g_numEdit.value;
		g_menuSel++;
		if (g_menuSel > 18)
			g_menuSel = 0;
		TouEdit_DrawPage(0);
	}
}

#define TOU_EDIT (*(TouRule_t *)&g_touEditRec)   /* the rule being edited, as built */

/* 0x4D704 - TOU editor field idx as a Modbus register value */
uint16_t TouEdit_FieldToReg(uint8_t idx)
{
	uint16_t v = 0;
	switch (idx)
	{
	case 0:
		v = g_touEditIdx;
		break;
	case 1:
		v = TOU_EDIT.enable;
		break;
	case 2:
		v = (TOU_EDIT.startHour << 8) | TOU_EDIT.startMin;
		break;
	case 3:
		v = (TOU_EDIT.endHour << 8) | TOU_EDIT.endMin;
		break;
	case 4:
		v = TOU_EDIT.targetSoc;
		break;
	case 5:
		v = TOU_EDIT.power;
		break;
	case 6:
		v = ((TOU_EDIT.startMonth + 1) << 8) | TOU_EDIT.startDay;
		break;
	case 7:
		v = ((TOU_EDIT.endMonth + 1) << 8) | TOU_EDIT.endDay;
		break;
	case 8:
	{
		uint8_t i;
		for (i = 0; i < 7; i++)
		{
			v <<= 1;
			v |= TOU_EDIT.days[6 - i] & 1;
		}
		break;
	}
	default:
		break;
	}
	return v;
}

/* 0x4DC7C - 0 when the TOU rule in the editor is active at time now (BCD clock) */
int Tou_RuleInactive(BcdClock_t now)
{
	uint32_t end, cur, start;
	cur = (BcdToBin(now.month) << 24) | (BcdToBin(now.day) << 16) | (BcdToBin(now.hour) << 8) | BcdToBin(now.min);
	if (TOU_EDIT.enable == 0)
		return 1;
	start = ((TOU_EDIT.startMonth + 1) << 24) | (TOU_EDIT.startDay << 16);
	end = ((TOU_EDIT.endMonth + 1) << 24) | (TOU_EDIT.endDay << 16) | (24 << 8);
	if (!((cur >= start && cur <= end) || (start > end && (cur >= start || cur <= end))))
		return 1;
	if (now.wday >= 1 && now.wday <= 7)
	{
		if (TOU_EDIT.days[(now.wday - 2 < 0) ? 6 : now.wday - 2] == 0)
			return 1;
	}
	else
		return 1;
	return 0;
}

#define TOU_RULE(i) ((TouRule_t *)&g_touSchedule[i])   /* through the struct type, as built */

/* 0x4DAFC - power of the TOU rule active at time now (-1 = none; 0 when soc >= its SOC limit) */
int Tou_ActivePower(uint8_t force, BcdClock_t now, int soc)
{
	int res = -1;
	uint8_t i;
	uint32_t start, end, cur;
	uint16_t hm;
	cur = (BcdToBin(now.month) << 24) | (BcdToBin(now.day) << 16) | (BcdToBin(now.hour) << 8) | BcdToBin(now.min);
	for (i = 0; i < 4; i++)
	{
		if (TOU_RULE(i)->enable == 0 && force == 0)
			continue;
		start = ((TOU_RULE(i)->startMonth + 1) << 24) | (TOU_RULE(i)->startDay << 16);
		end = ((TOU_RULE(i)->endMonth + 1) << 24) | (TOU_RULE(i)->endDay << 16) | (24 << 8);
		if (!((cur >= start && cur <= end) || (start > end && (cur >= start || cur <= end))))
			continue;
		if (now.wday >= 1 && now.wday <= 7)
		{
			if (TOU_RULE(i)->days[(now.wday - 2 < 0) ? 6 : now.wday - 2] == 0)
				continue;
		}
		else
			continue;
		hm = cur;
		start = (TOU_RULE(i)->startHour << 8) | TOU_RULE(i)->startMin;
		end = (TOU_RULE(i)->endHour << 8) | TOU_RULE(i)->endMin;
		if ((hm >= start && hm <= end) || (start > end && (hm >= start || hm <= end)))
		{
			if (TOU_RULE(i)->targetSoc > soc)
				res = (int16_t)TOU_RULE(i)->power;
			else
				res = 0;
			break;
		}
		else
		{
			res = -1;
			continue;
		}
	}
	return res;
}
/* 0x4D7AC - Modbus write of TOU editor field idx; 1 = rejected */
uint8_t TouEdit_WriteReg(uint8_t idx, uint16_t v)
{
	uint16_t j;
	switch (idx)
	{
	case 0:
		if (v >= 4)
			return 1;
		g_touEditIdx = v;
		MemCopy16(g_touEditRec.b, g_touSchedule[g_touEditIdx].b, 36);
	case 1:
		TOU_EDIT.enable = v ? 1 : 0;
		MemCopy16(g_touSchedule[g_touEditIdx].b, g_touEditRec.b, 36);
		break;
	case 2:
		if ((v >> 8) > 23 || (uint8_t)v > 59)
			return 1;
		TOU_EDIT.startHour = v >> 8;
		TOU_EDIT.startMin = (uint8_t)v;
		break;
	case 3:
		if ((v >> 8) > 23 || (uint8_t)v > 59)
			return 1;
		TOU_EDIT.endHour = v >> 8;
		TOU_EDIT.endMin = (uint8_t)v;
		break;
	case 4:
		if (v > 100)
			return 1;
		TOU_EDIT.targetSoc = v;
		break;
	case 5:
		if (v > 3000)
			return 1;
		TOU_EDIT.power = v;
		break;
	case 6:
		if ((v >> 8) == 0 || (v >> 8) > 12 || (uint8_t)v > 31 || (uint8_t)v == 0)
			return 1;
		TOU_EDIT.startMonth = (v >> 8) - 1;
		TOU_EDIT.startDay = (uint8_t)v;
		break;
	case 7:
		if ((v >> 8) == 0 || (v >> 8) > 12 || (uint8_t)v > 31 || (uint8_t)v == 0)
			return 1;
		TOU_EDIT.endMonth = (v >> 8) - 1;
		TOU_EDIT.endDay = (uint8_t)v;
		break;
	case 8:
		for (j = 0; j < 7; j++)
			TOU_EDIT.days[j] = (v >> j) & 1;
		break;
	default:
		return 1;
	}
	return 0;
}

/* 0x2BFA4 - two-step % editor for the battery settings: the first value (row 2) goes to
 * +0x14 and becomes the minimum of the second (row 6, +0x12) */
void BatPctPair_Apply(void)
{
	uint16_t v;
	int r;

	/* CE_MODIFIED: other places on the screen; both values are taken together at the end (original: on-grid at once, so Back
	 * at the EPS number left half of the change for "Save"); an EPS number that was
	 * larger than the on-grid one stays (original: became the on-grid one; it still does when the two were equal); a PYLON battery with a depth above 80 % asks first */
	r = NumEdit_Step(DEPTH_COL, g_menuSel == 0 ? DEPTH_ROW_ON : DEPTH_ROW_EPS, NUMEDIT_OK, "%");
	if (r == 0) {
		if (g_menuSel == 0) {
			g_menuSel = 1;
			v = (uint16_t)g_numEdit.value;
			g_numEdit._0d = 0;
			g_numEdit.min = v;   /* the on-grid number, for BatDepth_Take */
			g_numEdit.value = g_batteryTypeSetting.depthOffGrid > v
				&& g_batteryTypeSetting.depthOffGrid != g_batteryTypeSetting.depthOnGrid ? g_batteryTypeSetting.depthOffGrid : v;
			NumEdit_Step(DEPTH_COL, DEPTH_ROW_EPS, NUMEDIT_OPEN, "%");
		} else if (!CE_Force_DepthAsk(g_numEdit.value)) {
			BatDepth_Take();
		}
	}
}

/* CE_MODIFIED (added): the end of BatPctPair_Apply, also OK in the question of CE_Force_DepthAsk */
void BatDepth_Take(void)
{
	int32_t max = CE_Depth_Limit(g_batteryTypeSetting.type);   /* again: the type can have changed since the screen opened */

	g_batteryTypeSetting.depthOnGrid = (uint16_t)(g_numEdit.min > max ? max : g_numEdit.min);
	g_batteryTypeSetting.depthOffGrid = (uint16_t)(g_numEdit.value > max ? max : g_numEdit.value);
	Msg_SetOk();
	g_menuSel = 0;
	/* CE_MODIFIED: Back closes the message like OK (Sofar: Back did nothing) */
	g_menu[0].ok = g_menu[0].back = BatDischargeDepth_Back;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
}

/* 0x29B8C - Peak Shaving thresholds: discharge (row 6) and charge (row 3), 100..2500 W */
void Menu_PeakShaveThresh(void)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	LCD_Clear();
	g_menuLast = 1;
	g_menuSel = 0;
	g_menu[0].back = NumEdit_Back;
	g_menu[0].ok = NumEdit_Ok;
	g_menu[0].down = g_menu[0].up = NumEdit_UpDown;
	g_menu[1].back = NumEdit_Back;
	g_menu[1].ok = NumEdit_Ok;
	g_menu[1].down = g_menu[1].up = NumEdit_UpDown;
	g_numEdit.min = 100;
	g_numEdit.max = 2500;
	g_numEdit.col = 10;
	g_numEdit.row = 3;
	g_numEdit.unit = "W";
	g_numEdit.apply = PeakShave_Apply;
	g_numEdit.dec = 0;
	LCD_DrawText(0, 0, g_txtWorkMode[4][g_language], 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_numEdit.row + 2, g_txtMisc[4][g_language], 0);
	g_numEdit.value = g_peakShave.dischargeThresh;
	NumEdit_Step(g_numEdit.col, g_numEdit.row + 3, NUMEDIT_SHOW, g_numEdit.unit);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_numEdit.row - 1, g_txtMisc[3][g_language], 0);
	g_numEdit.value = g_peakShave.chargeThresh;
	NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.unit);
}

/* 0x2AF3C - battery brand list (3 lines, the stored one selected) */
void Menu_BatBrand(void)
{
	uint8_t i, k, row, page, pages;

	NAV_PUSH_SEL();
	g_menuLast = AHCHOICE_LAST;
	g_menuSel = g_bms.ahChoice.byte;
	if (g_menuSel > g_menuLast)
		g_menuSel = g_menuLast;
	for (i = 0; i < g_menuLast + 1; i++) {
		g_menu[i].back = BatBrand_Back;
		g_menu[i].ok = Bat_RememberLine;
		g_menu[i].down = g_menu[i].up = TextList_UpDownClear;
		g_menu[i].text = g_txtBatBrands[i][g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language];
	}
	LCD_Clear();
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x318AC - Set ForceChargeTime: start / end hour and minute as four number fields */
void Menu_ForceChargeTime(void)
{
	uint8_t i;

	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = 0;
	g_forceChargeTime[0] = BcdToBin(g_forceChargeTimeEe.start >> 8);
	g_forceChargeTime[1] = BcdToBin((uint8_t)g_forceChargeTimeEe.start);
	g_forceChargeTime[2] = BcdToBin(g_forceChargeTimeEe.end >> 8);
	g_forceChargeTime[3] = BcdToBin((uint8_t)g_forceChargeTimeEe.end);
	LCD_Clear();
	for (i = 1; i < 4; i++) {
		g_numEdit.max = g_forceChargeTimeEdit[i].max;
		g_numEdit.min = g_forceChargeTimeEdit[i].min;
		g_numEdit.col = g_forceChargeTimeEdit[i].col;
		g_numEdit.row = g_forceChargeTimeEdit[i].row;
		g_numEdit.dec = 0;
		g_numEdit.value = g_forceChargeTime[i];
		g_numEdit.unit = g_forceChargeTimeEdit[i].unit;
		g_numEdit.apply = ForceChargeTime_Apply;
		NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_SHOW, g_numEdit.unit);
	}
	g_numEdit.max = g_forceChargeTimeEdit[0].max;
	g_numEdit.min = g_forceChargeTimeEdit[0].min;
	g_numEdit.col = g_forceChargeTimeEdit[0].col;
	g_numEdit.row = g_forceChargeTimeEdit[0].row;
	g_numEdit.dec = 0;
	g_numEdit.value = g_forceChargeTime[0];
	g_numEdit.unit = g_forceChargeTimeEdit[0].unit;
	g_numEdit.apply = ForceChargeTime_Apply;
	NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.unit);
	for (i = 0; i < 4; i++) {
		g_menu[i].back = ForceChargeTime_Back;
		g_menu[i].ok = NumEdit_Ok;
		g_menu[i].down = g_menu[i].up = NumEdit_UpDown;
	}
	LCD_DrawText(0, 0, g_txtForceCharge[1][g_language], 0);
	for (i = 0; i < 2; i++)
		LCD_DrawText(k_fctLabels[i].col, k_fctLabels[i].row, k_fctLabels[i].text[g_language], 0);
}
