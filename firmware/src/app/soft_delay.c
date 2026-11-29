/* 0x1D0B8 - n times Delay1ms (1000 inner delay loops each) */
#include <stdint.h>

extern void Delay1ms(void);   /* 0x53C26 */

void SoftDelay(uint16_t n)
{
	while (n--)
		Delay1ms();
}
