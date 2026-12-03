/* Meter control apply. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
enum { E_OFF = 0, E_ON = 1 };
typedef enum { B_FALSE = 0, B_TRUE } Bool_e;

extern u8 g_meterCtrl;
extern struct { u8 b[0x46]; u8 b46; struct { u8 f0 : 3; u8 meterOff : 1; u8 f4 : 4; } b47; } g_invStatus;   /* 0x100014D6 */
extern u16 g_meterPowerW;   /* 0x2007C17A */
extern u8 g_unk_2007c17c, g_meterType;   /* 0x2007C17D */
extern struct { u8 b[0xC]; u16 f0c; } g_meterScale;   /* 0x100016AC */
extern struct { u8 b[0x1A]; u16 meterTmo; } g_stateFlags;   /* 0x100014B0 */
extern void AntiReflux_SaveAll(void), Msg_SetOk(void), Uart3_SetupDefault(void);

/* 0x2C630 - Meter Control OK: 0x55 = on, 0xAA = off */
/* NOT 1:1 (MeterCtrl_Apply): 3 bytes: the g_invStatus +0x47 bit-3 clear uses bic r0 / ldr r1 / strb r0,[r1] instead of bic r1 / ldr r0 / strb r1,[r0]; the next two instructions overwrite r0 and r1 */
void MeterCtrl_Apply(void)
{
	g_meterCtrl = g_numEdit.value ? SETTING_ON : SETTING_OFF;
	AntiReflux_SaveAll();
	Msg_SetOk();
	if (g_meterCtrl == SETTING_OFF)
	{
		g_invStatus.b47.meterOff = 0;
		g_meterPowerW = 0;
		g_meterScale.f0c = 1;
		g_stateFlags.meterTmo = 5;
		g_meterType = 0;
	}
	else
		Uart3_SetupDefault();
	g_unk_2007c17c = 0;
	g_menu[0].ok = g_menu[0].back = Menu_Back;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
}