/* Small system helpers (0x49xxx..0x4Fxxx). */
#include <stdint.h>
#include "LPC17xx.h"
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/clock.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "me3k/util.h"

/* 0x4927C */
void CsvLine_Clear(void)
{
	uint8_t i;
	for (i = 0; i < 200; i++)
		g_csvLine[i] = 0;
}

/* 0x4B8C0 - uC/OS-II tick */
void SysTick_Handler(void)
{
	SysTick->CTRL;
	OSIntEnter();
	OSTimeTick();
	OSIntExit();
}

/* 0x4F958 - copy the clock, then LastDateStamp_Save */
void LastDateStamp_SetNow(void)
{
	*(BcdClock_t *)g_lastDateStamp = g_clockBcd;
	LastDateStamp_Save();
}

/* 0x4FDBC - send "AT+\r\n" to the Wi-Fi module on UART0: the AT test command of Hi-Flying style
 * modules, normally answered "+ok" */
void Uart0_SendAt(void)
{
	g_uart0TxBuf[0] = 'A';
	g_uart0TxBuf[1] = 'T';
	g_uart0TxBuf[2] = '+';
	g_uart0TxBuf[3] = '\r';
	g_uart0TxBuf[4] = '\n';
	g_uart0TxLen = 5;
	Uart0_Send(LPC_UART0, g_uart0TxBuf, g_uart0TxLen);
}

/* 0x4FCB4 - Wi-Fi module test, every 4 s from Task09: only when DSP parameter 0x39 bit 7 is set */
void Uart0_AtPoll(void)
{
	if ((g_dspParam39.b[0] & DSPPARAM39_TEST_MODE) != DSPPARAM39_TEST_MODE)
		return;
	if (CE_Wifi_Cut())   /* CE_MODIFIED: Wi-Fi Link cut, nothing goes to the module (gcc/port/ce_menu.c) */
		return;
	Uart0_SendAt();
}

/* 0x4FC68 - answer a Modbus frame from the Wi-Fi module (g_uart0RxBuf) on UART0; 1 = nothing to send */
uint8_t Uart0_HandleFrame(void)
{
	__aeabi_memclr(g_uart0TxBuf, sizeof(g_uart0TxBuf));
	/* CE_MODIFIED: with Updates by Wi-Fi off a request that changes something is refused (gcc/port/ce_menu.c); the
	 * others go to Modbus_SlaveDispatchFull as in Sofar's. g_uart0TxLen: the bytes after the head, CRC included */
	g_uart0TxLen = CE_Wifi_Dispatch(g_uart0RxBuf, (uint8_t)(MB_HEAD_LEN + g_uart0TxLen - 2), g_uart0TxBuf);
	if (g_uart0TxLen != MB_REPLY_UNHANDLED && g_uart0TxLen != 0)
		Uart0_Send(LPC_UART0, g_uart0TxBuf, g_uart0TxLen);
	else
		return 1;
	return 0;
}

/* 0x4B89C - every 6th call: SystemInfo_Page(4) */
void SystemInfo_Refresh(void)
{
	if (++g_sysInfoRefreshCnt > 5)
	{
		g_sysInfoRefreshCnt = 0;
		SystemInfo_Page(SYSINFO_REFRESH);
	}
}

/* 0x4B448 */
void EnergyMode_4(void)
{
	if (EnergyMode_0())
		return;
	PeakShave_SendToDsp(1);
	SysFlags_B2Write(SYSF_B2_ENERGY_BITS, 0);   /* CE_MODIFIED: locked */
	g_dspCmdMode = DSPCMD_AUTO;
}
/* 0x4CFF4 - reset: 0/1 = system reset request, 2 = core (VECTRESET) */
void Sys_Reset(uint8_t mode)
{
	switch (mode)
	{
	case 0:
	case 1:
		OS_SET_PRIVILEGED();
		SCB->AIRCR = (0x5FA << SCB_AIRCR_VECTKEY_Pos) | SCB_AIRCR_SYSRESETREQ_Msk;
		break;
	case 2:
		OS_SET_PRIVILEGED();
		SCB->AIRCR = (0x5FA << SCB_AIRCR_VECTKEY_Pos) | SCB_AIRCR_VECTRESET_Msk;
		break;
	default:
		break;
	}
	__DSB();
	while (1);
}

/* 0x49B0C - save the storage mode when it changed, then run it */
void StorageMode_SaveIfChanged(void)
{
	uint8_t b;
	Eeprom_Read(&b, EE_WORK_MODE, 1);
	if (g_storageMode != b)
	{
		b = g_storageMode;
		Eeprom_Write(&b, EE_WORK_MODE, 1);
		Eeprom_Write(&b, EE_WORK_MODE + EE_MIRROR, 1);
	}
	EnergyMode_Run();
}
/* 0x4B0EC - default product serial number */
void ProductSN_Default(void)
{
	g_productSN[0] = 'S';
	g_productSN[1] = 'E';
	g_productSN[2] = '1';
	g_productSN[3] = 'E';
	g_productSN[4] = 'S';
	g_productSN[5] = '0';
	g_productSN[6] = '5';
	g_productSN[7] = '0';
	g_productSN[8] = 'E';
	g_productSN[9] = '3';
	g_productSN[10] = '1';
	g_productSN[11] = '0';
	g_productSN[12] = '0';
	g_productSN[13] = '1';
	ProductSN_Save();
}

#define CMD9 9   /* SEND_CSD; the other SD commands: mmc_sd.c */

/* 0x49230 - read the SD card CSD (CMD9); sets/clears the SD fault flag */
uint8_t Sd_ReadCsd(void)
{
	uint8_t buf[16];
	uint8_t r;
	r = SD_SendCommand(CMD9, 0, 0xFF);
	if (r)
	{
		g_invStatus.armFaults.sdFault = 1;
		return r;
	}
	g_invStatus.armFaults.sdFault = 0;
	SD_ReceiveData(buf, 16, 1);
	return 0;
}

/* 0x4B480 - send the peak shaving thresholds and the enable flag to the DSP (command 2) */
uint8_t PeakShave_SendToDsp(uint8_t on)
{
	uint8_t buf[5];
	buf[0] = g_peakShave.chargeThresh >> 8;
	buf[1] = g_peakShave.chargeThresh;
	buf[2] = g_peakShave.dischargeThresh >> 8;
	buf[3] = g_peakShave.dischargeThresh;
	buf[4] = on ? 1 : 0;
	if (InternalLink_SendLocked(DSPVARS_PEAK_SHAVE, buf, 5) == 0)
		return 0;
	return 1;
}