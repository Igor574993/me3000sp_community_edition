/* 0x4C86C - storage mode 0 (self consumption) charge / discharge permission per battery type:
 * g_sysFlags +2 bit 5 = stop discharging (force charge), bit 6 = stop charging; g_dspChargePowerW =
 * charge power request. Lead-acid (type 0/2/4) uses the voltage / depth limits of g_bms, Pylon
 * (1) the SOC, type 3 the BMS force-charge bit. Returns bit 5. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern struct {
	u16 type;                /* +0x00 */
	u16 capacity;            /* +0x02 */
	u8  b04[8];
	u16 x0c;                 /* +0x0C min discharge voltage */
	u16 b0e;
	u16 x10;                 /* +0x10 low voltage protection */
	u16 x12;                 /* +0x12 depth off grid */
	u16 x14;                 /* +0x14 depth on grid */
	u8  b16[4];
	u8  perm;                /* +0x1A 2 = discharge allowed, 4 = force charge */
} g_bms;
extern struct { u8 b[0x56]; u16 volt; u16 soc; } g_invStatus;   /* 0x100014D6 */
extern struct { u8 b0, b1; struct { u8 f0 : 5; u8 noDis : 1; u8 noChg : 1; u8 f7 : 1; } b2; } g_sysFlags;
extern struct { u8 f0 : 5; u8 b5 : 1; u8 f6 : 2; } g_dspFlagsFA;   /* 0x2007C0FA */
extern u16 maybe_g_forceChargeState[3];   /* 0x2007C16C */
extern u8 maybe_g_dspCmdMode, g_oemTrina, g_forceChargeActive, g_forceChargeDue, g_lowVoltDebounce, g_fullSocSeconds;   /* 0x2007C18E 0x2007C17E 0x2007C1B0 0x2007C1B1 0x2007C1E0 */
extern u16 g_dspChargePowerW, g_dspDischargePowerW;   /* 0x2007C1E2 0x2007C1E4 */
extern int16_t g_dspPowerOffsetW;   /* 0x2007C1E6 */
extern void Ee_Save13A0(void), Ee_Save13BC(void);

#define STOP_BOTH() \
	g_sysFlags.b2.noDis = 1; \
	g_sysFlags.b2.noChg = 1
#define ALLOW_BOTH() \
	g_sysFlags.b2.noDis = 0; \
	g_sysFlags.b2.noChg = 0
#define FC_END() \
	ALLOW_BOTH(); \
	g_dspChargePowerW = 0; \
	g_forceChargeActive = 0; \
	g_forceChargeDue = 0; \
	g_fullSocSeconds = 0; \
	Ee_Save13A0(); \
	Ee_Save13BC()

