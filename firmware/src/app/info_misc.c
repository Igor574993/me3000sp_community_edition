/* System information helpers 0x1F964, 0x1FE28. */
#include <stdint.h>
#include <stdio.h>
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/inv_status.h"
#include "me3k/as_built.h"
ME3K_AS_BUILT_DATA(const char *, g_unk_2007ca08Pairs[][2], g_unk_2007ca08);   /* the table as [n][2] pairs */

#define u8  uint8_t
#define u16 uint16_t



/* 0x1F964 - level icon (5 steps of 20) at (1, 0x5A) */
void Info_DrawLevelIcon(void)
{
	if (g_invStatus.soc <= 20)
		LCD_Image24(1, 0x5A, k_batLevelIcon0);
	else if (g_invStatus.soc <= 40)
		LCD_Image24(1, 0x5A, k_batLevelIcon1);
	else if (g_invStatus.soc <= 60)
		LCD_Image24(1, 0x5A, k_batLevelIcon2);
	else if (g_invStatus.soc <= 80)
		LCD_Image24(1, 0x5A, k_batLevelIcon3);
	else
		LCD_Image24(1, 0x5A, k_batLevelIcon4);
}


/* 0x1FE28 - CT direction text (language 0/1) into buf */
void CtDir_Text(char *buf)
{
	if (g_ctDirection)
		sprintf(buf, g_unk_2007ca08Pairs[g_language > 1 ? 1 : g_language][1]);
	else
		sprintf(buf, g_unk_2007ca08Pairs[g_language > 1 ? 1 : g_language][0]);
}
