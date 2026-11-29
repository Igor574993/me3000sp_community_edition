/* u32 counters saved little-endian in EEPROM (two copies): save / load pairs. The other copies of
 * these two functions are added by tools/clonegen.py. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern int Eeprom_Read(void *dst, u16 addr, u16 len);
extern u32 g_energyTotalB, likely_g_pvEnergyTotal;   /* 0x2007C11C 0x2007C114 */

/* 0x4FEA4 - save g_energyTotalB to EEPROM 0x19B */
void Ee19B_Save(void)
{
	u8 b[4];
	b[0] = g_energyTotalB;
	b[1] = g_energyTotalB >> 8;
	b[2] = g_energyTotalB >> 16;
	b[3] = g_energyTotalB >> 24;
	Eeprom_Write(b, 0x19B, 4);
	Eeprom_Write(b, 0x19B + 0x4000, 4);
}

/* 0x3D71C - load g_energyTotalB from EEPROM 0x19B (either copy) */
void Ee19B_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x19B, 4) != 0 && Eeprom_Read(b, 0x19B + 0x4000, 4) != 0)
		return;
	g_energyTotalB = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x3D764: clone of Ee19B_Load (tools/clonegen.py) */
extern u32 g_energyTotalBBase, likely_g_pvEnergyTotal;   /* 0x2007C13C 0x2007C114 */
void EnergyTotalBBase_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x19f, 4) != 0 && Eeprom_Read(b, 0x19f + 0x4000, 4) != 0)
		return;
	g_energyTotalBBase = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x3DDA4: clone of Ee19B_Load (tools/clonegen.py) */
extern u32 g_energyTotalC, likely_g_pvEnergyTotal;   /* 0x2007C124 0x2007C114 */
void EnergyTotalC_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x1a3, 4) != 0 && Eeprom_Read(b, 0x1a3 + 0x4000, 4) != 0)
		return;
	g_energyTotalC = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x3DDEC: clone of Ee19B_Load (tools/clonegen.py) */
extern u32 g_energyTotalCBase, likely_g_pvEnergyTotal;   /* 0x2007C140 0x2007C114 */
void EnergyTotalCBase_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x1a7, 4) != 0 && Eeprom_Read(b, 0x1a7 + 0x4000, 4) != 0)
		return;
	g_energyTotalCBase = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x40234: clone of Ee19B_Load (tools/clonegen.py) */
void likely_PvEnergyTotal_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x18f, 4) != 0 && Eeprom_Read(b, 0x18f + 0x4000, 4) != 0)
		return;
	likely_g_pvEnergyTotal = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x4027C: clone of Ee19B_Load (tools/clonegen.py) */
extern u32 likely_g_pvEnergyTotalBase, likely_g_pvEnergyTotal;   /* 0x2007C138 0x2007C114 */
void likely_PvEnergyTotalBase_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x193, 4) != 0 && Eeprom_Read(b, 0x193 + 0x4000, 4) != 0)
		return;
	likely_g_pvEnergyTotalBase = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x402C4: clone of Ee19B_Load (tools/clonegen.py) */
extern u32 maybe_g_pvEnergyTodaySaved, likely_g_pvEnergyTotal;   /* 0x2007C144 0x2007C114 */
void maybe_PvEnergyTodaySaved_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x197, 4) != 0 && Eeprom_Read(b, 0x197 + 0x4000, 4) != 0)
		return;
	maybe_g_pvEnergyTodaySaved = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x4FEEC: clone of Ee19B_Save (tools/clonegen.py) */
void EnergyTotalBBase_Save(void)
{
	u8 b[4];
	b[0] = g_energyTotalBBase;
	b[1] = g_energyTotalBBase >> 8;
	b[2] = g_energyTotalBBase >> 16;
	b[3] = g_energyTotalBBase >> 24;
	Eeprom_Write(b, 0x19f, 4);
	Eeprom_Write(b, 0x19f + 0x4000, 4);
}

/* 0x4FF34: clone of Ee19B_Save (tools/clonegen.py) */
void EnergyTotalC_Save(void)
{
	u8 b[4];
	b[0] = g_energyTotalC;
	b[1] = g_energyTotalC >> 8;
	b[2] = g_energyTotalC >> 16;
	b[3] = g_energyTotalC >> 24;
	Eeprom_Write(b, 0x1a3, 4);
	Eeprom_Write(b, 0x1a3 + 0x4000, 4);
}

/* 0x4FF7C: clone of Ee19B_Save (tools/clonegen.py) */
void EnergyTotalCBase_Save(void)
{
	u8 b[4];
	b[0] = g_energyTotalCBase;
	b[1] = g_energyTotalCBase >> 8;
	b[2] = g_energyTotalCBase >> 16;
	b[3] = g_energyTotalCBase >> 24;
	Eeprom_Write(b, 0x1a7, 4);
	Eeprom_Write(b, 0x1a7 + 0x4000, 4);
}

