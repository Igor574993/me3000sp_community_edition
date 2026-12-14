/* NXP LPC17xx driver library default configuration - matched against ME3000SP ARM.bin. */
#include "lpc17xx_libcfg_default.h"

void check_failed(uint8_t *file, uint32_t line)
{
	/* User can add his own implementation to report the file name and line number,
	 ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */

	/* Infinite loop */
	while(1);
}
