/* 0x4CDF4 - CMSIS system_LPC17xx.c (V1.x layout: PCLKSEL right after CCLKCFG, SystemFrequency)
 * with the vector table moved to the application at 0x18000. 12 MHz crystal, PLL0 = 0x5005F,
 * CCLKCFG = 3, PCONP = 0x042887DE, flash accelerator 0x4000. */
#include "LPC17xx.h"

#define IRC_OSC  4000000UL
#define OSC_CLK 12000000UL
#define RTC_CLK    32000UL

extern uint32_t SystemFrequency;   /* 0x2007C004 (RW data of the original; the gcc build pins it there too) */
extern uint32_t __Vectors[];   /* 0x18000, startup_lpc17xx.s */

void SystemInit(void)
{
	SCB->VTOR = (uint32_t)__Vectors;
	LPC_SC->SCS = 0x20;
	while ((LPC_SC->SCS & (1 << 6)) == 0);
	LPC_SC->CCLKCFG = 3;
	LPC_SC->PCLKSEL0 = 0;
	LPC_SC->PCLKSEL1 = 0;
	LPC_SC->CLKSRCSEL = 1;
	LPC_SC->PLL0CFG = 0x5005F;
	LPC_SC->PLL0CON = 0x01;
	LPC_SC->PLL0FEED = 0xAA;
	LPC_SC->PLL0FEED = 0x55;
	while (!(LPC_SC->PLL0STAT & (1 << 26)));
	LPC_SC->PLL0CON = 0x03;
	LPC_SC->PLL0FEED = 0xAA;
	LPC_SC->PLL0FEED = 0x55;
	LPC_SC->USBCLKCFG = 0;
	LPC_SC->PCONP = 0x042887DE;
	LPC_SC->CLKOUTCFG = 0;

	if (((LPC_SC->PLL0STAT >> 24) & 3) == 3) {
		switch (LPC_SC->CLKSRCSEL & 0x03) {
		case 0:
		case 3:
			SystemFrequency = (IRC_OSC * ((2 * ((LPC_SC->PLL0STAT & 0x7FFF) + 1)))
				/ (((LPC_SC->PLL0STAT >> 16) & 0xFF) + 1) / ((LPC_SC->CCLKCFG & 0xFF) + 1));
			break;
		case 1:
			SystemFrequency = (OSC_CLK * ((2 * ((LPC_SC->PLL0STAT & 0x7FFF) + 1)))
				/ (((LPC_SC->PLL0STAT >> 16) & 0xFF) + 1) / ((LPC_SC->CCLKCFG & 0xFF) + 1));
			break;
		case 2:
			SystemFrequency = (RTC_CLK * ((2 * ((LPC_SC->PLL0STAT & 0x7FFF) + 1)))
				/ (((LPC_SC->PLL0STAT >> 16) & 0xFF) + 1) / ((LPC_SC->CCLKCFG & 0xFF) + 1));
			break;
		}
	} else {
		switch (LPC_SC->CLKSRCSEL & 0x03) {
		case 0:
		case 3:
			SystemFrequency = IRC_OSC / ((LPC_SC->CCLKCFG & 0xFF) + 1);
			break;
		case 1:
			SystemFrequency = OSC_CLK / ((LPC_SC->CCLKCFG & 0xFF) + 1);
			break;
		case 2:
			SystemFrequency = RTC_CLK / ((LPC_SC->CCLKCFG & 0xFF) + 1);
			break;
		}
	}
	LPC_SC->FLASHCFG = (LPC_SC->FLASHCFG & ~0x0000F000) | 0x4000;
}
