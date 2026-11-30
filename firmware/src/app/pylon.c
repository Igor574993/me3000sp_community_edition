/* Sofar application code: Pylontech low-voltage RS485 protocol master (UART2).
 * See docs/pylontech.md. Frames: '~' + ASCII-hex(VER ADR CID1 CID2 LENGTH INFO CHKSUM) + '\r'.
 * The request is built as raw bytes in g_pylonTx[0..10] and hex-encoded into g_pylonAscii;
 * the reply is read back into g_pylonAscii and decoded into g_pylonRx. */
#include "lpc17xx_uart.h"
#include "LPC17xx.h"
#include "me3k_enums.h"

typedef struct os_event OS_EVENT;
extern void OSSemSet(OS_EVENT *pevent, uint16_t cnt, uint8_t *err);
/* Sofar's prototype passes the timeout as 32 bits (no narrowing at the call sites). */
extern void OSSemPend(OS_EVENT *pevent, uint32_t timeout, uint8_t *err);
#define OS_TIMEOUT 10

extern uint8_t  HexNibbleToAscii(uint8_t n);
extern uint8_t  AsciiToHexNibble(uint8_t c);
extern uint16_t Pylon_FrameChecksum(uint8_t *buf, uint16_t len);
extern void     Uart2_FlushRx(void);
extern uint32_t Uart2_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen);
extern uint32_t Uart2_Read(LPC_UART_TypeDef *UARTPort, uint8_t *rxbuf, uint8_t buflen);

typedef struct
{
	int16_t  unk0;           /* +0x00 */
	int16_t  unk2;           /* +0x02 */
	uint16_t chgCurLimit;    /* +0x04  0.1 A */
	uint16_t dischgCurLimit; /* +0x06  0.1 A, stored positive */
	int16_t  unk8;           /* +0x08 */
	uint16_t soc;            /* +0x0A  % */
	uint16_t capacityAh;     /* +0x0C */
	uint16_t unkE;           /* +0x0E */
	uint8_t  failCount;      /* +0x10  dropped from the totals at 6 */
} PylonBatt_t;               /* 18 bytes */

/* BMS data block at 0x2007F49C (only the fields used here). */
typedef struct
{
	uint16_t batteryType;    /* +0x00  1 = Pylontech RS485 */
	uint8_t  unk02[0x20];
	uint16_t cycles;         /* +0x22 */
	uint8_t  unk24[0x08];
	int16_t  current;        /* +0x2C  0.01 A */
	uint16_t voltage;        /* +0x2E  0.1 V */
	uint8_t  unk30[0x02];
	int16_t  tempC;          /* +0x32  °C */
} BmsData_t;

/* View of the status block at 0x100014D6 (fields used here). */
typedef struct
{
	uint8_t  unk00[0x36];
	int16_t  battTempC;      /* +0x36  0x1000150C */
	uint8_t  unk38[0x28];
	uint16_t battCycles;     /* +0x60  0x10001536 */
} StatusBattView_t;

extern BmsData_t        g_bms;            /* 0x2007F49C */
extern StatusBattView_t g_invStatus;   /* 0x100014D6 */
extern uint16_t         g_mbInfoRegs[];   /* 0x1000153C, Modbus reg r at [r - 0x200] */

extern uint8_t     g_pylonTx[];     /* 0x2007F39E: 7E 20 ADR 46 CID2 E0 02 ADR CHKhi CHKlo 0D */
extern uint8_t     g_pylonAscii[];  /* 0x2007F3DE */
extern uint8_t     g_pylonRx[];     /* 0x2007F308: [0]'~' [1]VER [2]ADR [3]CID1 [4]RTN [5..6]LEN [7..]INFO */
extern PylonBatt_t g_pylonBatt[8];  /* 0x2007F4E0 */
extern OS_EVENT   *g_semUart2Rx;    /* 0x2007C03C */
extern uint8_t     g_bmsCommLost;   /* 0x2007C150 */

/* 0x0004052C - CID2 0x42 "get analog value" for battery idx (address idx+2).
 * The 128-character reply is decoded at FIXED offsets (assumes 15 cells and 5 temperatures).
 * Battery 0 supplies temperature, current, voltage and cycles; every battery its SOC and capacity. */
