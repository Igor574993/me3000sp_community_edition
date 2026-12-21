/* 0x59040 - XMODEM-1K receive over UART0 (Georges Menie's xmodemReceive, adapted): only STX
 * 1 KiB packets are accepted and each one goes straight to DspUpg_SendHex instead of a buffer.
 * 0 = end of transfer, -1 cancelled / SOH, -2 sync error, -3 too many retries / DSP error,
 * -4 ETX. */
#ifndef ME3K_SPIN
#define ME3K_SPIN()   /* empty delay loop body (armcc -O0 keeps the loop; gcc\compat.h makes it a barrier) */
#endif
#include <stdint.h>
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/hw.h"

#define SOH 0x01
#define STX 0x02
#define ETX 0x03
#define EOT 0x04
#define ACK 0x06
#define NAK 0x15
#define CAN 0x18
#define DLY_1S 1000
#define MAXRETRANS 10

int xmodemReceive(uint8_t *buf, int n)   /* buf, n: unused, the packets go to DspUpg_SendHex (the caller passes them) */
{
	uint8_t c;
	uint8_t *p;
	int bufsz;
	int crc = 0;
	uint8_t trychar = 'C';
	uint8_t packetno = 1;
	uint32_t i;
	uint8_t retry;
	uint8_t retrans = MAXRETRANS;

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
					CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
					for (i = 0; i < 60000; i++)
						ME3K_SPIN();
					return -4;
				case EOT:
					Xm_FlushInput();
					Xm_OutByte(ACK);
					CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
					for (i = 0; i < 60000; i++)
						ME3K_SPIN();
					return 0;
				case CAN:
					if (Xm_InByte(DLY_1S, &c) == 1 && c == CAN) {
						Xm_FlushInput();
						Xm_OutByte(ACK);
						CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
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
		CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
		for (i = 0; i < bufsz + (crc ? 1 : 0) + 3; ++i) {
			if (!Xm_InByte(DLY_1S, &c))
				goto reject;
			*p++ = c;
		}
		if (g_xmodemBuf[1] == (uint8_t)(~g_xmodemBuf[2]) &&
		    (g_xmodemBuf[1] == packetno || g_xmodemBuf[1] == (uint8_t)packetno - 1) &&
		    FrameCheck(crc, &g_xmodemBuf[3], bufsz)) {
			if (g_xmodemBuf[1] == packetno) {
				if (bufsz) {
					if (DspUpg_SendHex(&g_xmodemBuf[3], bufsz, DSPUPG_MODE_DATA)) {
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
