/* BMS firmware updater state accessors (g_batUpgState block). */
#include <stdint.h>
#include "me3k/battery.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern struct { u8 b[0x849]; u8 b849; } g_batUpgState;   /* 0x10005474 */
extern struct { u16 w0, w2, w4, w6, w8, wA; } g_batUpgStatus;   /* 0x10005462 */
extern u8 g_batUpgBmsVer;   /* 0x2007C360 */

/* 0x50C7C */
u8 BatUpg_GetState849(void)
{
	return g_batUpgState.b849;
}

/* 0x51058 */
void BatUpg_SetStatus(u32 v)
{
	g_batUpgStatus.w0 = BatUpg_GetState849();
	g_batUpgStatus.w2 = v;
	g_batUpgStatus.w4 = (v >> 16) & 0xFFFF;
}

/* 0x57DC4 */
void BatUpg_SetVersionWord(u8 hi)
{
	g_batUpgStatus.wA = (hi << 8) | g_batUpgBmsVer;
}
