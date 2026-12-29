/* 0x4C86C - storage mode 0 (self consumption) charge / discharge permission per battery type:
 * g_sysFlags.b2.forcedCharge = charge with g_dspChargePowerW (the charge power request),
 * g_sysFlags.b2.dischargeBlocked = no discharge (also below the discharge depth g_bms +0x14). Lead-acid (type 0/2/4) uses the voltage / depth limits of g_bms, Pylon
 * (1) the SOC, type 3 the BMS force-charge bit. Returns bit 5. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/dsplink.h"
#include "me3k/ui.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/ce.h"

/* CE_MODIFIED: both bits in one locked write (SysFlags_B2Write) */
#define STOP_BOTH() \
	SysFlags_B2Write(SYSF_B2_ENERGY_BITS, SYSF_B2_ENERGY_BITS)
#define ALLOW_BOTH() \
	SysFlags_B2Write(SYSF_B2_ENERGY_BITS, 0)
#define FC_END() \
	ALLOW_BOTH(); \
	g_dspChargePowerW = 0; \
	g_forceChargeActive = 0; \
	g_forceChargeDue = 0; \
	g_fullSocSeconds = 0; \
	ForceChargeState_Save(); \
	ForceChargeDue_Save()

uint8_t EnergyMode_0(void)
{
	uint16_t p;
	int c;
	int depth = CE_Depth_OnGrid();

	c = g_bms.capacity >> 2;
	p = g_invStatus.soc * c * 3;
	if (p < 500)
		p = 500;
	else if (p > 1500)
		p = 1500;
	g_dspPowerOffsetW = 0;
	if (g_bms.type == BATTYPE_PYLON) {
		if (g_forceChargeTimers[FORCECHG_RUN] != 0) {
			if (g_invStatus.soc > 94) {
				ALLOW_BOTH();
				g_dspCmdMode = DSPCMD_DISCHARGE;
				g_dspDischargePowerW = 200;
				g_dspChargePowerW = 0;
			} else {
				STOP_BOTH();
				g_dspCmdMode = DSPCMD_AUTO;
				g_dspChargePowerW = 200;
				g_dspDischargePowerW = 0;
			}
		} else if (g_oemTrina == 1) {
			if (g_invStatus.battV < 466) {
				STOP_BOTH();
				g_dspChargePowerW = 500;
			} else if (g_invStatus.battV > 496) {
				ALLOW_BOTH();
				g_dspChargePowerW = 0;
			}
			g_dspCmdMode = DSPCMD_AUTO;
		} else if (!CE_PylValuesIn()) {
			/* CE_MODIFIED: nothing is decided before the battery's values are in (original: the rule
			 * below ran with SOC 0 and 0 V after every start, switched force charge on and made every
			 * Passive command BUSY until the next pass, up to a minute later; gcc/port/ce_menu.c) */
			g_dspCmdMode = DSPCMD_AUTO;
		} else {
			/* CE_MODIFIED: the SOC of the rule is a setting, Force charge at SOC (gcc/port/ce_menu.c). Original, and
			 * the default: on below 46.6 V or at SOC <= 15, off above 49.6 V or at SOC >= 19 */
			int rule = CE_Force_Rule(g_invStatus.battV, g_invStatus.soc);

			if (rule == FORCERULE_START) {
				STOP_BOTH();
				g_dspChargePowerW = 500;
			} else if (rule == FORCERULE_END && !g_forceChargeActive) {
				ALLOW_BOTH();
				g_dspChargePowerW = 0;
			}
			g_dspCmdMode = DSPCMD_AUTO;
		}
	} else if (g_bms.type == BATTYPE_ALPHA) {
		if (g_bms.perm.byte & BMSPERM_FORCE_CHG) {
			STOP_BOTH();
			g_dspChargePowerW = 500;
		} else {
			ALLOW_BOTH();
			g_dspChargePowerW = 0;
		}
		g_dspCmdMode = DSPCMD_AUTO;
	} else if (g_bms.type == BATTYPE_AMASS) {
		if (g_invStatus.battV <= g_bms.minDischargeV - 10 || g_invStatus.soc <= (100 - g_bms.depthOffGrid) >> 1
		    || (g_bms.perm.byte & BMSPERM_FORCE_CHG)) {
			STOP_BOTH();
			if (g_bms.perm.byte & BMSPERM_FORCE_CHG)
				g_dspChargePowerW = p;
			else
				g_dspChargePowerW = 500;
		} else if (g_invStatus.battV >= g_bms.minDischargeV + 13 && g_invStatus.soc >= -g_bms.depthOffGrid + 101) {
			ALLOW_BOTH();
			g_dspChargePowerW = 0;
		} else if (!(g_bms.perm.byte & BMSPERM_DIS_OK)) {
			SYSF_B2_SET(SYSF_B2_DISCHARGE_BLOCKED, 1);   /* CE_MODIFIED: locked */
		}
		g_dspCmdMode = DSPCMD_AUTO;
	} else if (g_bms.type == BATTYPE_GENERAL || g_bms.type == BATTYPE_LG) {
		if (g_invStatus.battV <= g_bms.minDischargeV - 10 || g_invStatus.soc <= (100 - g_bms.depthOffGrid) >> 1
		    || (g_bms.perm.byte & BMSPERM_FORCE_CHG)) {
			STOP_BOTH();
			g_dspChargePowerW = 500;
		} else if (g_invStatus.battV >= g_bms.minDischargeV + 13 && g_invStatus.soc >= -g_bms.depthOffGrid + 101) {
			if (!g_forceChargeActive) {
				ALLOW_BOTH();
				g_dspChargePowerW = 0;
			}
		} else if (!(g_bms.perm.byte & BMSPERM_DIS_OK)) {
			SYSF_B2_SET(SYSF_B2_DISCHARGE_BLOCKED, 1);   /* CE_MODIFIED: locked */
		}
		g_dspCmdMode = DSPCMD_AUTO;
	} else {
		if (g_invStatus.battV <= (g_bms.lowVProt > 430 ? g_bms.lowVProt : 430) || g_invStatus.soc <= 10) {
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
		g_dspCmdMode = DSPCMD_AUTO;
	}
	if (!g_sysFlags.b2.forcedCharge) {
		if (g_dspFlagsFA.epsOut) {
			SYSF_B2_SET(SYSF_B2_DISCHARGE_BLOCKED, 0);   /* CE_MODIFIED: locked */
		} else if (g_bms.type == BATTYPE_PYLON && !CE_PylValuesIn()) {
			/* CE_MODIFIED: nor is the discharge depth applied to an SOC that has not arrived (original:
			 * SOC 0 after a start blocked discharging until the next pass, and a Passive discharge
			 * command was BUSY meanwhile) */
		/* CE_MODIFIED: the depth from CE_Depth_OnGrid, for PYLON at most what goes with Force charge at SOC
		 * (original: g_bms.depthOnGrid, whatever was stored) */
		} else if (g_invStatus.soc < 100 - depth) {
			SYSF_B2_SET(SYSF_B2_DISCHARGE_BLOCKED, 1);   /* CE_MODIFIED: locked */
			g_dspPowerOffsetW = 0;
		} else if (g_invStatus.soc > 101 - depth) {
			SYSF_B2_SET(SYSF_B2_DISCHARGE_BLOCKED, 0);   /* CE_MODIFIED: locked */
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
	return g_sysFlags.b2.forcedCharge;
}
