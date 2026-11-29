/* 0x2DA80 - setup wizard number entry (one digit per OK): the step descriptor in
 * k_wizNumSteps[g_wizardNumStep] gives the digit count, decimals and unit; direct steps store
 * the selected line instead. The value goes to the g_bms halfword of the step. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

typedef struct { u8 _0; u8 len; u8 _2[2]; const char *unit; u8 dec; u8 direct; u16 min; u16 max; u8 _e[2]; } WizNum_t;
extern const WizNum_t k_wizNumSteps[];   /* 0x63244 */
extern u8 g_wizardNumStep;   /* 0x2007C248 */
extern volatile u8 g_menuSel;
extern u8 g_menuLast;
extern u16 g_bms[];
extern u8 g_wizDigits[4];                /* 0x2007C218 */
extern u16 g_wizValue, g_wizValue2;      /* 0x2007C220, 0x2007C222 */
extern char g_wizText[30];               /* 0x100051E6 */
extern char g_wizNumText[];              /* 0x2007C240 */
extern void likely_SetupWizard_Next(void);
extern void Wizard_NumToDigits(u16 v, u8 dec, u8 len);   /* 0x58018 */
extern void MemFill(void *p, u8 v, u16 n);
extern char *strcat(char *d, const char *s);
extern void LCD_TextSel(u8 col, u8 row, const char *s, u8 sel);

void likely_Wizard_NumOk(void)
{
	u16 v;
	u8 s;
	u8 len;
	u8 direct;
	WizNum_t e;

	e = k_wizNumSteps[g_wizardNumStep];
	direct = e.direct;
	len = e.len;
	if (direct == 1) {
		g_bms[g_wizardNumStep] = g_menuSel;
		likely_SetupWizard_Next();
	} else if (g_menuLast - 1 > g_menuSel) {
		g_menuSel++;
		switch (g_menuLast) {
		case 1: v = g_wizDigits[0]; break;
		case 2: v = g_wizDigits[1] + g_wizDigits[0] * 10; break;
		case 3: v = g_wizDigits[0] * 100 + g_wizDigits[1] * 10 + g_wizDigits[2]; break;
		case 4: v = g_wizDigits[0] * 1000 + g_wizDigits[1] * 100 + g_wizDigits[2] * 10 + g_wizDigits[3]; break;
		default:
#ifndef __CC_ARM
					v = 0;   /* not reached: every number step has 1..4 digits */
		#endif
			break;
		}
		g_wizValue = v;
		Wizard_NumToDigits(v, e.dec, len);
		MemFill(g_wizText, 0, 30);
		strcat(g_wizText, g_wizNumText);
		strcat(g_wizText, e.unit);
		s = g_menuSel;
		if (len - e.dec <= s)
			s++;
		LCD_TextSel(12, 3, g_wizText, s);
	} else {
		switch (g_menuLast) {
		case 1: v = g_wizDigits[0]; break;
		case 2: v = g_wizDigits[1] + g_wizDigits[0] * 10; break;
		case 3: v = g_wizDigits[0] * 100 + g_wizDigits[1] * 10 + g_wizDigits[2]; break;
		case 4: v = g_wizDigits[0] * 1000 + g_wizDigits[1] * 100 + g_wizDigits[2] * 10 + g_wizDigits[3]; break;
		default:
#ifndef __CC_ARM
					v = 0;   /* not reached: every number step has 1..4 digits */
		#endif
			break;
		}
		g_wizValue2 = v;
		g_bms[g_wizardNumStep] = v;
		likely_SetupWizard_Next();
	}
}

typedef struct { int id; const char *text[10]; } WizOpt_t;
extern const struct { void (*fn)(void); const char *title[10]; const WizOpt_t *opts; } k_wizardSteps[];
extern u8 g_wizardStep, g_language;   /* 0x2007C247 */
extern void LCD_Clear(void);
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);

/* 0x2DC54 - setup wizard Up: next option of a direct step, else the selected digit +1 (wraps
 * to 0; refused outside min..max) */
void likely_Wizard_NumUp(void)
{
	u16 v;
	u8 s;
	u8 old;
	u8 len;
	u8 direct;
	WizNum_t e;

	e = k_wizNumSteps[g_wizardNumStep];
	len = e.len;
	direct = e.direct;
	if (direct == 1) {
		if (g_menuLast - 1 <= g_menuSel)
			g_menuSel = 0;
		else
			g_menuSel++;
		LCD_Clear();
		LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0);
		LCD_DrawText(10, 3, k_wizardSteps[g_wizardStep].opts[g_menuSel].text[g_language], 0);
	} else {
		old = g_wizDigits[g_menuSel];
		if (g_wizDigits[g_menuSel] < 9)
			g_wizDigits[g_menuSel]++;
		else
			g_wizDigits[g_menuSel] = 0;
		LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0);
		switch (g_menuLast) {
		case 1: v = g_wizDigits[0]; break;
		case 2: v = g_wizDigits[1] + g_wizDigits[0] * 10; break;
		case 3: v = g_wizDigits[0] * 100 + g_wizDigits[1] * 10 + g_wizDigits[2]; break;
		case 4: v = g_wizDigits[0] * 1000 + g_wizDigits[1] * 100 + g_wizDigits[2] * 10 + g_wizDigits[3]; break;
		default:
#ifndef __CC_ARM
					v = 0;   /* not reached: every number step has 1..4 digits */
		#endif
			break;
		}
		if (e.max < v || e.min > v) {
			g_wizDigits[g_menuSel] = old;
			return;
		}
		Wizard_NumToDigits(v, e.dec, len);
		MemFill(g_wizText, 0, 30);
		strcat(g_wizText, g_wizNumText);
		strcat(g_wizText, e.unit);
		s = g_menuSel;
		if (len - e.dec <= s)
			s++;
		LCD_TextSel(12, 3, g_wizText, s);
	}
}

