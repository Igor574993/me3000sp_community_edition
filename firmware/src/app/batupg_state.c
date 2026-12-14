/* BMS firmware updater state accessors (g_batUpgState block). */
#include <stdint.h>
#include "me3k/battery.h"

/* 0x50C7C */
uint8_t BatUpg_GetState849(void)
{
	return g_batUpgState.b849;
}

/* 0x51058 */
void BatUpg_SetStatus(uint32_t v)
{
	g_batUpgStatus.state = BatUpg_GetState849();
	g_batUpgStatus.valueLo = v;
	g_batUpgStatus.valueHi = (v >> 16) & 0xFFFF;
}

/* 0x57DC4 */
void BatUpg_SetVersionWord(uint8_t hi)
{
	g_batUpgStatus.wA = (hi << 8) | g_batUpgBmsVer;
}
