/* include/me3k/ui.h - menus, editors and screens of the front panel.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_UI_H
#define ME3K_UI_H

#include <stdint.h>

/* SystemInfo_Page: key, and the pages of g_infoPage */
enum {
	SYSINFO_NEXT     = 1,
	SYSINFO_PREV     = 2,
	SYSINFO_FIRST    = 3,
	SYSINFO_REFRESH  = 4,    /* draw again, the battery pages only */
	SYSINFO_BAT_PAGE = 4     /* 0..3 the system, from here on the battery */
};

/* the pages of the home screen (g_menuSel while it is shown, g_homeSel) */
enum {
	HOMEPAGE_FLOW   = 0,     /* the power flow picture */
	HOMEPAGE_VALUES = 1,     /* grid and battery values */
	HOMEPAGE_CT     = 2      /* the CT powers */
};

enum {
	MENU_TICKS      = 6000,  /* g_menuTimeout: 60 s without a key */
	DIGIT_BLANK     = 10,    /* g_pwdDigits, g_digitEdit, g_digitEdit2: not entered yet */
	CTRL81_ENABLE   = 0x0F,  /* g_ctrl81S1, as sent to the DSP */
	CTRL81_DISABLE  = 0x0A
};

/* ---- src/app/bms_update.c ---- */
/* "Start Update BMS": check the SD card, then flash the BMS application and core */
void Menu_StartBmsUpdate(void);

/* ---- src/app/country.c ---- */
/* country list (0..0x81) */
void Menu_CountryList(void);
/* country selected; some codes are not allowed here */
void Country_ListOk(void);
/* country list Up: skip the hidden codes (unless 0x5A) and the 50..99 / 110..127 gaps */
void Country_ListUp(void);
/* country list Down */
void Country_ListDown(void);
/* setup wizard: next step (k_wizardSteps[n].fn; 13 steps, 3 for battery types 0..5); after the last one show ... */
void SetupWizard_Next(void);
/* setup wizard: battery type list (Trina / SN 0x5A / standard name tables) */
void Wizard_BatteryType(void);
/* setup wizard battery type list: Down (next entry in the list order of the model) */
void Wizard_BatteryTypeDown(void);
/* setup wizard battery type list: Up (previous entry) */
void Wizard_BatteryTypeUp(void);

/* ---- src/app/date_edit.c ---- */
/* draw "20yy-mm-dd hh:mm:ss" with the selected digit inverted */
void DateEdit_Draw(void);
/* open the date/time editor: split the clock into 12 digits (yy mm dd hh mm ss), keep a copy of the clock, ... */
void DateEdit_Open(void);
/* "Set Time" screen: the date/time editor with its own Back */
void Menu_SetTime(void);
/* date/time editor Down: the selected BCD digit -1 (not below 0, month / day units not below 1 with a 0 tens ... */
void DateEdit_Down(void);
/* date/time editor Up: the selected BCD digit +1 within the month / day (leap year, 30-day months) / hour / ... */
void DateEdit_Up(void);

/* ---- src/app/date_line.c ---- */
void Home_DrawDateLine(void);

/* ---- src/app/energy_page.c ---- */
void Energy_DrawPage(uint8_t page);

/* ---- src/app/event_list.c ---- */
/* event list with trigger time (g_eventListView == 0) or event text */
void EventList_Draw(void);
void EventList_DrawActive(void);

/* ---- src/app/gen_simple.c ---- */
void EventPage_Reopen(void);
void EventPage_Refresh(void);
void WorkModeTiming_Back(void);
void WorkModePassive_Back(void);
void Home_Back(void);
void EpsModeCtrl_Open(void);
void Menu_Nop(void);
void Key_InjectBack(void);

/* ---- src/app/gen_simple2.c ---- */
void Wizard_CountryStep(void);
void Wizard_NumStep1(void);
void Wizard_NumStep9(void);
void Wizard_NumStep7(void);
void Wizard_NumStep5(void);
void Wizard_NumStep4(void);
void Wizard_NumStep3(void);
void Wizard_NumStep6(void);
void Wizard_NumStep8(void);
void Wizard_NumStep11(void);
void Wizard_NumStep12(void);
void Wizard_DateStep(void);

/* ---- src/app/home_draw.c ---- */
void Home_Draw(void);

/* ---- src/app/info_lines_grid.c ---- */
/* |f5a| in kW at (4, 2) */
void Info_DrawPvPower(void);
/* positive f5e in kW at (0x11, 5) */
void Info_DrawLoadPower(void);
/* append the country name */
void Info_AppendCountry(char *buf);
/* "Enabled 5s" */
void Info_DrawEnabled5s(char *buf);
/* "ddd.d%" line */
void Info_DrawEpsVoltage(void);
/* "dd.dd" + 0x19 0x45 (Hz) from f1c */
void Info_DrawGridFreq(void);
/* "dd.dd" + unit 0x12 from f20 */
void Info_DrawGridCurrent(void);
/* |f18| in kW at (0x11, 2) */
void Info_DrawGridPower(void);
/* "ddd.d%" line from f1e */
void Info_DrawGridVoltage(void);

/* ---- src/app/info_settings.c ---- */
/* "dd.dd" from the 4 version characters (EEPROM 0x16) */
void Info_DrawVersion16(uint8_t *p);
void Msg_InputPassword(void);
/* PF time setting line "DFLT:0.000s SET:d.ddds" */
void Info_DrawPfTimeLine(char *buf);
/* CTPV scale "d.dd" */
void Info_DrawCtpvScale(char *buf);
void Msg_PasswordLine(void);
/* power factor setting (DSP parameter 0x36) as "100%" / "Leading 95%" */
void Info_DrawPowerFactor(char *buf);
void Home_Open(void);
/* QV time setting line "DFLT: 3.0s SET: d.0s" */
void Info_DrawQvTimeLine(char *buf);
void Info_DrawFwVersion(uint8_t *p);
void Msg_SetOk(void);
void Msg_SetDisabled(void);

/* ---- src/app/info_lines.c ---- */
/* |f5c| / 10 as "d.dd" + 2 unit glyphs at column 4, row 5 */
void Info_DrawInvPower(void);
/* positive part of f50 */
void Info_DrawChargeCurrent(void);
/* negative part of f50 */
void Info_DrawDischargeCurrent(void);
/* temperature f36, "-dd" (limited to 99) and the degree sign */
void Info_DrawBattTemp(void);
/* "ddd.d%" (the line only with g_menuSel == 1) */
void Info_DrawBattVoltage(void);
/* battery SOC "1dd" + '%' (0x49) */
void Info_DrawSoc(void);

