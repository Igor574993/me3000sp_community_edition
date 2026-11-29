/* 0x59040 - XMODEM-1K receive over UART0 (Georges Menie's xmodemReceive, adapted): only STX
 * 1 KiB packets are accepted and each one goes straight to DspUpg_SendHex instead of a buffer.
 * 0 = end of transfer, -1 cancelled / SOH, -2 sync error, -3 too many retries / DSP error,
 * -4 ETX. */
#ifndef ME3K_SPIN
#define ME3K_SPIN()   /* empty delay loop body (armcc -O0 keeps the loop; gcc\compat.h makes it a barrier) */
#endif
#include <stdint.h>

#define u8  uint8_t
#define u32 uint32_t

#define SOH 0x01
#define STX 0x02
#define ETX 0x03
#define EOT 0x04
#define ACK 0x06
#define NAK 0x15
#define CAN 0x18
#define DLY_1S 1000
#define MAXRETRANS 10

extern u8 Xm_InByte(u32 n, u8 *p);
extern void Xm_FlushInput(void);
extern void Xm_OutByte(u8 c);
extern int FrameCheck(int crc, const u8 *buf, int sz);
extern u8 DspUpg_SendHex(const u8 *data, u32 len, u8 mode);
extern void WDT_Feed(void);
extern u8 g_xmodemBuf[1030];

int xmodemReceive(void)
{
	u8 c;
	u8 *p;
	int bufsz;
	int crc = 0;
	u8 trychar = 'C';
	u8 packetno = 1;
	u32 i;
	u8 retry;
	u8 retrans = MAXRETRANS;

	for (;;) {
		for (retry = 0; retry < 10; ++retry) {
			if (Xm_InByte(60000, &c) == 1) {
				switch (c) {
				case SOH:
					Xm_FlushInput();
					Xm_OutByte(ACK);
					for (i = 0; i < 60000; i++)
						ME3K_SPIN();
					return -1;
				case STX:
					bufsz = 1024;
					goto start_recv;
				case ETX:
					Xm_FlushInput();
					Xm_OutByte(ACK);
					WDT_Feed();
					for (i = 0; i < 60000; i++)
						ME3K_SPIN();
					return -4;
				case EOT:
					Xm_FlushInput();
					Xm_OutByte(ACK);
					WDT_Feed();
					for (i = 0; i < 60000; i++)
						ME3K_SPIN();
					return 0;
				case CAN:
					if (Xm_InByte(DLY_1S, &c) == 1 && c == CAN) {
						Xm_FlushInput();
						Xm_OutByte(ACK);
						WDT_Feed();
						for (i = 0; i < 60000; i++)
							ME3K_SPIN();
						return -1;
					}
					break;
				default:
					break;
				}
			}
			if (trychar)
				Xm_OutByte(trychar);
		}
		if (trychar == 'C') {
			trychar = NAK;
			continue;
		}
		Xm_FlushInput();
		Xm_OutByte(CAN);
		Xm_OutByte(CAN);
		Xm_OutByte(CAN);
		return -2;

	start_recv:
		if (trychar == 'C')
			crc = 1;
		trychar = 0;
		p = g_xmodemBuf;
		*p++ = c;
		WDT_Feed();
		for (i = 0; i < bufsz + (crc ? 1 : 0) + 3; ++i) {
			if (!Xm_InByte(DLY_1S, &c))
				goto reject;
			*p++ = c;
		}
		if (g_xmodemBuf[1] == (u8)(~g_xmodemBuf[2]) &&
		    (g_xmodemBuf[1] == packetno || g_xmodemBuf[1] == (u8)packetno - 1) &&
		    FrameCheck(crc, &g_xmodemBuf[3], bufsz)) {
			if (g_xmodemBuf[1] == packetno) {
				if (bufsz) {
					if (DspUpg_SendHex(&g_xmodemBuf[3], bufsz, 0)) {
						Xm_FlushInput();
						Xm_OutByte(CAN);
						Xm_OutByte(CAN);
						Xm_OutByte(CAN);
						return -3;
					}
				}
				++packetno;
				retrans = MAXRETRANS + 1;
			}
			if (--retrans == 0) {
				Xm_FlushInput();
				Xm_OutByte(CAN);
				Xm_OutByte(CAN);
				Xm_OutByte(CAN);
				return -3;
			}
			Xm_OutByte(ACK);
			continue;
		}
	reject:
		Xm_FlushInput();
		Xm_OutByte(NAK);
	}
}
