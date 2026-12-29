/* Busy-wait delays: DelayLoop and the three fixed delays of the bit-banged I2C buses. */
#include <stdint.h>
#include "me3k/util.h"

/* CE_MODIFIED: Sofar's loop in assembly, instruction for instruction (0x1D0CE, without its unused push / pop {r4}):
 *     for (i = 0; i < n; i++) for (j = 0; j < 20; j++) __nop();
 * compiled by GCC it takes about 20 % longer, and with it every delay. naked: GCC adds no code of its own; noipa: its callers here assume nothing about the registers; aligned: each
 * instruction at its original position in a 16-byte flash line, the unit the LPC1768 reads its flash in (flashcheck
 * compares both with the original). r0 = n, r1 = i, r2 = n, r3 = j. */
__attribute__((naked, noipa, aligned(16))) void DelayLoop(unsigned int n)
{
	__asm__ volatile (
		"	mov	r2, r0\n"
		"	movs	r1, #0\n"        /* i = 0 */
		"	b	4f\n"
		"1:	movs	r3, #0\n"        /* j = 0 */
		"	b	3f\n"
		"2:	nop\n"
		"	adds	r3, r3, #1\n"
		"3:	cmp	r3, #20\n"
		"	bcc	2b\n"
		"	adds	r1, r1, #1\n"
		"4:	cmp	r1, r2\n"
		"	bcc	1b\n"
		"	bx	lr\n");
}

/* The three fixed delays of the bit-banged I2C buses (0x537C8, 0x53C26, 0x53C32). They are in
 * this file because their frame is `push {lr}` only: the compiler knew the delay loop needs no
 * 8-byte stack alignment (same-file callee rule). */
void Delay5us_b(void) { DelayLoop(5); }
void Delay1ms(void) { DelayLoop(1000); }
void Delay5us(void) { DelayLoop(3); }
