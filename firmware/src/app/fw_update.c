/* Firmware update by XMODEM on UART0 (FwUpdate_Xmodem). */
#include <stdint.h>
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/state_flags.h"
#include "me3k/hw.h"

/* 0x59264 - firmware update by XMODEM on UART0: mode 1 = ARM (mark EEPROM, jump to the
 * bootloader), 2 / 3 = DSP 'M' / 'S' (start the DSP updater, then receive the file) */
/* NO BIN MATCH, SAME EFFECT (FwUpdate_Xmodem): bic-r1 bit-clear shape of g_stateFlags (3 instructions) */
int FwUpdate_Xmodem(void)
{
	int r;
	if (g_fwUpdateReq.mode == 1) {
		CE_BatteryIdleBeforeReset(0, 0);   /* CE_MODIFIED: 0 A before the boot loader takes over */
		CE_UpdMark_New(0xA5);              /* CE_MODIFIED: the 45 s of an earlier update must not end this one */
		g_armUpdateFlag = 0xA5;
		Eeprom_Write(&g_armUpdateFlag, 0x2000, 1);
		Eeprom_Write(&g_armUpdateFlag, 0x6000, 1);
		SF_SET(b5, serviceHold, 0);   /* CE_MODIFIED: SF_SET */
		SoftDelay(1000);
		CE_RESTART_NOTE(CE_RR_SERIAL);   /* CE_MODIFIED: "Last restart" (me3k/ce.h) */
		JumpToImage2(0);
	} else if (g_fwUpdateReq.mode == 2) {
		if (Dsp_Update(0x4D) != 0) {
			Xm_OutByte(0x43);
			Xm_OutByte(0x43);
			Xm_OutByte(0x43);
			SoftDelay(500);
			Xm_OutByte(0x18);
			Xm_OutByte(0x18);
			Xm_OutByte(0x18);
			return -1;
		}
	} else if (g_fwUpdateReq.mode == 3) {
		if (Dsp_Update(0x53)) {
			Xm_OutByte(0x43);
			Xm_OutByte(0x43);
			Xm_OutByte(0x43);
			SoftDelay(500);
			Xm_OutByte(0x18);
			Xm_OutByte(0x18);
			Xm_OutByte(0x18);
			return -1;
		}
	}
	CE_WdtTimeOut(60000000);   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtTimeOut); original: WDT_UpdateTimeOut(60000000) */
	DspUpg_SendHex(&g_fwUpdatePending + 1, 0, 2);
	Xm_OutByte(0x43);
	Xm_OutByte(0x43);
	Xm_OutByte(0x43);
	r = xmodemReceive(&g_fwUpdatePending + 1, 5);
	if (r < 0)
		return r;
	DspUpg_SendHex(&g_fwUpdatePending + 1, 0, 1);
	CE_WdtTimeOut(5000000);    /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtTimeOut); original: WDT_UpdateTimeOut(5000000) */
	return 0;
}
