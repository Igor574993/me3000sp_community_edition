/* On-chip ADC use: channels 0, 1, 2, 3 and 5 in burst mode, results scaled to millivolts
 * (x * 3258 / 4096, 3.258 V reference) into g_adcMv[5]. */
#include "lpc17xx_adc.h"
#include "me3k/system.h"

#define u8  uint8_t
#define u32 uint32_t

extern u32 g_adcMv[5];

/* 0x1A890 */
void Adc_Setup(void)
{
	ADC_Init(LPC_ADC, 1000000);
	ADC_IntConfig(LPC_ADC, ADC_ADINTEN0, DISABLE);
	ADC_IntConfig(LPC_ADC, ADC_ADINTEN1, DISABLE);
	ADC_IntConfig(LPC_ADC, ADC_ADINTEN2, DISABLE);
	ADC_IntConfig(LPC_ADC, ADC_ADINTEN3, DISABLE);
	ADC_IntConfig(LPC_ADC, ADC_ADINTEN5, DISABLE);
	ADC_ChannelCmd(LPC_ADC, 0, ENABLE);
	ADC_ChannelCmd(LPC_ADC, 1, ENABLE);
	ADC_ChannelCmd(LPC_ADC, 2, ENABLE);
	ADC_ChannelCmd(LPC_ADC, 3, ENABLE);
	ADC_ChannelCmd(LPC_ADC, 5, ENABLE);
	ADC_BurstCmd(LPC_ADC, ENABLE);
}

/* 0x1A910 - read the five channels once any of them has a result (always returns 1) */
u8 Adc_Read(void)
{
	if ((LPC_ADC->ADSTAT & 0x2F) == 0)
		return 1;
	g_adcMv[0] = ADC_ChannelGetData(LPC_ADC, 0);
	g_adcMv[0] = g_adcMv[0] * 3258 >> 12;
	g_adcMv[1] = ADC_ChannelGetData(LPC_ADC, 1);
	g_adcMv[1] = g_adcMv[1] * 3258 >> 12;
	g_adcMv[2] = ADC_ChannelGetData(LPC_ADC, 2);
	g_adcMv[2] = g_adcMv[2] * 3258 >> 12;
	g_adcMv[3] = ADC_ChannelGetData(LPC_ADC, 3);
	g_adcMv[3] = g_adcMv[3] * 3258 >> 12;
	g_adcMv[4] = ADC_ChannelGetData(LPC_ADC, 5);
	g_adcMv[4] = g_adcMv[4] * 3258 >> 12;
	return 1;
}
