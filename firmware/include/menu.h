/* Front-panel menu system: shared types, globals and navigation macros (docs\menu.md). */
#ifndef MENU_H
#define MENU_H
#include <stdint.h>
#include "me3k/sys_flags.h"   /* g_sysFlags */

typedef void (*Fn_t)(void);

enum {
	MENU_LINES = 64,         /* lines g_menu holds */
	MENU_ROWS  = 9           /* text rows of the screen: the lines of one page of a list */
};

/* NumEdit_Step, NumEdit_StepOption, NumEdit_StepCodes: mode, what to do before the value is drawn.
 * OK and Back return 0 when the editor is left */
enum {
	NUMEDIT_UP    = 0,
	NUMEDIT_DOWN  = 1,
	NUMEDIT_OK    = 2,       /* next digit, after the last one done */
	NUMEDIT_BACK  = 3,       /* previous digit, before the first one done */
	NUMEDIT_OPEN  = 4,       /* value into its range, first digit marked */
	NUMEDIT_PLAIN = 5,       /* draw only, without leading zeros */
	NUMEDIT_SHOW  = 6        /* value into its range, nothing marked */
};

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
int NumEdit_DrawValue(NumEdit_t e);   /* src/app/num_draw.c */

typedef struct { uint8_t depth; uint8_t sel[10]; } NavSel_t;     /* g_navSel, 0x100051D0 */
typedef struct { uint8_t depth; Fn_t scr[10]; } NavScr_t;        /* g_navScr, 0x100051A4 */

extern NumEdit_t  g_numEdit;
extern NavSel_t   g_navSel;
extern NavScr_t   g_navScr;
extern volatile uint8_t g_menuSel;
extern uint8_t    g_menuLast;
extern Fn_t       g_curScreen;
extern uint8_t    g_key;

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

/* CE_MODIFIED: Up on the first line of a selection list goes to the last line, Down on the last
 * line to the first. These follow the "if (...) g_menuSel--;" / "g_menuSel++;" of a list key
 * handler, where the original has nothing (the key does nothing at the end of a list); every use
 * of CE_WRAP_TO_LAST / CE_WRAP_TO_FIRST in src/app is such a place. Lists with
 * more than one page (9 lines) are cleared, because the handlers redraw only the lines of the
 * page they land on. */
#define CE_WRAP_TO_LAST  else { if (g_menuLast >= MENU_ROWS) LCD_Clear(); g_menuSel = g_menuLast; }
#define CE_WRAP_TO_FIRST else { if (g_menuLast >= MENU_ROWS) LCD_Clear(); g_menuSel = 0; }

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
	NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.unit); \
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
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.options); \
}

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
extern MenuLine_t g_menu[MENU_LINES];   /* 0x100008C8 the lines of the open menu */
extern Fn_t g_uiPeriodicFn;   /* 0x2007C050 the open screen's refresh: Task08 calls it every second while g_sysFlags.b2.liveScreen */
extern Fn_t g_uiPeriodicFnShadow;   /* 0x2007C054 a copy of g_uiPeriodicFn kept by the Auto Test; only written, never read */
extern Fn_t g_pwdCancelScreen;   /* 0x2007C05C the password screen's Back */
extern Fn_t g_pwdOkScreen;   /* 0x2007C060 the password screen's OK (right password) */

#endif