/* ---- src/app/info_misc.c ---- */
/* level icon (5 steps of 20) at (1, 0x5A) */
void Info_DrawLevelIcon(void);
/* CT direction text (language 0/1) into buf */
void CtDir_Text(char *buf);

/* ---- src/app/info_power.c ---- */
void PowerPage_DrawPhases(void);
/* CT A/B/C and CT PV powers with their load factors */
void Info_DrawCtPowers(void);

/* ---- src/app/key_process.c ---- */
void Key_Process(uint32_t back, uint32_t ok, uint32_t up, uint32_t down);

/* ---- src/app/keys.c ---- */
void Key_TimerIsr(void);

/* ---- src/app/info_label_value.c ---- */
/* "label:" on row 2n-1, the value right-aligned below; both branches are the same */
void Info_LabelValue(const char *label, const char *val, uint8_t flag, uint8_t n);

/* ---- src/app/lcd.c ---- */
void NumEdit_OkOption(void);
void NumEdit_UpDownOption(void);
void NumEdit_Ok(void);
void NumEdit_Back(void);
void NumEdit_UpDown(void);
void Menu_Back(void);
void BatAmps_Down(void);
void BatAmps_Up(void);
void BatOverVProt_Down(void);
void BatOverVProt_Up(void);
void BatMaxChargeA_Down(void);
void BatMaxChargeA_Up(void);
void BatMaxChargeV_Down(void);
void BatMaxChargeV_Up(void);
void BatMinDischargeV_Down(void);
void BatMinDischargeV_Up(void);
void BatLowVProt_Down(void);
void BatLowVProt_Up(void);
void BatEmptyV_Down(void);
void BatEmptyV_Up(void);
void BatFullV_Down(void);
void BatFullV_Up(void);
/* list line: "n." (n capped at 99, digits from `zero`) then the text, rest of the line blanked */
void Menu_DrawItem(uint8_t n, uint8_t zero, uint8_t sep, uint8_t row, const char *text, uint8_t inv);
void Menu_DrawLine(uint8_t n, uint8_t row, const char *text, uint8_t sel);
void Msg_SysInit(void);
void BatCapacity_Down(void);
void BatCapacity_Up(void);
void EpsChangeover_Down(void);
void EpsChangeover_Up(void);
/* number step on row 2 or 6 */
/* CE_MODIFIED: where the Discharge Depth screen has its two numbers, on-grid and EPS (original: column 10, rows 2 and 6;
 * NumStep_Row2or6 and BatDischargeDepth_Up are used by that screen only) */
#define DEPTH_COL      23
#define DEPTH_ROW_ON   1
#define DEPTH_ROW_EPS  3
void NumStep_Row2or6(void);
void BatDischargeDepth_Up(void);

/* ---- src/app/menu_apply.c ---- */
/* Settings -> Auto Test: open the autotest screen */
void Menu_Settings_OkAutoTest(void);
/* Baudrate editor Up/Down */
void Comm_BaudUpDown(void);
void TimingEdit_Next(void);
/* Control 81.S1: read DSP parameter 0x32, set byte 1, write it back */
void Control81S1_Apply(void);
void Settings_OkEpsMode(void);
void Settings_OkWorkMode(void);
void Settings_OkCommunication(void);
void CommParity_UpDown(void);
/* force charge time editor Back/step: previous field, or leave */
void ForceChargeTime_Back(void);
/* open the TOU slot editor on slot 0 (copied to g_touEditRec) */
void TouEdit_Open(void);
/* TOU slot editor Back: save the slot (field 0) or step back one field */
void TouEdit_Back(void);
/* TOU slot editor Up/Down; on field 0 it switches between the slots */
void TouEdit_UpDown(void);
/* draw the TOU editor digit rows: "hh:mm" time rows or 4-digit value rows */
void TouEdit_DrawRows(void);
/* TOU slot editor: draw the page (redraw) and the selected field */
void TouEdit_DrawPage(uint8_t redraw);
/* timing editor: split the 6 values into digits (BCD times, decimal for every third) and draw */
void TimingEdit_Open(void);
/* TOU slot editor OK: store the field and go to the next one (wraps after 18) */
void TouEdit_Ok(void);
/* TOU editor field idx as a Modbus register value */
uint16_t TouEdit_FieldToReg(uint8_t idx);
/* Modbus write of TOU editor field idx; 1 = rejected */
uint8_t TouEdit_WriteReg(uint8_t idx, uint16_t v);
/* Peak Shaving thresholds: discharge (row 6) and charge (row 3), 100..2500 W */
void Menu_PeakShaveThresh(void);
/* battery brand list (3 lines, the stored one selected) */
void Menu_BatBrand(void);
/* Set ForceChargeTime: start / end hour and minute as four number fields */
void Menu_ForceChargeTime(void);

/* ---- src/app/menu_bat.c ---- */
/* Max Discharge(A) 0..70.00 */
void Menu_BatMaxDischargeA(void);
/* Max Charge(A) 0..65.00 */
void Menu_BatMaxChargeA(void);
/* Over(V)Protection: at least the max charge voltage (47.0 V) .. 59.3 V */
void Menu_BatOverVProt(void);
/* Battery Capacity 1..999 Ah */
void Menu_BatCapacity(void);
/* Empty Discharged(V) 42.50 .. min(54.00, full - 0.01) */
void Menu_BatEmptyV(void);
/* Full Charged(V) max(47.01, empty + 0.01) .. 58.90 */
void Menu_BatFullV(void);
/* Max Charge(V): max(46.0, min discharge + 0.1) .. min(58.9, over protection - 0.1) */
void Menu_BatMaxChargeV(void);
/* Min Discharge(V): limits depend on the battery type */
void Menu_BatMinDischargeV(void);
/* Low(V)Protection: below the min discharge voltage (max 54.0 V) */
void Menu_BatLowVProt(void);
/* Discharge Depth: EPS (off-grid) and on-grid, 0..90 % (type 1 unless Trina: CE_Depth_Limit) */
void Menu_BatDischargeDepth(void);
/* password, then the Battery Parameter screen */
void Menu_GoBatteryParam(void);
/* Settings: OK on "Battery Parameter" */
void Menu_Settings_OkBattery(void);
/* OK on the battery type list: the line becomes the battery type (the list order depends on Trina / SN 0x5A ... */
void Menu_BatteryParam_Ok(void);
/* Battery Parameter list: type, capacity (not for the BMS battery types 0..5), discharge depth, brand (type ... */
void Menu_BatteryParamList(void);
/* Battery Parameter list with the user-defined battery items (capacity, voltages, currents; only for the ... */
void Menu_BatteryParamListFull(void);
/* Battery Type list: the brands of the OEM variant (Trina: 4, AZZURRO: 6, others: 7), cursor on the ... */
void Menu_BatteryParam(void);

