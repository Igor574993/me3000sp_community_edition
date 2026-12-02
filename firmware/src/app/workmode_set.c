/* 0x250F4 - set the storage (work) mode: 0 Auto, 1 Time-of-use (save the 4 schedules; needs one
 * enabled), 2 Timing (store the 6 timing values when they check out), 3 Passive, 4 Peak Shaving.
 * Returns 1 when refused. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

typedef struct { u16 en; u8 rest[34]; } TouSchedule_t;
typedef struct { u16 val; u8 kind; u8 row; u8 col; u8 _5; } TimingCfg_t;
extern TouSchedule_t g_touSchedule[4];
extern TimingCfg_t g_timingCfg[6];
extern u16 g_tmChgStart, g_tmChgEnd, g_tmDisStart, g_tmDisEnd, g_tmChgPower, g_tmDisPower;
extern u8 g_storageMode;
extern struct { u8 unk00, mode; } g_passive;
extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern int maybe_Timing_CheckWindows(void);
extern void PeakShave_Save(void);
extern int PeakShave_SendToDsp(u8 a);   /* 0x4B480 */
extern void StorageMode_SaveIfChanged(void);   /* 0x49B0C */

/* NOT 1:1 (WorkMode_Set): 4 instructions: in the Timing branch the constant 0x2010 is built in r2 instead of r3 (movw r2 / add r1,r2,r4,lsl #1, twice); r2 is overwritten right after and r3 is not an argument of Eeprom_Write - tools/regmap.py PROVEN */
u8 WorkMode_Set(u8 mode)
{
	u8 i;
	u8 err = 0;
	if (mode == WORKMODE_AUTO) { } else if (mode == WORKMODE_TIME_OF_USE) {
		err = 1;
		for (i = 0; i < 4; i++) {
			if (g_touSchedule[i].en)
				err = 0;
			Eeprom_Write(&g_touSchedule[i], 0x1200 + i * 36, 36);
			Eeprom_Write(&g_touSchedule[i], (u16)(0x1200 + i * 36) + 0x4000, 36);
		}
	} else if (mode == WORKMODE_TIMING) {
		if (maybe_Timing_CheckWindows()) {
			g_timingCfg[0].val = g_tmChgStart;
			g_timingCfg[1].val = g_tmChgEnd;
			g_timingCfg[2].val = g_tmChgPower;
			g_timingCfg[3].val = g_tmDisStart;
			g_timingCfg[4].val = g_tmDisEnd;
			g_timingCfg[5].val = g_tmDisPower;
			for (i = 0; i < 6; i++) {
				Eeprom_Write(&g_timingCfg[i], 0x2010 + i * 2, 2);
				Eeprom_Write(&g_timingCfg[i], 0x2010 + i * 2 + 0x4000, 2);
			}
		} else {
			err = 1;
		}
	} else if (mode == WORKMODE_PASSIVE) {
		if (g_storageMode != WORKMODE_PASSIVE) {
			g_passive.unk00 = g_storageMode;
			g_passive.mode = PASSIVE_MODE_STANDBY;
		}
	} else if (mode == WORKMODE_PEAK_SHAVING) {
		PeakShave_Save();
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

