/* Event list pages (0x1D688): 8 events per page "NN: ID xxx <text>" from the event records. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/events.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/settings.h"
#include "me3k/os.h"

/* 0x1E084 - event list with trigger time (g_eventListView == 0) or event text */
void EventList_Draw(void)
{
	uint8_t err;
	uint32_t v;
	uint8_t i, col, idx, j, n, d1, d2;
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
		LCD_DrawText(0, 0, g_txtSysInfo[0][g_language], 0);
	n = 0;
	if (g_menuSel == g_menuLast)
		n = g_eventRecCount % EVENTS_PER_PAGE;
	if (n == 0)
		n = EVENTS_PER_PAGE;
	for (i = 0; i < n; i++)
	{
		col = 0;
		idx = i + g_menuSel * EVENTS_PER_PAGE;
		v = g_eventRecs[EventRec_Offset(idx)];
		BinToBcd16(g_bcdScratch, &v);
		Record_DrawTime(idx);
		if (idx == EVENTREC_COUNT - 1)
		{
			LCD_PutGlyph(col++, i + 1, 1);
			LCD_PutGlyph(col++, i + 1, 0);
			LCD_PutGlyph(col++, i + 1, 0);
			LCD_PutGlyph(col++, i + 1, GLYPH_DOT);
		}
		else if (idx > 8)
		{
			d1 = (idx + 1) / 10;
			d2 = (idx + 1) % 10;
			LCD_PutGlyph(col++, i + 1, d1);
			LCD_PutGlyph(col++, i + 1, d2);
			LCD_PutGlyph(col++, i + 1, GLYPH_DOT);
			LCD_PutGlyph(col++, i + 1, GLYPH_BLANK);
		}
		else
		{
			LCD_PutGlyph(col++, i + 1, idx + 1);
			LCD_PutGlyph(col++, i + 1, GLYPH_DOT);
			LCD_PutGlyph(col++, i + 1, GLYPH_BLANK);
			LCD_PutGlyph(col++, i + 1, GLYPH_BLANK);
		}
		LCD_PutGlyph(col++, i + 1, GLYPH_I);
		LCD_PutGlyph(col++, i + 1, GLYPH_D);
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
			LCD_PutGlyph(col++, i + 1, GLYPH_BLANK);
		}
		LCD_PutGlyph(col++, i + 1, GLYPH_BLANK);
		if (g_eventListView == 0)
		{
			for (j = 0; j < 16; j++)
				LCD_PutGlyph(col++, i + 1, g_dateGlyphs[j]);
		}
		else if (*(uint8_t *)&v)
			LCD_DrawText(col, i + 1, g_txtEvents[*(uint8_t *)&v - 1][g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language], 0);
	}
	OSMutexPost(g_mtx3);
}

/* 0x1D688 */
void EventList_DrawActive(void)
{
	uint32_t v;
	uint8_t err;
	uint8_t n, i, col, idx, d1, d2;
	LCD_Clear();
	if (g_activeEvents.count == 0)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, g_txtNoEvents[g_language], 0);
		return;
	}
	LCD_DrawText(0, 0, g_txtSysInfo[0][g_language], 0);
	OSMutexPend(g_mtx3, 0, &err);
	n = 0;
	if (g_menuSel == g_menuLast)
		n = g_activeEvents.count % EVENTS_PER_PAGE;
	if (n == 0)
		n = EVENTS_PER_PAGE;
	for (i = 0; i < n; i++)
	{
		col = 0;
		idx = i + g_menuSel * EVENTS_PER_PAGE;
		v = g_activeEventRecs[idx][0];
		BinToBcd16(g_bcdScratch, &v);
		if (idx > 8)
		{
			d1 = (idx + 1) / 10;
			d2 = (idx + 1) % 10;
			LCD_PutGlyph(col++, i + 1, d1);
			LCD_PutGlyph(col++, i + 1, d2);
			LCD_PutGlyph(col++, i + 1, GLYPH_DOT);
		}
		else
		{
			LCD_PutGlyph(col++, i + 1, idx + 1);
			LCD_PutGlyph(col++, i + 1, GLYPH_DOT);
			LCD_PutGlyph(col++, i + 1, GLYPH_BLANK);
		}
		LCD_PutGlyph(col++, i + 1, GLYPH_BLANK);
		LCD_PutGlyph(col++, i + 1, GLYPH_I);
		LCD_PutGlyph(col++, i + 1, GLYPH_D);
		if (g_bcdScratch[1])
			LCD_PutGlyph(col++, i + 1, g_bcdScratch[1] & 0xF);
		LCD_PutGlyph(col++, i + 1, g_bcdScratch[0] >> 4);
		LCD_PutGlyph(col++, i + 1, g_bcdScratch[0] & 0xF);
		if (!g_bcdScratch[1])
			LCD_PutGlyph(col++, i + 1, GLYPH_BLANK);
		if (*(uint8_t *)&v)
			LCD_DrawText(col + 1, i + 1, g_txtEvents[*(uint8_t *)&v - 1][g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language], 0);
	}
	OSMutexPost(g_mtx3);
}
