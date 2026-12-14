/* 0x572F8 - pin functions (two key pin layouts, g_keyPinsAlt), pull modes off, GPIO directions
 * and initial levels; g_lcdPanelType (LCD panel variant) = !P0.6 */
#include "LPC17xx.h"
#include "me3k_enums.h"
#include "me3k/util.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"


void Gpio_Init(void)
{
	LPC_PINCON->PINSEL0 = 0xC0500A5A;
	if (g_keyPinsAlt == 0)
		LPC_PINCON->PINSEL1 = 0x3C;
	else
		LPC_PINCON->PINSEL1 = 0x15403C;
	LPC_PINCON->PINSEL2 = 0;
	if (g_keyPinsAlt == 0)
		LPC_PINCON->PINSEL3 = 0;
	else
		LPC_PINCON->PINSEL3 = 0xC0000000;
	LPC_PINCON->PINSEL4 = 0x0100000A;
	LPC_PINCON->PINSEL7 = 0;
	LPC_PINCON->PINSEL9 = 0;
	LPC_PINCON->PINSEL10 = 0;
	LPC_PINCON->PINMODE0 = 0;
	LPC_PINCON->PINMODE1 = 0;
	LPC_PINCON->PINMODE2 = 0;
	LPC_PINCON->PINMODE3 = 0;
	LPC_PINCON->PINMODE4 = 0;
	LPC_PINCON->PINMODE7 = 0;
	LPC_PINCON->PINMODE9 = 0;
	LPC_GPIO0->FIOMASK = 0;
	LPC_GPIO1->FIOMASK = 0;
	LPC_GPIO2->FIOMASK = 0;
	LPC_GPIO3->FIOMASK = 0;
	LPC_GPIO4->FIOMASK = 0;
	LPC_GPIO0->FIODIR |= 0x200;
	LPC_GPIO0->FIODIR |= 0x400000;
	LPC_GPIO0->FIODIR |= 0x100;
	LPC_GPIO0->FIOCLR = 0x200;
	LPC_GPIO0->FIOCLR = 0x400000;
	LPC_GPIO0->FIOCLR = 0x100;
	LPC_GPIO0->FIODIR |= 0x10000;
	LPC_GPIO0->FIOSET |= 0x10000;
	LPC_GPIO0->FIODIR |= 0x100;
	LPC_GPIO1->FIODIR |= 0x2;
	LPC_GPIO1->FIODIR |= 0x100;
	LPC_GPIO0->FIODIR &= ~0x40;
	LPC_GPIO0->FIODIR |= 0x80;
	LPC_GPIO1->FIODIR |= 0x1;
	LPC_GPIO1->FIODIR |= 0x10;
	LPC_GPIO1->FIOCLR = 0x10;
	LPC_GPIO1->FIODIR |= 0x8000;
	LPC_GPIO1->FIODIR |= 0x4000;
	LPC_GPIO1->FIODIR |= 0x20000;
	LPC_GPIO1->FIODIR |= 0x10000;
	LPC_GPIO4->FIODIR |= 0x10000000;
	LPC_GPIO1->FIODIR |= 0x200;
	LPC_GPIO1->FIODIR |= 0x400;
	LPC_GPIO4->FIODIR |= 0x20000000;
	LPC_GPIO1->FIODIR |= 0x40000000;
	LPC_GPIO1->FIOSET |= 0x40000000;
	LPC_GPIO0->FIODIR |= 0x10000000;
	LPC_GPIO0->FIODIR |= 0x8000000;
	LPC_GPIO0->FIOSET |= 0x10000000;
	LPC_GPIO0->FIOSET |= 0x8000000;
	LPC_GPIO2->FIODIR |= 0x2000;
	LPC_GPIO2->FIOCLR |= 0x2000;
	LPC_GPIO2->FIODIR |= 0x10;
	LPC_GPIO2->FIOSET |= 0x10;
	LPC_GPIO2->FIODIR |= 0x200;
	LPC_GPIO2->FIOCLR |= 0x200;
	LPC_GPIO2->FIODIR |= 0x400;
	LPC_GPIO2->FIOSET |= 0x400;
	LPC_GPIO2->FIODIR &= ~0x800;
	LPC_GPIO3->FIODIR |= 0x4000000;
	LPC_GPIO3->FIOSET |= 0x4000000;
	LPC_GPIO1->FIODIR &= ~0x1000000;
	LPC_GPIO1->FIODIR &= ~0x8000000;
	LPC_GPIO1->FIODIR &= ~0x400000;
	LPC_GPIO1->FIODIR &= ~0x2000000;
	LPC_GPIO2->FIODIR |= 0x8;
	LPC_GPIO2->FIOCLR |= 0x8;
	LPC_GPIO0->FIODIR &= ~0x10;
	LPC_GPIO0->FIODIR |= 0x20;
	LPC_GPIO0->FIODIR &= ~0x80000;
	LPC_GPIO0->FIODIR &= ~0x100000;
	if (g_keyPinsAlt == 0) {
		LPC_GPIO0->FIODIR &= ~0x800000;
		LPC_GPIO0->FIODIR &= ~0x1000000;
		LPC_GPIO0->FIODIR &= ~0x2000000;
		LPC_GPIO0->FIODIR &= ~0x4000000;
		LPC_GPIO1->FIODIR &= ~0x20000000;
	} else {
		LPC_GPIO1->FIODIR &= ~0x40000;
		LPC_GPIO1->FIODIR &= ~0x80000;
		LPC_GPIO1->FIODIR &= ~0x100000;
		LPC_GPIO1->FIODIR &= ~0x200000;
	}
	/* CE_MODIFIED (bug of the original fixed). P0.6 (LCD /RD) selects the LCD
	 * panel variant. The original reads it about 3 us after switching it to input, with only
	 * the internal pull-up raising the line. On the older board the line is still low then (its
	 * boot loader has just driven it low, docs/two-bugs-in-depth.md) and the wrong variant, v2, is chosen: the picture sits 72 pixels to the right and the
	 * contrast voltage is too high (screen almost black). Seen with the vendor's 3.x firmware and
	 * with the first Community Edition build. Let the line settle first. */
	{
		int i;
		for (i = 0; i < 50; i++)
			Delay1ms();
	}
	if (LPC_GPIO0->FIOPIN & 0x40)
		g_lcdPanelType = LCDPANEL_OLD_V1;
	else
		g_lcdPanelType = LCDPANEL_NEW_V2;
	LPC_GPIO0->FIODIR |= 0x40;
	LPC_GPIO0->FIODIR &= ~0x200000;
}
