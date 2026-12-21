/* Functions 0x1D0EC..0x1D1D9: the "Batt Cycles:" home screen line, NVIC_DisableIRQ, the switch to
 * unprivileged thread mode, an empty function. */
#include <stdint.h>
#include "me3k/lcd.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/inv_status.h"
#include "me3k/os.h"
#include "me3k/hw.h"

/* 0x1D0EC - "Batt Cycles:" line: battCycles as 4 digits and glyph 0x25, then the next row */
void Info_DrawBattCycles(void)
{
	uint32_t v = g_invStatus.battCycles;
	BinToBcd16(g_bcdScratch, &v);
	LCD_DrawText(0, g_msgRow, g_txtInfoBattCycles[g_language], 0);
	LCD_PutGlyph(0x15, g_msgRow, (unsigned)g_bcdScratch[1] >> 4);
	LCD_PutGlyph(0x16, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x17, g_msgRow, (unsigned)g_bcdScratch[0] >> 4);
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, GLYPH_T);
	g_msgRow++;
}


/* CMSIS 5 style __NVIC_DisableIRQ (inlined even at -O0) */
static __inline void NVIC_DisableIRQ(int IRQn)
{
	if ((int32_t)(IRQn) >= 0)
	{
		NVIC_ENABLE->ICER[(((uint32_t)(int32_t)IRQn) >> 5UL)] = (uint32_t)(1UL << (((uint32_t)(int32_t)IRQn) & 0x1FUL));
		__dsb(0xF);
		__isb(0xF);
	}
}

/* 0x1D184 - critical section: op 4, disable IRQ 1 (TIMER0), CONTROL = 1 */
void Timer0Irq_DisablePriv(void)
{
	OS_ENTER_CRITICAL();
	OS_SET_PRIVILEGED();
	NVIC_DisableIRQ(1);
	OS_SET_UNPRIVILEGED();
	OS_EXIT_CRITICAL();
}

/* 0x1D1D8 */
void SysInfo_NoLine(void)
{
}
