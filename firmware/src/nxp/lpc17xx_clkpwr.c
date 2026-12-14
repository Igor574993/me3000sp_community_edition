/* NXP LPC17xx clock/power driver (v2.x lpc17xx_clkpwr.c), the functions used by the CAN driver. */
#include "LPC17xx.h"
#include "lpc_types.h"
#include "me3k/system.h"


#define CLKPWR_PCONP_BITMASK	0xEFEFF7DE

/* 0x0001B578 */
void CLKPWR_ConfigPPWR (uint32_t PPType, FunctionalState NewState)
{
	if (NewState == ENABLE)
	{
		LPC_SC->PCONP |= PPType & CLKPWR_PCONP_BITMASK;
	}
	else if (NewState == DISABLE)
	{
		LPC_SC->PCONP &= (~PPType) & CLKPWR_PCONP_BITMASK;
	}
}

/* 0x0001B5B0 */
uint32_t CLKPWR_GetPCLKSEL (uint32_t ClkType);

uint32_t CLKPWR_GetPCLK (uint32_t ClkType)
{
	uint32_t retval, div;

	retval = SystemCoreClock;
	div = CLKPWR_GetPCLKSEL(ClkType);

	switch (div)
	{
	case 0:
		div = 4;
		break;

	case 1:
		div = 1;
		break;

	case 2:
		div = 2;
		break;

	case 3:
		div = 8;
		break;
	}
	retval /= div;

	return retval;
}

/* 0x0001B5F0 */
uint32_t CLKPWR_GetPCLKSEL (uint32_t ClkType)
{
	uint32_t bitpos, retval;

	if (ClkType < 32)
	{
		bitpos = ClkType;
		retval = LPC_SC->PCLKSEL0;
	}
	else
	{
		bitpos = ClkType - 32;
		retval = LPC_SC->PCLKSEL1;
	}

	retval = ((retval >> bitpos) & 0x03);
	return retval;
}

/* 0x0001B618 */
void CLKPWR_SetPCLKDiv (uint32_t ClkType, uint32_t DivVal)
{
	uint32_t bitpos;

	/* if/else, not NXP's ternary: the ternary keeps ClkType in r0 and mismatches */
	if (ClkType < 32) bitpos = ClkType; else bitpos = ClkType - 32;

	/* PCLKSEL0 selected */
	if (ClkType < 32)
	{
		/* Clear two bit at bit position */
		LPC_SC->PCLKSEL0 &= (~(0x03 << bitpos));

		/* Set two selected bit */
		LPC_SC->PCLKSEL0 |= (DivVal << bitpos);
	}
	/* PCLKSEL1 selected */
	else
	{
		/* Clear two bit at bit position */
		LPC_SC->PCLKSEL1 &= ~(0x03 << bitpos);

		/* Set two selected bit */
		LPC_SC->PCLKSEL1 |= (DivVal << bitpos);
	}
}