u8 EnergyMode_0(void)
{
	u16 p;
	int c;

	c = g_bms.capacity >> 2;
	p = g_invStatus.soc * c * 3;
	if (p < 500)
		p = 500;
	else if (p > 1500)
		p = 1500;
	g_dspPowerOffsetW = 0;
	if (g_bms.type == BATTYPE_PYLON) {
		if (maybe_g_forceChargeState[1] != 0) {
			if (g_invStatus.soc > 94) {
				ALLOW_BOTH();
				maybe_g_dspCmdMode = DSPCMD_DISCHARGE;
				g_dspDischargePowerW = 200;
				g_dspChargePowerW = 0;
			} else {
				STOP_BOTH();
				maybe_g_dspCmdMode = DSPCMD_AUTO;
				g_dspChargePowerW = 200;
				g_dspDischargePowerW = 0;
			}
		} else if (g_oemTrina == 1) {
			if (g_invStatus.volt < 466) {
				STOP_BOTH();
				g_dspChargePowerW = 500;
			} else if (g_invStatus.volt > 496) {
				ALLOW_BOTH();
				g_dspChargePowerW = 0;
			}
			maybe_g_dspCmdMode = DSPCMD_AUTO;
		} else {
			if (g_invStatus.volt < 466 || g_invStatus.soc <= 15) {
				STOP_BOTH();
				g_dspChargePowerW = 500;
			} else if ((g_invStatus.volt > 496 || g_invStatus.soc >= 19) && !g_forceChargeActive) {
				ALLOW_BOTH();
				g_dspChargePowerW = 0;
			}
			maybe_g_dspCmdMode = DSPCMD_AUTO;
		}
	} else if (g_bms.type == BATTYPE_ALPHA) {
		if (g_bms.perm & 4) {
			STOP_BOTH();
			g_dspChargePowerW = 500;
		} else {
			ALLOW_BOTH();
			g_dspChargePowerW = 0;
		}
		maybe_g_dspCmdMode = DSPCMD_AUTO;
	} else if (g_bms.type == BATTYPE_AMASS) {
		if (g_invStatus.volt <= g_bms.x0c - 10 || g_invStatus.soc <= (100 - g_bms.x12) >> 1
		    || (g_bms.perm & 4)) {
			STOP_BOTH();
			if (g_bms.perm & 4)
				g_dspChargePowerW = p;
			else
				g_dspChargePowerW = 500;
		} else if (g_invStatus.volt >= g_bms.x0c + 13 && g_invStatus.soc >= -g_bms.x12 + 101) {
			ALLOW_BOTH();
			g_dspChargePowerW = 0;
		} else if (!(g_bms.perm & 2)) {
			g_sysFlags.b2.noChg = 1;
		}
		maybe_g_dspCmdMode = DSPCMD_AUTO;
	} else if (g_bms.type == BATTYPE_GENERAL || g_bms.type == BATTYPE_LG) {
		if (g_invStatus.volt <= g_bms.x0c - 10 || g_invStatus.soc <= (100 - g_bms.x12) >> 1
		    || (g_bms.perm & 4)) {
			STOP_BOTH();
			g_dspChargePowerW = 500;
		} else if (g_invStatus.volt >= g_bms.x0c + 13 && g_invStatus.soc >= -g_bms.x12 + 101) {
			if (!g_forceChargeActive) {
				ALLOW_BOTH();
				g_dspChargePowerW = 0;
			}
		} else if (!(g_bms.perm & 2)) {
			g_sysFlags.b2.noChg = 1;
		}
		maybe_g_dspCmdMode = DSPCMD_AUTO;
	} else {
		if (g_invStatus.volt <= (g_bms.x10 > 430 ? g_bms.x10 : 430) || g_invStatus.soc <= 10) {
			if (g_lowVoltDebounce)
				g_lowVoltDebounce--;
			if (!g_lowVoltDebounce) {
				STOP_BOTH();
				g_dspChargePowerW = 500;
			}
		} else if (g_invStatus.soc >= 40) {
			g_lowVoltDebounce = 3;
			ALLOW_BOTH();
			g_dspChargePowerW = 0;
		}
		maybe_g_dspCmdMode = DSPCMD_AUTO;
	}
	if (!g_sysFlags.b2.noDis) {
		if (g_dspFlagsFA.b5) {
			g_sysFlags.b2.noChg = 0;
		} else if (g_invStatus.soc < 100 - g_bms.x14) {
			g_sysFlags.b2.noChg = 1;
			g_dspPowerOffsetW = 0;
		} else if (g_invStatus.soc > -g_bms.x14 + 101) {
			g_sysFlags.b2.noChg = 0;
		}
	}
	if (g_forceChargeActive) {
		STOP_BOTH();
		g_dspChargePowerW = p;
		if (g_invStatus.soc >= 99) {
			if (g_invStatus.soc >= 100) {
				FC_END();
			} else {
				g_fullSocSeconds++;
				if (g_fullSocSeconds >= 30) {
					FC_END();
				}
			}
		}
	} else {
		g_fullSocSeconds = 0;
	}
	return g_sysFlags.b2.noDis;
}
