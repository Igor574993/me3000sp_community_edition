/* uint32_t counters saved little-endian in EEPROM (two copies): save / load pairs. The other copies of
 * these two functions are added by tools/clonegen.py. */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/settings.h"

/* 0x4FEA4 - save g_energyTotalB to EEPROM 0x19B */
void EnergyTotalB_Save(void)
{
	uint8_t b[4];
	b[0] = g_energyTotalB;
	b[1] = g_energyTotalB >> 8;
	b[2] = g_energyTotalB >> 16;
	b[3] = g_energyTotalB >> 24;
	Eeprom_Write(b, 0x19B, 4);
	Eeprom_Write(b, 0x19B + 0x4000, 4);
}

/* 0x3D71C - load g_energyTotalB from EEPROM 0x19B (either copy) */
void EnergyTotalB_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, 0x19B, 4) != 0 && Eeprom_Read(b, 0x19B + 0x4000, 4) != 0)
		return;
	g_energyTotalB = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x3D764: clone of EnergyTotalB_Load (tools/clonegen.py) */
void EnergyTotalBBase_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, 0x19f, 4) != 0 && Eeprom_Read(b, 0x19f + 0x4000, 4) != 0)
		return;
	g_energyTotalBBase = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x3DDA4: clone of EnergyTotalB_Load (tools/clonegen.py) */
void EnergyTotalC_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, 0x1a3, 4) != 0 && Eeprom_Read(b, 0x1a3 + 0x4000, 4) != 0)
		return;
	g_energyTotalC = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x3DDEC: clone of EnergyTotalB_Load (tools/clonegen.py) */
void EnergyTotalCBase_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, 0x1a7, 4) != 0 && Eeprom_Read(b, 0x1a7 + 0x4000, 4) != 0)
		return;
	g_energyTotalCBase = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x40234: clone of EnergyTotalB_Load (tools/clonegen.py) */
void PvEnergyTotal_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, 0x18f, 4) != 0 && Eeprom_Read(b, 0x18f + 0x4000, 4) != 0)
		return;
	g_pvEnergyTotal = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x4027C: clone of EnergyTotalB_Load (tools/clonegen.py) */
void PvEnergyTotalBase_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, 0x193, 4) != 0 && Eeprom_Read(b, 0x193 + 0x4000, 4) != 0)
		return;
	g_pvEnergyTotalBase = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x402C4: clone of EnergyTotalB_Load (tools/clonegen.py) */
void PvEnergyTodaySaved_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, 0x197, 4) != 0 && Eeprom_Read(b, 0x197 + 0x4000, 4) != 0)
		return;
	g_pvEnergyTodaySaved = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

/* 0x4FEEC: clone of EnergyTotalB_Save (tools/clonegen.py) */
void EnergyTotalBBase_Save(void)
{
	uint8_t b[4];
	b[0] = g_energyTotalBBase;
	b[1] = g_energyTotalBBase >> 8;
	b[2] = g_energyTotalBBase >> 16;
	b[3] = g_energyTotalBBase >> 24;
	Eeprom_Write(b, 0x19f, 4);
	Eeprom_Write(b, 0x19f + 0x4000, 4);
}

/* 0x4FF34: clone of EnergyTotalB_Save (tools/clonegen.py) */
void EnergyTotalC_Save(void)
{
	uint8_t b[4];
	b[0] = g_energyTotalC;
	b[1] = g_energyTotalC >> 8;
	b[2] = g_energyTotalC >> 16;
	b[3] = g_energyTotalC >> 24;
	Eeprom_Write(b, 0x1a3, 4);
	Eeprom_Write(b, 0x1a3 + 0x4000, 4);
}

/* 0x4FF7C: clone of EnergyTotalB_Save (tools/clonegen.py) */
void EnergyTotalCBase_Save(void)
{
	uint8_t b[4];
	b[0] = g_energyTotalCBase;
	b[1] = g_energyTotalCBase >> 8;
	b[2] = g_energyTotalCBase >> 16;
	b[3] = g_energyTotalCBase >> 24;
	Eeprom_Write(b, 0x1a7, 4);
	Eeprom_Write(b, 0x1a7 + 0x4000, 4);
}

/* 0x4FFC4: clone of EnergyTotalB_Save (tools/clonegen.py) */
void PvEnergyTotal_Save(void)
{
	uint8_t b[4];
	b[0] = g_pvEnergyTotal;
	b[1] = g_pvEnergyTotal >> 8;
	b[2] = g_pvEnergyTotal >> 16;
	b[3] = g_pvEnergyTotal >> 24;
	Eeprom_Write(b, 0x18f, 4);
	Eeprom_Write(b, 0x18f + 0x4000, 4);
}

/* 0x5000C: clone of EnergyTotalB_Save (tools/clonegen.py) */
void PvEnergyTotalBase_Save(void)
{
	uint8_t b[4];
	b[0] = g_pvEnergyTotalBase;
	b[1] = g_pvEnergyTotalBase >> 8;
	b[2] = g_pvEnergyTotalBase >> 16;
	b[3] = g_pvEnergyTotalBase >> 24;
	Eeprom_Write(b, 0x193, 4);
	Eeprom_Write(b, 0x193 + 0x4000, 4);
}

/* 0x50054: clone of EnergyTotalB_Save (tools/clonegen.py) */
void PvEnergyTodaySaved_Save(void)
{
	uint8_t b[4];
	b[0] = g_pvEnergyTodaySaved;
	b[1] = g_pvEnergyTodaySaved >> 8;
	b[2] = g_pvEnergyTodaySaved >> 16;
	b[3] = g_pvEnergyTodaySaved >> 24;
	Eeprom_Write(b, 0x197, 4);
	Eeprom_Write(b, 0x197 + 0x4000, 4);
}

/* 0x4005C - load g_runTime from EEPROM 0x6D (either copy): byte 0 -> .min, bytes 1..3 -> .hours */
void RunTime_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, 0x6D, 4) != 0 && Eeprom_Read(b, 0x6D + 0x4000, 4) != 0)
		return;
	g_runTime.hours = (b[3] << 16) | (b[2] << 8) | b[1];
	g_runTime.min = b[0];
	g_runTime.sec = 0;
}
/* 0x40388: clone of RunTime_Load (tools/clonegen.py) */
void ChargeTime_Load(void)
{
	uint8_t b[4];
	if (Eeprom_Read(b, 0x69, 4) != 0 && Eeprom_Read(b, 0x69 + 0x4000, 4) != 0)
		return;
	g_chargeTime.hours = (b[3] << 16) | (b[2] << 8) | b[1];
	g_chargeTime.min = b[0];
	g_chargeTime.sec = 0;
}

/* 0x4ABF0 - save 4 bytes at the record address for 0x13F (both copies) */
void YearRec_Save(const uint8_t *p)
{
	uint16_t a;
	a = YearRec_Addr(0x13F);
	Eeprom_Write(p, a, 4);
	a = YearRec_Addr(0x13F) + 0x4000;
	Eeprom_Write(p, a, 4);
}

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

/* 0x4AC7C - save the count g_watchedEventCount and its g_watchedEventCodes bytes at 0xB00 */
void Fc38Block_Save(void)
{
	Eeprom_Write(&g_watchedEventCount, 0xB00, 1);
	Eeprom_Write(&g_watchedEventCount, 0x4B00, 1);
	Eeprom_Write(g_watchedEventCodes, 0xB01, g_watchedEventCount);
	Eeprom_Write(g_watchedEventCodes, 0x4B01, g_watchedEventCount);
}