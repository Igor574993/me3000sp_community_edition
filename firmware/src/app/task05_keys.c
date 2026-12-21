/* Task05 (prio 5): delivers key events to the menu task. Key_Process posts g_semTask05 with the
 * released key in g_keyEvent; Back+OK pressed together (code 3) switches to the next display
 * language (0..9, saved to EEPROM) and then acts as Back. Keys 1/2/4/8 wake Task06, which runs
 * the handler of the current menu level (g_menu). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/events.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/os.h"



/* 0x0003810C */
void Task05_Keys(void *pdata)
{
	uint8_t err;
	uint32_t timeout;

	pdata = pdata;
	Sd_Mount();
	g_semTask05 = OSSemCreate(0);
	timeout = 0;
	while (1)
	{
		OSSemPend(g_semTask05, timeout, &err);
		g_taskAlive[TASKALIVE_KEYS]++;
		g_key = g_keyEvent;
		g_keyEvent = 0;
		if (g_key == KEY_BACK_OK)                    /* Back + OK: next language */
		{
			if (++g_language >= LANG_COUNT)
			{
				g_language = LANG_CHINESE;
			}
			Language_Save();
			g_key = KEY_BACK;
		}
		if ((g_key == KEY_BACK) || (g_key == KEY_OK) || (g_key == KEY_UP) || (g_key == KEY_DOWN))
		{
			OSSemPost(g_semTask06);
		}
	}
}
