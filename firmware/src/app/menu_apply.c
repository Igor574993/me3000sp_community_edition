/* Apply handlers of the setting editors (0x2BA64..0x2D0FF, partly): take g_numEdit.value, check
 * it, store it into the setting, save, show the result, reinstall the screen's keys.
 * docs\settings.md has the setting <-> RAM <-> EEPROM table. */
#include "menu.h"
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

typedef struct {
	u16 type;                /* +0x00 */
	u16 capacity;            /* +0x02 Ah */
	u16 _04;
	u16 maxChargeV;          /* +0x06 x0.1 V */
	u16 maxChargeA;          /* +0x08 x0.01 A */
	u16 overVProt;           /* +0x0A x0.1 V */
	u16 minDischargeV;       /* +0x0C x0.1 V */
	u16 maxDischargeA;       /* +0x0E x0.01 A */
	u16 lowVProt;            /* +0x10 x0.1 V */
	u16 depthOffGrid;        /* +0x12 % */
	u16 depthOnGrid;         /* +0x14 % */
	u16 emptyV;              /* +0x16 x0.01 V */
	u16 fullV;               /* +0x18 x0.01 V */
	u8 _1a[0x44 - 0x1A];     /* rest of the 0x44-byte record (a copy of g_bms; +0x34 = selected line) */
} BatSet_t;

extern BatSet_t g_batteryTypeSetting;
extern u16 g_ctpvScale;
extern u8  g_forceChargeEn;

extern int  NumEdit_Step(u8 col, u8 row, u8 mode, const char *unit);
extern void Msg_SetOk(void);
extern void Msg_SetDisabled(void);
extern void Menu_BackToSettingsList(void);
extern void BatMaxDischargeA_Back(void);   /* 0x2A844 */
extern void ForceChargeEn_Back(void);   /* 0x31850 */
extern void CtpvScale_Save(void);
extern void ForceChargeEn_Save(void);

