/* 0x387E0 - Task08: 1 s supervisor. RTC watchdog (restart the oscillator when the clock stops),
 * DSP command queue, display refresh under g_mtx1, energy bookkeeping, the "clear" requests of
 * g_stateFlags, run-time counters and the minute tick handling. */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/clock.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/os.h"
#include "menu.h"

void Task08_Supervisor(void *pdata)
{
	uint8_t err;
	uint16_t tmo;
	uint8_t done;
	uint8_t len;

	done = 0;
	pdata = pdata;
	g_semTask08 = OSSemCreate(0);
	tmo = 150;
	while (1) {
		OSSemPend(g_semTask08, tmo, &err);
		g_taskAlive[TASKALIVE_SUPERVISOR]++;
		OSSemPost(g_semTask11);
		if (g_productSN[0] == SERIAL_TRINA)
			g_oemTrina = 1;
		else
			g_oemTrina = 0;
		if (err == OS_TIMEOUT && g_clockBcd.sec == 0) {
			if (g_rtcType == RTCTYPE_DS1307) {
				Rtc_StopOsc();
				SoftDelay(100);
				Rtc_StartOsc();
				Rtc0_WriteRam89();
				Rtc0_WriteMarker();
			} else if (g_rtcType == RTCTYPE_PCF8563) {
				Rtc1_Reset();
				SoftDelay(100);
				Rtc1_Init();
			}
		}
		if (g_invStatus.armFaults.rtcFault) {
			if (err != OS_TIMEOUT) {
				g_invStatus.armFaults.rtcFault = 0;
				if (g_rtcType == RTCTYPE_DS1307)
					Rtc_WriteClock();
				else if (g_rtcType == RTCTYPE_PCF8563)
					Rtc_SetFromClock();
				tmo = 150;
			}
		} else if (err == OS_TIMEOUT) {
			if (g_rtcType == RTCTYPE_DS1307) {
				Rtc_StopOsc();
				SoftDelay(100);
				Rtc_StartOsc();
				Rtc0_WriteRam89();
				Rtc0_WriteMarker();
			} else if (g_rtcType == RTCTYPE_PCF8563) {
				Rtc1_Reset();
				SoftDelay(100);
				Rtc1_Init();
			}
			g_invStatus.armFaults.rtcFault = 1;
			tmo = 100;
		}
		DspCmdQueue_Run();
		if (g_sysFlags.b0.dspReady && !g_stateFlags.b2.shown) {
			if (!g_sysFlags.b2.inWizard) {
				SF_SET(b2, shown, 1);   /* CE_MODIFIED: SF_SET */
				g_stateFlags.cnt12 = 0;
				Home_Open();
			}
			Key_InjectBack();
		}
		if (!g_sysFlags.b2.inWizard && g_stateFlags.cnt12 != 0) {
			g_stateFlags.cnt12--;
			if (g_stateFlags.cnt12 == 0) {
				SF_SET(b2, shown, 1);   /* CE_MODIFIED: SF_SET */
				Home_Open();
				Key_InjectBack();
			}
		}
		OSMutexPend(g_mtx1, 0, &err);
		if (err == OS_NO_ERR) {
			if ((g_sysFlags.b2.liveScreen || g_sysFlags.b2.redraw == 1) && !g_sysFlags.b2.energyPage && !g_sysFlags.b2.inWizard) {
				SYSF_B2_SET(SYSF_B2_REDRAW, 0);   /* CE_MODIFIED: locked */
				if (g_uiPeriodicFn)
					g_uiPeriodicFn();
				else
					Home_Draw();
			}
			g_unk_2007c164 = 0;
			if (g_sysFlags.b2.energyPage && !g_sysFlags.b2.liveScreen)
				Energy_DrawPage(g_menuSel);
		}
		OSMutexPost(g_mtx1);
		EnergyLog_Tick();
		if (g_fwUpdatePending)
			OSSemPost(g_semTask06);
		if (g_stateFlags.b0.clrAll) {
			SF_SET(b0, clrAll, 0);   /* CE_MODIFIED: SF_SET */
			CountryValid_Save2();
			RunCounters_ClearAll();
			LastDateStamp_SetNow();   /* CE_MODIFIED: see Menu_ClearProd */
			CountryUnlock_Clear();
			Energy_ClearAll();
			EnergyStats_ClearAll();
			EventRec_Clear();
			EventLog_Clear();
			ClrProdLog_Clear();
			ClrEventsLog_Clear();
		}
		if (g_stateFlags.b0.clrToday) {
			SF_SET(b0, clrToday, 0);   /* CE_MODIFIED: SF_SET */
			Energy_ClearToday();
		}
		if (g_stateFlags.b4.clrProd) {
			SF_SET(b4, clrProd, 0);   /* CE_MODIFIED: SF_SET */
			Energy_ClearAll();
			EnergyStats_ClearAll();
			RunCounters_ClearAll();
			LastDateStamp_SetNow();   /* CE_MODIFIED: see Menu_ClearProd */
			len = strlen(k_txtClearProd);
			EventCsv_Add(k_txtClearProd, len);
			ClrProdLog_Add();
		}
		if (g_stateFlags.b4.clrEvents) {
			SF_SET(b4, clrEvents, 0);   /* CE_MODIFIED: SF_SET */
			EventRec_Clear();
			EventLog_Clear();
			ClrProdLog_Clear();   /* the 'clear production data' log, as the original does */
			ClrEventsLog_Add();
			len = strlen(k_txtClearEvents);
			EventCsv_Add(k_txtClearEvents, len);
		}
		if (g_invStatus.state == INVSTATE_CHARGE) {
			RunClock_TickSecond();
			ChargeTime_Tick();
		}
		RunTime_Tick();
		if (g_sysFlags.b0.dspReplied) {
			g_task08Seconds = 0;
			if (!g_sysFlags.b0.dspAlive)
				SYSF_B0_SET(SYSF_B0_DSP_ALIVE, 1);   /* CE_MODIFIED: locked */
			if (!g_sysFlags.b0.dspSeen)
				SYSF_B0_SET(SYSF_B0_DSP_SEEN, 1);   /* CE_MODIFIED: locked */
			/* CE_MODIFIED: stamps the date only after the first exchange took the old stamp (linkStarted,
			 * ilink_exchange.c); before, the stamp could come first and the month / year catch-up was skipped */
			if (g_stateFlags.b5.linkStarted) {
				if (!done) {
					if (g_lastDateStamp[4] != g_clockBcd.day || g_lastDateStamp[5] != g_clockBcd.month
					    || g_lastDateStamp[6] != g_clockBcd.year)
						LastDateStamp_SetNow();
				}
				done = 1;
			}
		} else {
			if (g_task08Seconds == 8)
				MbInfoRegs_Clear();
			if (g_sysFlags.b0.dspSeen && g_task08Seconds == 10)
				Energy_SaveAll();
			done = 0;
			if (g_sysFlags.b0.dspSeen) {
				if (g_sysFlags.b0.dspAlive) {
					if (g_task08Seconds >= 10)
						SYSF_B0_SET(SYSF_B0_DSP_ALIVE, 0);   /* CE_MODIFIED: locked */
				} else if (g_task08Seconds > 0xFD20) {
					SYSF_B0_SET(SYSF_B0_DSP_SEEN, 0);   /* CE_MODIFIED: locked */
				}
			}
			g_task08Seconds++;
		}
	}
}
