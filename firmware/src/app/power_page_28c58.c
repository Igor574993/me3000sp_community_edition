/* 0x28C58 - phase power page draw, then maybe_g_dspCmdMode = 1 */
#include <stdint.h>
#include "me3k_enums.h"

extern uint8_t maybe_g_dspCmdMode;   /* 0x2007C1E0 */
extern void PowerPage_DrawPhases(void);   /* 0x1FE7C */

void maybe_PowerPage_DrawStandby(void)
{
	PowerPage_DrawPhases();
	maybe_g_dspCmdMode = DSPCMD_STANDBY;
}
