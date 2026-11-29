/* Auto test value lines and record helpers. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void likely_AutoTest_DrawVoltLine(u8 col, u8 row, u16 v, u16 fmt);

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

extern u16 EeRec1082_Addr(u16 v);   /* 0x1B830 */
extern int Eeprom_Read(void *dst, u16 addr, u16 len);

/* 0x3DC8C - read event record idx (1-based, 6 bytes) */
void EventRec_Read(u8 idx, u8 *buf)
{
	u16 a;
	a = EeRec1082_Addr(0x1082 + 6 * (idx - 1));
	Eeprom_Read(buf, a, 6);
}

/* 0x21274: clone of AutoTest_DrawDfltRslt (tools/clonegen.py) */
extern void likely_AutoTest_DrawFreqLine(u8 col, u8 row, u16 v, u16 fmt);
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
extern u16 EventLogRec_Addr(u16 v);   /* 0x1B8F8 */
void EventLogRec_Read(u8 idx, u8 *buf)
{
	u16 a;
	a = EventLogRec_Addr(0x1005 + 0xc * (idx - 1));
	Eeprom_Read(buf, a, 0xc);
}
