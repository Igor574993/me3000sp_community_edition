/* Internal link (DSP) request wrappers, 0x236FC..0x243D3: wait until the link is free (flag
 * g_sysFlags.b0.busy, guarded by g_mtxInternalLink, up to 3 retries of 10 ticks), then run the
 * request up to 3 times until it succeeds (0) or the request has ended (g_sysFlags.b1.reqDone).
 * Request results: 0 ok, 0xFF fatal, else retry. Returns 0 ok, 1 failed. */
#include <stdint.h>
#include "me3k/dsplink.h"
#include "me3k/as_built.h"
#include "me3k/sys_flags.h"
#include "me3k/os.h"
ME3K_AS_BUILT(uint8_t, ILink_SendFrame2_len16, ILink_SendFrame2, (uint8_t sub, uint8_t *data, uint16_t len));   /* defined with a uint8_t len; see me3k/as_built.h */
ME3K_AS_BUILT(uint8_t, InternalLink_SendFrame_len16, InternalLink_SendFrame, (uint8_t sub, uint8_t *data, uint16_t len));   /* defined with a uint8_t len; see me3k/as_built.h */

#define LINK_LOCKED_D(name, params, call, dly) \
uint8_t name params \
{ \
	uint8_t err; \
	uint8_t r; \
	uint8_t retry; \
	OSMutexPend(g_mtxInternalLink, 0, &err); \
	retry = 0; \
	while ((g_sysFlags.b0.byte & SYSF_B0_BUSY) != 0) \
	{ \
		OSMutexPost(g_mtxInternalLink); \
		OSTimeDly(dly); \
		retry++; \
		if (retry > 3) \
			return 1; \
		OSMutexPend(g_mtxInternalLink, 0, &err); \
	} \
	SYSF_B0_SET(SYSF_B0_BUSY, 1);   /* CE_MODIFIED: locked */ \
	OSMutexPost(g_mtxInternalLink); \
	r = 0; \
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 0);   /* CE_MODIFIED: locked */ \
	while (r < 3 && g_sysFlags.b1.reqDone == 0) \
	{ \
		r = call; \
		if (r == 0xFF || (g_sysFlags.b1.reqDone && r)) \
		{ \
			SYSF_B0_SET(SYSF_B0_BUSY, 0);   /* CE_MODIFIED: locked */ \
			return 1; \
		} \
	} \
	SYSF_B0_SET(SYSF_B0_BUSY, 0);   /* CE_MODIFIED: locked */ \
	return 0; \
}

#define LINK_LOCKED(name, params, call) LINK_LOCKED_D(name, params, call, 10)

/* 0x23A88 */
LINK_LOCKED(ILink_SetReactiveModeLocked, (uint8_t *x), ILink_SetReactiveMode(x))

/* 0x236FC */
LINK_LOCKED(ILink_SetPowerLimitPctLocked, (uint8_t *x), ILink_SetPowerLimitPct(x))
/* 0x237B8 */
LINK_LOCKED(ILink_ClearEnergyLocked, (void), ILink_ClearEnergy())
/* 0x23B44 */
LINK_LOCKED(likely_ILink_SetPowerFactorLocked, (uint8_t *x), likely_ILink_SetPowerFactor(x))
/* 0x23C00 */
LINK_LOCKED(ILink_SetReactivePowerLocked, (uint8_t *x), ILink_SetReactivePower(x))
/* 0x23CBC - read DSP parameter block id into buf */
LINK_LOCKED_D(DspParam_Read, (uint8_t id, uint8_t *buf), ILink_ReadParam(id, buf), 15)
/* 0x23E48 - read DSP parameter 0x3A */
LINK_LOCKED_D(ILink_ReadParam3ALocked, (uint8_t *buf), ILink_ReadParam(0x3A, buf), 15)
/* 0x23F50 */
LINK_LOCKED_D(ILink_SetRemoteSwitchLocked, (uint8_t *x), ILink_SetRemoteSwitch(x), 15)
/* 0x2400C */
LINK_LOCKED(ILink_CountryDefaultsLocked, (void), ILink_CountryDefaults())
/* 0x240C4 - write DSP parameter block id from buf */
LINK_LOCKED_D(DspParam_Write, (uint8_t id, uint8_t *buf), ILink_WriteParam(id, buf), 15)
/* 0x24184 - write DSP parameter 0x3A */
LINK_LOCKED_D(ILink_WriteParam3ALocked, (uint8_t *buf), ILink_WriteParam(0x3A, buf), 15)
/* 0x24244 */
LINK_LOCKED_D(ILink_SendFrameLocked, (uint8_t a, uint8_t *b, uint16_t n), ILink_SendFrame2_len16(a, b, n), 15)
/* 0x2430C */
LINK_LOCKED_D(InternalLink_SendLocked, (uint8_t cmd, uint8_t *data, uint16_t len), InternalLink_SendFrame_len16(cmd, data, len), 15)