/* ---- src/app/menu_bat_done.c ---- */
/* Back: two levels up, to Settings */
void Menu_BackToSettings(void);

/* ---- src/app/menu_comm.c ---- */
/* Modbus address 1..99 */
void Menu_CommAddr(void);
/* baud rate 9600 / 19200 / 38400 / 57600 / 115200 (option list) */
void Menu_CommBaud(void);
/* data bits 5..8 */
void Menu_CommDataBits(void);
/* parity None / Odd / Even */
void Menu_CommParity(void);
/* stop bits 1..2 */
void Menu_CommStopBits(void);

/* ---- src/app/menu_editors.c ---- */
void Menu_AntiRefluxCtrl(void);
void Menu_RefluxPower(void);
void Menu_HardAntiRefluxCtrl(void);
void Menu_HardRefluxPower(void);
/* Meter Control on/off */
void Menu_MeterCtrl(void);
/* Logic interface on/off */
void Menu_LogicInterface(void);
/* EPS mode on/off */
void Menu_EpsModeCtrl(void);
/* CT Calibration -300..300 W */
void Menu_CtCalibration(void);
/* CTpv Scale Factor 1.00..5.00 */
void Menu_CtpvScale(void);
/* Set EPS Changeover Time 1..600 s */
void Menu_EpsChangeoverTime(void);
/* Set ForceCharge Enable on/off */
void Menu_ForceChargeEn(void);
/* CT Direction: option editor and the CT A/B/C power lines */
void Menu_CtDirection(void);

/* ---- src/app/menu_main.c ---- */
/* Back from Energy Statistic */
void Menu_EnergyStat_Back(void);
void EventList_Ok(void);
/* item 4: Energy Statistic */
void Menu_Main_OkEnergyStat(void);
/* item 1: Event List */
void Menu_Main_OkEventList(void);
void EventList_Ok2(void);
/* item 3: Software Update (via the password screen) */
void Menu_Main_OkUpdate(void);
/* item 0: Enter Setting */
void Menu_Main_OkSettings(void);
/* item 2: System Information */
void Menu_Main_OkSystemInfo(void);
/* Back from Event List */
void Menu_EventList_Back(void);
void Menu_Main(void);
void ForceChargeTime_Back2(void);
void BatMaxDischargeA_Back(void);
void BatOverVProt_Back(void);
void BatMaxChargeA_Back(void);
void BatMaxChargeV_Back(void);
void BatMinDischargeV_Back(void);
void BatLowVProt_Back(void);
void BatEmptyV_Back(void);
void BatFullV_Back(void);
void Control81S1_Back(void);
void ClearEvents_Back(void);
void TwoLineSettings_OkEpsChangeover(void);
void EpsChangeover_Back(void);
void TwoLineSettings_Back(void);
void LogicIf_Back(void);
void CountryUnlock_Back(void);
void Menu_BackToMain2(void);
void PfTime_Back(void);
void QvTime_Back(void);
void StartParams_Back(void);
void SetTime_Back(void);
void Menu_BackToSettings2(void);
void Language_Back(void);
void Menu_Communication_Back(void);
void Communication_Back(void);

/* ---- src/app/menu_misc.c ---- */
/* Back from an event page */
void EventPage_Back(void);
void EpsMode_Back(void);
void FaultRecord_Back(void);
void ForceChargeEn_Back(void);
/* open an event page */
void EventPage_Open(void);
void Settings_OkLogicIf(void);
void Settings_OkCtpvScale(void);
void EventPage_Open2(void);
/* "Success" message */
void Msg_Success(void);
/* clear production data ("ClearProd") */
void Menu_ClearProd(void);
/* CT calibration editor OK */
void CtCalib_Ok(void);
/* toggle g_eventListView and redraw */
void EventList_ToggleView(void);
/* password screen Back: leave on the first digit, else re-enter */
void Password_Back(void);
void TimingEdit_Back(void);
/* password, then SystemInfo_Draw */
void Menu_PasswordThen26b60(void);
void Menu_CountryUnlock(void);
/* Up/Down between energy statistic pages */
void EnergyStat_UpDown(void);
/* Up/Down with wrap-around, then redraw Home_Draw */
void Menu_UpDownWrap(void);
/* event list pages: 8 events per page */
void EventList_Pages(void);
/* fault record pages: 8 per page; OK toggles the view (EventList_ToggleView) */
void FaultRecord_Pages(void);
/* Back from CT Direction */
void CtDir_Back(void);
/* Up/Down on the country number (Set Country) */
void CountryNum_UpDown(void);
void Wizard_Finish(void);
/* settings list by access level */
void Menu_SettingsList(void);
/* password, then the Update menu */
void Menu_PasswordUpdate(void);
/* open the event list pages */
void EventList_Open(void);
/* language selected (unknown index -> English) */
void Language_Ok(void);
/* Logic Interface OK: 0x55 = enabled, 0xAA = disabled */
void LogicIf_Ok(void);
void StartParams_Open(void);
void Menu_ClearEvents(void);
/* Back from Work Mode */
void WorkMode_Back(void);
/* password, then PCC lock flag clear */
void Menu_PasswordPccUnlock(void);
/* Back in the settings list: jump to the last line first, then leave */
void SettingsList_Back(void);
/* message, then password for CT Direction */
void Menu_PasswordCtDir(void);
/* EPS Mode Control OK (not in storage mode 3) */
void EpsMode_Ok(void);
/* Up/Down forwarded to SystemInfo_Page (2 = up, 1 = down) */
void Menu_UpDownForward(void);
/* Back to the main menu */
void Menu_BackToMain(void);
/* Set Country (only in the first 24 h of operation, or when unlocked) */
void Menu_SetCountryLocked(void);
void EventList_Open2(void);

