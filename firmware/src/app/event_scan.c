/* 0x4B8D8 - fault / event scanner (once a second): the lithium battery alarm words (per bit,
 * "LiBatAlarm_Bw_bn" lines), then about 80 status bits (g_invStatus / g_bms / Modbus alarm
 * registers, now) against their copies from the last call (g_dspTripFlags / g_eventMask168 /
 * g_eventMask16A / g_bmsAlarmMask, before): Event_Raise logs the edges. Returns 1 when nothing
 * new was logged. (armcc keeps every local of this large function on the stack.) */
#include <stdint.h>
#include <stdio.h>

#define u8  uint8_t
#define u16 uint16_t

typedef struct { u8 b0 : 1, b1 : 1, b2 : 1, b3 : 1, b4 : 1, b5 : 1, b6 : 1, b7 : 1; } Bits8_t;
#define B(sym, off, n) (((Bits8_t *)((u8 *)&(sym) + (off)))->b##n)

extern struct { u8 b0, idx; } maybe_g_activeEvents;   /* 0x2007C358 */
extern struct { u8 b[4]; struct { u8 f0 : 3; u8 b3 : 1; u8 f4 : 4; } b4; } g_stateFlags;   /* 0x100014B0 */
extern struct { u8 list[50]; } g_activeEventCodes;   /* 0x1000147C */
extern u8 g_invStatus[0x48], g_dspTripFlags[10], g_eventMask168[2], g_eventMask16A[2];   /* 0x2007C168 0x2007C16A 0x100014CC 0x100014D6 */
extern u8 g_dspParam39;   /* 0x2007C18C */
extern u8 g_bms[0x2C], g_mbInfoRegs[0x84];
extern u16 g_bmsAlarmMask[];   /* 0x100015EC */
extern struct { u16 a[4]; u16 alarm[8]; } g_mbReg0239_HSTemp;
extern struct { u16 alarm[8]; } g_mbReg0239_HSTemp_8;
extern const char *g_txtEvents[];   /* 0x10000024 */
extern void MemFill(void *p, u8 v, unsigned n);
extern u8 Event_Log(int code), Code_InList(int code);
extern void likely_EventCsv_Add(const char *s, u8 n);
extern u8 Event_Raise(u8 id, u8 now, u8 before, const char *name);
extern const char k_ev_GridOVP[];
extern const char k_ev_GridUVP[];
extern const char k_ev_GridOFP[];
extern const char k_ev_GridUFP[];
extern const char k_ev_BatOVP[];
extern const char k_ev_VLvrtlow[];
extern const char k_ev_HW_LLCBus_OVP[];
extern const char k_ev_HW_Boost_OVP[];
extern const char k_ev_HwBuckBoostOCP[];
extern const char k_ev_HwBatOCP[];
extern const char k_ev_HwAcOCP[];
extern const char k_ev_HwADFaultIGrid[];
extern const char k_ev_HwADFaultDCI[];
extern const char k_ev_HwADFaultVGrid[];
extern const char k_ev_MChip_Fault[];
extern const char k_ev_HwAuxPowerFault[];
extern const char k_ev_LLCBusOVP[];
extern const char k_ev_SwBusOVP[];
extern const char k_ev_BatOCP[];
extern const char k_ev_DciOCP[];
extern const char k_ev_SwOCPInstant[];
extern const char k_ev_BuckOCP[];
extern const char k_ev_AcRmsOCP[];
extern const char k_ev_Overload[];
extern const char k_ev_MeterCommFault[];
extern const char k_ev_Inconsistency_VGrid[];
extern const char k_ev_Inconsistency_FGrid[];
extern const char k_ev_Inconsistency_DCI[];
extern const char k_ev_LiBat_Com_Err[];
extern const char k_ev_SpiCommLose[];
extern const char k_ev_SciCommLose[];
extern const char k_ev_RecoverRelayFail[];
extern const char k_ev_OverTemp_BAT[];
extern const char k_ev_OverTemp_HeatSink[];
extern const char k_ev_OverTemp_Env[];
extern const char k_ev_unrecoverHwAcOCP[];
extern const char k_ev_unrecoverBusOVP[];
extern const char k_ev_unrecoverEPSBatOCP[];
extern const char k_ev_unrecoverOCPInstant[];
extern const char k_ev_unrecoverWRITEEEPROM[];
extern const char k_ev_unrecoverREADEEPROM[];
extern const char k_ev_unrecoverRelayFail[];
extern const char k_ev_OverTempDerating[];
extern const char k_ev_OverFreqDerating[];
extern const char k_ev_RemoteDerating[];
extern const char k_ev_RemoteOff[];
extern const char k_ev_BatLowVoltage[];
extern const char k_ev_BatLowVoltageShut[];
extern const char k_ev_CLSRefluxLimitAlarm[];
extern const char k_ev_SwVerNotConsistent[];
extern const char k_ev_CommEEPROMfault[];
extern const char k_ev_RTCFault[];
extern const char k_ev_BatOCD[];
extern const char k_ev_BatSCD[];
extern const char k_ev_BatOV[];
extern const char k_ev_BatUV[];
extern const char k_ev_BatOTD[];
extern const char k_ev_BatOTC[];
extern const char k_ev_BatUTD[];
extern const char k_ev_BatUTC[];

