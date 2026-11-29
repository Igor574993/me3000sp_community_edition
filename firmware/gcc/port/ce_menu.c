/* Menu additions of the Community Edition (GCC build only).
 *
 * - Main menu: a sixth line "Community Extras", and Up/Down wrap around (Up on the first line
 *   goes to the last one and the other way round). Hooked into Menu_Main and MainMenu_UpDown.
 * - "Community Extras": a list of functions the vendor's firmware does not have.
 *     1. Reboot Device: asks for confirmation, then restarts the ARM controller.
 *
 * The texts are English only for now. The main menu texts of the original are a table at a
 * fixed RAM address with five entries, so the sixth line gets its text here. */
#include "menu.h"
#include "ucos_ii.h"

#define MAIN_LINES_ORIG 5

extern const char *g_txtMainMenu[][10];
extern void OSMutexPend(OS_EVENT *pevent, uint16_t timeout, uint8_t *err);
extern OS_EVENT *g_mtx0;                 /* serialises the EEPROM access */
extern uint8_t g_energySaveBusy;         /* an energy block is being saved */

extern void Menu_Main(void);
extern void Screen_Home(void);
extern void MainMenu_UpDown(void);
extern void Menu_DrawLine(uint8_t n, uint8_t row, const char *text, uint8_t sel);
extern void LCD_DrawTextAligned(uint8_t mode, uint8_t col, uint8_t row, const char *s, uint8_t inv);
extern void EnergyStats_StampAll(void);
extern void Key_HoldAction(void);        /* stops the watchdog feed: the device resets */

static const char k_txtExtras[] = "Community Extras";
static const char *const k_txtExtrasList[] = {
	"Reboot Device",
};
#define EXTRAS_LINES (sizeof k_txtExtrasList / sizeof k_txtExtrasList[0])

static void CE_Extras(void);

/* ---- list helpers (lists of up to 9 lines: one page) ---- */

static void CE_ListStep(void)
{
	switch (g_key)
	{
	case 4:
		g_menuSel = g_menuSel > 0 ? g_menuSel - 1 : g_menuLast;
		break;
	case 8:
		g_menuSel = g_menuSel < g_menuLast ? g_menuSel + 1 : 0;
		break;
	default:
		break;
	}
}

/* ---- main menu ---- */

void CE_MainMenu_Draw(void)
{
	uint8_t i;

	for (i = 0; i <= g_menuLast; i++)
		Menu_DrawLine(i + 1, i, i < MAIN_LINES_ORIG ? g_txtMainMenu[i][g_language] : k_txtExtras,
		              g_menuSel == i ? 1 : 0);
}

void CE_MainMenu_UpDown(void)
{
	CE_ListStep();
	CE_MainMenu_Draw();
}

static void CE_MainMenu_OkExtras(void)
{
	g_sysFlags.inMenu = 0;
	NAV_PUSH_SEL();
	g_menuSel = 0;
	CE_Extras();
}

/* called by Menu_Main after it has installed the five original lines */
void CE_MainMenu_Extend(void)
{
	g_menuLast = MAIN_LINES_ORIG;
	g_menu[0].up = MainMenu_UpDown;                      /* wrap to the last line */
	g_menu[MAIN_LINES_ORIG - 1].down = MainMenu_UpDown;
	g_menu[MAIN_LINES_ORIG].back = Screen_Home;
	g_menu[MAIN_LINES_ORIG].ok = CE_MainMenu_OkExtras;
	g_menu[MAIN_LINES_ORIG].down = g_menu[MAIN_LINES_ORIG].up = MainMenu_UpDown;
}

/* ---- Reboot Device ---- */

static void CE_Reboot_Back(void)
{
	NAV_POP_SEL();
	CE_Extras();
}

/* Restart the same way the vendor's firmware does after "Software Update": save the energy
 * counters, then stop feeding the watchdog. The timer interrupt that feeds it then writes an
 * invalid feed sequence, which resets the controller at once (a full chip reset, the boot
 * loader runs as after power-on).
 * In addition the EEPROM mutex is taken first and never given back, so the reset cannot fall
 * into an EEPROM write of another task. */
