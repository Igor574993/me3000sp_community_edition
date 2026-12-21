/* 0x21024 - home screen refresh (when the screen is shown and not in a menu): page 0 the power
 * flow picture with blinking arrows (directions from the grid / battery power signs), page 1 the
 * values, other pages the CT powers */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/modbus.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"

void Home_Draw(void)
{
	if (!g_stateFlags.b2.shown)
		return;
	if (!g_sysFlags.b2.liveScreen)
		return;
	/* CE_MODIFIED: the Pylontech pages after the three original ones (gcc/port/ce_menu.c) */
	if (CE_Home_DrawPage()) {
		g_homeSel = g_menuSel;
		return;
	}
	if (g_menuSel == HOMEPAGE_FLOW) {
		Info_DrawLevelIcon();
		if (g_stateFlags.b2.blink) {
			/* CE_MODIFIED: a plain line in place of the battery arrows when no current flows in
			 * Standby or while the Community Edition holds the battery (original: the charge arrows
			 * at 0 A; gcc/port/ce_menu.c) */
			if (CE_Home_BattHeld()) {
			} else if (g_invStatus.battI >= 0) {
				LCD_IconArrowLeft(0x0E, 0x6B, 1);
				LCD_IconArrowLeft(0x19, 0x6B, 0);
			} else {
				LCD_IconArrowRight(0x0E, 0x6B, 0);
				LCD_IconArrowRight(0x19, 0x6B, 1);
			}
			LCD_IconArrowRight(0x0E, 0x35, 0);
			LCD_IconArrowRight(0x19, 0x35, 1);
			if (g_invStatus.gridPower >= 0) {
				LCD_IconArrowRight(0x36, 0x35, 0);
				LCD_IconArrowRight(0x42, 0x35, 1);
			} else {
				LCD_IconArrowLeft(0x36, 0x35, 1);
				LCD_IconArrowLeft(0x42, 0x35, 0);
			}
			LCD_IconArrowRight(0x36, 0x6B, 0);
			LCD_IconArrowRight(0x42, 0x6B, 1);
			SF_SET(b2, blink, 0);   /* CE_MODIFIED: SF_SET */
		} else {
			if (CE_Home_BattHeld()) {     /* CE_MODIFIED: see above */
			} else if (g_invStatus.battI >= 0) {
				LCD_IconArrowLeft(0x0E, 0x6B, 0);
				LCD_IconArrowLeft(0x19, 0x6B, 1);
			} else {
				LCD_IconArrowRight(0x0E, 0x6B, 1);
				LCD_IconArrowRight(0x19, 0x6B, 0);
			}
			LCD_IconArrowRight(0x19, 0x35, 0);
			LCD_IconArrowRight(0x0E, 0x35, 1);
			if (g_invStatus.gridPower >= 0) {
				LCD_IconArrowRight(0x36, 0x35, 1);
				LCD_IconArrowRight(0x42, 0x35, 0);
			} else {
				LCD_IconArrowLeft(0x36, 0x35, 0);
				LCD_IconArrowLeft(0x42, 0x35, 1);
			}
			LCD_IconArrowRight(0x42, 0x6B, 0);
			LCD_IconArrowRight(0x36, 0x6B, 1);
			SF_SET(b2, blink, 1);   /* CE_MODIFIED: SF_SET */
		}
		Home_DrawStatus();
		Info_DrawGridPower();
		Info_DrawInvPower();
		Info_DrawPvPower();
		Info_DrawLoadPower();
		Home_DrawDateLine();
		CE_Home_DrawCell();   /* CE_MODIFIED: highest / lowest cell voltage (gcc/port/ce_menu.c) */
		Status_DrawIcons(g_rs485ActivityTimer, g_uart0ActivityTimer);
		LCD_IconPv(1, 0x27);
		LCD_IconGrid(0x47, 0x1E);
		LCD_IconLoad(0x47, 0x5A);
		LCD_IconInverter(0x20, 0x2D);
		LCD_Bar56(0x0A, 0x38);
		LCD_Bar56(0x32, 0x38);
		LCD_Bar56(0x0A, 0x6E);
		LCD_Bar56(0x32, 0x6E);
	} else if (g_menuSel == HOMEPAGE_VALUES) {
		g_msgRow = 0;
		switch (g_invStatus.state) {
		case INVSTATE_EPS:
			Info_DrawEpsVoltage();
			break;
		default:
			Info_DrawGridVoltage();
			break;
		}
		Info_DrawGridCurrent();
		Info_DrawGridFreq();
		Info_DrawBattVoltage();
		Info_DrawChargeCurrent();
		Info_DrawDischargeCurrent();
		Info_DrawSoc();
		Info_DrawBattCycles();
		Info_DrawBattTemp();
	} else {
		Info_DrawCtPowers();
	}
	g_homeSel = g_menuSel;
}
