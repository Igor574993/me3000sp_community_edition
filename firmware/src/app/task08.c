/* 0x387E0 - Task08: 1 s supervisor. RTC watchdog (restart the oscillator when the clock stops),
 * DSP command queue, display refresh under g_mtx1, energy bookkeeping, the "clear" requests of
 * g_stateFlags, run-time counters and the minute tick handling. */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct os_event OS_EVENT;
extern OS_EVENT *OSSemCreate(u16 cnt);
extern void OSSemPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSSemPost(OS_EVENT *pevent);
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern OS_EVENT *g_semTask08, *g_semTask11, *g_semTask06, *g_mtx1;

extern struct { u16 w[8]; } g_taskAlive;
extern u8 g_productSN[14];
extern u8 g_oemTrina;
extern u8 g_clockBcd[7], likely_g_lastDateStamp[7];   /* 0x2007C0A6 0x2007C0B4 */
extern u8 g_rtcType;                 /* 0x2007C187 RTC type: 0 internal, 1 external */
extern struct { u16 state; u8 b[0x44]; struct { u8 f0 : 5; u8 rtcRetry : 1; u8 f6 : 2; } b46; } g_invStatus;   /* 0x100014D6 */
extern struct {
	struct { u8 f0 : 2; u8 minute : 1; u8 b3 : 1; u8 b4 : 1; u8 b5 : 1; u8 f6 : 2; } b0;
	u8 b1;
	struct { u8 f0 : 1; u8 b1 : 1; u8 f2 : 1; u8 b3 : 1; u8 b4 : 1; u8 f5 : 2; u8 b7 : 1; } b2;
} g_sysFlags;
extern struct {
	struct { u8 f0 : 6; u8 clrAll : 1; u8 b7 : 1; } b0;
	u8 b1;
	struct { u8 b0 : 1; u8 f1 : 7; } b2;
	u8 b3;
	struct { u8 clrProd : 1; u8 clrEvents : 1; u8 f2 : 6; } b4;
	u8 b5[0x0D];
	u8 cnt12;                             /* +0x12 */
} g_stateFlags;   /* 0x100014B0 */
extern void (*g_uiPeriodicFn)(void);   /* 0x2007C050 */
extern u8 g_unk_2007c164, g_fwUpdatePending;   /* 0x2007E15C */
extern volatile u8 g_menuSel;
extern u32 g_task08Seconds;   /* 0x2007C1C4 */
extern const char k_txtClearProd[];           /* 0x62224 "ClearProd" */
extern const char k_txtClearEvents[];      /* "ClearEvents" */

extern void Rtc_StopOsc(void), Rtc_StartOsc(void), maybe_Rtc_WriteCtrl89(void), maybe_Rtc_WriteSignature(void);   /* 0x24EE8 0x24E88 */
extern void maybe_Rtc_Reset(void), maybe_Rtc_Init(void), Rtc_WriteClock(void), Rtc_SetFromClock(void);   /* 0x578F8 0x579BC 0x579AE */
extern void SoftDelay(uint16_t n);
extern void DspCmdQueue_Run(void), Home_Open(void), Key_InjectBack(void), Home_Draw(void);   /* 0x20F6C 0x56EB0 */
extern void Energy_DrawPage(u8 page), likely_EnergyLog_Tick(void), CountryValid_Save2(void);   /* 0x537A4 */
extern void RunCounters_ClearAll(void), CountryUnlock_Clear(void), Energy_ClearAll(void), EnergyStats_ClearAll(void);   /* 0x1C66C 0x1C658 0x1C3AC */
extern void EventRec_Clear(void), EventLog_Clear(void), EeRec1695_Clear(void), EeRec10BE_Clear(void);   /* 0x230E0 0x1C420 */
extern void Energy_ClearToday(void), EventCount_Add(void), EeRec10BE_Count(void);   /* 0x49C8C 0x1C5BC */
extern void likely_EventCsv_Add(const char *s, u8 n);
extern void RunClock_TickSecond(void), RunTime69_Tick(void), RunTime_Tick(void), LastDateStamp_SetNow(void);   /* 0x3AD20 0x4F958 */
extern void MbInfoRegs_Clear(void), likely_Energy_SaveAll(void);

