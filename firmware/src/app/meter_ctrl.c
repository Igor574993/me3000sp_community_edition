/* Meter control apply. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"

enum { E_OFF = 0, E_ON = 1 };
typedef enum { B_FALSE = 0, B_TRUE } Bool_e;

/* 0x2C630 - Meter Control OK: 0x55 = on, 0xAA = off */
/* NOT 1:1 (MeterCtrl_Apply): 3 bytes: the g_invStatus +0x47 bit-3 clear uses bic r0 / ldr r1 / strb r0,[r1] instead of bic r1 / ldr r0 / strb r1,[r0]; the next two instructions overwrite r0 and r1 */
void MeterCtrl_Apply(void)
{
	/* CE_MODIFIED: first of all, because the save below lets Task13 run and poll the meter. The original set the
	 * protocol only at a start with Meter Control on or when a meter answered: one that did not was polled
	 * through a null pointer (a crash and a restart) */
	if (g_numEdit.value)
		Meter_SetProtocol();
	g_meterCtrl = g_numEdit.value ? SETTING_ON : SETTING_OFF;
	AntiReflux_SaveAll();
	Msg_SetOk();
	if (g_meterCtrl == SETTING_OFF)
	{
		g_invStatus.armFaults.meterLost = 0;
		g_meterPowerW = 0;
		g_meterScale.ratio = 1;
		g_stateFlags.meterTmo = METER_REPLY_TMO;
		g_meterType = METERTYPE_NONE;
	}
	else
		Uart3_SetupDefault();
	g_unk_2007c17c = 0;
	g_menu[0].ok = g_menu[0].back = Menu_Back;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
}