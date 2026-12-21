/* Auto test value lines and record helpers. */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/eeprom.h"
#include "me3k/events.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"

/* 0x212D8 - "DFLT:" value on row, "RSLT:" value on row + 1 */
void AutoTest_DrawDfltRslt(uint8_t row, uint16_t dflt, uint16_t dfmt, uint16_t rslt, uint16_t rfmt)
{
	uint8_t col;
	col = 0;
	col = LCD_DrawText(col, row, "DFLT:", 0);
	AutoTest_DrawVoltLine(col, row, dflt, dfmt);
	row++;
	col = 0;
	col = LCD_DrawText(col, row, "RSLT:", 0);
	AutoTest_DrawVoltLine(col, row, rslt, rfmt);
}

/* 0x3DC8C - read event record idx (1-based, 6 bytes) */
void ClrProdLog_Read(uint8_t idx, uint8_t *buf)
{
	uint16_t a;
	a = ClrProdLog_Addr(EE_CLRPROD_RECS + 6 * (idx - 1));
	Eeprom_Read(buf, a, 6);
}

/* 0x21274: clone of AutoTest_DrawDfltRslt (tools/clonegen.py) */
void AutoTest_DrawFreqResult(uint8_t row, uint16_t dflt, uint16_t dfmt, uint16_t rslt, uint16_t rfmt)
{
	uint8_t col;
	col = 0;
	col = LCD_DrawText(col, row, "DFLT:", 0);
	AutoTest_DrawFreqLine(col, row, dflt, dfmt);
	row++;
	col = 0;
	col = LCD_DrawText(col, row, "RSLT:", 0);
	AutoTest_DrawFreqLine(col, row, rslt, rfmt);
}

/* 0x40EBC: clone of ClrProdLog_Read (tools/clonegen.py) */
void EventLogRec_Read(uint8_t idx, uint8_t *buf)
{
	uint16_t a;
	a = EventLogRec_Addr(EE_EVENT_LOG_RECS + 0xc * (idx - 1));
	Eeprom_Read(buf, a, 0xc);
}
