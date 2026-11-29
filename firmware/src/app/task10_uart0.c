/* 0x38D5C - Task10: UART0 (the second Modbus port / PC link); in the default mode receive
 * frames, otherwise count incoming bytes as link activity (g_invStatus +0x47 bit 1 after
 * 200 polls) */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

typedef struct os_event OS_EVENT;
extern OS_EVENT *OSSemCreate(u16 cnt);
extern void OSSemPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern void OSSemSet(OS_EVENT *pevent, u16 cnt, u8 *err);
extern OS_EVENT *g_semTask10;
extern void Uart0_Setup(void), Uart0_RxFrame(void);
extern u8 Uart0_GetByte(u8 *p);
extern struct { u16 w[8]; } g_taskAlive;
extern u8 g_dspParam39, g_uart0RxTimeout, g_uart0RxState, g_uart0IdleCnt;   /* 0x2007C1FF 0x2007C1FD 0x2007C1FE 0x2007C18C */
extern struct { u8 b[0x47]; struct { u8 f0 : 1; u8 linkAct : 1; u8 f2 : 6; } b47; } g_invStatus;   /* 0x100014D6 */

/* NOT 1:1 (Task10_Uart0): 3 bytes: the linkAct = 0 bit clear is bic r0 / ldr r1 / strb r0,[r1] instead of bic r1 / ldr r0 / strb r1,[r0] (registers swapped, same value stored to the same byte; the next instruction branches to the loop head, which overwrites r0 and r1 first) */
void Task10_Uart0(void *pdata)
{
	u8 err;
	u8 c;
	u8 n;
	u16 tmo;

	Uart0_Setup();
	g_semTask10 = OSSemCreate(1);
	tmo = 0;
	g_uart0RxTimeout = g_uart0RxState = 0;
	while (1) {
		OSSemPend(g_semTask10, tmo, &err);
		OSSemSet(g_semTask10, 0, &err);
		g_taskAlive.w[5]++;
		if (!(g_dspParam39 & 0x80)) {
			g_uart0IdleCnt = 0;
			Uart0_RxFrame();
		} else {
			n = Uart0_GetByte(&c);
			if (n == 0) {
				g_uart0IdleCnt = 0;
				g_invStatus.b47.linkAct = 0;
			} else {
				g_uart0IdleCnt++;
				if (g_uart0IdleCnt > 200) {
					g_uart0IdleCnt = 0;
					g_invStatus.b47.linkAct = 1;
				}
			}
		}
	}
}

