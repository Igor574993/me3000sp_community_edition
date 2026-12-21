/* 0x250F4 - set the storage (work) mode: 0 Auto, 1 Time-of-use (save the 4 schedules; needs one
 * enabled), 2 Timing (store the 6 timing values when they check out), 3 Passive, 4 Peak Shaving.
 * Returns 1 when refused. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/ce.h"

/* NOT 1:1 (WorkMode_Set): 4 instructions: in the Timing branch the constant 0x2010 is built in r2 instead of r3 (movw r2 / add r1,r2,r4,lsl #1, twice); r2 is overwritten right after and r3 is not an argument of Eeprom_Write - tools/regmap.py PROVEN */
uint8_t WorkMode_Set(uint8_t mode)
{
	uint8_t i;
	uint8_t err = 0;
	if (mode == WORKMODE_AUTO) { } else if (mode == WORKMODE_TIME_OF_USE) {
		err = 1;
		for (i = 0; i < 4; i++) {
			if (g_touSchedule[i].enable)
				err = 0;
			Eeprom_Write(&g_touSchedule[i], EE_TOU + i * 36, 36);
			Eeprom_Write(&g_touSchedule[i], (uint16_t)(EE_TOU + i * 36) + EE_MIRROR, 36);
		}
	} else if (mode == WORKMODE_TIMING) {
		if (Timing_CheckWindows()) {
			g_timingCfg[TIMINGCFG_CHG_START].val = g_tmChgStart;
			g_timingCfg[TIMINGCFG_CHG_END].val = g_tmChgEnd;
			g_timingCfg[TIMINGCFG_CHG_POWER].val = g_tmChgPower;
			g_timingCfg[TIMINGCFG_DIS_START].val = g_tmDisStart;
			g_timingCfg[TIMINGCFG_DIS_END].val = g_tmDisEnd;
			g_timingCfg[TIMINGCFG_DIS_POWER].val = g_tmDisPower;
			for (i = 0; i < 6; i++) {
				Eeprom_Write(&g_timingCfg[i], EE_TIMING + i * 2, 2);
				Eeprom_Write(&g_timingCfg[i], EE_TIMING + i * 2 + EE_MIRROR, 2);
			}
		} else {
			err = 1;
		}
	} else if (mode == WORKMODE_PASSIVE) {
		if (g_storageMode != WORKMODE_PASSIVE) {
			g_passive.unk00 = g_storageMode == WORKMODE_RUN_ONCE ? WORKMODE_AUTO : g_storageMode;   /* CE_MODIFIED: not Run Once, whose run is over (original: g_storageMode) */
			g_passive.mode = PASSIVE_MODE_STANDBY;
		}
	} else if (mode == WORKMODE_PEAK_SHAVING) {
		PeakShave_Save();
	} else if (mode == WORKMODE_RUN_ONCE) {
		/* CE_MODIFIED: Run Once; the run is set up and checked by its menu (gcc/port/ce_menu.c), and
		 * only its Start may choose it (not Sofar's Passive timeout returning to the previous mode) */
		if (!CE_RunOnce_Armed())
			err = 1;
	} else {
		err = 1;
		return 1;
	}
	if (mode != WORKMODE_PEAK_SHAVING && PeakShave_SendToDsp(0))
		err = 1;
	if (!err) {
		g_storageMode = mode;
		StorageMode_SaveIfChanged();
	}
	return err;
}

