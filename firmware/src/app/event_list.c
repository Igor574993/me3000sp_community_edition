/* Event list pages (0x1D688): 8 events per page "NN: ID xxx <text>" from the event records. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct os_event OS_EVENT;
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern OS_EVENT *g_mtx3;

extern void LCD_Clear(void);
extern void LCD_DrawTextAligned(u8 mode, u8 col, u8 row, const char *s, u8 inv);
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void LCD_PutGlyph(u8 col, u8 row, u8 idx);
extern void BinToBcd16(u8 *dst, u32 *v);

typedef struct { u8 b0; u8 count; } EvtCount_t;
extern EvtCount_t maybe_g_activeEvents;   /* 0x2007C358 */
extern const char *g_txtNoEvents[];   /* 0x2007E060 "No Events!" */
extern const char *g_txtSysInfo[];   /* 0x2007D430 "EventID" */
extern u8 g_language;
extern u8 g_activeEventRecs[][8];         /* 0x100012EC event records, [0] = event code */
extern u8 g_bcdScratch[2];   /* 0x10000E38 */
extern const char *g_txtEvents[][2]; /* 0x10000024 event texts per code - 1, [language 0/1] */

extern u8 g_eventRecCount, g_eventListView;   /* 0x100003FD 0x100003FC */
extern const char *g_txtEventHeader[];   /* 0x2007D408 "EventID   TrigTime         " */
extern u8 g_eventRecs[];   /* 0x10000FCC */
extern u8 g_dateGlyphs[16];   /* 0x2007F0E8 */
extern int EventRec_Offset(u8 x);   /* 0x1B8B4 */
extern void Record_DrawTime(u8 idx);

/* 0x1E084 - event list with trigger time (g_eventListView == 0) or event text */
void EventList_Draw(void)
{
	u8 err;
	u32 v;
	u8 i, col, idx, j, n, d1, d2;
	LCD_Clear();
	if (g_eventRecCount == 0)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, g_txtNoEvents[g_language], 0);
		return;
	}
	OSMutexPend(g_mtx3, 0, &err);
	if (g_eventListView == 0)
		LCD_DrawText(0, 0, g_txtEventHeader[g_language], 0);
	else
		LCD_DrawText(0, 0, g_txtSysInfo[g_language], 0);
	n = 0;
	if (g_menuSel == g_menuLast)
		n = g_eventRecCount % 8;
	if (n == 0)
		n = 8;
	for (i = 0; i < n; i++)
	{
		col = 0;
		idx = i + g_menuSel * 8;
		v = g_eventRecs[EventRec_Offset(idx)];
		BinToBcd16(g_bcdScratch, &v);
		Record_DrawTime(idx);
		if (idx == 99)
		{
			LCD_PutGlyph(col++, i + 1, 1);
			LCD_PutGlyph(col++, i + 1, 0);
			LCD_PutGlyph(col++, i + 1, 0);
			LCD_PutGlyph(col++, i + 1, 0x0A);
		}
		else if (idx > 8)
		{
			d1 = (idx + 1) / 10;
			d2 = (idx + 1) % 10;
			LCD_PutGlyph(col++, i + 1, d1);
			LCD_PutGlyph(col++, i + 1, d2);
			LCD_PutGlyph(col++, i + 1, 0x0A);
			LCD_PutGlyph(col++, i + 1, 0x0D);
		}
		else
		{
			LCD_PutGlyph(col++, i + 1, idx + 1);
			LCD_PutGlyph(col++, i + 1, 0x0A);
			LCD_PutGlyph(col++, i + 1, 0x0D);
			LCD_PutGlyph(col++, i + 1, 0x0D);
		}
		LCD_PutGlyph(col++, i + 1, 0x1A);
		LCD_PutGlyph(col++, i + 1, 0x15);
		if (g_bcdScratch[1])
		{
			LCD_PutGlyph(col++, i + 1, g_bcdScratch[1] & 0xF);
			LCD_PutGlyph(col++, i + 1, g_bcdScratch[0] >> 4);
			LCD_PutGlyph(col++, i + 1, g_bcdScratch[0] & 0xF);
		}
		else
		{
			LCD_PutGlyph(col++, i + 1, g_bcdScratch[0] >> 4);
			LCD_PutGlyph(col++, i + 1, g_bcdScratch[0] & 0xF);
			LCD_PutGlyph(col++, i + 1, 0x0D);
		}
		LCD_PutGlyph(col++, i + 1, 0x0D);
		if (g_eventListView == 0)
		{
			for (j = 0; j < 16; j++)
				LCD_PutGlyph(col++, i + 1, g_dateGlyphs[j]);
		}
		else if (*(u8 *)&v)
			LCD_DrawText(col, i + 1, g_txtEvents[*(u8 *)&v - 1][g_language > 1 ? 1 : g_language], 0);
	}
	OSMutexPost(g_mtx3);
}

/* 0x1D688 */
void EventList_DrawActive(void)
{
	u32 v;
	u8 err;
	u8 n, i, col, idx, d1, d2;
	LCD_Clear();
	if (maybe_g_activeEvents.count == 0)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, g_txtNoEvents[g_language], 0);
		return;
	}
	LCD_DrawText(0, 0, g_txtSysInfo[g_language], 0);
	OSMutexPend(g_mtx3, 0, &err);
	n = 0;
	if (g_menuSel == g_menuLast)
		n = maybe_g_activeEvents.count % 8;
	if (n == 0)
		n = 8;
	for (i = 0; i < n; i++)
	{
		col = 0;
		idx = i + g_menuSel * 8;
		v = g_activeEventRecs[idx][0];
		BinToBcd16(g_bcdScratch, &v);
		if (idx > 8)
		{
			d1 = (idx + 1) / 10;
			d2 = (idx + 1) % 10;
			LCD_PutGlyph(col++, i + 1, d1);
			LCD_PutGlyph(col++, i + 1, d2);
			LCD_PutGlyph(col++, i + 1, 0x0A);
		}
		else
		{
			LCD_PutGlyph(col++, i + 1, idx + 1);
			LCD_PutGlyph(col++, i + 1, 0x0A);
			LCD_PutGlyph(col++, i + 1, 0x0D);
		}
		LCD_PutGlyph(col++, i + 1, 0x0D);
		LCD_PutGlyph(col++, i + 1, 0x1A);
		LCD_PutGlyph(col++, i + 1, 0x15);
		if (g_bcdScratch[1])
			LCD_PutGlyph(col++, i + 1, g_bcdScratch[1] & 0xF);
		LCD_PutGlyph(col++, i + 1, g_bcdScratch[0] >> 4);
		LCD_PutGlyph(col++, i + 1, g_bcdScratch[0] & 0xF);
		if (!g_bcdScratch[1])
			LCD_PutGlyph(col++, i + 1, 0x0D);
		if (*(u8 *)&v)
			LCD_DrawText(col + 1, i + 1, g_txtEvents[*(u8 *)&v - 1][g_language > 1 ? 1 : g_language], 0);
	}
	OSMutexPost(g_mtx3);
}
