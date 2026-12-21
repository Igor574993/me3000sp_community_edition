/* 0x1CD4C - copy of the passive-mode state (g_passive) taken for the remote-control timeout:
 * restored by Task09 when the remote side stops sending (see docs/passive_commands.md). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/energy.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/as_built.h"




void PassiveCtrl_Snapshot(void)
{
	g_passiveSnap.ctrlState = g_passive.ctrlState;
	g_passiveSnap.mode = g_passive.mode;
	g_passiveSnap.powerW = g_passive.powerW;
	g_passiveSnap.autoOffsetW = g_passive.autoOffsetW;
	g_passiveSnap.sp106 = g_passive.sp106;
	g_passiveSnap.sp108 = g_passive.sp108;
	g_passiveSnap.sp10A = g_passive.sp10A;
}

ME3K_AS_BUILT(uint32_t, Clock_ToTimeT_u32, Clock_ToTimeT, (void));   /* defined returning time_t; see me3k/as_built.h */

/* 0x344BC - passive control state: 0 = auto (mode 7), 1 = band sp106..sp10A, 2 = time window:
 * before sp118 band sp10C..sp110, until sp118 + sp11A band sp112..sp116, after that restore the
 * snapshot taken before the window */
void PassiveCtrl_Apply(void)
{
	uint32_t t = 0;
	if (g_passive.ctrlState == PASSIVECTRL_AUTO) {
		g_passive.mode = PASSIVE_MODE_BAND_AUTO;
	} else if (g_passive.ctrlState == PASSIVECTRL_BAND) {
		Passive_ClampPower(g_invStatus.pvPower, g_invStatus.loadPower, g_passive.sp106, g_passive.sp108, g_passive.sp10A);
	} else if (g_passive.ctrlState == PASSIVECTRL_WINDOW) {
		if (g_stateFlags.b1.day)
			return;
		t = Clock_ToTimeT_u32();
		if (g_passive.sp118 > t) {
			g_passive.mode = PASSIVE_MODE_BAND;
			Passive_ClampPower(g_invStatus.pvPower, g_invStatus.loadPower, g_passive.sp10C, g_passive.sp10E, g_passive.sp110);
		} else if (g_passive.sp118 + g_passive.sp11A >= t) {
			g_passive.mode = PASSIVE_MODE_BAND;
			Passive_ClampPower(g_invStatus.pvPower, g_invStatus.loadPower, g_passive.sp112, g_passive.sp114, g_passive.sp116);
		} else if (g_passive.sp118 + g_passive.sp11A < t) {
			if (g_passiveSnap.ctrlState == PASSIVECTRL_AUTO || g_passiveSnap.ctrlState == PASSIVECTRL_FIXED) {
				g_passive.mode = g_passiveSnap.mode;
				g_passive.powerW = g_passiveSnap.powerW;
				g_passive.autoOffsetW = g_passiveSnap.autoOffsetW;
			} else if (g_passiveSnap.ctrlState == PASSIVECTRL_BAND) {
				g_passive.sp106 = g_passiveSnap.sp106;
				g_passive.sp108 = g_passiveSnap.sp108;
				g_passive.sp10A = g_passiveSnap.sp10A;
				g_passive.mode = PASSIVE_MODE_BAND;
				Passive_ClampPower(g_invStatus.pvPower, g_invStatus.loadPower, g_passive.sp106, g_passive.sp108, g_passive.sp10A);
			}
		}
	}
}
