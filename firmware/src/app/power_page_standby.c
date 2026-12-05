/* 0x28C58 - the refresh of the CT Direction screen: draws the phase powers and commands standby */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ui.h"
#include "me3k/dsplink.h"


void CtDirPage_Refresh(void)
{
	PowerPage_DrawPhases();
	g_dspCmdMode = DSPCMD_STANDBY;
}
