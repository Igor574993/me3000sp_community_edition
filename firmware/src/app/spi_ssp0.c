/* SSP0 as the SD card SPI bus (separate module, at 0x57BF0). */
#include "LPC17xx.h"
#include "lpc17xx_clkpwr.h"
#include "me3k/events.h"
#include "me3k/hw.h"

/* 0x00057BF0 */
void SSP0_Init(void)
{
	LPC_SC->PCONP |= CLKPWR_PCONP_PCSSP0;       /* PCSSP0 */
	LPC_GPIO0->FIODIR |= P0_SD_CS;             /* P0.16 = SD chip select, output */
	LPC_GPIO0->FIOPIN |= P0_SD_CS;
	LPC_PINCON->PINSEL1 &= ~0x3;              /* P0.16 GPIO */
	LPC_PINCON->PINSEL0 &= ~0xC0000000;
	LPC_PINCON->PINSEL0 |= 0x80000000;        /* P0.15 SCK0 */
	LPC_PINCON->PINSEL1 &= ~0x3C;
	LPC_PINCON->PINSEL1 |= 0x28;              /* P0.17 MISO0, P0.18 MOSI0 */
	LPC_SC->PCLKSEL1 &= ~(3 << 10);
	LPC_SC->PCLKSEL1 |= 1 << 10;              /* PCLK_SSP0 = CCLK */
	LPC_SSP0->CPSR = 0xB4;
	LPC_SSP0->CR0 = 0x07;                     /* 8 bit, SPI, CPOL = CPHA = 0 */
	LPC_SSP0->CR1 = 0x02;                     /* enable, master */
}

/* 0x00057C90 */
uint8_t SPI_ReadWriteByte(uint8_t data)
{
	LPC_SSP0->DR = data;
	while (LPC_SSP0->SR & 0x10);              /* BSY */
	return LPC_SSP0->DR;
}