/* ---- src/app/menu_pcc.c ---- */
void Menu_PccImportLimit(void);
void Menu_PccLimitTime(void);
void Menu_PccExportLimit(void);
void Menu_PccProtectTime(void);
void Menu_PccDeviceType(void);
void Menu_PccLimitBit(void);
void Menu_PccLockEnable(void);
void Menu_PccResetFlag(void);
/* Lock flag bit cleared (the caller pushed the navigation state) */
void Menu_PccLockFlagClear(void);
void Menu_Pcc(void);
/* list Up/Down key handler: move the selection, clear the screen when it crosses line 3, redraw the 9-line page */
void MenuList_UpDown(void);
/* language list (10 entries, the current one selected) */
void Menu_Language(void);
/* PCC status query: state (+0x0A), fault bits (+0x0B), lock flag, remaining resets */
void Menu_PccStatus(void);

/* ---- src/app/menu_screens.c ---- */
/* Set Communication */
void Menu_Communication(void);
/* System Information: 3 pages drawn by SystemInfo_Page */
void Menu_SystemInfo(void);
/* password prompt: 4 digits at text columns 11..14, row 4 */
void Menu_Password(void);
/* password digit Down: blank (10) -> 0, else count down 9..0 with wrap; redraw */
void Password_DigitDown(void);
/* password digit Up: blank (10) -> 0, else count up 0..9 with wrap; redraw */
void Password_DigitUp(void);
/* Energy Statistic: 5 pages (Today .. Lifetime), Down = next page */
void Menu_EnergyStat(void);
/* home screen (energy-flow picture); Back -> Menu_Main via Home_Back */
void Screen_Home(void);
/* Event List: Current EventList / history */
void Menu_EventList(void);
/* Auto Test list */
void Menu_AutoTest(void);
/* Work Mode Set: Auto / Time-of-use / Timing / Passive / Peak Shaving, cursor on the current mode */
void Menu_WorkMode(void);
void Menu_Settings(void);
/* Up/Down in the Event List menu */
void EventListMenu_UpDown(void);
void Settings_OkMeterCtrl(void);
void Settings_OkCtCalib(void);
void Settings_OkClearEnergy(void);
void Settings_OkSafetyParams(void);
void Settings_OkSetCountry(void);
void WorkModeMenu_UpDown(void);
void TwoLineMenu_UpDown(void);
void MainMenu_UpDown(void);
/* Back to the installer or the user settings list */
void Menu_BackToSettingsList(void);
/* Up in the country list */
void CountryList_Up(void);
void BatteryParam_Back(void);
void BatDischargeDepth_Back(void);
/* CE_MODIFIED (added): the two depths of the editor taken for "Save", "Success" (menu_apply.c) */
void BatDepth_Take(void);
void BatBrand_Back(void);
/* Down in the country list */
void CountryList_Down(void);
/* Set Country: list of country names 0..0x81 */
void Menu_SetCountry(void);
/* Control 81.S1: Enable / Disable */
void Menu_Control81S1(void);
/* Up/Down in Control 81.S1: 0 = enable (0x0F), 1 = disable (0x0A) */
void Ctrl81S1_UpDown(void);
/* Up/Down in a g_menu[].text list (clears the screen when the page changes) */
void Menu_ListUpDown(void);
/* QV Time Setting: two digits "dd s" */
void Menu_QvTime(void);
/* PF Time Setting: four digits "d.ddd s" */
void Menu_PfTime(void);
/* Up/Down in a g_menu[].text list (no page-change clear) */
void TextList_UpDown(void);
/* push the screen, then Menu_AntiReflux from the first line */
void Menu_AntiRefluxFromTop(void);
void Settings_OkPcc(void);
void CommMenu_UpDown(void);
/* Up/Down in a g_menu[].text list, clearing the screen at a page edge */
void TextList_UpDownClear(void);
/* Update menu: Update(PCS) / Update(BMS) */
void Menu_Update(void);
/* Anti-reflux menu */
void Menu_AntiReflux(void);
/* language list Up/Down */
void LanguageList_UpDown(void);
/* glyphs "20yy-mm-dd hh:mm" of record idx */
void Record_DrawTime(uint8_t idx);
/* start parameters menu */
void Menu_StartParams(void);
/* start parameters menu Up/Down */
void StartParams_UpDown(void);
/* Up/Down in a g_menu[].text list (clears the screen when the page changes) */
void TextList_UpDownPage(void);
/* two-line settings menu */
void Menu_TwoLineSettings(void);
/* QV Time digit Down: blank (10) -> 0, else count down to 0 (no wrap); redraw */
void QvTime_DigitDown(void);
/* PF Time digit Down: blank -> 0, else count down to 0; redraw "d.ddd" */
void PfTime_DigitDown(void);
/* PF Time digit Up: the first digit is 0 or 1 and with 1 the rest stay 0 (max 1.000) */
void PfTime_DigitUp(void);
/* QV Time digit Up: the first digit is 0..3 and with 3 the second stays 0 (max 30) */
void QvTime_DigitUp(void);
/* OK on the password prompt: next digit, or after the 4th compare with the passwords (level 3 / 2 / user 1; ... */
void Menu_PasswordCheck(void);

/* ---- src/app/menu_keys.c ---- */
/* System Information: four pages, OK does nothing, Up/Down turn the page */
void Menu_SystemInfoPages(void);

/* ---- src/app/modbus_settime.c ---- */
/* OK in the date/time editor: next digit, after the last one check and set the clock (logged like the RS485 ... */
void DateEdit_Ok(void);

/* ---- src/app/numedit.c ---- */
/* option list editor: options[value] is shown */
int NumEdit_StepOption(uint8_t col, uint8_t row, uint8_t mode, const char *options);
/* number editor: digit-wise editing (g_numEdit._0d = cursor digit from the left), value shown with ... */
int NumEdit_Step(uint8_t col, uint8_t row, uint8_t mode, const char *unit);
/* NumEdit_Step for a code with gaps: Up / Down jump over 50..104, 110..115 and 118..127 (only 0..49, ... */
int NumEdit_StepCodes(uint8_t col, uint8_t row, uint8_t mode, const char *unit);

