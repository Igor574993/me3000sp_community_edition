#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern struct { u8 mode; u8 pad[3]; u32 value; } g_fwUpdateReq;   /* 0x2007E154 */
extern u8 g_fwUpdatePending[];   /* 0x2007E15C */
extern u8 g_armUpdateFlag;                         /* 0x2007C0A2 0xA5 = ARM update requested (EEPROM 0x2000) */
extern struct { u8 b[5]; struct { u8 f0 : 3; u8 serviceHold : 1; u8 f4 : 4; } b5; } g_stateFlags;   /* 0x100014B0 */
extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern void SoftDelay(u16 n);
extern void JumpToImage2(u32 a);
extern u8 Dsp_Update(u8 which);
extern void Xm_OutByte(u8 c);
extern void WDT_UpdateTimeOut(u32 us);
extern u8 DspUpg_SendHex(const u8 *data, u32 len, u8 mode);
extern int xmodemReceive(u8 *buf, int n);

/* 0x59264 - firmware update by XMODEM on UART0: mode 1 = ARM (mark EEPROM, jump to the
 * bootloader), 2 / 3 = DSP 'M' / 'S' (start the DSP updater, then receive the file) */
/* NO BIN MATCH, SAME EFFECT (FwUpdate_Xmodem): bic-r1 bit-clear shape of g_stateFlags (3 instructions) */
#ifndef __CC_ARM
extern void CE_BatteryIdleBeforeReset(uint8_t wait, uint8_t row);
#endif
int FwUpdate_Xmodem(void)
{
	int r;
	if (g_fwUpdateReq.mode == 1) {
#ifndef __CC_ARM
		CE_BatteryIdleBeforeReset(0, 0);   /* Community Edition: 0 A before the boot loader takes over */
#endif
		g_armUpdateFlag = 0xA5;
		Eeprom_Write(&g_armUpdateFlag, 0x2000, 1);
		Eeprom_Write(&g_armUpdateFlag, 0x6000, 1);
		g_stateFlags.b5.serviceHold = 0;
		SoftDelay(1000);
		JumpToImage2(0);
	} else if (g_fwUpdateReq.mode == 2) {
		if (Dsp_Update(0x4D) != 0) {
			Xm_OutByte(0x43);
			Xm_OutByte(0x43);
			Xm_OutByte(0x43);
			SoftDelay(500);
			Xm_OutByte(0x18);
			Xm_OutByte(0x18);
			Xm_OutByte(0x18);
			return -1;
		}
	} else if (g_fwUpdateReq.mode == 3) {
		if (Dsp_Update(0x53)) {
			Xm_OutByte(0x43);
			Xm_OutByte(0x43);
			Xm_OutByte(0x43);
			SoftDelay(500);
			Xm_OutByte(0x18);
			Xm_OutByte(0x18);
			Xm_OutByte(0x18);
			return -1;
		}
	}
	WDT_UpdateTimeOut(60000000);
	DspUpg_SendHex(g_fwUpdatePending + 1, 0, 2);
	Xm_OutByte(0x43);
	Xm_OutByte(0x43);
	Xm_OutByte(0x43);
	r = xmodemReceive(g_fwUpdatePending + 1, 5);
	if (r < 0)
		return r;
	DspUpg_SendHex(g_fwUpdatePending + 1, 0, 1);
	WDT_UpdateTimeOut(5000000);
	return 0;
}
