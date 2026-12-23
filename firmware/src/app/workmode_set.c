/* 0x250F4 - set the storage (work) mode: 0 Auto, 1 Time-of-use (save the 4 schedules; needs one
 * enabled), 2 Timing (needs saved windows that check out), 3 Passive, 4 Peak Shaving.
 * Returns 1 when refused. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/ce.h"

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
		/* CE_MODIFIED: the windows as they are in g_timingCfg. The original built them here from the
		 * digits of its editor (Timing_CheckWindows), which are 0 after a start and not those of a later save:
		 * work mode 2 alone, over Modbus, overwrote the saved windows. The values a client wrote
		 * (0x1201..0x1206) are taken over before, by its 0x1200 = 2 only (dsp_cmdq.c). */
		if (CE_Timing_Ok(0))
			CE_Timing_Save();
		else
			err = 1;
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