/* ---- src/app/pct_format.c ---- */
/* format an energy value (1/100 kWh) as "d.ddKWh" with up to 8 integer digits */
void Energy_FormatKwh(uint32_t v, char *out);

/* ---- src/app/power_page_standby.c ---- */
void CtDirPage_Refresh(void);

/* ---- src/app/status_line.c ---- */
void Home_DrawStatus(void);

/* ---- src/app/status_icons.c ---- */
/* status icons at x 0 (blinking when both a and the meter are on) and x 0x45 */
void Status_DrawIcons(uint8_t rs485, uint8_t uart0);

/* ---- src/app/active_events.c ---- */
void CountryStdVersion_Text(uint8_t *buf);

/* ---- src/app/lcd_init.c ---- */
/* open a sub screen from the main menu */
void Menu_OpenSub(void);

/* ---- src/app/sys_helpers.c ---- */
/* every 6th call: SystemInfo_Page(4) */
void SystemInfo_Refresh(void);

/* ---- src/app/sys_info.c ---- */
/* System Information: serial, software versions, hardware version */
void SystemInfo_Draw(void);

/* ---- src/app/sys_info_pages.c ---- */
void SystemInfo_Page(uint8_t key);

/* ---- src/app/text_parts.c ---- */
/* Modbus address as two decimal digits */
void ModbusAddr_ToText(uint8_t *buf);
/* "Enabled" / "Disabled" for the logic interface */
void LogicIf_AppendText(char *s);
/* name of the current work (storage) mode */
void WorkMode_AppendText(char *s);

/* ---- src/app/time_digit_edit.c ---- */
void TimeDigitEdit_Key(void);

/* ---- src/app/tou_splitvalue.c ---- */
/* no caller left: CE_Timing_WritePending */
uint8_t TouEdit_SplitValue(uint8_t f, int16_t v);

/* ---- src/app/wiz_num.c ---- */
void Wizard_NumToDigits(int val, int dec, int w);

/* ---- src/app/wizard_bat_select.c ---- */
void Wizard_Step3(void);
void Wizard_Step2(void);
void Wizard_Step10(void);
void Wizard_Step8(void);
void Wizard_Step6(void);
void Wizard_Step5(void);
void Wizard_Step4(void);
void Wizard_Step7(void);
void Wizard_Step9(void);
void Wizard_Step11(void);
void Wizard_Step12(void);

/* ---- src/app/wizard_num.c ---- */
void Wizard_NumOk(void);
/* setup wizard Up: next option of a direct step, else the selected digit +1 (wraps to 0; refused outside ... */
void Wizard_NumUp(void);
/* setup wizard Down: previous option of a direct step (wraps to the last), else the selected digit -1 (wraps ... */
void Wizard_NumDown(void);
/* setup wizard number step: open the editor for the g_bms value of the step (digits from its current value), ... */
void Wizard_NumScreen(void);

/* g_wizardStep: the step, index into k_wizardSteps. With a battery that has a BMS (BATTYPE_AMASS..
 * BATTYPE_DOWELL) the wizard ends before WIZSTEP_CAPACITY. */
enum {
	WIZSTEP_TIME            = 0,
	WIZSTEP_COUNTRY         = 1,
	WIZSTEP_BATTERY_TYPE    = 2,
	WIZSTEP_CAPACITY        = 3,
	WIZSTEP_MAX_CHARGE_V    = 4,
	WIZSTEP_MAX_CHARGE_A    = 5,
	WIZSTEP_OVER_V_PROT     = 6,
	WIZSTEP_MIN_DISCHARGE_V = 7,
	WIZSTEP_MAX_DISCHARGE_A = 8,
	WIZSTEP_LOW_V_PROT      = 9,
	WIZSTEP_DEPTH           = 10,
	WIZSTEP_EMPTY_V         = 11,
	WIZSTEP_FULL_V          = 12,
	WIZSTEP_COUNT           = 13
};

/* g_wizardNumStep: the value a number step edits, as index into k_wizNumSteps and as word of the
 * battery settings (g_bms.h[]) */
enum {
	WIZNUM_CAPACITY        = 1,
	WIZNUM_MAX_CHARGE_V    = 3,
	WIZNUM_MAX_CHARGE_A    = 4,
	WIZNUM_OVER_V_PROT     = 5,
	WIZNUM_MIN_DISCHARGE_V = 6,
	WIZNUM_MAX_DISCHARGE_A = 7,
	WIZNUM_LOW_V_PROT      = 8,
	WIZNUM_DEPTH_OFF_GRID  = 9,
	WIZNUM_EMPTY_V         = 11,
	WIZNUM_FULL_V          = 12
};

/* k_wizardSteps: the setup wizard's steps */
typedef struct { int id; const char *text[10]; } WizOpt_t;
typedef struct { void (*fn)(void); const char *title[10]; const WizOpt_t *opts; } WizardStep_t;