static void CE_Reboot_Do(void)
{
	uint8_t err;
	uint8_t i;

	LCD_Clear();
	LCD_DrawTextAligned(1, 0, 3, "Rebooting...", 0);
	for (i = 0; i < 200 && g_energySaveBusy; i++)        /* let a running save finish (max 2 s) */
		OSTimeDly(1);
	EnergyStats_StampAll();
	OSMutexPend(g_mtx0, 0, &err);
	Key_HoldAction();
	for (;;)
		;
}

static void CE_Reboot_Ask(void)
{
	NAV_PUSH_SEL();
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_Reboot_Back;
	g_menu[0].ok = CE_Reboot_Do;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	LCD_DrawTextAligned(1, 0, 2, "Reboot Device?", 0);
	LCD_DrawTextAligned(1, 0, 5, "OK: reboot", 0);
	LCD_DrawTextAligned(1, 0, 6, "Back: cancel", 0);
}

/* ---- Community Extras list ---- */

static void CE_Extras_Draw(void)
{
	uint8_t i;

	for (i = 0; i <= g_menuLast; i++)
		Menu_DrawLine(i + 1, i, k_txtExtrasList[i], g_menuSel == i ? 1 : 0);
}

static void CE_Extras_UpDown(void)
{
	CE_ListStep();
	CE_Extras_Draw();
}

static void CE_Extras_Back(void)
{
	NAV_POP_SEL();
	Menu_Main();
}

static void CE_Extras(void)
{
	static const Fn_t ok[EXTRAS_LINES] = {
		CE_Reboot_Ask,
	};
	uint8_t i;

	g_menuLast = EXTRAS_LINES - 1;
	for (i = 0; i < EXTRAS_LINES; i++)
	{
		g_menu[i].back = CE_Extras_Back;
		g_menu[i].ok = ok[i];
		g_menu[i].down = g_menu[i].up = CE_Extras_UpDown;
	}
	LCD_Clear();
	CE_Extras_Draw();
}

/* ---- wrap-around in the lists of the original ---- */

/* The list key handlers that wrap around (CE_WRAP_TO_LAST / CE_WRAP_TO_FIRST in their source) */
extern void EventListMenu_UpDown(void), WorkModeMenu_UpDown(void), TwoLineMenu_UpDown(void);
extern void AutoTestMenu_UpDown(void), StartParams_UpDown(void), LanguageList_UpDown(void);
extern void TextList_UpDown(void), CommMenu_UpDown(void), TextList_UpDownPage(void);
extern void TextList_UpDownClear(void), maybe_MenuList_UpDown(void), Ctrl81S1_UpDown(void);
extern void Menu_ListUpDown(void);

static const Fn_t k_wrapHandlers[] = {
	EventListMenu_UpDown, WorkModeMenu_UpDown, TwoLineMenu_UpDown, AutoTestMenu_UpDown,
	StartParams_UpDown, LanguageList_UpDown, TextList_UpDown, CommMenu_UpDown,
	TextList_UpDownPage, TextList_UpDownClear, maybe_MenuList_UpDown, Ctrl81S1_UpDown,
	Menu_ListUpDown, MainMenu_UpDown,
};

/* Called by Task06 before it runs the handler of a key. Most lists of the original give
 * their first line Menu_Nop for Up and their last line Menu_Nop for Down. When such a key
 * arrives and the list uses one of the handlers above, run that handler instead (it is the one
 * the line has for the other direction) and report the key as done. */
int CE_MenuEdgeKey(uint8_t sel)
{
	Fn_t h;
	unsigned i;

	if (g_menuLast == 0 || g_menuLast > 63)
		return 0;
	if (g_key == 4 && sel == 0 && g_menu[sel].up == Menu_Nop)
		h = g_menu[sel].down;
	else if (g_key == 8 && sel == g_menuLast && g_menu[sel].down == Menu_Nop)
		h = g_menu[sel].up;
	else
		return 0;
	for (i = 0; i < sizeof k_wrapHandlers / sizeof k_wrapHandlers[0]; i++)
		if (h == k_wrapHandlers[i])
		{
			h();
			return 1;
		}
	return 0;
}
