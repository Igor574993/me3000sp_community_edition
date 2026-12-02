/* 0x1CD4C - copy of the passive-mode state (g_passive) taken for the remote-control timeout:
 * restored by Task09 when the remote side stops sending (see docs/passive_commands.md). */
#include <stdint.h>
#include "me3k_enums.h"

typedef struct
{
	uint8_t  unk00;
	uint8_t  mode;
	uint16_t powerW;
	int16_t  autoOffsetW;
	uint8_t  remoteAlive;
	uint8_t  unk07;
	uint16_t cmd104Value;
	int16_t  unk0A;
	int32_t  sp106;
	int32_t  sp108;
	int32_t  sp10A;
	int32_t  sp10C;
	int32_t  sp10E;
	int32_t  sp110;
	int32_t  sp112;
	int32_t  sp114;
	int32_t  sp116;
	int32_t  sp118;
	int32_t  sp11A;
	uint16_t ctrlState;
} PassiveCtrl_t;

typedef struct
{
	uint8_t  mode;           /* +0x00 */
	uint16_t powerW;         /* +0x02 */
	int16_t  autoOffsetW;    /* +0x04 */
	uint16_t ctrlState;      /* +0x06 */
	int32_t  sp106;          /* +0x08 */
	int32_t  sp108;          /* +0x0C */
	int32_t  sp10A;          /* +0x10 */
} PassiveSnap_t;

extern PassiveCtrl_t g_passive;
extern PassiveSnap_t g_passiveSnap;      /* 0x2007C2B4 */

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

extern struct { uint8_t b[0x5A]; int16_t x5a; int16_t x5c; int16_t x5e; } g_invStatus;   /* 0x100014D6 */
extern struct { uint8_t b0; struct { uint8_t f0 : 5; uint8_t hold : 1; uint8_t f6 : 2; } b1; } g_stateFlags;   /* 0x100014B0 */
extern int Passive_ClampPower(int a, int b, int c, int lo, int hi);
extern uint32_t Clock_ToTimeT(void);

/* 0x344BC - passive control state: 0 = auto (mode 7), 1 = band sp106..sp10A, 2 = time window:
 * before sp118 band sp10C..sp110, until sp118 + sp11A band sp112..sp116, after that restore the
 * snapshot taken before the window */
void PassiveCtrl_Apply(void)
{
	uint32_t t = 0;
	if (g_passive.ctrlState == 0) {
		g_passive.mode = PASSIVE_MODE_BAND_AUTO;
	} else if (g_passive.ctrlState == 1) {
		Passive_ClampPower(g_invStatus.x5a, g_invStatus.x5e, g_passive.sp106, g_passive.sp108, g_passive.sp10A);
	} else if (g_passive.ctrlState == 2) {
		if (g_stateFlags.b1.hold)
			return;
		t = Clock_ToTimeT();
		if (g_passive.sp118 > t) {
			g_passive.mode = PASSIVE_MODE_BAND;
			Passive_ClampPower(g_invStatus.x5a, g_invStatus.x5e, g_passive.sp10C, g_passive.sp10E, g_passive.sp110);
		} else if (g_passive.sp118 + g_passive.sp11A >= t) {
			g_passive.mode = PASSIVE_MODE_BAND;
			Passive_ClampPower(g_invStatus.x5a, g_invStatus.x5e, g_passive.sp112, g_passive.sp114, g_passive.sp116);
		} else if (g_passive.sp118 + g_passive.sp11A < t) {
			if (g_passiveSnap.ctrlState == 0 || g_passiveSnap.ctrlState == 3) {
				g_passive.mode = g_passiveSnap.mode;
				g_passive.powerW = g_passiveSnap.powerW;
				g_passive.autoOffsetW = g_passiveSnap.autoOffsetW;
			} else if (g_passiveSnap.ctrlState == 1) {
				g_passive.sp106 = g_passiveSnap.sp106;
				g_passive.sp108 = g_passiveSnap.sp108;
				g_passive.sp10A = g_passiveSnap.sp10A;
				g_passive.mode = PASSIVE_MODE_BAND;
				Passive_ClampPower(g_invStatus.x5a, g_invStatus.x5e, g_passive.sp106, g_passive.sp108, g_passive.sp10A);
			}
		}
	}
}