/* menu tables of src/app/menu_apply.c, energy_page.c, wizard_num.c */
typedef struct { uint8_t col, row; uint16_t min, max, r6; const char *unit; } FieldEdit_t;
typedef struct { uint8_t b0, b1; uint16_t min, max; uint8_t r6[2]; const char *unit; } TouField_t;
typedef struct { const char *text[10]; uint8_t row, col; uint8_t r2a[2]; } TimingLabel_t;
typedef struct { const char *text[10]; uint8_t row, col; } FctLabel_t;
typedef struct { uint32_t idx; const char *text[10]; } EnergyPeriodName_t;
typedef struct { const char *text[10]; uint8_t row; uint8_t col; uint8_t w; uint8_t vcol; uint8_t pad[4]; } EnergyRowLabel_t;
typedef struct { uint8_t r0; uint8_t len; uint8_t r2[2]; const char *unit; uint8_t dec; uint8_t direct; uint16_t min; uint16_t max; uint8_t re[2]; } WizNum_t;

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* "ClearProd" */
extern const char k_txtClearProd[];   /* 0x62224 */
/* "ClearEvents" (event log text) */
extern const char k_txtClearEvents[];   /* 0x6222E */
extern const FieldEdit_t g_forceChargeTimeEdit[4];   /* 0x62270 the forced-charge time fields */
extern const TimingLabel_t k_timingLabels[6];   /* 0x622F0 the timing mode labels */
extern const FctLabel_t k_fctLabels[2];   /* 0x623F8 forced-charge time labels */
extern const WizardStep_t k_wizardSteps[];   /* 0x62450 the setup wizard's steps */
/* "DSPM" */
extern const char k_txtDspM[];   /* 0x62D74 */
/* "DSPS" */
extern const char k_txtDspS[];   /* 0x62D79 */
extern EnergyPeriodName_t g_energyPeriodNames[6];   /* 0x62F88 Energy Statistic: period names */
extern EnergyRowLabel_t g_energyRowLabels[10];   /* 0x63064 Energy Statistic: row labels */
extern const WizNum_t k_wizNumSteps[];   /* 0x63244 the setup wizard's number editors */
extern const TouField_t k_touEditFields[];   /* 0x633A4 the time-of-use editor's fields */
/* "Break!(ESC) exit" */
extern const char k_txtBreakEsc[];   /* 0x6363C */
/* "Testfail" */
extern const char k_txtTestFail[];   /* 0x6364D */
/* "(OK) Test 59.S1" */
extern const char k_txtOk59S1[];   /* 0x63671 */
/* "(OK) Test 59.S2" */
extern const char k_txtOk59S2[];   /* 0x63687 */
/* "(OK) Test 27.S1" */
extern const char k_txtOk27S1[];   /* 0x63697 */
/* "(OK) Test 27.S2" */
extern const char k_txtOk27S2[];   /* 0x636A7 */
/* "(OK) Test 81>.s1" */
extern const char k_txtOk81oS1[];   /* 0x636B7 */
/* "(OK) Test 81>.s2" */
extern const char k_txtOk81oS2[];   /* 0x636C8 */
/* "(OK) Test 81<.s1" */
extern const char k_txtOk81uS1[];   /* 0x636D9 */
/* "(OK) Test 81<.s2" */
extern const char k_txtOk81uS2[];   /* 0x636EA */
/* "Testing 59.S1..." */
extern const char k_txtTesting59S1[];   /* 0x636FB */
/* "Testing 59.S2... " */
extern const char k_txtTest59S2[];   /* 0x63712 */
/* "Testing 27.S1... " */
extern const char k_txtTest27S1[];   /* 0x63729 */
/* "Testing 27.S2..." */
extern const char k_txtTest27S2[];   /* 0x63740 */
/* "Testing 81>S1..." */
extern const char k_txtTest81oS1[];   /* 0x63751 */
/* "Testing 81>S2..." */
extern const char k_txtTest81oS2[];   /* 0x63762 */
/* "Testing 81<S1..." */
extern const char k_txtTest81uS1[];   /* 0x63773 */
/* "Testing 81<S2..." */
extern const char k_txtTest81uS2[];   /* 0x63784 */
/* uint16_t Back+OK hold time 0..250 */
extern uint16_t g_keyHoldCnt;   /* 0x10000006 */
/* uint16_t key auto-repeat timer */
extern uint16_t g_keyRepeatCnt;   /* 0x10000008 */
/* uint8_t[4] glyph indices of the password digits on screen (14 = blank) */
extern uint8_t g_pwdShown[4];   /* 0x1000001E */
/* time-of-use editor option texts; option texts per field */
extern const char *g_txtTouOptions[][10];   /* 0x10000560 */
extern uint16_t g_mbReg0216_EpsV;   /* 0x10001568 SOFAR_REG_EPSV EPS output voltage, 0.1 V */
extern char g_wizText[30];   /* 0x100051E6 */
extern int8_t g_touEditDigits[24];   /* 0x10005F44 time-of-use editor digits: hh mm hh mm pppp (charge), the same (discharge) */
/* uint8_t selected line = index into g_menu */
extern volatile uint8_t g_menuSel;   /* 0x2007C04C */
/* home screen selection */
extern uint8_t g_homeSel;   /* 0x2007C04D */
/* uint8_t last line index of the current list */
extern uint8_t g_menuLast;   /* 0x2007C04E */
/* uint8_t[] password digits being entered (Menu_Password) */
extern uint8_t g_pwdDigits[4];   /* 0x2007C058 */
/* uint8_t hardware variant: 0 = keys on P0.23..26, else P1.18..21; 0 = keys on P0, else on P1 */
extern uint8_t g_keyPinsAlt;   /* 0x2007C06B */
/* uint8_t released key code (set by Key_Process, consumed by Task05); released key code for Task05 */
extern uint8_t g_keyEvent;   /* 0x2007C0A0 */
/* uint8_t current key for the menu code: 1 Back, 2 OK, 4 Up, 8 Down */
extern uint8_t g_key;   /* 0x2007C0A1 */
/* uint8_t set by the password check: 1 user, 2 / 3 higher levels */
extern uint8_t g_accessLevel;   /* 0x2007C0DA */
/* 0x55 = setup wizard done, EEPROM 0x33 */
extern uint8_t g_wizardDone;   /* 0x2007C0F8 */
/* menu timeout (ticks), 0 = stay */
extern uint32_t g_menuTimeout;   /* 0x2007C0FC */
/* uint16_t CTpv Scale Factor x100 (1.00..5.00), EEPROM 0x130B */
extern uint16_t g_ctpvScale;   /* 0x2007C154 */
/* uint16_t Hard Reflux Power (W), 0..3100, EEPROM 0x1304 */
extern uint16_t g_hardRefluxPower;   /* 0x2007C176 */
/* uint8_t Hard Anti Reflux Control on/off, EEPROM 0x1306 */
extern uint8_t g_hardRefluxEn;   /* 0x2007C178 */
/* uint8_t 1 when g_productSN[0] == 'T' (4-line battery list AMASS/Trinabess/LG/Alpha); 1 = echo requests
 * instead of answering */
