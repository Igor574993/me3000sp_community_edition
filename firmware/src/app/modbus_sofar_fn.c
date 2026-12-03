/* Sofar application code: Sofar-specific Modbus function handlers (0x36800..0x37240 region).
 * Each handler takes the received frame and a response buffer and returns the response length
 * (0 = no reply). Requests to MODBUS_ADDR_SOFAR (0x88) get no reply; when g_oemTrina == 1 the request
 * is echoed back unchanged (8 bytes).
 * Matching notes: the explicit __nop() after the command call is in the original; the CRC local
 * is 'unsigned int' (crc >> 8 is LSR, not ASR). */
#include <stdint.h>
#include "me3k_enums.h"

extern uint8_t Modbus_CrcMismatch(uint8_t *buf, uint8_t len);
extern uint16_t Modbus_CRC16(uint8_t *puchMsg, uint8_t usDataLen);
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);
extern uint8_t Sofar_ExecPassiveCmd(uint16_t cmd, int16_t value, uint8_t flag);
extern uint8_t CE_PassiveReasonBits(void);   /* passive_ctrl.c: reason bits 4..6 */

extern uint8_t g_oemTrina;      /* 1 = echo requests instead of answering */
extern uint8_t g_invStatus[];    /* 0x100014D6 status block; byte [0x42] >> 4 is returned in replies */

/* 0x00036C50 - FC 0x42 "passive mode": frame = addr 42 CMDhi CMDlo VALhi VALlo CRC CRC.
 * Reply: addr 42 02 <reasons> <result> CRC CRC (7 bytes); the values are named in
 * include/me3k_enums.h (SOFAR_LO_BYTE_*, SOFAR_BUSY_HI_BYTE_REASON_*). Used by Sofar2mqtt for
 * standby (0x0100), discharge (0x0101), charge (0x0102), auto (0x0103). */
uint8_t Sofar_Fn42_PassiveCmd(uint8_t *req, uint8_t *resp)
{
	uint8_t status = 0;
	uint8_t len;
	uint16_t cmd;
	unsigned int crc;
	int16_t val;

	if (Modbus_CrcMismatch(req, 6))
	{
		status = SOFAR_LO_BYTE_CRC_FAIL;
	}
	else
	{
		cmd = req[2];
		cmd <<= 8;
		cmd |= req[3];
		val = req[4];
		val <<= 8;
		val |= req[5];
		status = Sofar_ExecPassiveCmd(cmd, val, 0);
		__nop();
	}
	if (req[0] == MODBUS_ADDR_SOFAR)          /* carried out, not answered */
	{
		return 0;
	}
	MemCopy16(resp, req, 8);
	if (g_oemTrina == 1)
	{
		return 8;
	}
	resp[2] = 2;
	resp[3] = (g_invStatus[0x42] >> 4) | CE_PassiveReasonBits();   /* DSPs' reasons, Community Edition's holds of the mode's direction */
	resp[4] = status;
	len = 7;
	crc = Modbus_CRC16(resp, len - 2);
	resp[5] = crc >> 8;
	resp[6] = crc;
	return len;
}

/* 0x00036998 - FC 0x49 heartbeat: frame = addr 49 22 01 22 02 CRC CRC (Sofar2mqtt sends this
 * every 9 s). Executes command 0x2201 (accepted in any state). Reply as for FC 0x42. */
