/* 0x4F1D8 - DSP firmware update: receive one answer frame on UART1 (':' n ... sum),
 * 1 = acknowledged (status byte 0), 0 = refused or timeout */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern u8 Uart1_GetByte(u8 *c);
extern u8 ByteSum_Neg(u8 *p, u8 n);
extern u8 g_dspUpgRx[];

u8 DspUpg_RxAnswer(void)
{
	u16 n = 0;
	u8 c;
	u8 r;
	u32 cnt = 0;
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