extern uint8_t g_oemTrina;   /* 0x2007C186 */
/* state texts for the SD log [state] */
extern const char *g_txtState[];   /* 0x2007C190 */
/* uint8_t Control 81.S1 choice */
extern uint8_t g_ctrl81S1;   /* 0x2007C212 */
/* text row of the status messages; message row */
extern uint8_t g_msgRow;   /* 0x2007C213 */
extern uint8_t g_wizDigits[4];   /* 0x2007C218 */
extern uint16_t g_wizValue;   /* 0x2007C220 */
extern uint16_t g_wizValue2;   /* 0x2007C222 */
/* uint8_t digits of the digit-by-digit editors (PF time: 4 digits at +0; QV time: 2 at +8) */
extern uint8_t g_digitEdit[4];   /* 0x2007C228 */
/* uint8_t digits of the QV Time Setting editor (2 BCD digits) */
extern uint8_t g_digitEdit2[];   /* 0x2007C230 */
extern char g_wizNumText[8];   /* 0x2007C240 */
/* setup wizard step (index into k_wizardSteps); country index */
extern uint8_t g_wizardStep;   /* 0x2007C247 */
/* setup wizard numeric step (index into k_wizNumSteps) */
extern uint8_t g_wizardNumStep;   /* 0x2007C248 */
/* const char *[5]: 9600 .. 115200bps (Baudrate options) */
extern const char *g_txtBaud[];   /* 0x2007C2CC */
extern const char *g_txtParity[3];   /* 0x2007C2E0 Parity options NONE, ODD, EVEN */
extern uint8_t g_menuListPage;   /* 0x2007C2EC */
extern uint8_t g_menuListPageShown;   /* 0x2007C2ED */
extern uint8_t g_textListPage;   /* 0x2007C2EE */
extern uint8_t g_textListPageShown;   /* 0x2007C2EF */
extern uint8_t g_listPage;   /* 0x2007C2F0 */
extern uint8_t g_listPageShown;   /* 0x2007C2F1 */
/* System Information page (0..6) */
extern uint8_t g_infoPage;   /* 0x2007C2F2 */
/* last System Information page (5 or 6) */
extern uint8_t g_infoPageMax;   /* 0x2007C2F3 */
/* battery brand names [n][2 languages]; "US2000", ... */
extern const char *g_txtBatBrands[][2];   /* 0x2007C478 */
/* Battery Parameter list texts [n][10 languages]; "Battery Type", "Battery Capacity", "Discharge
 * Depth" */
extern const char *g_txtBatParam[][10];   /* 0x2007C490 */
/* "Battery Capacity" */
extern const char *g_txtBatCapacity[];   /* 0x2007C4B8 */
/* "Discharge Depth" */
extern const char *g_txtBatDischargeDepth[];   /* 0x2007C4E0 */
extern const char *g_txtBatMaxChargeA[][10];   /* 0x2007C508 "Max Charge(A)", "Over(V)Protection" [n][language] */
/* "Over(V)Protection" */
extern const char *g_txtBatOverVProt[];   /* 0x2007C530 */
/* "Max Charge(V)" */
extern const char *g_txtBatMaxChargeV[];   /* 0x2007C558 */
/* "Max Discharge(A)" */
extern const char *g_txtBatMaxDischargeA[];   /* 0x2007C580 */
/* "Low(V)Protection", "Min Discharge(V)", ... */
extern const char *g_txtBatLowVProt[];   /* 0x2007C5A8 */
/* "Min Discharge(V)" */
extern const char *g_txtBatMinDischargeV[];   /* 0x2007C5D0 */
/* "Empty Discharged(V)" */
extern const char *g_txtBatEmptyV[];   /* 0x2007C5F8 */
extern const char *g_txtBatVoltLimits[][10];   /* 0x2007C620 "Empty Discharged(V)", "Full Charged(V)" [n][language] */
/* text tables x5: Auto, Time-of-use, Timing, Passive, Peak Shaving Mode */
extern const char *g_txtWorkMode[][10];   /* 0x2007C6C0 */
/* "Update(PCS)", "Update(BMS)", TOU rules; [2..5] TOU editor rules text */
extern const char *g_txtUpdate[][10];   /* 0x2007C788 */
/* const char *[lang][2] option texts */
extern const char *g_optLimitBit[][2];   /* 0x2007C878 */
/* const char *[lang][2]: domestic / non-domestic */
extern const char *g_optDeviceType[][2];   /* 0x2007C8C8 */
/* const char *[lang][2] option texts */
extern const char *g_optLockEnable[][2];   /* 0x2007C918 */
/* const char *[lang][2] option texts */
extern const char *g_optResetFlag[][2];   /* 0x2007C968 */
/* const char *[lang][2] option texts */
extern const char *g_optLockFlagClear[][2];   /* 0x2007C9B8 */
extern const char *g_txtMisc[][10];   /* 0x2007CA08 texts [n][language]: [2] System Information, [3] / [4] peak shaving; the first entries are also read as [n][2] pairs (CT direction options) */
/* const char *[5][10]: Enter Setting, Event List, System Information, Software Update, Energy
 * Statistic */
