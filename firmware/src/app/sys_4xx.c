/* Small system helpers (0x49xxx..0x4Fxxx). */
#include <stdint.h>
#include "LPC17xx.h"
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern void OSIntEnter(void), OSIntExit(void), OSTimeTick(void);

/* 0x4927C */
extern u8 g_csvLine[200];   /* 0x2007E878 */
void CsvLine_Clear(void)
{
	u8 i;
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

/* 0x4F958 - copy the clock, then Ee57_Save */
typedef struct { u8 b[7]; } Clock7_t;
extern Clock7_t likely_g_lastDateStamp, g_clockBcd;   /* 0x2007C0B4 0x2007C0A6 */
extern void Ee57_Save(void);
void LastDateStamp_SetNow(void)
{
	likely_g_lastDateStamp = g_clockBcd;
	Ee57_Save();
}

/* 0x4FDBC - send "AT+\r\n" on UART0 */
extern u8 g_uart0TxBuf[200];   /* 0x2007E79E */
extern u8 g_uart0TxLen;   /* 0x2007C1FC */
extern uint32_t Uart0_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen);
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

/* 0x4FCB4 */
extern u8 g_dspParam39;   /* 0x2007C18C */
void Uart0_AtPoll(void)
{
	if ((g_dspParam39 & 0x80) != 0x80)
		return;
	Uart0_SendAt();
}

/* 0x4FC68 - build a frame from g_uart0RxBuf and send it on UART0; 1 = nothing to send */
extern u8 g_uart0RxBuf[];   /* 0x2007E708 */
extern void __aeabi_memclr(void *p, unsigned n);
extern u8 Modbus_SlaveDispatch2(const u8 *src, u8 *dst);
u8 Uart0_HandleFrame(void)
{
	__aeabi_memclr(g_uart0TxBuf, 200);
	g_uart0TxLen = Modbus_SlaveDispatch2(g_uart0RxBuf, g_uart0TxBuf);
	if (g_uart0TxLen != 0xFF && g_uart0TxLen != 0)
		Uart0_Send(LPC_UART0, g_uart0TxBuf, g_uart0TxLen);
	else
		return 1;
	return 0;
}

/* 0x4B89C - every 6th call: maybe_SystemInfo_Page(4) */
extern u8 g_sysInfoRefreshCnt;   /* 0x2007C2F4 */
extern void maybe_SystemInfo_Page(u8 key);
void SystemInfo_Refresh(void)
{
	if (++g_sysInfoRefreshCnt > 5)
	{
		g_sysInfoRefreshCnt = 0;
		maybe_SystemInfo_Page(4);
	}
}

/* 0x4B448 */
extern struct { u8 b[2]; u8 f0 : 5; u8 f5 : 1; u8 f6 : 1; u8 f7 : 1; } g_sysFlags;
extern u8 maybe_g_dspCmdMode;   /* 0x2007C1E0 */
extern int EnergyMode_0(void);
extern u8 PeakShave_SendToDsp(u8 on);   /* 0x4B480 */
void EnergyMode_4(void)
{
	if (EnergyMode_0())
		return;
	PeakShave_SendToDsp(1);
	g_sysFlags.f5 = 0;
	g_sysFlags.f6 = 0;
	maybe_g_dspCmdMode = DSPCMD_AUTO;
}
/* 0x4CFF4 - reset: 0/1 = system reset request, 2 = core (VECTRESET) */
void __svc(0) OS_Svc(int op);
void Sys_Reset(u8 mode)
{
	switch (mode)
	{
	case 0:
	case 1:
		OS_Svc(4);
		SCB->AIRCR = 0x05FA0004;
		break;
	case 2:
		OS_Svc(4);
		SCB->AIRCR = 0x05FA0001;
		break;
	default:
		break;
	}
	__DSB();
	while (1);
}

/* 0x49B0C - save the storage mode when it changed, then run it */
extern u8 g_storageMode;
extern int Eeprom_Read(void *dst, u16 addr, u16 len);
extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern void EnergyMode_Run(void);
void StorageMode_SaveIfChanged(void)
{
	u8 b;
	Eeprom_Read(&b, 0x3E, 1);
	if (g_storageMode != b)
	{
		b = g_storageMode;
		Eeprom_Write(&b, 0x3E, 1);
		Eeprom_Write(&b, 0x403E, 1);
	}
	EnergyMode_Run();
}
/* 0x4B0EC - default product serial number */
extern u8 g_productSN[14];
extern void ProductSN_Save(void);   /* 0x4B130 */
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

/* 0x49230 - read the SD card CSD (CMD9); sets/clears the SD fault flag */
extern struct { u8 b[0x46]; struct { u8 f0 : 7; u8 sdFault : 1; } b46; } g_invStatus;   /* 0x100014D6 */
extern u8 SD_SendCommand(u8 cmd, uint32_t arg, u8 crc);
extern u8 SD_ReceiveData(u8 *buf, u16 len, u8 release);
u8 Sd_ReadCsd(void)
{
	u8 buf[16];
	u8 r;
	r = SD_SendCommand(9, 0, 0xFF);
	if (r)
	{
		g_invStatus.b46.sdFault = 1;
		return r;
	}
	g_invStatus.b46.sdFault = 0;
	SD_ReceiveData(buf, 16, 1);
	return 0;
}

/* 0x4B480 - send the peak shaving thresholds and the enable flag to the DSP (command 2) */
extern struct { u16 chargeThresh, dischargeThresh; } g_peakShave;
extern u8 InternalLink_SendLocked(u8 cmd, u8 *buf, u8 len);
u8 PeakShave_SendToDsp(u8 on)
{
	u8 buf[5];
	buf[0] = g_peakShave.chargeThresh >> 8;
	buf[1] = g_peakShave.chargeThresh;
	buf[2] = g_peakShave.dischargeThresh >> 8;
	buf[3] = g_peakShave.dischargeThresh;
	buf[4] = on ? 1 : 0;
	if (InternalLink_SendLocked(2, buf, 5) == 0)
		return 0;
	return 1;
}