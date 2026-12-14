/* 0x24BC4 / 0x24BD4 - I2C interrupt handlers: run the NXP master state machine */
#include "lpc17xx_i2c.h"
#include "me3k/system.h"

void I2C0_IRQHandler(void)
{
	I2C_MasterHandler(LPC_I2C0);
}

void I2C1_IRQHandler(void)
{
	I2C_MasterHandler(LPC_I2C1);
}
