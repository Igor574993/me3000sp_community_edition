/* 0x39980 - Task09 per-minute jobs: EEPROM check flag, the off-grid timer, periodic saves of the
 * clock / run time / energy, the state text in the SD log (on change and every 16 / 48 minutes),
 * the energy manager and the task alive counters */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/battery.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"

void Task09_MinuteJobs(void)
{
	uint8_t i;
	uint8_t n;

	g_invStatus.armFaults.eepromFault = Eeprom_CheckMarker();
	if (g_countryUnlockMin) {
		g_countryUnlockMin--;
		if (g_countryUnlockMin == 0) {
			SF_SET(b4, countryUnlock, 0);   /* CE_MODIFIED: SF_SET */
			CountryUnlock_Save();
		}
	}
	if ((g_clockBcd.min & 0xF) == 5) {
		Clock_SaveEeprom();
		EnergyStats_StampAll();
	}
	if (g_clockBcd.min % 0x15 == 0) {
		g_runClock.b[1] = g_clockBcd.day;
		g_runClock.b[0] = g_clockBcd.month;
		RunClock_Save();
		ChargeTime_Save();
		RunTime_Save();
		CountryUnlock_Save();
	}
	if (g_invStatus.state != INVSTATE_STANDBY && g_invStatus.state != INVSTATE_FAULT && g_invStatus.state != INVSTATE_PERMANENT) {
		if (g_clockBcd.min % 16 == 0) {
			n = strlen(g_txtState[g_invStatus.state]);
			EventCsv_Add(g_txtState[g_invStatus.state], n);
		}
		if (g_forceChargeTimers[FORCECHG_RUN])
			g_forceChargeTimers[FORCECHG_RUN]--;
		if (g_forceChargeTimers[FORCECHG_RUN] == 0)
			g_forceChargeTimers[FORCECHG_IDLE] = 0;
	} else {
		if (g_clockBcd.min % 0x30 == 0) {
			n = strlen(g_txtState[g_invStatus.state]);
			EventCsv_Add(g_txtState[g_invStatus.state], n);
		}
		if (g_forceChargeTimers[FORCECHG_IDLE] < FORCECHG_IDLE_MAX)
			g_forceChargeTimers[FORCECHG_IDLE]++;
		else
			g_forceChargeTimers[FORCECHG_RUN] = FORCECHG_RUN_LEN;
	}
	if (g_invStatus.state != g_lastState) {
		n = strlen(g_txtState[g_invStatus.state]);
		EventCsv_Add(g_txtState[g_invStatus.state], n);
		g_lastState = g_invStatus.state;
	}
	EnergyMode_Run();
	if (g_bmsType0Hold) {
		g_bmsType0Hold--;
		if (g_bmsType0Hold == 0)
			g_bms.perm.w = 0;
	}
	for (i = 0; i < 7; i++) {
		(g_taskAlive + 7)[i] = g_taskAlive[i];
		g_taskAlive[i] = 0;
	}
	if (g_productSN[0] == SERIAL_AZZURRO) {
		ForceCharge_Request();
	} else {
		g_forceChargeActive = g_forceChargeDue = g_forceChargeTimers[FORCECHG_NOTFULL] = 0;
	}
}
