/* 0x4F1D8 - DSP firmware update: receive one answer frame on UART1 (':' n ... sum),
 * 1 = acknowledged (status byte 0), 0 = refused or timeout */
#include <stdint.h>
#include "me3k/dsplink.h"
#include "me3k/util.h"

uint8_t DspUpg_RxAnswer(void)
{
	uint16_t n = 0;
	uint8_t c;
	uint8_t r;
	uint32_t cnt = 0;
	while (1) {
		r = Uart1_GetByte(&c);
		cnt++;
		if (cnt >= 0x500000)
			return 0;
		if (r == 0) {
			switch (n) {
			case 0:
				if (c == ':') {
					g_dspUpgRx[n] = c;
					n++;
				}
				break;
			case 1:
				if (c <= 2) {
					g_dspUpgRx[n] = c;
					n++;
				} else {
					n = 0;
				}
				break;
			case 2:
				g_dspUpgRx[n] = c;
				n++;
				break;
			default:
				g_dspUpgRx[n] = c;
				if (ByteSum_Neg(g_dspUpgRx, 3) == g_dspUpgRx[3]) {
					if (g_dspUpgRx[2] == 0)
						return 1;
					else
						return 0;
				}
				n = 0;
				break;
			}
		}
	}
}