/* 0x2D880 - setup wizard Down: previous option of a direct step (wraps to the last), else the
 * selected digit -1 (wraps to 9; refused outside min..max) */
void likely_Wizard_NumDown(void)
{
	u16 v;
	u8 s;
	u8 len;
	u8 old;
	u8 direct;
	WizNum_t e;

	e = k_wizNumSteps[g_wizardNumStep];
	len = e.len;
	direct = e.direct;
	if (direct == 1) {
		if (g_menuSel == 0)
			g_menuSel = g_menuLast - 1;
		else
			g_menuSel--;
		LCD_Clear();
		LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0);
		LCD_DrawText(10, 3, k_wizardSteps[g_wizardStep].opts[g_menuSel].text[g_language], 0);
	} else {
		old = g_wizDigits[g_menuSel];
		if (g_wizDigits[g_menuSel] > 0)
			g_wizDigits[g_menuSel]--;
		else
			g_wizDigits[g_menuSel] = 9;
		LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0);
		switch (g_menuLast) {
		case 1: v = g_wizDigits[0]; break;
		case 2: v = g_wizDigits[1] + g_wizDigits[0] * 10; break;
		case 3: v = g_wizDigits[0] * 100 + g_wizDigits[1] * 10 + g_wizDigits[2]; break;
		case 4: v = g_wizDigits[0] * 1000 + g_wizDigits[1] * 100 + g_wizDigits[2] * 10 + g_wizDigits[3]; break;
		default:
#ifndef __CC_ARM
					v = 0;   /* not reached: every number step has 1..4 digits */
		#endif
			break;
		}
		if (e.max < v || e.min > v) {
			g_wizDigits[g_menuSel] = old;
			return;
		}
		Wizard_NumToDigits(v, e.dec, len);
		MemFill(g_wizText, 0, 30);
		strcat(g_wizText, g_wizNumText);
		strcat(g_wizText, e.unit);
		s = g_menuSel;
		if (len - e.dec <= s)
			s++;
		LCD_TextSel(12, 3, g_wizText, s);
	}
}

typedef void (*Fn_t)(void);
extern struct { Fn_t ok, back, up, down; const char *text; } g_menu[];
extern u8 g_bcdScratch[2];   /* 0x10000E38 */
extern void BinToBcd16(u8 *dst, u16 *v);

/* 0x2D614 - setup wizard number step: open the editor for the g_bms value of the step (digits
 * from its current value), or the option list of a direct step; Back goes to the previous step */
void likely_Wizard_NumScreen(void)
{
	u16 v;
	WizNum_t e;
	u8 i;
	u8 direct;
	u8 len;

	v = g_bms[g_wizardNumStep];
	e = k_wizNumSteps[g_wizardNumStep];
	g_menuLast = e.len;
	g_menuSel = 0;
	direct = e.direct;
	len = e.len;
	if (direct == 1) {
		for (i = 0; i < g_menuLast; i++) {
			g_menu[i].back = k_wizardSteps[g_wizardStep - 1].fn;
			g_menu[i].ok = likely_Wizard_NumOk;
			g_menu[i].up = likely_Wizard_NumUp;
			g_menu[i].down = likely_Wizard_NumDown;
		}
		LCD_Clear();
		LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0);
		LCD_DrawText(10, 3, k_wizardSteps[g_wizardStep].opts[g_menuSel].text[g_language], 0);
	} else {
		g_menu[0].back = k_wizardSteps[g_wizardStep - 1].fn;
		g_menu[0].ok = likely_Wizard_NumOk;
		g_menu[0].up = likely_Wizard_NumUp;
		g_menu[0].down = likely_Wizard_NumDown;
		for (i = 1; i < g_menuLast; i++) {
			g_menu[i].back = likely_Wizard_NumScreen;
			g_menu[i].ok = likely_Wizard_NumOk;
			g_menu[i].up = likely_Wizard_NumUp;
			g_menu[i].down = likely_Wizard_NumDown;
		}
		BinToBcd16(g_bcdScratch, &v);
		switch (g_menuLast) {
		case 1:
			break;
		case 2:
			g_wizDigits[0] = g_bcdScratch[0] >> 4;
			g_wizDigits[1] = g_bcdScratch[0] & 0xF;
			break;
		case 3:
			g_wizDigits[0] = g_bcdScratch[1] & 0xF;
			g_wizDigits[1] = g_bcdScratch[0] >> 4;
			g_wizDigits[2] = g_bcdScratch[0] & 0xF;
			break;
		case 4:
			g_wizDigits[0] = g_bcdScratch[1] >> 4;
			g_wizDigits[1] = g_bcdScratch[1] & 0xF;
			g_wizDigits[2] = g_bcdScratch[0] >> 4;
			g_wizDigits[3] = g_bcdScratch[0] & 0xF;
			break;
		default:
			break;
		}
		LCD_Clear();
		LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0);
		Wizard_NumToDigits(v, e.dec, len);
		MemFill(g_wizText, 0, 30);
		strcat(g_wizText, g_wizNumText);
		strcat(g_wizText, e.unit);
		LCD_TextSel(12, 3, g_wizText, g_menuSel);
	}
}
