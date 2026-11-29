/* Internal link (DSP) request wrappers, 0x236FC..0x243D3: wait until the link is free (flag
 * g_sysFlags.b0 bit 0, guarded by g_mtxInternalLink, up to 3 retries of 10 ticks), then run the
 * request up to 3 times until it succeeds (0) or the abort flag (b1 bit 5) is set.
 * Request results: 0 ok, 0xFF fatal, else retry. Returns 0 ok, 1 failed. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

typedef struct os_event OS_EVENT;
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern void OSTimeDly(u16 ticks);
extern OS_EVENT *g_mtxInternalLink;

typedef struct {
	union {
		u8 byte;
		struct { u8 busy : 1; u8 f1 : 7; } bit;
	} b0;
	struct { u8 f0 : 5; u8 abort : 1; u8 f6 : 2; } b1;
} LinkFlags_t;
extern LinkFlags_t g_sysFlags;

#define LINK_LOCKED_D(name, params, call, dly) \
u8 name params \
{ \
	u8 err; \
	u8 r; \
	u8 retry; \
	OSMutexPend(g_mtxInternalLink, 0, &err); \
	retry = 0; \
	while ((g_sysFlags.b0.byte & 1) != 0) \
	{ \
		OSMutexPost(g_mtxInternalLink); \
		OSTimeDly(dly); \
		retry++; \
		if (retry > 3) \
			return 1; \
		OSMutexPend(g_mtxInternalLink, 0, &err); \
	} \
	g_sysFlags.b0.bit.busy = 1; \
	OSMutexPost(g_mtxInternalLink); \
	r = 0; \
	g_sysFlags.b1.abort = 0; \
	while (r < 3 && g_sysFlags.b1.abort == 0) \
	{ \
		r = call; \
		if (r == 0xFF || (g_sysFlags.b1.abort && r)) \
		{ \
			g_sysFlags.b0.bit.busy = 0; \
			return 1; \
		} \
	} \
	g_sysFlags.b0.bit.busy = 0; \
	return 0; \
}

#define LINK_LOCKED(name, params, call) LINK_LOCKED_D(name, params, call, 10)

extern u8 ILink_Req84(u8 *x);

/* 0x23A88 */
LINK_LOCKED(ILink_Req84Locked, (u8 *x), ILink_Req84(x))

extern u8 ILink_Req82(u8 *x), ILink_Req83(u8 *x), ILink_Req80(u8 *x), ILink_Req81(u8 *x);
extern u8 ILink_Req40(void), ILink_Req50(void);
extern u8 ILink_ReadParam(u8 id, u8 *buf), ILink_WriteParam(u8 id, u8 *buf);
extern u8 ILink_SendFrame2(u8 a, u8 *b, u16 n);   /* 0x5055C */
extern u8 InternalLink_SendFrame(u8 cmd, u8 *data, u16 len);

/* 0x236FC */
LINK_LOCKED(ILink_Req81Locked, (u8 *x), ILink_Req81(x))
/* 0x237B8 */
LINK_LOCKED(ILink_Req50Locked, (void), ILink_Req50())
/* 0x23B44 */
LINK_LOCKED(ILink_Req82Locked, (u8 *x), ILink_Req82(x))
/* 0x23C00 */
LINK_LOCKED(ILink_Req83Locked, (u8 *x), ILink_Req83(x))
/* 0x23CBC - read DSP parameter block id into buf */
LINK_LOCKED_D(DspParam_Read, (u8 id, u8 *buf), ILink_ReadParam(id, buf), 15)
/* 0x23E48 - read DSP parameter 0x3A */
LINK_LOCKED_D(ILink_ReadParam3ALocked, (u8 *buf), ILink_ReadParam(0x3A, buf), 15)
/* 0x23F50 */
LINK_LOCKED_D(ILink_Req80Locked, (u8 *x), ILink_Req80(x), 15)
/* 0x2400C */
LINK_LOCKED(ILink_Req40Locked, (void), ILink_Req40())
/* 0x240C4 - write DSP parameter block id from buf */
LINK_LOCKED_D(DspParam_Write, (u8 id, u8 *buf), ILink_WriteParam(id, buf), 15)
/* 0x24184 - write DSP parameter 0x3A */
LINK_LOCKED_D(ILink_WriteParam3ALocked, (u8 *buf), ILink_WriteParam(0x3A, buf), 15)
/* 0x24244 */
LINK_LOCKED_D(ILink_SendFrameLocked, (u8 a, u8 *b, u16 n), ILink_SendFrame2(a, b, n), 15)
/* 0x2430C */
LINK_LOCKED_D(InternalLink_SendLocked, (u8 cmd, u8 *data, u16 len), InternalLink_SendFrame(cmd, data, len), 15)