/* 0x4FFC4: clone of Ee19B_Save (tools/clonegen.py) */
void likely_PvEnergyTotal_Save(void)
{
	u8 b[4];
	b[0] = likely_g_pvEnergyTotal;
	b[1] = likely_g_pvEnergyTotal >> 8;
	b[2] = likely_g_pvEnergyTotal >> 16;
	b[3] = likely_g_pvEnergyTotal >> 24;
	Eeprom_Write(b, 0x18f, 4);
	Eeprom_Write(b, 0x18f + 0x4000, 4);
}

/* 0x5000C: clone of Ee19B_Save (tools/clonegen.py) */
void likely_PvEnergyTotalBase_Save(void)
{
	u8 b[4];
	b[0] = likely_g_pvEnergyTotalBase;
	b[1] = likely_g_pvEnergyTotalBase >> 8;
	b[2] = likely_g_pvEnergyTotalBase >> 16;
	b[3] = likely_g_pvEnergyTotalBase >> 24;
	Eeprom_Write(b, 0x193, 4);
	Eeprom_Write(b, 0x193 + 0x4000, 4);
}

/* 0x50054: clone of Ee19B_Save (tools/clonegen.py) */
void maybe_PvEnergyTodaySaved_Save(void)
{
	u8 b[4];
	b[0] = maybe_g_pvEnergyTodaySaved;
	b[1] = maybe_g_pvEnergyTodaySaved >> 8;
	b[2] = maybe_g_pvEnergyTodaySaved >> 16;
	b[3] = maybe_g_pvEnergyTodaySaved >> 24;
	Eeprom_Write(b, 0x197, 4);
	Eeprom_Write(b, 0x197 + 0x4000, 4);
}

extern struct { u8 f0; u8 f1; u8 _2[2]; u32 f4; } g_runTime6D;   /* 0x2007C0D0 */

/* 0x4005C - load g_runTime6D from EEPROM 0x6D (either copy): byte 0 -> .f1, bytes 1..3 -> .f4 */
void Ee6D_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x6D, 4) != 0 && Eeprom_Read(b, 0x6D + 0x4000, 4) != 0)
		return;
	g_runTime6D.f4 = (b[3] << 16) | (b[2] << 8) | b[1];
	g_runTime6D.f1 = b[0];
	g_runTime6D.f0 = 0;
}
/* 0x40388: clone of Ee6D_Load (tools/clonegen.py) */
extern struct { u8 f0; u8 f1; u8 _2[2]; u32 f4; } g_runTime69;   /* 0x2007C0C8 */
void RunTime69_Load(void)
{
	u8 b[4];
	if (Eeprom_Read(b, 0x69, 4) != 0 && Eeprom_Read(b, 0x69 + 0x4000, 4) != 0)
		return;
	g_runTime69.f4 = (b[3] << 16) | (b[2] << 8) | b[1];
	g_runTime69.f1 = b[0];
	g_runTime69.f0 = 0;
}

extern u16 YearRec_Addr(u16 v);   /* 0x1B8D4 */

/* 0x4ABF0 - save 4 bytes at the record address for 0x13F (both copies) */
void EeRec13F_Save(const u8 *p)
{
	u16 a;
	a = YearRec_Addr(0x13F);
	Eeprom_Write(p, a, 4);
	a = YearRec_Addr(0x13F) + 0x4000;
	Eeprom_Write(p, a, 4);
}

extern u8 g_yearRecIdx;   /* 0x2007C110 record ring index 0..19 */

/* 0x4AC24 - step the record ring index back and save it */
void EeRing_StepBack(void)
{
	if (g_yearRecIdx)
		g_yearRecIdx--;
	else
		g_yearRecIdx = 19;
	Eeprom_Write(&g_yearRecIdx, 0x13E, 1);
	Eeprom_Write(&g_yearRecIdx, 0x413E, 1);
}

extern u8 g_fc38Len, g_fc38Data[];   /* 0x2007C0A4 0x10000E48 */

/* 0x4AC7C - save the count g_fc38Len and its g_fc38Data bytes at 0xB00 */
void EeB00_Save(void)
{
	Eeprom_Write(&g_fc38Len, 0xB00, 1);
	Eeprom_Write(&g_fc38Len, 0x4B00, 1);
	Eeprom_Write(g_fc38Data, 0xB01, g_fc38Len);
	Eeprom_Write(g_fc38Data, 0x4B01, g_fc38Len);
}