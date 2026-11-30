/* PCC Limit Scheme Config editor screens (0x3216C..0x324FF, partly). */
#include "menu.h"
#include "me3k_enums.h"

#define u8  uint8_t

typedef struct {
	u8 flags, f01, f02;
	u8 exportLimit, importLimit, limitTime, protectTime;   /* +3..+6 */
	u8 _07[0x51 - 7];        /* rest of g_pccCfg (0x51 bytes) */
} PccView_t;
extern PccView_t g_pccCfg;
extern u8 g_language;
extern const char *g_txtPccExport[], *g_txtPccImport[], *g_txtPccLimitTime[], *g_txtPccProtectTime[];

extern u8   LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern int  NumEdit_Step(u8 col, u8 row, u8 mode, const char *unit);
extern void NumEdit_Back(void), NumEdit_Ok(void), NumEdit_UpDown(void);
extern void Pcc_ApplyExportLimit(void), Pcc_ApplyImportLimit(void);
extern void Pcc_ApplyLimitTime(void), Pcc_ApplyProtectTime(void);

/* numeric editor screen: push nav state, install the editor keys, draw the title and the value */
#define PCC_EDIT_SCREEN(name, fn_, unit_, hi, field, title) \
void name(void) \
{ \
	u8 row; \
	NAV_PUSH_SEL(); \
	NAV_PUSH_SCR(g_curScreen); \
	row = 3; \
	g_menuLast = 0; \
	g_menuSel = 0; \
	LCD_Clear(); \
	g_menu[0].back = NumEdit_Back; \
	g_menu[0].ok = NumEdit_Ok; \
	g_menu[0].down = g_menu[0].up = NumEdit_UpDown; \
	g_numEdit.apply = fn_; \
	g_numEdit.col = 8; \
	g_numEdit.row = row + 1; \
	g_numEdit.unit = unit_; \
	g_numEdit.max = (hi); \
	g_numEdit.min = 1; \
	g_numEdit.dec = 0; \
	g_numEdit.value = g_pccCfg.field; \
	LCD_DrawText(0, 0, title[g_language], 0); \
	NumEdit_Step(g_numEdit.col, g_numEdit.row, 4, g_numEdit.unit); \
}

PCC_EDIT_SCREEN(Menu_PccImportLimit, Pcc_ApplyImportLimit, "(%)", 100, importLimit, g_txtPccImport)
PCC_EDIT_SCREEN(Menu_PccLimitTime, Pcc_ApplyLimitTime, "(s)", 255, limitTime, g_txtPccLimitTime)
PCC_EDIT_SCREEN(Menu_PccExportLimit, Pcc_ApplyExportLimit, "(%)", 100, exportLimit, g_txtPccExport)
PCC_EDIT_SCREEN(Menu_PccProtectTime, Pcc_ApplyProtectTime, "(s)", 255, protectTime, g_txtPccProtectTime)

typedef struct {
	union { u8 byte; struct { u8 limitOn : 1; u8 lockEn : 1; u8 b2 : 6; } bit; } fl;
	u8 b1[6];
	u8 deviceType;           /* +7 */
	u8 resetReq;             /* +8 */
} PccFlagsView_t;
#define g_pcc (*(PccFlagsView_t *)&g_pccCfg)

extern const char *g_optLimitBit[][2], *g_optLockEnable[][2], *g_optDeviceType[][2], *g_optResetFlag[][2];
extern const char *g_txtPccLimitBit[], *g_txtPccLockEnable[], *g_txtPccDeviceType[], *g_txtPccResetFlag[];
extern int  NumEdit_StepOption(u8 col, u8 row, u8 mode, const char *options);
extern void NumEdit_OkOption(void), NumEdit_UpDownOption(void), Menu_Back(void);
extern void Pcc_ApplyLimitBit(void), Pcc_ApplyLockEnable(void), Pcc_ApplyDeviceType(void);
extern void Pcc_ApplyResetFlag(void);
void Menu_PccLimitBit(void), Menu_PccDeviceType(void), Menu_PccExportLimit(void), Menu_PccImportLimit(void);
void Menu_PccLimitTime(void), Menu_PccProtectTime(void), Menu_PccLockEnable(void), Menu_PccResetFlag(void);