/* Battery Capacity 1..999 Ah */
void Bat_ApplyCapacity(void)
{
	u8 row, col;

	col = 10;
	row = 3;
	u16 v;

	if (!NumEdit_Step(col, row, 2, "Ah")) {
		v = g_numEdit.value;
		if (v < 1000) {
			g_batteryTypeSetting.capacity = v;
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		g_menu[0].back = Menu_Nop;
		g_menu[0].ok = Menu_BackToSettingsList;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* Max Discharge(A) x0.01, max 70.00 */
void Bat_ApplyMaxDischargeA(void)
{
	u8 row = 3;
	u16 v;

	if (!NumEdit_Step(10, row, 2, "A")) {
		v = g_numEdit.value;
		if (v <= 7000) {
			g_batteryTypeSetting.maxDischargeA = v;
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		g_menu[0].back = Menu_Nop;
		g_menu[0].ok = BatMaxDischargeA_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* Set ForceCharge Enable: option 0 = on (0xAA), 1 = off (0x55) */
void ForceCharge_ApplyEnable(void)
{
	g_forceChargeEn = g_numEdit.value ? SETTING_ON : SETTING_OFF;
	ForceChargeEn_Save();
	Msg_SetOk();
	g_menu[0].back = ForceChargeEn_Back;
	g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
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

extern void BatOverVProt_Back(void);   /* 0x2A96C */
extern void BatMaxChargeA_Back(void);   /* 0x2AA90 */
extern void BatEmptyV_Back(void);   /* 0x2B1DC */
extern void BatFullV_Back(void);   /* 0x2B31C */

/* battery-parameter apply with an upper limit / a range (same code in the original, per field) */
#define BAT_APPLY_MAX(name, unit, hi, field, next) \
void name(void) \
{ \
	u8 row = 3; \
	u16 v; \
	if (!NumEdit_Step(10, row, 2, unit)) { \
		v = g_numEdit.value; \
		if (v <= (hi)) { \
			g_batteryTypeSetting.field = v; \
			Msg_SetOk(); \
		} else { \
			Msg_SetDisabled(); \
		} \
		g_menuSel = 0; \
		g_menu[0].back = Menu_Nop; \
		g_menu[0].ok = next; \
		g_menu[0].down = g_menu[0].up = Menu_Nop; \
	} \
}

#define BAT_APPLY_RANGE(name, unit, lo, hi, field, next) \
void name(void) \
{ \
	u8 row = 3; \
	u16 v; \
	if (!NumEdit_Step(10, row, 2, unit)) { \
		v = g_numEdit.value; \
		if (v >= (lo) && v <= (hi)) { \
			g_batteryTypeSetting.field = v; \
			Msg_SetOk(); \
		} else { \
			Msg_SetDisabled(); \
		} \
		g_menuSel = 0; \
		g_menu[0].back = Menu_Nop; \
		g_menu[0].ok = next; \
		g_menu[0].down = g_menu[0].up = Menu_Nop; \
	} \
}

BAT_APPLY_MAX(Bat_ApplyOverVProt, "V", 593, overVProt, BatOverVProt_Back)          /* Over(V)Protection <= 59.3 V */
BAT_APPLY_MAX(Bat_ApplyMaxChargeA, "A", 6500, maxChargeA, BatMaxChargeA_Back)        /* Max Charge(A) <= 65.00 A */
BAT_APPLY_RANGE(Bat_ApplyEmptyV, "V", 4250, 5400, emptyV, BatEmptyV_Back)    /* Empty Discharged(V) 42.50..54.00 */
BAT_APPLY_RANGE(Bat_ApplyFullV, "V", 4701, 5890, fullV, BatFullV_Back)     /* Full Charged(V) 47.01..58.90 */

extern void BatMaxChargeV_Back(void);   /* 0x2ABD4 */
extern void BatMinDischargeV_Back(void);   /* 0x2AD88 */
extern void BatLowVProt_Back(void);   /* 0x2AF0C */

#define BAT_KNOWN_TYPE(t) ((t) == BATTYPE_AMASS || (t) == BATTYPE_PYLON || (t) == BATTYPE_ALPHA || (t) == BATTYPE_LG || (t) == BATTYPE_GENERAL || (t) == BATTYPE_DOWELL)

/* Max Charge(V) <= 58.9 V (both branches are the same in the original) */
void Bat_ApplyMaxChargeV(void)
{
	u8 row = 3;
	u16 v;

	if (!NumEdit_Step(10, row, 2, "V")) {
		v = g_numEdit.value;
		if (BAT_KNOWN_TYPE(g_batteryTypeSetting.type)) {
			if (v <= 589) {
				g_batteryTypeSetting.maxChargeV = v;
				Msg_SetOk();
			} else {
				Msg_SetDisabled();
			}
			g_menuSel = 0;
			g_menu[0].back = Menu_Nop;
			g_menu[0].ok = BatMaxChargeV_Back;
			g_menu[0].down = g_menu[0].up = Menu_Nop;
		} else {
			if (v <= 589) {
				g_batteryTypeSetting.maxChargeV = v;
				Msg_SetOk();
			} else {
				Msg_SetDisabled();
			}
			g_menuSel = 0;
			g_menu[0].back = Menu_Nop;
			g_menu[0].ok = BatMaxChargeV_Back;
			g_menu[0].down = g_menu[0].up = Menu_Nop;
		}
	}
}

/* Min Discharge(V): 47.0..52.0 V for known types, else 43.5..54.0 V */
void Bat_ApplyMinDischargeV(void)
{
	u8 row = 3;
	u16 v;

	if (!NumEdit_Step(10, row, 2, "V")) {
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
		g_menu[0].back = Menu_Nop;
		g_menu[0].ok = BatMinDischargeV_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

/* Low(V)Protection: 46.0..54.0 V for known types, else 42.5..54.0 V */
void Bat_ApplyLowVProt(void)
{
	u16 v;
	u16 lo, hi;
	u8 row = 3;

	if (!NumEdit_Step(10, row, 2, "V")) {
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
		g_menu[0].back = Menu_Nop;
		g_menu[0].ok = BatLowVProt_Back;
		g_menu[0].down = g_menu[0].up = Menu_Nop;
	}
}

extern u8  g_antiRefluxEn, g_hardRefluxEn;
extern u16 g_antiRefluxPower, g_hardRefluxPower;
extern int  InternalLink_SendLocked(u8 cmd, const u8 *data, u8 len);
extern void AntiReflux_SaveAll(void);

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
	InternalLink_SendLocked(3, buf, 4); \
	AntiReflux_SaveAll(); \
	Msg_SetOk(); \
	g_menu[0].ok = g_menu[0].back = Menu_Back; \
	g_menu[0].up = g_menu[0].down = Menu_Nop

/* Anti Reflux Control on/off */
void AntiReflux_ApplyEnable(void)
{
	u8 buf[4];

	g_antiRefluxEn = g_numEdit.value;
	ANTIREFLUX_SEND(buf);
}

/* Reflux Power */
void AntiReflux_ApplyPower(void)
{
	u8 buf[4];

	g_antiRefluxPower = g_numEdit.value;
	ANTIREFLUX_SEND(buf);
}

/* Hard Anti Reflux Control on/off */
void AntiReflux_ApplyHardEnable(void)
{
	u8 buf[4];

	g_hardRefluxEn = g_numEdit.value;
	ANTIREFLUX_SEND(buf);
}

/* Hard Reflux Power */
void AntiReflux_ApplyHardPower(void)
{
	u8 buf[4];

	g_hardRefluxPower = g_numEdit.value;
	ANTIREFLUX_SEND(buf);
}

/* ---- PCC limitation scheme (g_pccCfg) ---- */
typedef struct {
	union {
		u8 byte;
		struct {
			u8 limitOn : 1;  /* bit 0  PCC Limit bit */
			u8 lockEn : 1;   /* bit 1  Lock enable bit */
			u8 b2 : 2;
			u8 locked : 1;   /* bit 4  edits refused */
			u8 reset : 1;    /* bit 5 */
			u8 b6 : 2;
		} bit;
	} fl;                    /* +0 */
	u8 _1, _2;
	u8 exportLimit, importLimit, limitTime, protectTime;   /* +3..+6 */
	u8 deviceType;           /* +7 */
	u8 resetReq;             /* +8 */
	u8 lockClearReq;         /* +9 */
	u8 state;                /* +0xA (2 = limitation active) */
	u8 _b, _c;
	u8 changed;              /* +0xD */
	u8 _e;
	u8 f0f;                  /* +0xF */
	u8 _10[0x1C];
	u8 f2c;                  /* +0x2C */
} PccCfgFull_t;
extern PccCfgFull_t g_pccCfg;
extern void Pcc_SaveDeviceType(void);   /* save +7 */
extern void Pcc_SaveFlags(void);   /* save +0 */

#define PCC_DONE() \
	g_menu[0].ok = g_menu[0].back = Menu_Back; \
	g_menu[0].up = g_menu[0].down = Menu_Nop

/* Device type */
void Pcc_ApplyDeviceType(void)
{
	if (g_pccCfg.fl.bit.locked || g_pccCfg.state == 2) {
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
	if (g_numEdit.value == 1 && g_pccCfg.state == 2 && !g_pccCfg.fl.bit.locked && !g_pccCfg.f0f &&
	    !g_pccCfg.deviceType) {
		if (g_pccCfg.f2c >= 3 && g_pccCfg.fl.bit.lockEn) {
			g_pccCfg.fl.byte |= 0x10;
			Msg_SetDisabled();
		} else {
			g_pccCfg.resetReq = 1;
			g_pccCfg.fl.byte |= 0x20;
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
	if (!g_pccCfg.fl.bit.locked) {
		if (g_numEdit.value == 1)
			g_pccCfg.fl.byte |= 0x01;
		else
			g_pccCfg.fl.byte &= ~0x01;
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
	if (g_pccCfg.fl.bit.locked || g_pccCfg.state == 2) {
		Msg_SetDisabled();
	} else {
		if (g_numEdit.value == 1)
			g_pccCfg.fl.byte |= 0x02;
		else
			g_pccCfg.fl.byte &= ~0x02;
		Pcc_SaveFlags();
		Msg_SetOk();
	}
	PCC_DONE();
}

extern const char *g_txtBaud[];
extern int  NumEdit_StepOption(u8 col, u8 row, u8 mode, const char *options);
extern int  WorkMode_Set(u8 mode);
extern void Menu_WorkMode(void);
extern void Menu_AutoTest(void);
extern void TouEdit_DrawRows(void);
extern void WorkModeTiming_Back(void);   /* 0x295F0 */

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
	u8 row = 3;

	switch (g_key) {
	case KEY_UP: NumEdit_StepOption(9, row + 1, 0, (const char *)g_txtBaud); break;
	case KEY_DOWN: NumEdit_StepOption(9, row + 1, 1, (const char *)g_txtBaud); break;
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

#ifndef __CC_ARM
extern void CE_Timing_Failed(void);
extern int CE_Timing_KeepDigits(void);
#endif
/* Work Mode Set -> Timing Mode */
void WorkMode_ApplyTiming(void)
{
	g_menuSel = 0;
	if (!WorkMode_Set(WORKMODE_TIMING))
		Msg_SetOk();
	else
#ifndef __CC_ARM
	{
		/* Community Edition: say why, and go back to the editor with the entries kept
		 * (gcc/port/ce_menu.c). The original shows a general failure text and drops them. */
		CE_Timing_Failed();
		return;
	}
#else
		Msg_SetDisabled();
#endif
	g_menu[0].back = WorkModeTiming_Back;
	g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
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

extern u8  g_ctDirection;
extern u16 g_epsChangeoverTime;
extern uint32_t g_uiPeriodicFn;   /* 0x2007C050 */
extern u8  g_accessLevel;
extern void Menu_CtDirection(void);
extern void CtDirection_Save(void);
extern void EpsChangeoverTime_Save(void);
extern void EpsChangeover_Back(void);   /* 0x3140C */
extern void Menu_BatteryParamList(void);
extern void maybe_Menu_BatteryParamListFull(void);

/* CT Direction: tell the DSP (internal link command 1), then save */
void CtDir_Apply(void)
{
	uint32_t v = (u8)g_numEdit.value;

	g_uiPeriodicFn = 0;
	g_sysFlags.inMenu = 0;
	if (!InternalLink_SendLocked(1, (const u8 *)&v, 1)) {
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
	u8 row = 3;
	u16 v;

	if (!NumEdit_Step(12, row + 1, 2, "s")) {
		v = g_numEdit.value;
		if (v > 0 && v <= 600) {
			g_epsChangeoverTime = v;
			EpsChangeoverTime_Save();
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		g_menu[0].back = EpsChangeover_Back;
		g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
	}
}

/* battery screen: remember the selected line, back to the brand screen for the access level */
void Bat_RememberLine(void)
{
	*(u16 *)((u8 *)&g_batteryTypeSetting + 0x34) = g_menuSel;
	NAV_POP_SEL();
	if (g_accessLevel == ACCESS_USER)
		Menu_BatteryParamList();
	else
		maybe_Menu_BatteryParamListFull();
}

extern u8  g_digitEdit[];
extern u8  g_digitEdit2[];
extern u16 g_pfTime;
extern u8  g_qvTime;
extern u8  BcdToBin(u8 b);
extern void PfTime_Save(void);
extern void QvTime_Save(void);
extern void PfTime_Back(void);   /* 0x32D54 */
extern void QvTime_Back(void);   /* 0x32FF0 */

/* PF Time Setting: OK moves to the next of 4 digits; on the last one assemble and check <= 1000 */
void PfTime_Apply(void)
{
	u16 v;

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
		g_menu[0].back = PfTime_Back;
		g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
	}
}

/* QV Time Setting: 2 BCD digits, <= 30 */
void QvTime_Apply(void)
{
	u8 v;

	if (g_menuSel == 0) {
		g_menuSel = 1;
	} else {
		v = g_digitEdit2[0]; v = (u8)(v << 4); v |= g_digitEdit2[1];
		v = BcdToBin(v);
		if (v <= 30) {
			g_qvTime = v;
			QvTime_Save();
			Msg_SetOk();
		} else {
			Msg_SetDisabled();
		}
		g_menuSel = 0;
		g_menu[0].back = QvTime_Back;
		g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
	}
}
extern u8 g_dspParamBuf[];
extern u8 g_ctrl81S1;
extern u8 DspParam_Read(u8 id, u8 *buf);
extern u8 DspParam_Write(u8 id, u8 *buf);
extern void Control81S1_Back(void);   /* 0x308D8 */

/* Control 81.S1: read DSP parameter 0x32, set byte 1, write it back */
void Control81S1_Apply(void)
{
	u8 r = 0xFF;

	r = DspParam_Read(0x32, g_dspParamBuf);
	if (r) {
		Msg_SetDisabled();
		return;
	}
	g_dspParamBuf[1] = g_ctrl81S1;
	r = DspParam_Write(0x32, g_dspParamBuf);
	if (r) {
		Msg_SetDisabled();
		return;
	}
	Msg_SetOk();
	g_menuSel = 0;
	g_menu[0].back = Control81S1_Back;
	g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
	;
}

typedef struct { u16 chargeThresh, dischargeThresh; } PeakShave_t;
typedef struct { u8 col, row; u16 min, max, _pad; const char *unit; } FieldEdit_t;
extern PeakShave_t g_peakShave;
extern u16 g_forceChargeTime[4];
extern const FieldEdit_t g_forceChargeTimeEdit[4];
extern int  PeakShave_SendToDsp(u8 x);   /* 0x4B480 */
extern int  ForceChargeTime_Save(void);
extern void ForceChargeTime_Back2(void);   /* 0x294DC */

/* Peak Shaving Mode: Charge Threshold (line 0), then Discharge Threshold; then switch to mode 4 */
void PeakShave_Apply(void)
{
	if (g_menuSel == 0) {
		g_peakShave.chargeThresh = g_numEdit.value;
		g_menuSel = 1;
		g_numEdit.value = g_peakShave.dischargeThresh;
		g_numEdit.row += 3;
		NumEdit_Step(g_numEdit.col, g_numEdit.row, 4, g_numEdit.unit);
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
		NumEdit_Step(g_numEdit.col, g_numEdit.row, 4, g_numEdit.unit);
	} else {
		if (!ForceChargeTime_Save())
			Msg_SetOk();
		else
			Msg_SetDisabled();
		g_menu[3].back = ForceChargeTime_Back2;
		g_menu[3].ok = Menu_Nop;
		g_menu[3].up = Menu_Nop;
		g_menu[3].down = Menu_Nop;
	}
}

/* 0x300A0: clone of Menu_Settings_OkAutoTest (tools/clonegen.py) */
extern void Menu_TwoLineSettings(void);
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
extern void Menu_Communication(void);
void Settings_OkCommunication(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_Communication();
}

/* 0x3447C: clone of Comm_BaudUpDown (tools/clonegen.py) */
extern const char *g_txtParity[];
void CommParity_UpDown(void)
{
	u8 row = 3;

	switch (g_key) {
	case KEY_UP: NumEdit_StepOption(9, row + 1, 0, (const char *)g_txtParity); break;
	case KEY_DOWN: NumEdit_StepOption(9, row + 1, 1, (const char *)g_txtParity); break;
	default: break;
	}
}

extern void maybe_Menu_BatteryParamListFull(void);

/* 0x2950C - force charge time editor Back/step: previous field, or leave */
void ForceChargeTime_Back(void)
{
	if (NumEdit_Step(g_numEdit.col, g_numEdit.row, 3, g_numEdit.unit) == 0)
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
			NumEdit_Step(g_numEdit.col, g_numEdit.row, 4, g_numEdit.unit);
		}
		else
		{
			NAV_POP_SEL();
			maybe_Menu_BatteryParamListFull();
		}
	}
}

typedef union { u8 b[36]; u16 h[18]; } TouSlot_t;
extern TouSlot_t g_touSchedule[4], g_touEditRec;   /* 0x10005F20 4 slots, the slot being edited */
extern u8 g_touEditIdx;                  /* 0x1000043D TOU slot being edited */
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);
extern void TouEdit_Back(void), TouEdit_Ok(void), TouEdit_UpDown(void), TouEdit_DrawPage(u8 redraw);

/* 0x29B08 - open the TOU slot editor on slot 0 (copied to g_touEditRec) */
void TouEdit_Open(void)
{
	u8 i;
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
typedef struct { u8 b0, b1; u16 min, max; u8 _6[2]; const char *unit; } TouField_t;
extern const TouField_t k_touEditFields[];         /* 0x633A4 TOU editor fields: unit == 0 -> option field */
extern const char *g_txtTouOptions[][10];       /* 0x10000560 option texts per field */
extern void WorkMode_ApplyTou(void);

/* 0x29A0C - TOU slot editor Back: save the slot (field 0) or step back one field */
void TouEdit_Back(void)
{
	u8 done;
	if (g_menuSel == 0)
	{
		MemCopy16(g_touSchedule[g_touEditIdx].b, g_touEditRec.b, 36);
		WorkMode_ApplyTou();
	}
	else
	{
		if (k_touEditFields[g_menuSel].unit)
			done = NumEdit_Step(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, 3, k_touEditFields[g_menuSel].unit) == 0;
		else
			done = NumEdit_StepOption(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, 3, g_txtTouOptions[g_menuSel][g_language]) == 0;
		if (done)
		{
			g_touEditRec.h[g_menuSel - 1] = (u16)g_numEdit.value;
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
		TOU_STEP(0)
	}
	else if (g_key == KEY_DOWN)
	{
		TOU_STEP(1)
	}
	if (g_menuSel == 0 && g_numEdit.value != g_touEditIdx)
	{
		MemCopy16(g_touSchedule[g_touEditIdx].b, g_touEditRec.b, 36);
		g_touEditIdx = g_numEdit.value;
		MemCopy16(g_touEditRec.b, g_touSchedule[g_touEditIdx].b, 36);
		TouEdit_DrawPage(1);
	}
}
typedef struct { u16 val; u8 kind; u8 row; u8 col; u8 _5; } TimingCfg_t;
extern TimingCfg_t g_timingCfg[6];
extern u8 g_touEditDigits[24];          /* 0x10005F44 TOU editor digits, 4 per row */
extern void LCD_PutGlyph(u8 col, u8 row, u8 idx), LCD_PutGlyphInv(u8 col, u8 row, u8 idx);

#define TOU_DIGIT(k, c) \
	if ((k) == g_menuSel) \
		LCD_PutGlyphInv(g_timingCfg[i].col + (c), g_timingCfg[i].row, g_touEditDigits[k]); \
	else \
		LCD_PutGlyph(g_timingCfg[i].col + (c), g_timingCfg[i].row, g_touEditDigits[k]);

/* 0x29170 - draw the TOU editor digit rows: "hh:mm" time rows or 4-digit value rows */
void TouEdit_DrawRows(void)
{
	u8 i, j;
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
			LCD_PutGlyph(g_timingCfg[i].col + 2, g_timingCfg[i].row, 0x33);
			LCD_PutGlyph(g_timingCfg[i].col + 3, g_timingCfg[i].row, 0x0D);
			LCD_PutGlyph(g_timingCfg[i].col + 6, g_timingCfg[i].row, 0x38);
		}
		else
		{
			for (j = 0; j < 4; j++)
			{
				TOU_DIGIT(j + i * 4, j)
			}
			LCD_PutGlyph(g_timingCfg[i].col + 4, g_timingCfg[i].row, 0x28);
		}
	}
}
typedef struct { u8 b[7]; } Clock7_t;
extern Clock7_t g_clockBcd;                /* 0x2007C0A6 BCD clock */
extern const char *g_txtWorkMode[][10];
extern const char *g_txtUpdate[][10];       /* 0x2007C788 [2..5] TOU editor rules text */
extern void LCD_FillPixelRow(u8 row, u8 v);
extern int Tou_RuleInactive(Clock7_t now);         /* 0 = the TOU rule is not active now */

#define TOU_FIELD(i, mode) \
	if (k_touEditFields[i].unit) \
		NumEdit_Step(k_touEditFields[i].b1, k_touEditFields[i].b0, mode, k_touEditFields[i].unit); \
	else \
		NumEdit_StepOption(k_touEditFields[i].b1, k_touEditFields[i].b0, mode, g_txtTouOptions[i][g_language]);

/* 0x289F4 - TOU slot editor: draw the page (redraw) and the selected field */
void TouEdit_DrawPage(u8 redraw)
{
	u8 i;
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
			TOU_FIELD(i, 6)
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
	TOU_FIELD(g_menuSel, 4)
}
typedef struct { const char *text[10]; u8 row, col; u8 _2a[2]; } TimingLabel_t;
extern const TimingLabel_t k_timingLabels[6];   /* 0x622F0 */
extern void WorkModeTiming_Back(void), TimingEdit_Next(void), maybe_TimeDigitEdit_Key(void), TimingEdit_Back(void);   /* 0x2C858 0x29604 0x295F0 */
extern void WorkMode_ApplyTiming(void);

/* 0x2961C - timing editor: split the 6 values into digits (BCD times, decimal for every third) and draw */
void TimingEdit_Open(void)
{
	u8 i, j;
#ifndef __CC_ARM
	if (!CE_Timing_KeepDigits())   /* Community Edition: back from a refused entry, keep the digits */
#endif
	for (i = 0; i < 6; i++)
	{
		if (i % 3 == 2)
		{
			((int8_t *)g_touEditDigits)[i * 4] = (int8_t)(g_timingCfg[i].val % 10000 / 1000);
			((int8_t *)g_touEditDigits)[i * 4 + 1] = (int8_t)(g_timingCfg[i].val % 1000 / 100);
			((int8_t *)g_touEditDigits)[i * 4 + 2] = (int8_t)(g_timingCfg[i].val % 100 / 10);
			((int8_t *)g_touEditDigits)[i * 4 + 3] = (int8_t)(g_timingCfg[i].val % 10);
		}
		else
		{
			g_touEditDigits[i * 4] = ((g_timingCfg[i].val >> 8) & 0xF0) >> 4;
			g_touEditDigits[i * 4 + 1] = (g_timingCfg[i].val >> 8) & 0x0F;
			g_touEditDigits[i * 4 + 2] = (g_timingCfg[i].val >> 4) & 0x0F;
			g_touEditDigits[i * 4 + 3] = g_timingCfg[i].val & 0x0F;
		}
	}
	g_menuSel = 0;
	g_menu[0].back = WorkModeTiming_Back;
	g_menu[0].ok = TimingEdit_Next;
	g_menu[0].down = g_menu[0].up = maybe_TimeDigitEdit_Key;
	for (j = 1; j < 24; j++)
	{
		g_menu[j].back = TimingEdit_Back;
		g_menu[j].ok = TimingEdit_Next;
		g_menu[j].down = g_menu[j].up = maybe_TimeDigitEdit_Key;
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
			LCD_PutGlyph(g_timingCfg[i].col + 2, g_timingCfg[i].row, 0x33);
			LCD_PutGlyph(g_timingCfg[i].col + 3, g_timingCfg[i].row, 0x0D);
			LCD_PutGlyph(g_timingCfg[i].col + 6, g_timingCfg[i].row, 0x38);
		}
		else
		{
			for (j = 0; j < 4; j++)
			{
				TOU_DIGIT(j + i * 4, j)
			}
			LCD_PutGlyph(g_timingCfg[i].col + 4, g_timingCfg[i].row, 0x28);
		}
	}
}
/* 0x2CBD4 - TOU slot editor OK: store the field and go to the next one (wraps after 18) */
void TouEdit_Ok(void)
{
	u8 done;
	if (k_touEditFields[g_menuSel].unit)
		done = NumEdit_Step(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, 2, k_touEditFields[g_menuSel].unit) == 0;
	else
		done = NumEdit_StepOption(k_touEditFields[g_menuSel].b1, k_touEditFields[g_menuSel].b0, 2, g_txtTouOptions[g_menuSel][g_language]) == 0;
	if (done)
	{
		if (g_menuSel == 0)
			g_touEditIdx = g_numEdit.value;
		else
			g_touEditRec.h[g_menuSel - 1] = (u16)g_numEdit.value;
		g_menuSel++;
		if (g_menuSel > 18)
			g_menuSel = 0;
		TouEdit_DrawPage(0);
	}
}
typedef struct { u16 f[11]; u16 day[7]; } TouRule_t;   /* g_touEditRec viewed as fields */
#define tou (*(TouRule_t *)&g_touEditRec)

/* 0x4D704 - TOU editor field idx as a Modbus register value */
u16 TouEdit_FieldToReg(u8 idx)
{
	u16 v = 0;
	switch (idx)
	{
	case 0:
		v = g_touEditIdx;
		break;
	case 1:
		v = tou.f[0];
		break;
	case 2:
		v = (tou.f[1] << 8) | tou.f[2];
		break;
	case 3:
		v = (tou.f[3] << 8) | tou.f[4];
		break;
	case 4:
		v = tou.f[5];
		break;
	case 5:
		v = tou.f[6];
		break;
	case 6:
		v = ((tou.f[7] + 1) << 8) | tou.f[8];
		break;
	case 7:
		v = ((tou.f[9] + 1) << 8) | tou.f[10];
		break;
	case 8:
	{
		u8 i;
		for (i = 0; i < 7; i++)
		{
			v <<= 1;
			v |= tou.day[6 - i] & 1;
		}
		break;
	}
	default:
		break;
	}
	return v;
}
extern u8 BcdToBin(u8 b);

/* 0x4DC7C - 0 when the TOU rule in the editor is active at time now (BCD clock) */
int Tou_RuleInactive(Clock7_t now)
{
	uint32_t end, cur, start;
	cur = (BcdToBin(now.b[5]) << 24) | (BcdToBin(now.b[4]) << 16) | (BcdToBin(now.b[2]) << 8) | BcdToBin(now.b[1]);
	if (tou.f[0] == 0)
		return 1;
	start = ((tou.f[7] + 1) << 24) | (tou.f[8] << 16);
	end = ((tou.f[9] + 1) << 24) | (tou.f[10] << 16) | (24 << 8);
	if (!((cur >= start && cur <= end) || (start > end && (cur >= start || cur <= end))))
		return 1;
	if (now.b[3] >= 1 && now.b[3] <= 7)
	{
		if (tou.day[(now.b[3] - 2 < 0) ? 6 : now.b[3] - 2] == 0)
			return 1;
	}
	else
		return 1;
	return 0;
}
#define TOU_RULE(i) ((TouRule_t *)&g_touSchedule[i])

/* 0x4DAFC - power of the TOU rule active at time now (-1 = none; 0 when soc >= its SOC limit) */
int Tou_ActivePower(u8 force, Clock7_t now, int soc)
{
	int res = -1;
	u8 i;
	uint32_t start, end, cur;
	u16 hm;
	cur = (BcdToBin(now.b[5]) << 24) | (BcdToBin(now.b[4]) << 16) | (BcdToBin(now.b[2]) << 8) | BcdToBin(now.b[1]);
	for (i = 0; i < 4; i++)
	{
		if (TOU_RULE(i)->f[0] == 0 && force == 0)
			continue;
		start = ((TOU_RULE(i)->f[7] + 1) << 24) | (TOU_RULE(i)->f[8] << 16);
		end = ((TOU_RULE(i)->f[9] + 1) << 24) | (TOU_RULE(i)->f[10] << 16) | (24 << 8);
		if (!((cur >= start && cur <= end) || (start > end && (cur >= start || cur <= end))))
			continue;
		if (now.b[3] >= 1 && now.b[3] <= 7)
		{
			if (TOU_RULE(i)->day[(now.b[3] - 2 < 0) ? 6 : now.b[3] - 2] == 0)
				continue;
		}
		else
			continue;
		hm = cur;
		start = (TOU_RULE(i)->f[1] << 8) | TOU_RULE(i)->f[2];
		end = (TOU_RULE(i)->f[3] << 8) | TOU_RULE(i)->f[4];
		if ((hm >= start && hm <= end) || (start > end && (hm >= start || hm <= end)))
		{
			if (TOU_RULE(i)->f[5] > soc)
				res = (int16_t)TOU_RULE(i)->f[6];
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
u8 TouEdit_WriteReg(u8 idx, u16 v)
{
	u16 j;
	switch (idx)
	{
	case 0:
		if (v >= 4)
			return 1;
		g_touEditIdx = v;
		MemCopy16(g_touEditRec.b, g_touSchedule[g_touEditIdx].b, 36);
	case 1:
		tou.f[0] = v ? 1 : 0;
		MemCopy16(g_touSchedule[g_touEditIdx].b, g_touEditRec.b, 36);
		break;
	case 2:
		if ((v >> 8) > 23 || (u8)v > 59)
			return 1;
		tou.f[1] = v >> 8;
		tou.f[2] = (u8)v;
		break;
	case 3:
		if ((v >> 8) > 23 || (u8)v > 59)
			return 1;
		tou.f[3] = v >> 8;
		tou.f[4] = (u8)v;
		break;
	case 4:
		if (v > 100)
			return 1;
		tou.f[5] = v;
		break;
	case 5:
		if (v > 3000)
			return 1;
		tou.f[6] = v;
		break;
	case 6:
		if ((v >> 8) == 0 || (v >> 8) > 12 || (u8)v > 31 || (u8)v == 0)
			return 1;
		tou.f[7] = (v >> 8) - 1;
		tou.f[8] = (u8)v;
		break;
	case 7:
		if ((v >> 8) == 0 || (v >> 8) > 12 || (u8)v > 31 || (u8)v == 0)
			return 1;
		tou.f[9] = (v >> 8) - 1;
		tou.f[10] = (u8)v;
		break;
	case 8:
		for (j = 0; j < 7; j++)
			tou.day[j] = (v >> j) & 1;
		break;
	default:
		return 1;
	}
	return 0;
}
extern void BatDischargeDepth_Back(void);   /* 0x2A70C */

/* 0x2BFA4 - two-step % editor for the battery settings: the first value (row 2) goes to
 * +0x14 and becomes the minimum of the second (row 6, +0x12) */
void maybe_BatPctPair_Apply(void)
{
	u16 v;
	u8 row = 2;
	int r;

	if (g_menuSel == 0)
		r = NumEdit_Step(10, row, 2, "%");
	else
		r = NumEdit_Step(10, row + 4, 2, "%");
	if (r == 0) {
		if (g_menuSel == 0) {
			g_menuSel = 1;
			v = (u16)g_numEdit.value;
			*(u16 *)((u8 *)&g_batteryTypeSetting + 0x14) = v;
			g_numEdit._0d = 0;
			g_numEdit.min = v;
			g_numEdit.value = v;
			NumEdit_Step(10, row + 4, 4, "%");
		} else {
			*(u16 *)((u8 *)&g_batteryTypeSetting + 0x12) = g_numEdit.value;
			Msg_SetOk();
			g_menuSel = 0;
			g_menu[0].back = Menu_Nop;
			g_menu[0].ok = BatDischargeDepth_Back;
			g_menu[0].down = g_menu[0].up = Menu_Nop;
		}
	}
}

extern const char *g_unk_2007ca08[][10];   /* peak shaving texts [n][language] */
extern void LCD_DrawTextAligned(u8 align, u8 col, u8 row, const char *s, u8 inv);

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
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_numEdit.row + 2, g_unk_2007ca08[4][g_language], 0);
	g_numEdit.value = g_peakShave.dischargeThresh;
	NumEdit_Step(g_numEdit.col, g_numEdit.row + 3, 6, g_numEdit.unit);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_numEdit.row - 1, g_unk_2007ca08[3][g_language], 0);
	g_numEdit.value = g_peakShave.chargeThresh;
	NumEdit_Step(g_numEdit.col, g_numEdit.row, 4, g_numEdit.unit);
}

extern struct { u8 b[0x34]; u8 brand; } g_bms;   /* +0x34 battery brand line */
extern const char *g_txtBatBrands[][2];                   /* 0x2007C478: "US2000", ... */
extern void BatBrand_Back(void), TextList_UpDownClear(void);   /* 0x2B088 */
extern void Menu_DrawLine(u8 n, u8 row, const char *text, u8 sel);

/* 0x2AF3C - battery brand list (3 lines, the stored one selected) */
void Menu_BatBrand(void)
{
	u8 i, k, row, page, pages;

	NAV_PUSH_SEL();
	g_menuLast = 2;
	g_menuSel = g_bms.brand;
	if (g_menuSel > g_menuLast)
		g_menuSel = g_menuLast;
	for (i = 0; i < g_menuLast + 1; i++) {
		g_menu[i].back = BatBrand_Back;
		g_menu[i].ok = Bat_RememberLine;
		g_menu[i].down = g_menu[i].up = TextList_UpDownClear;
		g_menu[i].text = g_txtBatBrands[i][g_language > 1 ? 1 : g_language];
	}
	LCD_Clear();
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

extern struct { u16 a; u16 pad; u16 b; } g_forceChargeTimeEe;   /* 0x2007C26E force charge start / end, BCD hh:mm */
extern u8 BcdToBin(u8 b);
extern void ForceChargeTime_Back(void), ForceChargeTime_Apply(void);
extern const char *g_txtForceCharge[][10];   /* 0x2007CD00 */
extern const struct { const char *text[10]; u8 row, col; } k_fctLabels[2];   /* 0x623F8 */

/* 0x318AC - Set ForceChargeTime: start / end hour and minute as four number fields */
void Menu_ForceChargeTime(void)
{
	u8 i;

	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = 0;
	g_forceChargeTime[0] = BcdToBin(g_forceChargeTimeEe.a >> 8);
	g_forceChargeTime[1] = BcdToBin((u8)g_forceChargeTimeEe.a);
	g_forceChargeTime[2] = BcdToBin(g_forceChargeTimeEe.b >> 8);
	g_forceChargeTime[3] = BcdToBin((u8)g_forceChargeTimeEe.b);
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
		NumEdit_Step(g_numEdit.col, g_numEdit.row, 6, g_numEdit.unit);
	}
	g_numEdit.max = g_forceChargeTimeEdit[0].max;
	g_numEdit.min = g_forceChargeTimeEdit[0].min;
	g_numEdit.col = g_forceChargeTimeEdit[0].col;
	g_numEdit.row = g_forceChargeTimeEdit[0].row;
	g_numEdit.dec = 0;
	g_numEdit.value = g_forceChargeTime[0];
	g_numEdit.unit = g_forceChargeTimeEdit[0].unit;
	g_numEdit.apply = ForceChargeTime_Apply;
	NumEdit_Step(g_numEdit.col, g_numEdit.row, 4, g_numEdit.unit);
	for (i = 0; i < 4; i++) {
		g_menu[i].back = ForceChargeTime_Back;
		g_menu[i].ok = NumEdit_Ok;
		g_menu[i].down = g_menu[i].up = NumEdit_UpDown;
	}
	LCD_DrawText(0, 0, g_txtForceCharge[1][g_language], 0);
	for (i = 0; i < 2; i++)
		LCD_DrawText(k_fctLabels[i].col, k_fctLabels[i].row, k_fctLabels[i].text[g_language], 0);
}
