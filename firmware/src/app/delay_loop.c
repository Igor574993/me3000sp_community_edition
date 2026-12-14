/* Busy-wait delays: DelayLoop and the three fixed delays of the bit-banged I2C buses. */
#include <stdint.h>
#include "me3k/util.h"

/* NO BIN MATCH, SAME EFFECT (DelayLoop): busy delay: the original has an unused push {r4,lr} frame and other loop registers (6 bytes more); both loops execute the same instructions per iteration, so the delay time is the same */
void DelayLoop(unsigned int n)
{
	unsigned int i, j;
	for (i = 0; i < n; i++)
		for (j = 0; j < 20; j++)
			__nop();
}

/* The three fixed delays of the bit-banged I2C buses (0x537C8, 0x53C26, 0x53C32). They are in
 * this file because their frame is `push {lr}` only: the compiler knew the delay loop needs no
 * 8-byte stack alignment (same-file callee rule). */
void Delay5us_b(void) { DelayLoop(5); }
void Delay1ms(void) { DelayLoop(1000); }
void Delay5us(void) { DelayLoop(3); }