/* on/off option screen */
#define PCC_OPTION_SCREEN(name, fn_, opts, valexpr, title) \
void name(void) \
{ \
	u8 row; \
	NAV_PUSH_SEL(); \
	NAV_PUSH_SCR(g_curScreen); \
	row = 3; \
	g_menuLast = 0; \
	g_menuSel = 0; \
	LCD_Clear(); \
	g_menu[0].back = Menu_Back; \
	g_menu[0].ok = NumEdit_OkOption; \
	g_menu[0].down = g_menu[0].up = NumEdit_UpDownOption; \
	g_numEdit.apply = fn_; \
	g_numEdit.col = 8; \
	g_numEdit.row = row + 1; \
	g_numEdit.options = (const char *)opts[g_language]; \
	g_numEdit.max = 1; \
	g_numEdit.min = 0; \
	g_numEdit.dec = 0; \
	g_numEdit.value = valexpr; \
	LCD_DrawText(0, 0, title[g_language], 0); \
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 4, g_numEdit.options); \
}

PCC_OPTION_SCREEN(Menu_PccDeviceType, Pcc_ApplyDeviceType, g_optDeviceType, g_pcc.deviceType == 1 ? 1 : 0, g_txtPccDeviceType)
PCC_OPTION_SCREEN(Menu_PccLimitBit, Pcc_ApplyLimitBit, g_optLimitBit, g_pcc.fl.byte & 1, g_txtPccLimitBit)
PCC_OPTION_SCREEN(Menu_PccLockEnable, Pcc_ApplyLockEnable, g_optLockEnable, g_pcc.fl.bit.lockEn, g_txtPccLockEnable)
PCC_OPTION_SCREEN(Menu_PccResetFlag, Pcc_ApplyResetFlag, g_optResetFlag, (g_pcc.resetReq == 1 ? 1 : 0) & 1, g_txtPccResetFlag)

typedef struct { u8 b[9]; u8 lockClearReq; } PccClearView_t;
extern const char *g_optLockFlagClear[][2], *g_txtPccLockFlagClear[];
extern void Pcc_ApplyLockFlagClear(void);

/* Lock flag bit cleared (the caller pushed the navigation state) */
void Menu_PccLockFlagClear(void)
{
	u8 row = 3;

	g_menuLast = 0;
	g_menuSel = 0;
	LCD_Clear();
	g_menu[0].back = Menu_Back;
	g_menu[0].ok = NumEdit_OkOption;
	g_menu[0].down = g_menu[0].up = NumEdit_UpDownOption;
	g_numEdit.apply = Pcc_ApplyLockFlagClear;
	g_numEdit.col = 8;
	g_numEdit.row = row + 1;
	g_numEdit.options = (const char *)g_optLockFlagClear[g_language];
	g_numEdit.max = 1;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = (*(PccClearView_t *)&g_pccCfg).lockClearReq == 1 ? 1 : 0;
	LCD_DrawText(0, 0, g_txtPccLockFlagClear[g_language], 0);
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 4, g_numEdit.options);
}

/* ---- Menu_Pcc (0x31BC0): "PCC Limit Scheme Config" list ---- */
extern const char *g_txtPccItemsA[][10];   /* = g_txtPccLimitBit: 7 tables */
extern const char *g_txtPccItemsB[][10];   /* = g_txtPccResetFlag: 3 tables */
extern void Menu_OpenSub(void), Menu_PccStatus(void), TextList_UpDownClear(void);
extern void Menu_DrawLine(u8 n, u8 row, const char *text, u8 sel);
void Menu_Pcc(void);