void Task08_Supervisor(void *pdata)
{
	u8 err;
	u16 tmo;
	u8 done;
	u8 len;

	done = 0;
	pdata = pdata;
	g_semTask08 = OSSemCreate(0);
	tmo = 150;
	while (1) {
		OSSemPend(g_semTask08, tmo, &err);
		g_taskAlive.w[2]++;
		OSSemPost(g_semTask11);
		if (g_productSN[0] == 'T')
			g_oemTrina = 1;
		else
			g_oemTrina = 0;
		if (err == OS_TIMEOUT && g_clockBcd[0] == 0) {
			if (g_rtcType == 0) {
				Rtc_StopOsc();
				SoftDelay(100);
				Rtc_StartOsc();
				maybe_Rtc_WriteCtrl89();
				maybe_Rtc_WriteSignature();
			} else if (g_rtcType == 1) {
				maybe_Rtc_Reset();
				SoftDelay(100);
				maybe_Rtc_Init();
			}
		}
		if (g_invStatus.b46.rtcRetry) {
			if (err != OS_TIMEOUT) {
				g_invStatus.b46.rtcRetry = 0;
				if (g_rtcType == 0)
					Rtc_WriteClock();
				else if (g_rtcType == 1)
					Rtc_SetFromClock();
				tmo = 150;
			}
		} else if (err == OS_TIMEOUT) {
			if (g_rtcType == 0) {
				Rtc_StopOsc();
				SoftDelay(100);
				Rtc_StartOsc();
				maybe_Rtc_WriteCtrl89();
				maybe_Rtc_WriteSignature();
			} else if (g_rtcType == 1) {
				maybe_Rtc_Reset();
				SoftDelay(100);
				maybe_Rtc_Init();
			}
			g_invStatus.b46.rtcRetry = 1;
			tmo = 100;
		}
		DspCmdQueue_Run();
		if (g_sysFlags.b0.b5 && !g_stateFlags.b2.b0) {
			if (!g_sysFlags.b2.b3) {
				g_stateFlags.b2.b0 = 1;
				g_stateFlags.cnt12 = 0;
				Home_Open();
			}
			Key_InjectBack();
		}
		if (!g_sysFlags.b2.b3 && g_stateFlags.cnt12 != 0) {
			g_stateFlags.cnt12--;
			if (g_stateFlags.cnt12 == 0) {
				g_stateFlags.b2.b0 = 1;
				Home_Open();
				Key_InjectBack();
			}
		}
		OSMutexPend(g_mtx1, 0, &err);
		if (err == 0) {
			if ((g_sysFlags.b2.b1 || g_sysFlags.b2.b7 == 1) && !g_sysFlags.b2.b4 && !g_sysFlags.b2.b3) {
				g_sysFlags.b2.b7 = 0;
				if (g_uiPeriodicFn)
					g_uiPeriodicFn();
				else
					Home_Draw();
			}
			g_unk_2007c164 = 0;
			if (g_sysFlags.b2.b4 && !g_sysFlags.b2.b1)
				Energy_DrawPage(g_menuSel);
		}
		OSMutexPost(g_mtx1);
		likely_EnergyLog_Tick();
		if (g_fwUpdatePending)
			OSSemPost(g_semTask06);
		if (g_stateFlags.b0.clrAll) {
			g_stateFlags.b0.clrAll = 0;
			CountryValid_Save2();
			RunCounters_ClearAll();
			CountryUnlock_Clear();
			Energy_ClearAll();
			EnergyStats_ClearAll();
			EventRec_Clear();
			EventLog_Clear();
			EeRec1695_Clear();
			EeRec10BE_Clear();
		}
		if (g_stateFlags.b0.b7) {
			g_stateFlags.b0.b7 = 0;
			Energy_ClearToday();
		}
		if (g_stateFlags.b4.clrProd) {
			g_stateFlags.b4.clrProd = 0;
			Energy_ClearAll();
			EnergyStats_ClearAll();
			RunCounters_ClearAll();
			len = strlen(k_txtClearProd);
			likely_EventCsv_Add(k_txtClearProd, len);
			EventCount_Add();
		}
		if (g_stateFlags.b4.clrEvents) {
			g_stateFlags.b4.clrEvents = 0;
			EventRec_Clear();
			EventLog_Clear();
			EeRec1695_Clear();
			EeRec10BE_Count();
			len = strlen(k_txtClearEvents);
			likely_EventCsv_Add(k_txtClearEvents, len);
		}
		if (g_invStatus.state == INVSTATE_CHARGE) {
			RunClock_TickSecond();
			RunTime69_Tick();
		}
		RunTime_Tick();
		if (g_sysFlags.b0.minute) {
			g_task08Seconds = 0;
			if (!g_sysFlags.b0.b3)
				g_sysFlags.b0.b3 = 1;
			if (!g_sysFlags.b0.b4)
				g_sysFlags.b0.b4 = 1;
			if (!done) {
				if (likely_g_lastDateStamp[4] != g_clockBcd[4] || likely_g_lastDateStamp[5] != g_clockBcd[5]
				    || likely_g_lastDateStamp[6] != g_clockBcd[6])
					LastDateStamp_SetNow();
			}
			done = 1;
		} else {
			if (g_task08Seconds == 8)
				MbInfoRegs_Clear();
			if (g_sysFlags.b0.b4 && g_task08Seconds == 10)
				likely_Energy_SaveAll();
			done = 0;
			if (g_sysFlags.b0.b4) {
				if (g_sysFlags.b0.b3) {
					if (g_task08Seconds >= 10)
						g_sysFlags.b0.b3 = 0;
				} else if (g_task08Seconds > 0xFD20) {
					g_sysFlags.b0.b4 = 0;
				}
			}
			g_task08Seconds++;
		}
	}
}
