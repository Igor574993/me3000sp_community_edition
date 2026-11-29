/* Reset handler of the arm-none-eabi-gcc build (replaces armlib's __main / __scatterload).
 * Initialises RAM the way the original image did - the same regions, the same initial values
 * (gcc\gen\ramdata.S holds the decompressed RW data of ARM.bin, pinned at the original
 * addresses) - then the runtime's own .data / .bss (newlib, FatFs statics), then calls main.
 * Like the original, SystemInit is called by main, not here. */
#include <stdint.h>

extern const uint32_t __me3k_copy_table[];   /* {lma, vma, bytes}..., {0, 0, 0} */
extern const uint32_t __me3k_zero_table[];   /* {address, bytes}..., {0, 0} */
extern uint32_t __data_lma[], __data_start[], __data_end[], __bss_start[], __bss_end[];
extern int main(void);

static void copy_words(uint32_t *dst, const uint32_t *src, uint32_t bytes)
{
	while (bytes >= 4) {
		*dst++ = *src++;
		bytes -= 4;
	}
}

static void zero_words(uint32_t *dst, uint32_t bytes)
{
	while (bytes >= 4) {
		*dst++ = 0;
		bytes -= 4;
	}
}

void Reset_Handler(void) __attribute__((noreturn));
void Reset_Handler(void)
{
	const uint32_t *t;

	for (t = __me3k_copy_table; t[2] != 0; t += 3)
		copy_words((uint32_t *)t[1], (const uint32_t *)t[0], t[2]);
	for (t = __me3k_zero_table; t[1] != 0; t += 2)
		zero_words((uint32_t *)t[0], t[1]);
	copy_words(__data_start, __data_lma, (uint32_t)((char *)__data_end - (char *)__data_start));
	zero_words(__bss_start, (uint32_t)((char *)__bss_end - (char *)__bss_start));
	main();
	for (;;)
		;
}
