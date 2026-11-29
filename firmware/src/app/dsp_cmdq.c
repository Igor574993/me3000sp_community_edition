/* 0x36750 - run the queued DSP commands (g_dspCmdQueue: 20 entries {cmd, value}, count at
 * +0x50, taken from the top): 0x1200 work mode, 0x1600 on/off, 0x1601 value * 10 / 3. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u16 cmd; u16 val; } DspCmd_t;
extern struct { DspCmd_t e[20]; u8 count; } g_dspCmdQueue;
extern void WorkMode_Set(u8 mode);
extern u8 ILink_Req84Locked(u8 *d), ILink_Req83Locked(u8 *d);   /* 0x23A88 0x23C00 */

#define QUEUE_POP(q, x) \
	do { \
		if ((q).count) \
			(q).count--; \
		(x) = (q).e[(q).count]; \
	} while (0)

void DspCmdQueue_Run(void)
{
	DspCmd_t e;
	u8 b[4];
	while (g_dspCmdQueue.count != 0) {
		QUEUE_POP(g_dspCmdQueue, e);
		switch (e.cmd) {
		case 0x1200:
			WorkMode_Set(e.val);
			break;
		case 0x1600:
			*(u32 *)b = 0;
			b[1] = e.val ? 3 : 0;
			ILink_Req84Locked(b);
			break;
		case 0x1601: {
			int16_t v = e.val;
			int x;
			*(u32 *)b = 0;
			x = v * 10 / 3;
			b[0] = x >> 8;
			b[1] = x;
			ILink_Req83Locked(b);
		}
		default:
			break;
		}
	}
}
