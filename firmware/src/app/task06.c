/* 0x381B0 - Task06: the user interface task. Creates the UART semaphores, loads all settings,
 * starts UART2 / CAN, runs the setup wizard while the "country not set" flag is on, then loops:
 * wait for a key (semaphore from Task05) with the menu timeout, run the handler of the selected
 * menu line (back / ok / up / down), and on timeout return to the home screen and switch the
 * LCD backlight (P1.4) off. Also drives a pending firmware update (g_fwUpdatePending). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/lcd.h"
#include "me3k/modbus.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "LPC17xx.h"
#include "menu.h"

#define NAV_RESET() \
	do { g_navSel.depth = 0; } while (0); \
	do { g_navScr.depth = 0; } while (0)

/* NO BIN MATCH, SAME EFFECT (Task06_InternalLink): same size; registers of tmo / r swapped (original tmo r5, r r6) and one bic-r1 bit clear */
void Task06_InternalLink(void *pdata)
{
	uint8_t err, err2, err3;
	uint8_t sel;
	uint32_t tmo;

	pdata = pdata;
	g_semTask06 = OSSemCreate(1);
	Uart1_Setup();
	g_semInternalLinkRx = OSSemCreate(0);
	g_semUart2Rx = OSSemCreate(0);
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
	g_uiPeriodicFn = 0;
	g_uiPeriodicFnShadow = 0;
	g_invStatus.pvToday = 0;
	MbInfoRegs_Clear();
	LCD_Reset();
	Settings_LoadAll();
	CE_Init();   /* CE_MODIFIED: its own settings (gcc/port/ce_menu.c) */
	Uart2_Setup();
	BmsCan_Init();
	tmo = 0;
	LPC_GPIO1->FIOCLR = P1_LCD_BACKLIGHT;
	NAV_RESET();
	if (g_sysFlags.b2.inWizard) {
		Wizard_DateStep();
		Key_InjectBack();
	}
	while (g_sysFlags.b2.inWizard) {
		OSSemPend(g_semTask06, tmo, &err);
		OSSemSet(g_semTask06, 0, &err2);
		if (err != OS_TIMEOUT) {
		LPC_GPIO1->FIOCLR = P1_LCD_BACKLIGHT;
		if (g_sysFlags.b0.menuIdle)
			SYSF_B0_SET(SYSF_B0_MENU_IDLE, 0);   /* CE_MODIFIED: locked */
		sel = g_menuSel;
		if (sel >= MENU_LINES)
			sel = MENU_LINES - 1;
		switch (g_key) {
		case KEY_BACK: g_menu[sel].back(); break;
		case KEY_OK: g_menu[sel].ok(); break;
		case KEY_UP: g_menu[sel].up(); break;
		case KEY_DOWN: g_menu[sel].down(); break;
		default: break;
		}
		g_key = 0;
		OSTimeDly(5);
		tmo = g_menuTimeout;
		}
	}
	while (1) {
		OSSemPend(g_semTask06, tmo, &err);
		OSSemSet(g_semTask06, 0, &err2);
		OSMutexPend(g_mtx1, 0, &err3);
		g_taskAlive[TASKALIVE_UI]++;
		/* CE_MODIFIED: Wi-Fi Link cut or Updates by Wi-Fi off: no serial update (its image would come
		 * in on UART0), also when RS485 started it (gcc/port/ce_menu.c) */
		if (g_fwUpdatePending && (CE_Wifi_Cut() || !CE_Wifi_UpdateAllowed()))
			g_fwUpdatePending = 0;
		if (g_fwUpdatePending) {
			int r;
			while (1) {
				r = FwUpdate_Xmodem();
				if (r <= 0) {
					g_fwUpdatePending = 0;
					SF_SET(b5, serviceHold, 0);   /* CE_MODIFIED: SF_SET */
					SYSF_B0_SET(SYSF_B0_DSP_READY, 0);   /* CE_MODIFIED: locked */
					break;
				} else {
					CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
				}
			}
		}
		if (err == OS_TIMEOUT) {
			if (g_sysFlags.b0.menuIdle) {
				SYSF_B2_SET(SYSF_B2_ENERGY_PAGE, 0);   /* CE_MODIFIED: locked */
				Timer0Irq_DisablePriv();
				Screen_Home();
				Timer0Irq_EnablePriv();
				SYSF_B0_SET(SYSF_B0_MENU_IDLE, 0);   /* CE_MODIFIED: locked */
				SF_SET(b4, eventPage, 0);   /* CE_MODIFIED: SF_SET */
				/* CE_MODIFIED: nor may a screen that was left open keep the DSP exchange off (serviceHold; the
				 * updates run in this task, so none is under way here) or the user password refused (sysInfoPwd) */
				SF_SET(b5, serviceHold, 0);
				SF_SET(b6, sysInfoPwd, 0);
				SYSF_B3_SET(SYSF_B3_IN_WORK_MODE, 0);   /* CE_MODIFIED: locked */
				NAV_RESET();
				tmo = 0;
			} else if (g_menuTimeout != 0) {
				LPC_GPIO1->FIOSET = P1_LCD_BACKLIGHT;
				SYSF_B0_SET(SYSF_B0_MENU_IDLE, 1);   /* CE_MODIFIED: locked */
				tmo = 1000;
			}
		} else {
			SYSF_B0_SET(SYSF_B0_MENU_IDLE, 0);   /* CE_MODIFIED: locked */
			if (LPC_GPIO1->FIOPIN & P1_LCD_BACKLIGHT) {
				LPC_GPIO1->FIOCLR = P1_LCD_BACKLIGHT;
				CE_Ask_Shown();   /* CE_MODIFIED (added): the same press, held, does not answer a question */
			} else {
				sel = g_menuSel;
				if (sel >= MENU_LINES)
					sel = MENU_LINES - 1;
				/* CE_MODIFIED: Up on the first / Down on the last line of a list whose
				 * handler for that key is Menu_Nop: wrap around (gcc/port/ce_menu.c) */
				if (CE_MenuEdgeKey(sel))
					g_key = 0;
				switch (g_key) {
				case KEY_BACK: g_menu[sel].back(); break;
				case KEY_OK: g_menu[sel].ok(); break;
				case KEY_UP: g_menu[sel].up(); break;
				case KEY_DOWN: g_menu[sel].down(); break;
				default: break;
				}
			}
			g_key = 0;
			OSTimeDly(5);
			tmo = g_menuTimeout;
		}
		OSMutexPost(g_mtx1);
	}
}