/* NOT 1:1 (likely_Event_ScanAll): 2 bytes differ, same size and same relocations. In
 * `g_activeEventCodes.list[maybe_g_activeEvents.idx] = code;` the original loads `code` (ldr r0,[sp,#0x48])
 * before the list address (ldr r2,=g_activeEventCodes); armcc 5.06u7 loads the address first.
 * Both are independent loads into the same registers before the same strb, so the effect is
 * identical. */
u8 likely_Event_ScanAll(void)
{
int code;
	u8 w;
	u8 b;
	u8 cnt;
	u8 len;
	char buf[40];

#ifndef __CC_ARM
	/* `code` is only set when DSP parameter 0x39 bit 7 is set; otherwise the original passes the
	 * stale stack word [sp,#0x48] to Code_InList. That only sets g_stateFlags+4 bit 3, which no
	 * code reads, so any value has the same effect: a defined one for GCC. */
	code = 0;
#endif
	cnt = 0;
	maybe_g_activeEvents.idx = 0;
	g_stateFlags.b4.b3 = 0;
	MemFill(g_activeEventCodes.list, 0xAA, 50);
	if (B(g_invStatus, 0x46, 7)) {
		if (g_dspParam39 & 0x80) {
			code = 0x62;
			if (!B(g_eventMask16A, 0, 7)) {
				if (!Event_Log(code))
					cnt++;
			}
			g_activeEventCodes.list[maybe_g_activeEvents.idx] = code;
			if (maybe_g_activeEvents.idx < 49)
				maybe_g_activeEvents.idx++;
		}
		if (Code_InList(code))
			g_stateFlags.b4.b3 = 1;
	}
	for (w = 2; w < 10; w++)
		for (b = 0; b < 16; b++) {
			if (!B(g_invStatus, 0x46, 7)) {
if ((g_mbReg0239_HSTemp.alarm[w >> 1] & (1 << b)) && !(g_bmsAlarmMask[w >> 1] & (1 << b))) {
					len = snprintf(buf, 40, "LiBatAlarm_B%d_b%d", w - 2, b);
					if (len > 40)
						len = 40;
					likely_EventCsv_Add(buf, len);
				}
			}
		}
	cnt += Event_Raise(0x1, B(g_invStatus, 2, 0), B(g_dspTripFlags, 0, 0), k_ev_GridOVP);
	cnt += Event_Raise(0x2, B(g_invStatus, 2, 1), B(g_dspTripFlags, 0, 1), k_ev_GridUVP);
	cnt += Event_Raise(0x3, B(g_invStatus, 2, 2), B(g_dspTripFlags, 0, 2), k_ev_GridOFP);
	cnt += Event_Raise(0x4, B(g_invStatus, 2, 3), B(g_dspTripFlags, 0, 3), k_ev_GridUFP);
	cnt += Event_Raise(0x5, B(g_invStatus, 2, 4), B(g_dspTripFlags, 0, 4), k_ev_BatOVP);
	cnt += Event_Raise(0x6, B(g_invStatus, 2, 5), B(g_dspTripFlags, 0, 5), "VOvrtHigh");
	cnt += Event_Raise(0x7, B(g_invStatus, 2, 6), B(g_dspTripFlags, 0, 6), k_ev_VLvrtlow);
	cnt += Event_Raise(0x9, B(g_invStatus, 3, 0), B(g_dspTripFlags, 1, 0), k_ev_HW_LLCBus_OVP);
	cnt += Event_Raise(0xa, B(g_invStatus, 3, 1), B(g_dspTripFlags, 1, 1), k_ev_HW_Boost_OVP);
	cnt += Event_Raise(0xb, B(g_invStatus, 3, 2), B(g_dspTripFlags, 1, 2), k_ev_HwBuckBoostOCP);
	cnt += Event_Raise(0xc, B(g_invStatus, 3, 3), B(g_dspTripFlags, 1, 3), k_ev_HwBatOCP);
	cnt += Event_Raise(0xf, B(g_invStatus, 3, 6), B(g_dspTripFlags, 1, 6), k_ev_HwAcOCP);
	cnt += Event_Raise(0x11, B(g_invStatus, 4, 0), B(g_dspTripFlags, 2, 0), k_ev_HwADFaultIGrid);
	cnt += Event_Raise(0x12, B(g_invStatus, 4, 1), B(g_dspTripFlags, 2, 1), k_ev_HwADFaultDCI);
	cnt += Event_Raise(0x13, B(g_invStatus, 4, 2), B(g_dspTripFlags, 2, 2), k_ev_HwADFaultVGrid);
	cnt += Event_Raise(0x15, B(g_invStatus, 4, 4), B(g_dspTripFlags, 2, 4), k_ev_MChip_Fault);
	cnt += Event_Raise(0x16, B(g_invStatus, 4, 5), B(g_dspTripFlags, 2, 5), k_ev_HwAuxPowerFault);
	cnt += Event_Raise(0x19, B(g_invStatus, 5, 0), B(g_dspTripFlags, 3, 0), k_ev_LLCBusOVP);
	cnt += Event_Raise(0x1a, B(g_invStatus, 5, 1), B(g_dspTripFlags, 3, 1), k_ev_SwBusOVP);
	cnt += Event_Raise(0x1b, B(g_invStatus, 5, 2), B(g_dspTripFlags, 3, 2), k_ev_BatOCP);
	cnt += Event_Raise(0x1c, B(g_invStatus, 5, 3), B(g_dspTripFlags, 3, 3), k_ev_DciOCP);
	cnt += Event_Raise(0x1d, B(g_invStatus, 5, 4), B(g_dspTripFlags, 3, 4), k_ev_SwOCPInstant);
	cnt += Event_Raise(0x1e, B(g_invStatus, 5, 5), B(g_dspTripFlags, 3, 5), k_ev_BuckOCP);
	cnt += Event_Raise(0x1f, B(g_invStatus, 5, 6), B(g_dspTripFlags, 3, 6), k_ev_AcRmsOCP);
	cnt += Event_Raise(0x22, B(g_invStatus, 6, 1), B(g_dspTripFlags, 4, 1), k_ev_Overload);
	cnt += Event_Raise(0x23, B(g_invStatus, 6, 2), B(g_dspTripFlags, 4, 2), g_txtEvents[69]);
	cnt += Event_Raise(0x24, B(g_invStatus, 71, 3), B(g_eventMask16A, 1, 3), k_ev_MeterCommFault);
	cnt += Event_Raise(0x31, B(g_invStatus, 8, 0), B(g_dspTripFlags, 6, 0), k_ev_Inconsistency_VGrid);
	cnt += Event_Raise(0x32, B(g_invStatus, 8, 1), B(g_dspTripFlags, 6, 1), k_ev_Inconsistency_FGrid);
	cnt += Event_Raise(0x33, B(g_invStatus, 8, 2), B(g_dspTripFlags, 6, 2), k_ev_Inconsistency_DCI);
	cnt += Event_Raise(0x34, B(g_invStatus, 70, 6), B(g_eventMask16A, 0, 6), k_ev_LiBat_Com_Err);
	cnt += Event_Raise(0x35, B(g_invStatus, 8, 4), B(g_dspTripFlags, 6, 4), k_ev_SpiCommLose);
	cnt += Event_Raise(0x36, B(g_invStatus, 8, 5), B(g_dspTripFlags, 6, 5), k_ev_SciCommLose);
	cnt += Event_Raise(0x37, B(g_invStatus, 8, 6), B(g_dspTripFlags, 6, 6), k_ev_RecoverRelayFail);
	cnt += Event_Raise(0x39, B(g_invStatus, 9, 0), B(g_dspTripFlags, 7, 0), k_ev_OverTemp_BAT);
	cnt += Event_Raise(0x3a, B(g_invStatus, 9, 1), B(g_dspTripFlags, 7, 1), k_ev_OverTemp_HeatSink);
	cnt += Event_Raise(0x3b, B(g_invStatus, 9, 2), B(g_dspTripFlags, 7, 2), k_ev_OverTemp_Env);
	cnt += Event_Raise(0x41, B(g_invStatus, 10, 0), B(g_dspTripFlags, 8, 0), k_ev_unrecoverHwAcOCP);
	cnt += Event_Raise(0x42, B(g_invStatus, 10, 1), B(g_dspTripFlags, 8, 1), k_ev_unrecoverBusOVP);
	cnt += Event_Raise(0x43, B(g_invStatus, 10, 2), B(g_dspTripFlags, 8, 2), k_ev_unrecoverEPSBatOCP);
	cnt += Event_Raise(0x46, B(g_invStatus, 10, 5), B(g_dspTripFlags, 8, 5), k_ev_unrecoverOCPInstant);
	cnt += Event_Raise(0x4b, B(g_invStatus, 11, 2), B(g_dspTripFlags, 9, 2), k_ev_unrecoverWRITEEEPROM);
	cnt += Event_Raise(0x4c, B(g_invStatus, 11, 3), B(g_dspTripFlags, 9, 3), k_ev_unrecoverREADEEPROM);
	cnt += Event_Raise(0x4d, B(g_invStatus, 11, 4), B(g_dspTripFlags, 9, 4), k_ev_unrecoverRelayFail);
	cnt += Event_Raise(0x51, B(g_invStatus, 66, 0), B(g_eventMask168, 0, 0), k_ev_OverTempDerating);
	cnt += Event_Raise(0x52, B(g_invStatus, 66, 1), B(g_eventMask168, 0, 1), k_ev_OverFreqDerating);
	cnt += Event_Raise(0x53, B(g_invStatus, 66, 2), B(g_eventMask168, 0, 2), k_ev_RemoteDerating);
	cnt += Event_Raise(0x54, B(g_invStatus, 66, 3), B(g_eventMask168, 0, 3), k_ev_RemoteOff);
	cnt += Event_Raise(0x55, B(g_invStatus, 66, 7), B(g_eventMask168, 0, 7), k_ev_BatLowVoltage);
	cnt += Event_Raise(0x56, B(g_invStatus, 67, 0), B(g_eventMask168, 1, 0), k_ev_BatLowVoltageShut);
	cnt += Event_Raise(0x57, B(g_invStatus, 67, 1), B(g_eventMask168, 1, 1), k_ev_CLSRefluxLimitAlarm);
	cnt += Event_Raise(0x5e, B(g_invStatus, 70, 3), B(g_eventMask16A, 0, 3), k_ev_SwVerNotConsistent);
	cnt += Event_Raise(0x5f, B(g_invStatus, 70, 4), B(g_eventMask16A, 0, 4), k_ev_CommEEPROMfault);
	if (g_dspParam39 & 0x80)
		cnt += Event_Raise(0x60, B(g_invStatus, 70, 5), B(g_eventMask16A, 0, 5), k_ev_RTCFault);
	cnt += Event_Raise(0x64, B(g_bms, 42, 0), B(g_bmsAlarmMask, 0, 0), k_ev_BatOCD);
	cnt += Event_Raise(0x65, B(g_bms, 42, 1), B(g_bmsAlarmMask, 0, 1), k_ev_BatSCD);
	cnt += Event_Raise(0x66, B(g_bms, 42, 2), B(g_bmsAlarmMask, 0, 2), k_ev_BatOV);
	cnt += Event_Raise(0x67, B(g_bms, 42, 3), B(g_bmsAlarmMask, 0, 3), k_ev_BatUV);
	cnt += Event_Raise(0x68, B(g_bms, 42, 4), B(g_bmsAlarmMask, 0, 4), k_ev_BatOTD);
	cnt += Event_Raise(0x69, B(g_bms, 42, 5), B(g_bmsAlarmMask, 0, 5), k_ev_BatOTC);
	cnt += Event_Raise(0x6a, B(g_bms, 42, 6), B(g_bmsAlarmMask, 0, 6), k_ev_BatUTD);
	cnt += Event_Raise(0x6b, B(g_bms, 42, 7), B(g_bmsAlarmMask, 0, 7), k_ev_BatUTC);
	cnt += Event_Raise(0x6c, B(g_bms, 43, 0), B(g_bmsAlarmMask, 1, 0), g_txtEvents[215]);
	cnt += Event_Raise(0x6d, B(g_bms, 43, 1), B(g_bmsAlarmMask, 1, 1), g_txtEvents[217]);
	cnt += Event_Raise(0x6e, B(g_bms, 43, 2), B(g_bmsAlarmMask, 1, 2), g_txtEvents[219]);
	cnt += Event_Raise(0x6f, B(g_bms, 43, 3), B(g_bmsAlarmMask, 1, 3), g_txtEvents[221]);
	cnt += Event_Raise(0x70, B(g_bms, 43, 4), B(g_bmsAlarmMask, 1, 4), g_txtEvents[223]);
	cnt += Event_Raise(0x71, B(g_bms, 43, 5), B(g_bmsAlarmMask, 1, 5), g_txtEvents[225]);
	cnt += Event_Raise(0x72, B(g_bms, 43, 6), B(g_bmsAlarmMask, 1, 6), g_txtEvents[227]);
	cnt += Event_Raise(0x73, B(g_bms, 43, 7), B(g_bmsAlarmMask, 1, 7), g_txtEvents[229]);
	cnt += Event_Raise(0x74, B(g_mbInfoRegs, 127, 0), B(g_bmsAlarmMask, 5, 0), g_txtEvents[231]);
	cnt += Event_Raise(0x75, B(g_mbInfoRegs, 127, 2), B(g_bmsAlarmMask, 5, 2), g_txtEvents[233]);
	cnt += Event_Raise(0x76, B(g_mbInfoRegs, 128, 2), B(g_bmsAlarmMask, 6, 2), g_txtEvents[235]);
	cnt += Event_Raise(0x77, B(g_mbInfoRegs, 128, 4), B(g_bmsAlarmMask, 6, 4), g_txtEvents[237]);
	cnt += Event_Raise(0x78, B(g_mbInfoRegs, 131, 2), B(g_bmsAlarmMask, 9, 2), g_txtEvents[239]);
	cnt += Event_Raise(0x79, B(g_mbInfoRegs, 130, 0), B(g_bmsAlarmMask, 8, 0), g_txtEvents[241]);
	cnt += Event_Raise(0x7a, B(g_mbInfoRegs, 130, 6), B(g_bmsAlarmMask, 8, 6), g_txtEvents[243]);
	cnt += Event_Raise(0x7b, B(g_mbInfoRegs, 131, 0), B(g_bmsAlarmMask, 9, 0), g_txtEvents[245]);
if (cnt) return 0; return 1;
}

