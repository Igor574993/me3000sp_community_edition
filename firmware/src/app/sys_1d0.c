/* Application functions 0x1D0EC..0x1D1D9: event list line, switch to unprivileged thread mode. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void LCD_PutGlyph(u8 col, u8 row, u8 idx);
extern void BinToBcd16(u8 *dst, u32 *v);

typedef struct {
	u8 b[0x60];
	u16 f60;
} Status14d6_t;
extern Status14d6_t g_invStatus;   /* 0x100014D6 */
extern u8 g_bcdScratch[2];   /* 0x10000E38 */
extern const char *g_unk_2007df20[];
extern u8 g_language;
extern u8 g_msgRow;   /* 0x2007C213 */

/* 0x1D0EC - one text line with a 4-digit number and '%' (glyph 0x25), then next row */
void LCD_PctLine(void)
{
	u32 v = g_invStatus.f60;
	BinToBcd16(g_bcdScratch, &v);
	LCD_DrawText(0, g_msgRow, g_unk_2007df20[g_language], 0);
	LCD_PutGlyph(0x15, g_msgRow, (unsigned)g_bcdScratch[1] >> 4);
	LCD_PutGlyph(0x16, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x17, g_msgRow, (unsigned)g_bcdScratch[0] >> 4);
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, 0x25);
	g_msgRow++;
}

void __svc(0) OS_Svc(int op);
extern void OS_SetUnprivileged(void);

typedef struct { volatile u32 ISER[8]; u32 r0[24]; volatile u32 ICER[8]; } NVIC_T;
#define NVIC ((NVIC_T *)0xE000E100)

/* CMSIS 5 style __NVIC_DisableIRQ (inlined even at -O0) */
static __inline void NVIC_DisableIRQ(int IRQn)
{
	if ((int32_t)(IRQn) >= 0)
	{
		NVIC->ICER[(((uint32_t)(int32_t)IRQn) >> 5UL)] = (uint32_t)(1UL << (((uint32_t)(int32_t)IRQn) & 0x1FUL));
		__dsb(0xF);
		__isb(0xF);
	}
}

/* 0x1D184 - critical section: op 4, disable IRQ 1 (TIMER0), CONTROL = 1 */
void Timer0Irq_DisablePriv(void)
{
	OS_Svc(2);
	OS_Svc(4);
	NVIC_DisableIRQ(1);
	OS_SetUnprivileged();
	OS_Svc(3);
}

/* 0x1D1D8 */
void Nop_1d1d8(void)
{
}
