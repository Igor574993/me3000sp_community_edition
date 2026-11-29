/* Front-panel menu system: shared types, globals and navigation macros (docs\menu.md). */
#ifndef MENU_H
#define MENU_H
#include <stdint.h>

typedef void (*Fn_t)(void);

typedef struct {
	Fn_t ok, back, up, down;
	const char *text;
} MenuLine_t;                       /* g_menu[64], 0x100008C8 */

typedef struct {
	int max;                 /* +0x00 */
	int min;                 /* +0x04 */
	int value;               /* +0x08 */
	uint8_t dec;             /* +0x0C decimals */
	uint8_t _0d;
	uint8_t col;             /* +0x0E */
	uint8_t row;             /* +0x0F */
	const char *options;     /* +0x10 option texts (list editors) */
	const char *unit;        /* +0x14 */
	Fn_t apply;              /* +0x18 */
} NumEdit_t;                        /* g_numEdit, 0x20081C14 */

typedef struct { uint8_t depth; uint8_t sel[10]; } NavSel_t;     /* g_navSel, 0x100051D0 */
typedef struct { uint8_t depth; Fn_t scr[10]; } NavScr_t;        /* g_navScr, 0x100051A4 */

/* the g_sysFlags bits the menu code uses (byte +2) */
typedef struct {
	uint8_t b0_0 : 7;
	uint8_t inHome : 1;      /* +0 bit 7: set by Screen_Home, cleared by Menu_Main */
	uint8_t b1_0 : 3;
	uint8_t b1_3 : 1;        /* +1 bit 3: set by the "ClearProd" command (0x260DC) */
	uint8_t addrChanged : 1; /* +1 bit 4: Modbus address changed (Comm_ApplyAddr) */
	uint8_t b1_5 : 3;
	uint8_t f2_0 : 1;
	uint8_t inMenu : 1;      /* +2 bit 1: cleared when a main-menu item opens */
	uint8_t f2_2 : 1;
	uint8_t f2_3 : 1;        /* +2 bit 3: show the country name on the date/time editor */
	uint8_t f2_4 : 1;        /* +2 bit 4: cleared by Back from Energy Statistic */
	uint8_t f2_5 : 3;
	uint8_t inWorkMode : 1;  /* +3 bit 0: set by Menu_WorkMode */
	uint8_t f3_1 : 7;
} MenuSysFlags_t;                   /* g_sysFlags, 0x2007C148 */

extern MenuLine_t g_menu[64];
extern NumEdit_t  g_numEdit;
extern NavSel_t   g_navSel;
extern NavScr_t   g_navScr;
extern volatile uint8_t g_menuSel;
extern uint8_t    g_menuLast;
extern Fn_t       g_curScreen;
extern uint8_t    g_key;
extern MenuSysFlags_t g_sysFlags;

#define NAV_PUSH_SEL() \
	do { \
		g_navSel.sel[g_navSel.depth] = g_menuSel; \
		if (g_navSel.depth < 9) g_navSel.depth++; \
	} while (0)

#define NAV_PUSH_SCR(s) \
	do { \
		g_navScr.scr[g_navScr.depth] = (s); \
		if (g_navScr.depth < 9) g_navScr.depth++; \
	} while (0)

#define NAV_POP_SEL() \
	do { \
		if (g_navSel.depth) g_navSel.depth--; \
		g_menuSel = g_navSel.sel[g_navSel.depth]; \
	} while (0)

#define NAV_POP_SCR() \
	do { \
		if (g_navScr.depth) g_navScr.depth--; \
		g_curScreen = g_navScr.scr[g_navScr.depth]; \
	} while (0)

#define NAV_POP() NAV_POP_SEL(); NAV_POP_SCR()

void Menu_Nop(void);
void Menu_Back(void);
void LCD_Clear(void);

/* Community Edition (GCC build): Up on the first line of a selection list goes to the last
 * line, Down on the last line to the first. These follow the "if (...) g_menuSel--;" /
 * "g_menuSel++;" of a list key handler; with the vendor's compiler they are empty. Lists with
 * more than one page (9 lines) are cleared, because the handlers redraw only the lines of the
 * page they land on. */
#ifndef __CC_ARM
#define CE_WRAP_TO_LAST  else { if (g_menuLast >= 9) LCD_Clear(); g_menuSel = g_menuLast; }
#define CE_WRAP_TO_FIRST else { if (g_menuLast >= 9) LCD_Clear(); g_menuSel = 0; }
int CE_MenuEdgeKey(uint8_t sel);   /* gcc/port/ce_menu.c */
#else
#define CE_WRAP_TO_LAST
#define CE_WRAP_TO_FIRST
#endif

/* ---- editor screens (number / option editor on one line) ---- */
extern uint8_t g_language;
uint8_t LCD_DrawText(uint8_t col, uint8_t row, const char *s, uint8_t inv);
int  NumEdit_Step(uint8_t col, uint8_t row, uint8_t mode, const char *unit);
int  NumEdit_StepOption(uint8_t col, uint8_t row, uint8_t mode, const char *options);
void NumEdit_Back(void);
void NumEdit_Ok(void);
void NumEdit_UpDown(void);
void NumEdit_OkOption(void);
void NumEdit_UpDownOption(void);

/* number editor: push nav state, install the editor keys, draw the title and the value */
#define MENU_EDIT_SCREEN(name, fn_, unit_, lo, hi, val, title) \
void name(void) \
{ \
	uint8_t row; \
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
	g_numEdit.min = (lo); \
	g_numEdit.dec = 0; \
	g_numEdit.value = (val); \
	LCD_DrawText(0, 0, title[g_language], 0); \
	NumEdit_Step(g_numEdit.col, g_numEdit.row, 4, g_numEdit.unit); \
}

/* on/off option editor (options = const char *[lang][2]) */
#define MENU_OPTION_SCREEN(name, fn_, opts, val, title) \
void name(void) \
{ \
	uint8_t row; \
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
	g_numEdit.value = (val); \
	LCD_DrawText(0, 0, title[g_language], 0); \
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 4, g_numEdit.options); \
}

#endif
