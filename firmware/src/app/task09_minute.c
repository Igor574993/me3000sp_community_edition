/* 0x39980 - Task09 per-minute jobs: EEPROM check flag, the off-grid timer, periodic saves of the
 * clock / run time / energy, the state text in the SD log (on change and every 16 / 48 minutes),
 * the energy manager and the task alive counters */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern struct { u16 state; u8 b2[0x44]; struct { u8 f0 : 4; u8 eeBad : 1; u8 f5 : 3; } b46; } g_invStatus;   /* 0x100014D6 */
extern struct { u8 b[4]; struct { u8 f0 : 4; u8 hold : 1; u8 f5 : 3; } b4; } g_stateFlags;   /* 0x100014B0 */
extern u16 g_countryUnlockMin;   /* 0x2007C0D8 */
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern u8 g_runClock[4];
extern const char *g_txtState[];       /* 0x2007C190 */
extern struct { u16 x0, x2, x4; } maybe_g_forceChargeState;   /* 0x2007C16C */
extern u16 g_lastState;                /* 0x2007C1C0 */
extern u8 g_bmsType0Hold;   /* 0x2007C15E */
extern struct { u8 b[0x1A]; u16 x1a; } g_bms;
extern u16 g_taskAlive[];
extern u8 g_productSN, g_forceChargeDue, g_forceChargeActive;   /* 0x2007C17E 0x2007C18E */
extern u8 Eeprom_CheckMarker(void);
extern void CountryUnlock_Save(void), Clock_SaveEeprom(void), EnergyStats_StampAll(void);   /* 0x4DDCC */
extern void RunClock_Save(void), RunTime69_Save(void), RunTime_Save(void);   /* 0x3AD58 */
extern void likely_EventCsv_Add(const char *text, u16 len);
extern void EnergyMode_Run(void), ForceCharge_Request(void);

void Task09_MinuteJobs(void)
{
	u8 i;
	u8 n;

	g_invStatus.b46.eeBad = Eeprom_CheckMarker();
	if (g_countryUnlockMin) {
		g_countryUnlockMin--;
		if (g_countryUnlockMin == 0) {
			g_stateFlags.b4.hold = 0;
			CountryUnlock_Save();
		}
	}
	if ((g_clockBcd[1] & 0xF) == 5) {
		Clock_SaveEeprom();
		EnergyStats_StampAll();
	}
	if (g_clockBcd[1] % 0x15 == 0) {
		g_runClock[1] = g_clockBcd[4];
		g_runClock[0] = g_clockBcd[5];
		RunClock_Save();
		RunTime69_Save();
		RunTime_Save();
		CountryUnlock_Save();
	}
	if (g_invStatus.state != INVSTATE_STANDBY && g_invStatus.state != INVSTATE_FAULT && g_invStatus.state != INVSTATE_PERMANENT) {
		if (g_clockBcd[1] % 16 == 0) {
			n = strlen(g_txtState[g_invStatus.state]);
			likely_EventCsv_Add(g_txtState[g_invStatus.state], n);
		}
		if (maybe_g_forceChargeState.x2)
			maybe_g_forceChargeState.x2--;
		if (maybe_g_forceChargeState.x2 == 0)
			maybe_g_forceChargeState.x0 = 0;
	} else {
		if (g_clockBcd[1] % 0x30 == 0) {
			n = strlen(g_txtState[g_invStatus.state]);
			likely_EventCsv_Add(g_txtState[g_invStatus.state], n);
		}
		if (maybe_g_forceChargeState.x0 < 1440)
			maybe_g_forceChargeState.x0++;
		else
			maybe_g_forceChargeState.x2 = 5;
	}
	if (g_invStatus.state != g_lastState) {
		n = strlen(g_txtState[g_invStatus.state]);
		likely_EventCsv_Add(g_txtState[g_invStatus.state], n);
		g_lastState = g_invStatus.state;
	}
	EnergyMode_Run();
	if (g_bmsType0Hold) {
		g_bmsType0Hold--;
		if (g_bmsType0Hold == 0)
			g_bms.x1a = 0;
	}
	for (i = 0; i < 7; i++) {
		(g_taskAlive + 7)[i] = g_taskAlive[i];
		g_taskAlive[i] = 0;
	}
	if (g_productSN == 0x5A) {
		ForceCharge_Request();
	} else {
		g_forceChargeActive = g_forceChargeDue = maybe_g_forceChargeState.x4 = 0;
	}
}
