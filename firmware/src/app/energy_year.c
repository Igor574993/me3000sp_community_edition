/* 0x4ABA0 - save one yearly value (year 1..20) at EEPROM 0x13F + 4 * (year - 1), through the
 * address mapping YearRec_Addr, primary and mirror copy */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern u16 YearRec_Addr(u16 addr);   /* 0x1B8D4 */
extern void Eeprom_Write(const void *src, u16 addr, u16 len);

void likely_Energy_SaveYear(u8 year, u8 *le32)
{
	u16 a;
	if (year < 1 || year > 20)
		return;
	a = YearRec_Addr(0x13F + (year - 1) * 4);
	Eeprom_Write(le32, a, 4);
	a = YearRec_Addr(0x13F + (year - 1) * 4) + 0x4000;
	Eeprom_Write(le32, a, 4);
}
