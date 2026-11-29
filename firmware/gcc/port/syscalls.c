/* newlib hooks for the arm-none-eabi-gcc build. The firmware uses malloc / free (EEPROM
 * compare, FatFs is configured without them), sprintf / snprintf and mktime; no file I/O.
 * The heap lives in free RAM that the original did not use (see gcc\me3k.ld); the other
 * system calls come from libnosys. */
#include <errno.h>
#include <stddef.h>
#include <stdint.h>

extern char __heap_start[], __heap_end[];
static char *heap_top;

void *_sbrk(ptrdiff_t incr)
{
	char *prev;

	if (heap_top == 0)
		heap_top = __heap_start;
	if (incr < 0 || heap_top + incr > __heap_end) {
		errno = ENOMEM;
		return (void *)-1;
	}
	prev = heap_top;
	heap_top += incr;
	return prev;
}
