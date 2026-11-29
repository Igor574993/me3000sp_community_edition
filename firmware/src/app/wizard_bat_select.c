/* Setup wizard / battery list: 11 small handlers found by tools\gaps.py (Ghidra had no functions
 * for them; they are only reached through g_menu handler pointers). Each selects battery list
 * entry g_wizardStep and opens the next screen. */
#include <stdint.h>

extern uint8_t g_wizardStep;   /* 0x2007C247 */
extern void Wizard_NumStep1(void);   /* 0x2D600 */
extern void maybe_Wizard_BatteryType(void);
extern void Wizard_NumStep9(void);   /* 0x2DE4C */
extern void Wizard_NumStep7(void);   /* 0x2DE60 */
extern void Wizard_NumStep5(void);   /* 0x2DE74 */
extern void Wizard_NumStep4(void);   /* 0x2DE88 */
extern void Wizard_NumStep3(void);   /* 0x2DE9C */
extern void Wizard_NumStep6(void);   /* 0x2DEB0 */
extern void Wizard_NumStep8(void);   /* 0x2DEC4 */
extern void Wizard_NumStep11(void);   /* 0x2E92C */
extern void Wizard_NumStep12(void);   /* 0x2E940 */
/* 0x2D538 */
void Wizard_Step3(void)
{
	g_wizardStep = 3;
	Wizard_NumStep1();
}

/* 0x2D54C */
void Wizard_Step2(void)
{
	g_wizardStep = 2;
	maybe_Wizard_BatteryType();
}

/* 0x2D574 */
void Wizard_Step10(void)
{
	g_wizardStep = 10;
	Wizard_NumStep9();
}

/* 0x2D588 */
void Wizard_Step8(void)
{
	g_wizardStep = 8;
	Wizard_NumStep7();
}

/* 0x2D59C */
void Wizard_Step6(void)
{
	g_wizardStep = 6;
	Wizard_NumStep5();
}

/* 0x2D5B0 */
void Wizard_Step5(void)
{
	g_wizardStep = 5;
	Wizard_NumStep4();
}

/* 0x2D5C4 */
void Wizard_Step4(void)
{
	g_wizardStep = 4;
	Wizard_NumStep3();
}

/* 0x2D5D8 */
void Wizard_Step7(void)
{
	g_wizardStep = 7;
	Wizard_NumStep6();
}

/* 0x2D5EC */
void Wizard_Step9(void)
{
	g_wizardStep = 9;
	Wizard_NumStep8();
}

/* 0x2E96C */
void Wizard_Step11(void)
{
	g_wizardStep = 11;
	Wizard_NumStep11();
}

/* 0x2E980 */
void Wizard_Step12(void)
{
	g_wizardStep = 12;
	Wizard_NumStep12();
}
