/* 0x28C58 - phase power page draw, then g_dspCmdMode = 1 */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ui.h"
#include "me3k/dsplink.h"


void maybe_PowerPage_DrawStandby(void)
{
	PowerPage_DrawPhases();
	g_dspCmdMode = DSPCMD_STANDBY;
}
