/* 0x3A620 - passive (remote) mode: turn g_passive.mode into the set-points for the energy
 * manager: maybe_g_dspCmdMode = 1 standby / 2 discharge / 3 charge / 0 auto, power to
 * g_dspDischargePowerW (discharge) or g_dspChargePowerW (charge), auto offset to g_dspPowerOffsetW. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern u8 g_storageMode;
extern struct { u8 b0, b1; struct { u8 f0 : 5; u8 hold : 1; u8 f6 : 2; } b2; } g_sysFlags;
extern struct { u8 unk00, mode; u16 powerW; int16_t autoOffsetW; } g_passive;
extern u8 maybe_g_dspCmdMode;   /* 0x2007C1E0 */
extern u16 g_dspChargePowerW, g_dspDischargePowerW;   /* 0x2007C1E2 0x2007C1E4 */
extern int16_t g_dspPowerOffsetW;   /* 0x2007C1E6 */
extern void PassiveCtrl_Apply(void);

void EnergyMode_PassiveApply(void)
{
	if (g_storageMode != WORKMODE_PASSIVE || g_sysFlags.b2.hold)
		return;
	PassiveCtrl_Apply();
	switch (g_passive.mode) {
	case 0:
		maybe_g_dspCmdMode = DSPCMD_STANDBY;
		g_dspChargePowerW = 0;
		g_dspDischargePowerW = 0;
		break;
	case 1:
	case 6:
		maybe_g_dspCmdMode = DSPCMD_DISCHARGE;
		g_dspChargePowerW = 0;
		g_dspDischargePowerW = g_passive.powerW;
		break;
	case 2:
	case 5:
		maybe_g_dspCmdMode = DSPCMD_CHARGE;
		g_dspChargePowerW = g_passive.powerW;
		g_dspDischargePowerW = 0;
		break;
	case 3:
	case 7:
		g_dspChargePowerW = g_dspDischargePowerW = maybe_g_dspCmdMode = 0;
		g_dspPowerOffsetW = g_passive.autoOffsetW;
		break;
	default:
		break;
	}
}

/* 0x221D8 - in the passive modes 4..7: p = a - b + c clamped to [lo, hi]; at a limit command a
 * fixed charge (mode 5) or discharge (mode 6) power of |limit|, inside the band auto mode 7 with
 * offset -c. Returns the clamped value (0 outside the passive modes). */
int maybe_Passive_ClampPower(int a, int b, int c, int lo, int hi)
{
	int r = 0;
	if (g_passive.mode < 4 || g_passive.mode > 7)
		return r;
	r = a - b + c;
	if (r >= hi) {
		r = hi;
		if (r >= 0) {
			g_passive.mode = 5;
			g_passive.powerW = r;
		} else {
			g_passive.mode = 6;
			g_passive.powerW = -r;
		}
	} else if (r <= lo) {
		r = lo;
		if (r >= 0) {
			g_passive.mode = 5;
			g_passive.powerW = r;
		} else {
			g_passive.mode = 6;
			g_passive.powerW = -r;
		}
	} else {
		g_passive.mode = 7;
		g_passive.autoOffsetW = -c;
	}
	return r;
}
