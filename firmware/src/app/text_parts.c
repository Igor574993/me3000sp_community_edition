/* Small helpers around 0x21000..0x23F48: text pieces for the info screens / logs, product SN
 * copy, the EINT2 interrupt and its setup, clearing the Modbus info registers. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/settings.h"
#include "me3k/ui.h"

#define u8  uint8_t
#define u16 uint16_t

typedef struct os_event OS_EVENT;
extern void OSIntEnter(void);
extern void OSIntExit(void);
extern u8 OSSemPost(OS_EVENT *pevent);
extern OS_EVENT *g_semTask08;
extern char *strcat(char *dst, const char *src);

extern u8 g_modbusAddr;
extern u8 g_productSN[];
extern u8 g_logicIf;
extern u8 g_storageMode;
extern u8 g_language;
extern const char *g_txtEnabled[][10];   /* 0x2007E010 "Enabled" / "Disabled" */
extern const char *g_txtWorkMode[][10];

/* 0x21000 - Modbus address as two decimal digits */
void ModbusAddr_ToText(u8 *buf)
{
	buf[0] = g_modbusAddr / 10 + '0';
	buf[1] = g_modbusAddr % 10 + '0';
}

/* 0x213E4 - the 14-character product serial number */
void ProductSN_Copy(u8 *dst)
{
	u8 i;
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
	strcat(s, g_txtWorkMode[g_storageMode][g_language]);
}
