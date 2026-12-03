/* Application functions 0x1D1DC..0x1D333: "label:" / value text pair, status icons. */
#include <stdint.h>
#include <stdio.h>
#include "me3k_enums.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/modbus.h"
#include "me3k/inv_status.h"

#define u8  uint8_t
#define u16 uint16_t



/* 0x1D26C - status icons at x 0 (blinking when both a and the meter are on) and x 0x45 */
void Status_DrawIcons(u8 a, u8 b)
{
	u8 on = 0;
	if (g_meterCtrl == SETTING_ON && !g_invStatus.armFaults.meterLost)
		on = 1;
	else
		on = 0;
	if (a && on)
	{
		if (g_iconBlink < 5)
		{
			LCD_Image32(0, 0, k_iconA);
			g_iconBlink++;
		}
		else
			LCD_Image32(0, 0, k_iconB);
		if (g_iconBlink < 10)
			g_iconBlink++;
		else
			g_iconBlink = 0;
	}
	else if (a)
		LCD_Image32(0, 0, k_iconA);
	else if (on)
		LCD_Image32(0, 0, k_iconB);
	else
		LCD_Image32(0, 0, k_iconBlank);
	if (b)
		LCD_Image32(0x45, 0, k_iconC);
	else
		LCD_Image32(0x45, 0, k_iconBlank);
}
