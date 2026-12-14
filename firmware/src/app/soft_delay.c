/* 0x1D0B8 - n times Delay1ms (1000 inner delay loops each) */
#include <stdint.h>
#include "me3k/util.h"


void SoftDelay(uint16_t n)
{
	while (n--)
		Delay1ms();
}
