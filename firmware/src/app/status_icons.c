/* Application functions 0x1D1DC..0x1D333: "label:" / value text pair, status icons. */
#include <stdint.h>
#include <stdio.h>
#include "me3k_enums.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/modbus.h"
#include "me3k/inv_status.h"

/* 0x1D26C - status icons: RS485 / meter at x 0 (the two in turn when both are active), UART0 at x 0x45 */
void Status_DrawIcons(uint8_t rs485, uint8_t uart0)
{
	uint8_t on = 0;
	if (g_meterCtrl == SETTING_ON && !g_invStatus.armFaults.meterLost)
		on = 1;
	else
		on = 0;
	if (rs485 && on)
	{
		if (g_iconBlink < 5)
		{
			LCD_Image32(0, 0, k_iconRs485);
			g_iconBlink++;
		}
		else
			LCD_Image32(0, 0, k_iconMeter);
		if (g_iconBlink < 10)
			g_iconBlink++;
		else
			g_iconBlink = 0;
	}
	else if (rs485)
		LCD_Image32(0, 0, k_iconRs485);
	else if (on)
		LCD_Image32(0, 0, k_iconMeter);
	else
		LCD_Image32(0, 0, k_iconBlank);
	if (uart0)
		LCD_Image32(0x45, 0, k_iconWifi);
	else
		LCD_Image32(0x45, 0, k_iconBlank);
}
