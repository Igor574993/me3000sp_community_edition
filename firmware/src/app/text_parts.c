/* Small helpers around 0x21000..0x23F48: text pieces for the info screens / logs, product SN
 * copy, the EINT2 interrupt and its setup, clearing the Modbus info registers. */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/os.h"
#include "me3k/ce.h"

/* 0x21000 - Modbus address as two decimal digits */
void ModbusAddr_ToText(uint8_t *buf)
{
	buf[0] = g_modbusAddr / 10 + '0';
	buf[1] = g_modbusAddr % 10 + '0';
}

/* 0x213E4 - the 14-character product serial number */
void ProductSN_Copy(uint8_t *dst)
{
	uint8_t i;
	for (i = 0; i < 14; i++)
		dst[i] = g_productSN[i];
}

/* 0x21EA0 - "Enabled" / "Disabled" for the logic interface */
void LogicIf_AppendText(char *s)
{
	if (g_logicIf == SETTING_ON)
		strcat(s, g_txtEnabled[0][g_language]);
	else
		strcat(s, g_txtEnabled[1][g_language]);
}

/* 0x21F0C - name of the current work (storage) mode */
void WorkMode_AppendText(char *s)
{
	strcat(s, CE_WorkModeName(g_storageMode));   /* CE_MODIFIED: Sofar's table has 5 modes (original: g_txtWorkMode[g_storageMode][g_language]) */
}
