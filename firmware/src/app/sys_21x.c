/* Auto test value lines and record helpers. */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/eeprom.h"
#include "me3k/events.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"

#define u8  uint8_t
#define u16 uint16_t


/* 0x212D8 - "DFLT:" value on row, "RSLT:" value on row + 1 */
void AutoTest_DrawDfltRslt(u8 row, u16 dflt, u16 dfmt, u16 rslt, u16 rfmt)
{
	u8 col;
	col = 0;
	col = LCD_DrawText(col, row, "DFLT:", 0);
	likely_AutoTest_DrawVoltLine(col, row, dflt, dfmt);
	row++;
	col = 0;
	col = LCD_DrawText(col, row, "RSLT:", 0);
	likely_AutoTest_DrawVoltLine(col, row, rslt, rfmt);
}


/* 0x3DC8C - read event record idx (1-based, 6 bytes) */
void EventRec_Read(u8 idx, u8 *buf)
{
	u16 a;
	a = EeRec1082_Addr(0x1082 + 6 * (idx - 1));
	Eeprom_Read(buf, a, 6);
}

/* 0x21274: clone of AutoTest_DrawDfltRslt (tools/clonegen.py) */
void likely_AutoTest_DrawFreqResult(u8 row, u16 dflt, u16 dfmt, u16 rslt, u16 rfmt)
{
	u8 col;
	col = 0;
	col = LCD_DrawText(col, row, "DFLT:", 0);
	likely_AutoTest_DrawFreqLine(col, row, dflt, dfmt);
	row++;
	col = 0;
	col = LCD_DrawText(col, row, "RSLT:", 0);
	likely_AutoTest_DrawFreqLine(col, row, rslt, rfmt);
}

/* 0x40EBC: clone of EventRec_Read (tools/clonegen.py) */
void EventLogRec_Read(u8 idx, u8 *buf)
{
	u16 a;
	a = EventLogRec_Addr(0x1005 + 0xc * (idx - 1));
	Eeprom_Read(buf, a, 0xc);
}
