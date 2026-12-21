/* 0x56F10 - main: reset cause, watchdog, key pins, peripherals, then the uC/OS-II tasks
 * (stack top = last word of each g_stkTaskNN array) and the five mutexes. */
#include <stdint.h>
#include "lpc17xx_wdt.h"
#include "me3k/clock.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/ui.h"
#include "me3k/sys_flags.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "LPC17xx.h"
#include "me3k/ce.h"

/* CE_MODIFIED: the stacks of Task11 and Task12 are no longer at their original addresses (the
 * enlarged Task07 / Task10 stacks took those slots; me3k/os.h). In RAM2F, Task12 lowest: an overflow
 * there would run into RAM used only during updates. 8-byte aligned like every stack top. */
OS_STK g_stkTask12[256] __attribute__((section(".stacks.task12"), aligned(8)));
OS_STK g_stkTask11[256] __attribute__((section(".stacks.task11"), aligned(8)));


int main(void)
{
	uint8_t err;
	uint8_t rsid;
	rsid = LPC_SC->RSID;
	g_ceRsid = rsid;   /* CE_MODIFIED: kept for "Last restart" (original: rsid = rsid, the value unused) */
	LPC_SC->RSID = LPC_SC->RSID & 0xF;
	SoftDelay(50);
	SystemInit();
	WDT_Init(WDT_CLKSRC_PCLK, WDT_MODE_RESET);
	WDT_Start(1000000);
	g_keyPinsAlt = 0;
	g_keyPinsAlt = (LPC_GPIO0->FIOPIN & P0_STRAP_REV_A) || (LPC_GPIO0->FIOPIN & P0_STRAP_REV_B) ? 1 : 0;
	Gpio_Init();
	Uart0Timeout_Init();
	if (LPC_GPIO0->FIOPIN & P0_STRAP_RTC) {
		g_rtcType = RTCTYPE_PCF8563;
		Rtc1_Init();
	} else {
		g_rtcType = RTCTYPE_DS1307;
	}
	InfoRegs_LoadStartValues();
	g_sysFlags.b2.inWizard = 1;
	Timer3_Setup();
	Eint2_Setup();
	SoftDelay(150);
	OSInit();
	OSTaskCreate(Task05_Keys, 0, &g_stkTask05[255], 5);
	OSTaskCreate(Task06_InternalLink, 0, &g_stkTask06[1023], 6);
	OSTaskCreate(Task08_Supervisor, 0, &g_stkTask08[511], 8);
	OSTaskCreate(Task09_Calendar, 0, &g_stkTask09[511], 9);
	OSTaskCreate(Task07_Rs485, 0, &g_stkTask07[383], 7);   /* CE_MODIFIED: 384 words */
	OSTaskCreate(Task10_Uart0, 0, &g_stkTask10[511], 10);   /* CE_MODIFIED: 512 words */
	OSTaskCreate(Task11_Indicators, 0, &g_stkTask11[255], 11);   /* CE_MODIFIED: 256 words, RAM2F */
	OSTaskCreate(Task12_Poll, 0, &g_stkTask12[255], 12);
	OSTaskCreate(Task_Prio13, 0, &g_stkTask13[255], 13);
	g_mtx0 = OSMutexCreate(0, &err);
	g_mtx1 = OSMutexCreate(1, &err);
	g_mtxInternalLink = OSMutexCreate(2, &err);
	g_mtx3 = OSMutexCreate(3, &err);
	g_mtx4 = OSMutexCreate(4, &err);
	OSStart();
	return 0;
}