void Pylon_GetAnalog(int idx)
{
	uint32_t timeout;   /* reverse-order stack slots: tmp@sp+4, err@+8, total@+0xC, rem@+0x10, rxCrc@+0x14, timeout@+0x18 */
	uint32_t rxCrc;
	int      rem;
	int      total;
	uint8_t  err;
	int      tmp;
	uint8_t  tx;
	uint16_t crc;
	uint8_t  rx;
	uint8_t  i;
	uint16_t v;
	uint8_t  adr;

	timeout = 100;
	tx = 1;
	rx = 1;
	if (idx >= 8)
	{
		return;
	}
	adr = idx + 2;
	Uart2_FlushRx();

	g_pylonTx[0] = 0x7E;
	g_pylonTx[1] = 0x20;
	g_pylonTx[2] = adr;
	g_pylonTx[3] = 0x46;
	g_pylonTx[4] = 0x42;
	g_pylonTx[5] = 0xE0;
	g_pylonTx[6] = 0x02;
	g_pylonTx[7] = adr;
	g_pylonTx[10] = 0x0D;
	g_pylonAscii[0] = g_pylonTx[0];
	for (i = 1; i < 8; i++)
	{
		g_pylonAscii[tx] = HexNibbleToAscii(g_pylonTx[i] >> 4);
		tx++;
		g_pylonAscii[tx] = HexNibbleToAscii(g_pylonTx[i] & 0x0F);
		tx++;
	}
	crc = Pylon_FrameChecksum(&g_pylonAscii[1], 14);
	g_pylonTx[8] = crc >> 8;
	g_pylonTx[9] = crc;
	for (i = 8; i < 10; i++)
	{
		g_pylonAscii[tx] = HexNibbleToAscii(g_pylonTx[i] >> 4);
		tx++;
		g_pylonAscii[tx] = HexNibbleToAscii(g_pylonTx[i] & 0x0F);
		tx++;
	}
	g_pylonAscii[tx] = g_pylonTx[10];

	OSSemSet(g_semUart2Rx, 0, &err);
	Uart2_Send((LPC_UART_TypeDef *)LPC_UART2, g_pylonAscii, tx + 1);
	for (i = 0; i < 0x80; i++)
	{
		OSSemPend(g_semUart2Rx, timeout, &err);
		if (err == OS_TIMEOUT)
		{
			g_pylonBatt[idx].failCount++;
			return;
		}
	}
	Uart2_Read((LPC_UART_TypeDef *)LPC_UART2, g_pylonAscii, 0x80);
	if ((g_pylonAscii[0] != '~') || (g_pylonAscii[0x7F] != '\r'))
	{
		Uart2_FlushRx();
		g_pylonBatt[idx].failCount++;
		return;
	}

	g_pylonRx[0] = g_pylonAscii[0];
	crc = Pylon_FrameChecksum(&g_pylonAscii[1], 0x7A);
	for (i = 1; i < 0x7E; i += 2)
	{
		g_pylonRx[rx] = AsciiToHexNibble(g_pylonAscii[i + 1]) | (AsciiToHexNibble(g_pylonAscii[i]) << 4);
		rx++;
	}
	g_pylonRx[rx] = g_pylonAscii[0x7F];
	rxCrc = g_pylonRx[rx - 1] | (g_pylonRx[rx - 2] << 8);
	if (rxCrc != crc)
	{
		Uart2_FlushRx();
		g_pylonBatt[idx].failCount++;
		return;
	}
	if (g_pylonRx[2] != adr)
	{
		Uart2_FlushRx();
		g_pylonBatt[idx].failCount++;
		return;
	}
	if (g_pylonRx[3] != 0x46)
	{
		Uart2_FlushRx();
		g_pylonBatt[idx].failCount++;
		return;
	}
	if (g_pylonRx[4] != 0)
	{
		Uart2_FlushRx();
		g_pylonBatt[idx].failCount++;
		return;
	}
	g_bmsCommLost = 0;
	g_pylonBatt[idx].failCount = 0;
	if (idx == 0)
	{
		tmp = (int16_t)((g_pylonRx[0x31] << 8) | g_pylonRx[0x32]);
		g_bms.tempC = (tmp - 2731) / 10;
		g_invStatus.battTempC = g_bms.tempC;
		g_mbInfoRegs[0x211 - 0x200] = g_invStatus.battTempC;
		tmp = (g_pylonRx[0x33] << 8) | g_pylonRx[0x34];
		g_bms.current = tmp * 10;
		v = (g_pylonRx[0x35] << 8) | g_pylonRx[0x36];
		g_bms.voltage = v / 100;
		g_invStatus.battCycles = (g_pylonRx[0x3C] << 8) | g_pylonRx[0x3D];
		g_bms.cycles = g_invStatus.battCycles;
	}
	rem = (g_pylonRx[0x37] << 8) | g_pylonRx[0x38];
	total = (g_pylonRx[0x3A] << 8) | g_pylonRx[0x3B];
	v = (rem * 100) / total;
	g_pylonBatt[idx].soc = v;
	g_pylonBatt[idx].capacityAh = total / 1000;
}