extern const char *g_txtMainMenu[][10];   /* 0x2007CAD0 */
/* "Enable 81.S1", "Disable 81.S1" */
extern const char *g_txt81S1[][10];   /* 0x2007CB98 */
extern const char *g_txtForceCharge[][10];   /* 0x2007CD00 "Set ForceCharge Enable" / "... Time" [n][language] */
/* anti-reflux menu texts; anti-reflux menu: [0..3] items, [4] "Meter Control" */
extern const char *g_txtAntiReflux[][10];   /* 0x2007CD50 */
/* text table: Anti Reflux Control */
extern const char *g_txtAntiRefluxCtrl[];   /* 0x2007CD50 */
/* text table: Reflux Power */
extern const char *g_txtRefluxPower[];   /* 0x2007CD78 */
/* text table: Hard Anti Reflux Control */
extern const char *g_txtHardAntiRefluxCtrl[];   /* 0x2007CDA0 */
/* text table: Hard Reflux Power */
extern const char *g_txtHardRefluxPower[];   /* 0x2007CDC8 */
/* text tables x7 (PCC list items 1..7); = g_txtPccLimitBit: 7 tables */
extern const char *g_txtPccItemsA[][10];   /* 0x2007CE18 */
/* text table: PCC Limit bit */
extern const char *g_txtPccLimitBit[];   /* 0x2007CE18 */
/* text table: Device type */
extern const char *g_txtPccDeviceType[];   /* 0x2007CE40 */
/* text table: current export limit */
extern const char *g_txtPccExport[];   /* 0x2007CE68 */
/* text table: current import limit */
extern const char *g_txtPccImport[];   /* 0x2007CE90 */
/* text table: current limit time */
extern const char *g_txtPccLimitTime[];   /* 0x2007CEB8 */
/* text table: current protect time */
extern const char *g_txtPccProtectTime[];   /* 0x2007CEE0 */
/* text table: Lock enable bit */
extern const char *g_txtPccLockEnable[];   /* 0x2007CF08 */
/* text tables x3 (PCC list items 8..10); = g_txtPccResetFlag: 3 tables */
extern const char *g_txtPccItemsB[][10];   /* 0x2007CF30 */
/* text table: Reset flag bit */
extern const char *g_txtPccResetFlag[];   /* 0x2007CF30 */
/* text table: Lock flag bit cleared */
extern const char *g_txtPccLockFlagClear[];   /* 0x2007CF58 */
/* text tables x19: Menu_Settings items (Battery Parameter ...) */
extern const char *g_txtSettings[][10];   /* 0x2007CFA8 */
extern const char *g_txtSetCountry[][10];   /* 0x2007D020 "Set Country" [n][language] */
/* "Logic interface" */
extern const char *g_txtLogicIf[];   /* 0x2007D110 */
extern const char *g_txtCtpvScale[][10];   /* 0x2007D1B0 "CTpv Scale Factor" [n][language] */
/* "CT Direction" */
extern const char *g_txtCtDirection[];   /* 0x2007D1D8 */
/* "Meter Control" */
extern const char *g_txtMeterCtrl[];   /* 0x2007D278 */
/* text tables x5: Communication Addr., Baudrate, Databits, Parity, Stopbits */
extern const char *g_txtComm[][10];   /* 0x2007D2A0 */
/* "Set START Parameters", "Set Safety Voltage", ... */
extern const char *g_txtStartParams[][10];   /* 0x2007D368 */
/* "EventID TrigTime" */
extern const char *g_txtEventHeader[];   /* 0x2007D408 */
extern const char *g_txtSysInfo[][10];   /* 0x2007D430 System Information / event list labels [n][language] */
/* country names */
extern const char *g_txtCountries[];   /* 0x2007D660 */
/* "Invalid Country Code!" */
extern const char *g_txtInvalidCountry[];   /* 0x2007D868 */
/* "SD Card Fault!", "Start Update"; [0] "SD Card Fault!", [1] "Start Update" */
extern const char *g_txtSdFault[][10];   /* 0x2007D890 */
/* "Start Update", "Start Update BMS" */
extern const char *g_txtStartUpdate[];   /* 0x2007D8B8 */
/* "Start Update BMS", "Updating ARM...", ...; [0] "Start Update BMS", [3] "Updating ARM...", [5]
 * "Update ARM Fail!", [6] "Update BMS Fail!" */
extern const char *g_txtBmsUpdate[][10];   /* 0x2007D8E0 */
/* "Updating DSP2..." */
extern const char *g_txtUpdatingDsp2[10];   /* 0x2007D908 */
/* "Updating DSP1..." */
extern const char *g_txtUpdatingDsp1[10];   /* 0x2007D930 */
extern const char *g_txtUpdating[][10];   /* 0x2007D958 "Start Update", "Updating ARM...", ... [n][language] */
/* "Update ARM Fail!", "Update BMS Fail!" */
extern const char *g_txtUpdateArmFail[];   /* 0x2007D9A8 */
/* "Update BMS Success!" */
extern const char *g_txtBmsUpdateOk2[];   /* 0x2007D9D0 */
/* "Update DSP2 Fail!" */
extern const char *g_txtUpdateDsp2Fail[];   /* 0x2007D9F8 */
/* "Update DSP1 Fail!" */
extern const char *g_txtUpdateDsp1Fail[];   /* 0x2007DA20 */
/* "Update DSP2 Success!" */
extern const char *g_txtUpdateDsp2Ok[];   /* 0x2007DA48 */
/* "Update DSP1 Success!" */
extern const char *g_txtUpdateDsp1Ok[];   /* 0x2007DA70 */
/* "Update BMS Success!" */
extern const char *g_txtBmsUpdateOk[];   /* 0x2007DA98 */
/* text tables x2: Current EventList, ... */
extern const char *g_txtEventMenu[][10];   /* 0x2007DAC0 */
extern const char *g_txtEpsMode[][10];   /* 0x2007DB10 EPS mode title / list [n][language] */
extern const char *g_txtEps[][10];   /* 0x2007DB38 EPS texts ("Set EPS Changeover Time", ...) [n][language] */
/* "Success"; " Input Password! " */
extern const char *g_txtSuccess[];   /* 0x2007DCC8 */
/* "Input Password!" */
extern const char *g_txtInputPassword[];   /* 0x2007DCF0 */
extern const char *g_txtPwdIncorrect[];   /* 0x2007DD18 "Incorrect, Try Again!" */
/* "Fail"; " Input Password! " */
extern const char *g_txtFail[];   /* 0x2007DD40 */
/* "Success" */
extern const char *g_txtSuccess2[];   /* 0x2007DD68 */
extern const char *g_txtSetDisable[][10];   /* 0x2007DDB8 "Set Disable!", "Battery Paras set complete!" [n][language] */
/* "Leading" / "Lagging" */
extern const char *g_txtLeadLag[][10];   /* 0x2007DE08 */
extern const char *g_txtInfoEpsV[];   /* 0x2007DE58 "EPS(V):" */
extern const char *g_txtInfoGridV[];   /* 0x2007DE80 "Grid(V):" */
extern const char *g_txtInfoGridI[];   /* 0x2007DEA8 "Grid(A):" */
extern const char *g_txtInfoGridFreq[];   /* 0x2007DED0 "Frequency:" */
extern const char *g_txtInfoBattV[];   /* 0x2007DEF8 "Batt(V):" */
extern const char *g_txtInfoChargeI[];   /* 0x2007DF48 "Batt Chrg Cur:" */
extern const char *g_txtInfoDischargeI[];   /* 0x2007DF70 "Batt DisChrg Cur:" */
extern const char *g_txtInfoBattTemp[];   /* 0x2007DF98 "Batt Temp:" */
extern const char *g_txtStatusMsgs[][10];   /* 0x2007DFC0 status line: [0] "None", [1] "Communicate Fail", ... [n][language] */
/* "Enabled" / "Disabled" */
extern const char *g_txtEnabled[][10];   /* 0x2007E010 */
/* "No Events!", " System Initializing... " */
extern const char *g_txtNoEvents[];   /* 0x2007E060 */
extern const char *g_txtSysInit[][10];   /* 0x2007E088 "System Initializing..." [n][language] */
/* language names */
extern const char *g_txtLanguages[];   /* 0x2007E128 */

#endif
