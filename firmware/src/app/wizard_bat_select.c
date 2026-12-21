/* Setup wizard / battery list: 11 small handlers found by tools\gaps.py (Ghidra had no functions
 * for them; they are only reached through g_menu handler pointers). Each selects battery list
 * entry g_wizardStep and opens the next screen. */
#include <stdint.h>
#include "me3k/ui.h"

/* 0x2D538 */
void Wizard_Step3(void)
{
	g_wizardStep = WIZSTEP_CAPACITY;
	Wizard_NumStep1();
}

/* 0x2D54C */
void Wizard_Step2(void)
{
	g_wizardStep = WIZSTEP_BATTERY_TYPE;
	Wizard_BatteryType();
}

/* 0x2D574 */
void Wizard_Step10(void)
{
	g_wizardStep = WIZSTEP_DEPTH;
	Wizard_NumStep9();
}

/* 0x2D588 */
void Wizard_Step8(void)
{
	g_wizardStep = WIZSTEP_MAX_DISCHARGE_A;
	Wizard_NumStep7();
}

/* 0x2D59C */
void Wizard_Step6(void)
{
	g_wizardStep = WIZSTEP_OVER_V_PROT;
	Wizard_NumStep5();
}

/* 0x2D5B0 */
void Wizard_Step5(void)
{
	g_wizardStep = WIZSTEP_MAX_CHARGE_A;
	Wizard_NumStep4();
}

/* 0x2D5C4 */
void Wizard_Step4(void)
{
	g_wizardStep = WIZSTEP_MAX_CHARGE_V;
	Wizard_NumStep3();
}

/* 0x2D5D8 */
void Wizard_Step7(void)
{
	g_wizardStep = WIZSTEP_MIN_DISCHARGE_V;
	Wizard_NumStep6();
}

/* 0x2D5EC */
void Wizard_Step9(void)
{
	g_wizardStep = WIZSTEP_LOW_V_PROT;
	Wizard_NumStep8();
}

/* 0x2E96C */
void Wizard_Step11(void)
{
	g_wizardStep = WIZSTEP_EMPTY_V;
	Wizard_NumStep11();
}

/* 0x2E980 */
void Wizard_Step12(void)
{
	g_wizardStep = WIZSTEP_FULL_V;
	Wizard_NumStep12();
}