/* 0x000408C0 - CID2 0x92 "get charge/discharge management info" for battery idx (address idx+2). */
void Pylon_GetChargeMgmt(int idx)
{
	uint32_t timeout;   /* stack slots are allocated in reverse order: err@sp, rxCrc@sp+4, timeout@sp+8 */
	uint32_t rxCrc;
	uint8_t  err;
	uint8_t  len;
	uint8_t  tx;
	uint16_t crc;
	uint8_t  rx;
	uint8_t  i;
	uint8_t  adr;

	len = 0x26;
	timeout = 100;
	tx = 1;
	rx = 1;
	if (idx >= 8)
	{
		return;
	}
	adr = idx + 2;
	Uart2_FlushRx();

	g_pylonTx[0] = 0x7E;
	g_pylonTx[1] = 0x20;
	g_pylonTx[2] = adr;
	g_pylonTx[3] = 0x46;
	g_pylonTx[4] = 0x92;
	g_pylonTx[5] = 0xE0;
	g_pylonTx[6] = 0x02;
	g_pylonTx[7] = adr;
	g_pylonTx[10] = 0x0D;
	g_pylonAscii[0] = g_pylonTx[0];
	for (i = 1; i < 8; i++)
	{
		g_pylonAscii[tx] = HexNibbleToAscii(g_pylonTx[i] >> 4);
		tx++;
		g_pylonAscii[tx] = HexNibbleToAscii(g_pylonTx[i] & 0x0F);
		tx++;
	}
	crc = Pylon_FrameChecksum(&g_pylonAscii[1], 14);
	g_pylonTx[8] = crc >> 8;
	g_pylonTx[9] = crc;
	for (i = 8; i < 10; i++)
	{
		g_pylonAscii[tx] = HexNibbleToAscii(g_pylonTx[i] >> 4);
		tx++;
		g_pylonAscii[tx] = HexNibbleToAscii(g_pylonTx[i] & 0x0F);
		tx++;
	}
	g_pylonAscii[tx] = g_pylonTx[10];

	OSSemSet(g_semUart2Rx, 0, &err);
	Uart2_Send((LPC_UART_TypeDef *)LPC_UART2, g_pylonAscii, tx + 1);
	for (i = 0; i < len; i++)
	{
		OSSemPend(g_semUart2Rx, timeout, &err);
		if (err == OS_TIMEOUT)
		{
			g_pylonBatt[idx].failCount++;
			return;
		}
	}
	Uart2_Read((LPC_UART_TypeDef *)LPC_UART2, g_pylonAscii, len);
	if ((g_pylonAscii[0] != '~') || (g_pylonAscii[len - 1] != '\r'))
	{
		Uart2_FlushRx();
		return;
	}

	g_pylonRx[0] = g_pylonAscii[0];
	crc = Pylon_FrameChecksum(&g_pylonAscii[1], len - 6);
	for (i = 1; i < len - 2; i += 2)
	{
		g_pylonRx[rx] = AsciiToHexNibble(g_pylonAscii[i + 1]) | (AsciiToHexNibble(g_pylonAscii[i]) << 4);
		rx++;
	}
	g_pylonRx[rx] = g_pylonAscii[len - 1];
	rxCrc = g_pylonRx[rx - 1] | (g_pylonRx[rx - 2] << 8);
	if (rxCrc != crc)
	{
		Uart2_FlushRx();
		g_pylonBatt[idx].failCount++;
		return;
	}
	g_bmsCommLost = 0;
	if (g_pylonRx[2] != adr)
	{
		Uart2_FlushRx();
		return;
	}
	if (g_pylonRx[3] != 0x46)
	{
		Uart2_FlushRx();
		return;
	}
	g_pylonBatt[idx].failCount = 0;
	g_pylonBatt[idx].chgCurLimit = g_pylonRx[0x0D] | (g_pylonRx[0x0C] << 8);
	g_pylonBatt[idx].dischgCurLimit = 0xFFFF - (g_pylonRx[0x0F] | (g_pylonRx[0x0E] << 8)) + 1;
}

/* 0x3DD34 - UART2 link test: send 01..08 and wait for up to 8 receive signals (100 ticks each);
 * a timeout gives 0, otherwise the BMS link counts as present (g_bmsCommLost = 0) and 1 */
uint8_t likely_Pylon_LinkTest(void)
{
	uint8_t err;
	uint8_t i;
	uint32_t tmo = 100;
	Uart2_FlushRx();
	g_pylonTx[0] = 1;
	g_pylonTx[1] = 2;
	g_pylonTx[2] = 3;
	g_pylonTx[3] = 4;
	g_pylonTx[4] = 5;
	g_pylonTx[5] = 6;
	g_pylonTx[6] = 7;
	g_pylonTx[7] = 8;
	Uart2_Send((LPC_UART_TypeDef *)LPC_UART2, g_pylonTx, 8);
	for (i = 0; i < 8; i++) {
		OSSemPend(g_semUart2Rx, tmo, &err);
		if (err == OS_TIMEOUT)
			return 0;
	}
	g_bmsCommLost = 0;
	return 1;
}