void Menu_Pcc(void)
{
	u8 i, k, row, page, pages;

	LCD_Clear();
	i = 0;
	g_menu[i].text = g_txtPccItemsA[0][g_language];
	g_menu[i++].ok = Menu_PccLimitBit;
	g_menu[i].text = g_txtPccItemsA[1][g_language];
	g_menu[i++].ok = Menu_PccDeviceType;
	g_menu[i].text = g_txtPccItemsA[2][g_language];
	g_menu[i++].ok = Menu_PccExportLimit;
	g_menu[i].text = g_txtPccItemsA[3][g_language];
	g_menu[i++].ok = Menu_PccImportLimit;
	g_menu[i].text = g_txtPccItemsA[4][g_language];
	g_menu[i++].ok = Menu_PccLimitTime;
	g_menu[i].text = g_txtPccItemsA[5][g_language];
	g_menu[i++].ok = Menu_PccProtectTime;
	g_menu[i].text = g_txtPccItemsA[6][g_language];
	g_menu[i++].ok = Menu_PccLockEnable;
	g_menu[i].text = g_txtPccItemsB[0][g_language];
	g_menu[i++].ok = Menu_PccResetFlag;
	g_menu[i].text = g_txtPccItemsB[1][g_language];
	g_menu[i++].ok = Menu_OpenSub;
	g_menu[i].text = g_txtPccItemsB[2][g_language];
	g_menu[i++].ok = Menu_PccStatus;
	g_menuLast = i - 1;
	g_curScreen = Menu_Pcc;
	for (i = 0; i <= g_menuLast; i++) {
		g_menu[i].back = Menu_Back;
		g_menu[i].up = TextList_UpDownClear;
		g_menu[i].down = TextList_UpDownClear;
	}
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}
extern u8 g_key;
extern u8 g_menuListPage, g_menuListPageShown;   /* 0x2007C2EC 0x2007C2ED list half shown now / before (clear on change) */

/* 0x2FF94 - list Up/Down key handler: move the selection, clear the screen when it crosses
 * line 3, redraw the 9-line page */
void maybe_MenuList_UpDown(void)
{
	u8 k, row = 3, page, pages;

	switch (g_key) {
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
		CE_WRAP_TO_LAST
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
		CE_WRAP_TO_FIRST
		break;
	default:
		break;
	}
	if (g_menuSel < 3)
		g_menuListPage = 0;
	else
		g_menuListPage = 1;
	if (g_menuListPage != g_menuListPageShown)
		LCD_Clear();
	g_menuListPageShown = g_menuListPage;
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

extern const char *g_txtLanguages[];   /* 0x2007E128 language names */
extern void Language_Back(void), Language_Ok(void), LanguageList_UpDown(void);   /* 0x33A0C */

/* 0x338E8 - language list (10 entries, the current one selected) */
void Menu_Language(void)
{
	u8 i, k, row, page, pages;

	NAV_PUSH_SEL();
	g_menuLast = 9;
	g_menuSel = g_language > g_menuLast ? g_menuLast : g_language;
	for (i = 0; i < g_menuLast + 1; i++) {
		g_menu[i].back = Language_Back;
		g_menu[i].ok = Language_Ok;
		g_menu[i].down = g_menu[i].up = LanguageList_UpDown;
	}
	g_menu[g_menuLast].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	page = 0;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_txtLanguages[k], g_menuSel == k ? 1 : 0);
}

extern void LCD_DrawTextAligned(u8 align, u8 col, u8 row, const char *s, u8 inv);
extern int sprintf(char *s, const char *fmt, ...);
#define PCC_B(i) (((u8 *)&g_pccCfg)[i])

/* 0x31EC0 - PCC status query: state (+0x0A), fault bits (+0x0B), lock flag, remaining resets */
void Menu_PccStatus(void)
{
	char buf[28] = {0};

	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = g_menuLast = 0;
	LCD_Clear();
	g_menu[0].back = Menu_Back;
	g_menu[0].ok = Menu_Back;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
	LCD_DrawText(0, 0, ((const char *(*)[10])g_txtPccLockFlagClear)[1][g_language], 0);
	if (PCC_B(0xA) == 0) {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Normal state", 0);
	} else if (PCC_B(0xA) == 1) {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Critical state", 0);
	} else if (PCC_B(0xA) == 2) {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Low power state", 0);
	} else if (PCC_B(0xA) == 3) {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Fault state", 0);
		if (PCC_B(0xB) & 1)
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "Communication fault", 0);
		else if ((PCC_B(0xB) & 2) == 2)
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "Internal fault", 0);
		else
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "External fault", 0);
	} else {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Status error", 0);
	}
	if (PCC_B(0) & 0x10)
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "Lock Status", 0);
	else
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "               ", 0);
	if (PCC_B(0x2C) < 4 && PCC_B(7) == 0) {
		sprintf(buf, "Resettable number:%d", 3 - PCC_B(0x2C));
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, buf, 0);
	} else {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, "No  reset  times\t  ", 0);
	}
}
