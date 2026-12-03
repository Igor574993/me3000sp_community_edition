/* 0x381B0 - Task06: the user interface task. Creates the UART semaphores, loads all settings,
 * starts UART2 / CAN, runs the setup wizard while the "country not set" flag is on, then loops:
 * wait for a key (semaphore from Task05) with the menu timeout, run the handler of the selected
 * menu line (back / ok / up / down), and on timeout return to the home screen and switch the
 * LCD backlight (P1.4) off. Also drives a pending firmware update (g_fwUpdatePending). */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct os_event OS_EVENT;
extern OS_EVENT *OSSemCreate(u16 cnt);
extern void OSSemPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern void OSSemSet(OS_EVENT *pevent, u16 cnt, u8 *err);
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern void OSTimeDly(u16 ticks);
extern OS_EVENT *g_semTask06, *g_semInternalLinkRx, *g_semUart2Rx, *g_mtx1;

typedef void (*Fn_t)(void);
typedef struct { Fn_t ok, back, up, down; const char *text; } MenuLine_t;
extern MenuLine_t g_menu[64];
extern struct { u8 depth; u8 sel[10]; } g_navSel;
extern struct { u8 depth; Fn_t scr[10]; } g_navScr;
extern volatile u8 g_menuSel;
extern u8 g_key;
extern struct {
	u8 f0_0 : 1; u8 keyWake : 1; u8 f0_2 : 3; u8 f0_5 : 1; u8 f0_6 : 2;
	u8 f1_0 : 5; u8 f1_5 : 1; u8 f1_6 : 2;
	u8 f2_0 : 3; u8 f2_3 : 1; u8 f2_4 : 1; u8 f2_5 : 3;
	u8 inWorkMode : 1; u8 f3_1 : 7;
} g_sysFlags;
extern struct {
	u8 b[4];
	struct { u8 f0 : 2; u8 eventPage : 1; u8 f3 : 5; } b4;
	struct { u8 f0 : 3; u8 serviceHold : 1; u8 f4 : 4; } b5;
} g_stateFlags;   /* 0x100014B0 */
extern struct { u8 b[0x32]; u16 w32; } g_invStatus;   /* 0x100014D6 */
extern struct { u16 w[8]; } g_taskAlive;
extern Fn_t g_uiPeriodicFn, maybe_g_uiPeriodicFnPrev;   /* 0x2007C050 0x2007C054 */
extern u32 g_menuTimeout;                 /* 0x2007C0FC menu timeout (ticks), 0 = stay */
extern u8 g_fwUpdatePending;                  /* 0x2007E15C firmware update pending */

typedef struct {
	volatile u32 FIODIR; u32 r0[3];
	volatile u32 FIOMASK, FIOPIN, FIOSET, FIOCLR;
} GPIO_T;
#define GPIO1 ((GPIO_T *)0x2009C020)
#define LCD_BL (1 << 4)

#define NAV_RESET() \
	do { g_navSel.depth = 0; } while (0); \
	do { g_navScr.depth = 0; } while (0)

extern void Uart1_Setup(void), Uart2_Setup(void), MbInfoRegs_Clear(void), LCD_Reset(void), BmsCan_Init(void);
extern void Settings_LoadAll(void);   /* 0x34674 */
extern void Wizard_DateStep(void), Key_InjectBack(void);   /* 0x2E994 0x56EB0 */
extern int FwUpdate_Xmodem(void);   /* 0x59264 */
extern void WDT_Feed(void);
#ifndef __CC_ARM
extern int CE_MenuEdgeKey(u8 sel);
extern void CE_Init(void);
#endif
extern void Timer0Irq_DisablePriv(void), Screen_Home(void), Timer0Irq_EnablePriv(void);

/* NO BIN MATCH, SAME EFFECT (Task06_InternalLink): same size; registers of tmo / r swapped (original tmo r5, r r6) and one bic-r1 bit clear */
void Task06_InternalLink(void *pdata)
{
	u8 err, err2, err3;
	u8 sel;
	u32 tmo;

	pdata = pdata;
	g_semTask06 = OSSemCreate(1);
	Uart1_Setup();
	g_semInternalLinkRx = OSSemCreate(0);
	g_semUart2Rx = OSSemCreate(0);
	g_sysFlags.f1_5 = 1;
	g_uiPeriodicFn = 0;
	maybe_g_uiPeriodicFnPrev = 0;
	g_invStatus.w32 = 0;
	MbInfoRegs_Clear();
	LCD_Reset();
	Settings_LoadAll();
#ifndef __CC_ARM
	CE_Init();   /* Community Edition: its own settings (gcc/port/ce_menu.c) */
#endif
	Uart2_Setup();
	BmsCan_Init();
	tmo = 0;
	GPIO1->FIOCLR = LCD_BL;
	NAV_RESET();
	if (g_sysFlags.f2_3) {
		Wizard_DateStep();
		Key_InjectBack();
	}
	while (g_sysFlags.f2_3) {
		OSSemPend(g_semTask06, tmo, &err);
		OSSemSet(g_semTask06, 0, &err2);
		if (err != OS_TIMEOUT) {
		GPIO1->FIOCLR = LCD_BL;
		if (g_sysFlags.keyWake)
			g_sysFlags.keyWake = 0;
		sel = g_menuSel;
		if (sel >= 64)
			sel = 63;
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
		g_taskAlive.w[1]++;
		if (g_fwUpdatePending) {
			int r;
			while (1) {
				r = FwUpdate_Xmodem();
				if (r <= 0) {
					g_fwUpdatePending = 0;
					g_stateFlags.b5.serviceHold = 0;
					g_sysFlags.f0_5 = 0;
					break;
				} else {
					WDT_Feed();
				}
			}
		}
		if (err == OS_TIMEOUT) {
			if (g_sysFlags.keyWake) {
				g_sysFlags.f2_4 = 0;
				Timer0Irq_DisablePriv();
				Screen_Home();
				Timer0Irq_EnablePriv();
				g_sysFlags.keyWake = 0;
				g_stateFlags.b4.eventPage = 0;
				g_sysFlags.inWorkMode = 0;
				NAV_RESET();
				tmo = 0;
			} else if (g_menuTimeout != 0) {
				GPIO1->FIOSET = LCD_BL;
				g_sysFlags.keyWake = 1;
				tmo = 1000;
			}
		} else {
			g_sysFlags.keyWake = 0;
			if (GPIO1->FIOPIN & LCD_BL) {
				GPIO1->FIOCLR = LCD_BL;
			} else {
				sel = g_menuSel;
				if (sel >= 64)
					sel = 63;
#ifndef __CC_ARM
				/* Community Edition: Up on the first / Down on the last line of a list whose
				 * handler for that key is Menu_Nop: wrap around (gcc/port/ce_menu.c) */
				if (CE_MenuEdgeKey(sel))
					g_key = 0;
#endif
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
