/* 0x38D5C - Task10: UART0, the link to the Wi-Fi module (built in, or the stick). Normally it receives Modbus
 * frames. In the factory test mode (DSP parameter 0x39 bit 7) Task09 sends the module "AT+"
 * (Uart0_AtPoll) and this task only watches for an answer: 200 polls without a byte set
 * armFaults.uart0Silent (g_invStatus +0x47 bit 1). See docs/wifi-interface.md */
#include <stdint.h>
#include "me3k/modbus.h"
#include "me3k/system.h"
#include "me3k/inv_status.h"
#include "me3k/dsplink.h"
#include "me3k/os.h"
#include "me3k/ce.h"

/* NOT 1:1 (Task10_Uart0): 3 bytes: the linkAct = 0 bit clear is bic r0 / ldr r1 / strb r0,[r1] instead of bic r1 / ldr r0 / strb r1,[r0] (registers swapped, same value stored to the same byte; the next instruction branches to the loop head, which overwrites r0 and r1 first) */
void Task10_Uart0(void *pdata)
{
	uint8_t err;
	uint8_t c;
	uint8_t n;
	uint16_t tmo;

	Uart0_Setup();
	g_semTask10 = OSSemCreate(1);
	tmo = 0;
	g_uart0RxTimeout = g_uart0RxState = 0;
	while (1) {
		OSSemPend(g_semTask10, tmo, &err);
		OSSemSet(g_semTask10, 0, &err);
		g_taskAlive[TASKALIVE_WIFI]++;
		if (!(g_dspParam39.b[0] & DSPPARAM39_TEST_MODE)) {
			g_uart0SilentPolls = 0;
			/* CE_MODIFIED: a read of Community Extras -> Wi-Fi Module has UART0 for its AT commands;
			 * with the Wi-Fi Link cut, what comes in is thrown away unanswered (gcc/port/ce_menu.c) */
			if (!CE_Wifi_Task10())
				Uart0_RxFrame();
		} else {
			n = Uart0_GetByte(&c);
			if (n == 0) {
				g_uart0SilentPolls = 0;
				g_invStatus.armFaults.uart0Silent = 0;
			} else {
				g_uart0SilentPolls++;
				if (g_uart0SilentPolls > 200) {
					g_uart0SilentPolls = 0;
					g_invStatus.armFaults.uart0Silent = 1;
				}
			}
		}
	}
}

