/* include/me3k/ui.h - menus, editors and screens of the front panel.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. */
#ifndef ME3K_UI_H
#define ME3K_UI_H

#include <stdint.h>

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
void likely_SetupWizard_Next(void);
/* setup wizard: battery type list (Trina / SN 0x5A / standard name tables) */
void maybe_Wizard_BatteryType(void);
/* setup wizard battery type list: Down (next entry in the list order of the model) */
void maybe_Wizard_BatteryTypeDown(void);
/* setup wizard battery type list: Up (previous entry) */
void maybe_Wizard_BatteryTypeUp(void);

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

/* ---- src/app/info_200.c ---- */
/* |f5a| in kW at (4, 2) */
void Info_DrawKwAbsF5a(void);
/* positive f5e in kW at (0x11, 5) */
void Info_DrawKwPosF5e(void);
/* append the country name */
void Info_AppendCountry(char *buf);
/* "Enabled 5s" */
void Info_DrawEnabled5s(char *buf);
/* "ddd.d%" line */
void Info_DrawPctLine(void);
/* "dd.dd" + 0x19 0x45 (Hz) from f1c */
void Info_DrawHzF1c(void);
/* "dd.dd" + unit 0x12 from f20 */
void Info_DrawF20(void);
/* |f18| in kW at (0x11, 2) */
void Info_DrawKwAbsF18(void);
/* "ddd.d%" line from f1e */
void Info_DrawPctF1e(void);

/* ---- src/app/info_20b.c ---- */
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
void Info_DrawF5c(void);
/* positive part of f50 */
void Info_DrawF50Pos(void);
/* negative part of f50 */
void Info_DrawF50Neg(void);
/* temperature f36, "-dd" (limited to 99) and the degree sign */
void Info_DrawTempF36(void);
/* "ddd.d%" (the line only with g_menuSel == 1) */
void Info_DrawPctSel1(void);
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

/* ---- src/app/label_value_1d1dc.c ---- */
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
/* Discharge Depth: EPS (off-grid) and on-grid, 0..90 % (80 % for type 1 unless Trina) */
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
void maybe_Menu_BatteryParamListFull(void);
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
/* Up/Down forwarded to maybe_SystemInfo_Page (2 = up, 1 = down) */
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
void maybe_MenuList_UpDown(void);
/* language list (10 entries, the current one selected) */
void Menu_Language(void);
/* PCC status query: state (+0x0A), fault bits (+0x0B), lock flag, remaining resets */
void Menu_PccStatus(void);

/* ---- src/app/menu_screens.c ---- */
/* Set Communication */
void Menu_Communication(void);
/* System Information: 3 pages drawn by maybe_SystemInfo_Page */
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

/* ---- src/app/menu_small.c ---- */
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
int maybe_NumEdit_StepCodes(uint8_t col, uint8_t row, uint8_t mode, const char *unit);

/* ---- src/app/pct_format.c ---- */
/* format an energy value (1/100 kWh) as "d.ddKWh" with up to 8 integer digits */
void Energy_FormatKwh(uint32_t v, char *out);

/* ---- src/app/power_page_28c58.c ---- */
void maybe_PowerPage_DrawStandby(void);

/* ---- src/app/status_line.c ---- */
void Home_DrawStatus(void);

/* ---- src/app/sys_1d1.c ---- */
/* status icons at x 0 (blinking when both a and the meter are on) and x 0x45 */
void Status_DrawIcons(uint8_t a, uint8_t b);

/* ---- src/app/sys_208.c ---- */
void CountryStdVersion_Text(uint8_t *buf);

/* ---- src/app/sys_25x.c ---- */
/* open a sub screen from the main menu */
void Menu_OpenSub(void);

/* ---- src/app/sys_4xx.c ---- */
void SystemInfo_Refresh(void);

/* ---- src/app/sys_info.c ---- */
/* System Information: serial, software versions, hardware version */
void SystemInfo_Draw(void);

/* ---- src/app/sys_info_pages.c ---- */
void maybe_SystemInfo_Page(uint8_t key);

/* ---- src/app/text_parts.c ---- */
/* Modbus address as two decimal digits */
void ModbusAddr_ToText(uint8_t *buf);
/* "Enabled" / "Disabled" for the logic interface */
void LogicIf_AppendText(char *s);
/* name of the current work (storage) mode */
void WorkMode_AppendText(char *s);

/* ---- src/app/time_digit_edit.c ---- */
void maybe_TimeDigitEdit_Key(void);

/* ---- src/app/tou_splitvalue.c ---- */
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
void likely_Wizard_NumOk(void);
/* setup wizard Up: next option of a direct step, else the selected digit +1 (wraps to 0; refused outside ... */
void likely_Wizard_NumUp(void);
/* setup wizard Down: previous option of a direct step (wraps to the last), else the selected digit -1 (wraps ... */
void likely_Wizard_NumDown(void);
/* setup wizard number step: open the editor for the g_bms value of the step (digits from its current value), ... */
void likely_Wizard_NumScreen(void);

#endif