uint8_t Sofar_Fn49_Heartbeat(uint8_t *req, uint8_t *resp)
{
	uint8_t status = 0;
	unsigned int crc;
	uint16_t cmd;
	uint16_t val;

	if (Modbus_CrcMismatch(req, 6))
	{
		status = SOFAR_LO_BYTE_CRC_FAIL;
	}
	else
	{
		cmd = (req[2] << 8) | req[3];
		val = (req[4] << 8) | req[5];
		status = Sofar_ExecPassiveCmd(cmd, val, 0);
		__nop();
	}
	if (req[0] == MODBUS_ADDR_SOFAR)          /* carried out, not answered */
	{
		return 0;
	}
	MemCopy16(resp, req, 8);
	if (g_oemTrina == 1)
	{
		return 8;
	}
	resp[2] = 2;
	resp[3] = (g_invStatus[0x42] >> 4) | CE_PassiveReasonBits();   /* DSPs' reasons, Community Edition's holds of the mode's direction */
	resp[4] = status;
	crc = Modbus_CRC16(resp, 5);
	resp[5] = crc >> 8;
	resp[6] = crc;
	return 7;
}

extern struct { uint8_t b0_0 : 6; uint8_t clrAll : 1; uint8_t clrToday : 1; uint8_t b1_3[3]; struct { uint8_t clrProd : 1; uint8_t clrEvents : 1; uint8_t f2 : 6; } b4; } g_stateFlags;   /* 0x100014B0 */
extern struct { uint8_t b0; struct { uint8_t f0 : 3; uint8_t f3 : 1; uint8_t f4 : 4; } b1; } g_sysFlags;
extern uint32_t likely_g_pvEnergyTotal, likely_g_pvEnergyTotalBase, g_energyTotalB, g_energyTotalBBase, g_energyTotalC, g_energyTotalCBase;   /* 0x2007C114 0x2007C138 0x2007C11C 0x2007C13C 0x2007C124 0x2007C140 */
extern int ILink_Req50Locked(void);   /* 0x237B8 */
extern void ILink_Exchange(void), likely_PvEnergyTotalBase_Save(void), EnergyTotalBBase_Save(void), EnergyTotalCBase_Save(void);   /* 0x3EDFC 0x5000C 0x4FEEC 0x4FF7C */

/* 0x3491C - command: set g_stateFlags.b4 bit 1, echo the request */
uint8_t Sofar_Fn34_Handler(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	g_stateFlags.b4.clrEvents = 1;
	n = 8;
	MemCopy16(resp, req, n);
	return n;
}

/* 0x34954 - command: set g_sysFlags.b1 bit 3 and g_stateFlags.b4 bit 0, echo the request */
uint8_t Sofar_Fn33_Handler(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	g_sysFlags.b1.f3 = 1;
	g_stateFlags.b4.clrProd = 1;
	n = 8;
	MemCopy16(resp, req, n);
	return n;
}

/* 0x3499C - command: reset the energy counters (copies the totals into the saved bases), echo */
uint8_t Sofar_Fn31_Handler(uint8_t *req, uint8_t *resp)
{
	int r;
	uint8_t n;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	r = ILink_Req50Locked();
	if (r)
		return 0;
	g_stateFlags.clrToday = 1;
	g_sysFlags.b1.f3 = 1;
	ILink_Exchange();
	likely_g_pvEnergyTotalBase = likely_g_pvEnergyTotal;
	likely_PvEnergyTotalBase_Save();
	g_energyTotalBBase = g_energyTotalB;
	EnergyTotalBBase_Save();
	g_energyTotalCBase = g_energyTotalC;
	EnergyTotalCBase_Save();
	n = 8;
	MemCopy16(resp, req, n);
	return n;
}
/* 0x35E80 - command: set g_sysFlags.b1 bit 3 and g_stateFlags bit 6, echo */
uint8_t Sofar_Fn30_Handler(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	g_sysFlags.b1.f3 = 1;
	g_stateFlags.clrAll = 1;
	n = 8;
	MemCopy16(resp, req, n);
	return n;
}

extern int ILink_Req40Locked(void);   /* 0x2400C */

/* 0x35EC8 - command ILink_Req40Locked, echo on success */
uint8_t Sofar_Fn32_Handler(uint8_t *req, uint8_t *resp)
{
	int r;
	uint8_t n;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	r = ILink_Req40Locked();
	if (r)
		return 0;
	n = 8;
	MemCopy16(resp, req, n);
	return n;
}