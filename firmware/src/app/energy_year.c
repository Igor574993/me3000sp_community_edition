/* 0x4ABA0 - save one yearly value (year 1..20) at EEPROM 0x13F + 4 * (year - 1), through the
 * address mapping YearRec_Addr, primary and mirror copy */
#include <stdint.h>
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"

void Energy_SaveYear(uint8_t year, uint8_t *le32)
{
	uint16_t a;
	if (year < 1 || year > 20)
		return;
	a = YearRec_Addr(EE_YEAR_RECS + (year - 1) * 4);
	Eeprom_Write(le32, a, 4);
	a = YearRec_Addr(EE_YEAR_RECS + (year - 1) * 4) + EE_MIRROR;
	Eeprom_Write(le32, a, 4);
}
