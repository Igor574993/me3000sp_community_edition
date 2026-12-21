/* Firmware update by XMODEM on UART0 (FwUpdate_Xmodem). */
#include <stdint.h>
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/state_flags.h"
#include "me3k/hw.h"

#define XM_CAN 0x18   /* XMODEM: cancel (CAN in xmodem.c); 'C' = the receiver asks for CRC packets */

/* 0x59264 - firmware update by XMODEM on UART0: mode 1 = ARM (mark EEPROM, jump to the
 * bootloader), 2 / 3 = DSP 'M' / 'S' (start the DSP updater, then receive the file) */
/* NO BIN MATCH, SAME EFFECT (FwUpdate_Xmodem): bic-r1 bit-clear shape of g_stateFlags (3 instructions) */
int FwUpdate_Xmodem(void)
{
	int r;
	if (g_fwUpdateReq.mode == FWUPD_ARM) {
		CE_BatteryIdleBeforeReset(0, 0);   /* CE_MODIFIED: 0 A before the boot loader takes over */
		CE_UpdMark_New(ARMUPD_SERIAL);              /* CE_MODIFIED: the 45 s of an earlier update must not end this one */
		g_armUpdateFlag = ARMUPD_SERIAL;
		Eeprom_Write(&g_armUpdateFlag, EE_ARM_UPDATE, 1);
		Eeprom_Write(&g_armUpdateFlag, EE_ARM_UPDATE + EE_MIRROR, 1);
		SF_SET(b5, serviceHold, 0);   /* CE_MODIFIED: SF_SET */
		SoftDelay(1000);
		CE_RESTART_NOTE(CE_RR_SERIAL);   /* CE_MODIFIED: "Last restart" (me3k/ce.h) */
		JumpToImage2(0);
	} else if (g_fwUpdateReq.mode == FWUPD_DSP_M) {
		if (Dsp_Update('M') != 0) {
			Xm_OutByte('C');
			Xm_OutByte('C');
			Xm_OutByte('C');
			SoftDelay(500);
			Xm_OutByte(XM_CAN);
			Xm_OutByte(XM_CAN);
			Xm_OutByte(XM_CAN);
			return -1;
		}
	} else if (g_fwUpdateReq.mode == FWUPD_DSP_S) {
		if (Dsp_Update('S')) {
			Xm_OutByte('C');
			Xm_OutByte('C');
			Xm_OutByte('C');
			SoftDelay(500);
			Xm_OutByte(XM_CAN);
			Xm_OutByte(XM_CAN);
			Xm_OutByte(XM_CAN);
			return -1;
		}
	}
	CE_WdtTimeOut(60000000);   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtTimeOut); original: WDT_UpdateTimeOut(60000000) */
	DspUpg_SendHex(&g_fwUpdatePending + 1, 0, DSPUPG_MODE_START);
	Xm_OutByte('C');
	Xm_OutByte('C');
	Xm_OutByte('C');
	r = xmodemReceive(&g_fwUpdatePending + 1, 5);
	if (r < 0)
		return r;
	DspUpg_SendHex(&g_fwUpdatePending + 1, 0, DSPUPG_MODE_FINISH);
	CE_WdtTimeOut(5000000);    /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtTimeOut); original: WDT_UpdateTimeOut(5000000) */
	return 0;
}
