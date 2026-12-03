/* Battery (BMS) firmware update from the SD card. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"

#define u8 uint8_t

typedef struct { uint32_t w[13]; } DIR_t;   /* FatFs DIR, 0x34 bytes */
extern int f_opendir(DIR_t *dp, const char *path);

typedef struct {
	volatile uint32_t FIODIR;
	uint32_t RESERVED0[3];
	volatile uint32_t FIOMASK;
	volatile uint32_t FIOPIN;
	volatile uint32_t FIOSET;
	volatile uint32_t FIOCLR;
} GPIO_T;
#define GPIO0 ((GPIO_T *)0x2009C000)

extern struct { u8 b[5]; struct { u8 f0 : 3; u8 serviceHold : 1; u8 f4 : 4; } b5; } g_stateFlags;   /* 0x100014B0 */
extern struct { u8 b[0x46]; struct { u8 f0 : 7; u8 sdFault : 1; } b46; } g_invStatus;   /* 0x100014D6 */
extern u8 g_msgRow;      /* 0x2007C213 message row */
extern u8 g_bmsUpdateStarted;      /* 0x10000420 BMS update running */
extern const char *g_txtSdFault[][10];   /* 0x2007D890 [0] "SD Card Fault!", [1] "Start Update" */
extern const char *g_txtBmsUpdate[][10];   /* 0x2007D8E0 [0] "Start Update BMS", [3] "Updating ARM...", [5] "Update ARM Fail!", [6] "Update BMS Fail!" */
extern const char *g_txtBmsUpdateOk[], *g_txtBmsUpdateOk2[];      /* 0x2007DA98 0x2007D9D0 "Update BMS Success!" */
extern void LCD_DrawTextAligned(u8 align, u8 col, u8 row, const char *s, u8 inv);
extern int Sd_ReadCsd(void);   /* 0x49230 */
extern void Sd_Mount(void), SoftDelay(uint32_t n);
extern u8 BatUpg_FlashApp(void), BatUpg_FlashCore(void);


typedef struct { uint32_t w[0x228 / 4]; } FIL_t;   /* FatFs FIL */
extern int f_open(FIL_t *fp, const char *path, u8 mode);
extern const char k_pathArmHex[], k_pathArmBin[];   /* 0x6223A 0x62254 "/ES3000firmware/ARM.hex", ".bin" */
extern const char *g_txtStartUpdate[], *g_txtUpdating[], *g_txtUpdateArmFail[];   /* 0x2007D8B8 0x2007D9A8 0x2007D958 "Start Update", "Updating ARM...", "Update ARM Fail!" */
extern u8 g_armUpdateFlag;                         /* 0x2007C0A2 0xAA = ARM update pending (EEPROM 0x2000) */
extern void SD_Init(void), EnergyStats_StampAll(void), Dsp_UpdateBothFromSd(void), Key_HoldAction(void);
extern void Eeprom_Write(const void *src, uint16_t addr, uint16_t len);

/* 0x272C8 - "Start Update": find ARM.hex / ARM.bin on the SD card and mark the update for the boot loader */
/* NOT 1:1 (ArmUpdate_Start): 6 bytes: the two g_stateFlags +5 bit-3 clears use bic r0 / ldr r1 / strb r0,[r1] instead of bic r1 / ldr r0 / strb r1,[r0] (same value, same byte; both paths continue at movw r0,#5000; bl SoftDelay, which overwrites r0 and does not read r1) */
#ifndef __CC_ARM
extern void CE_BatteryIdleBeforeReset(uint8_t wait, uint8_t row);
extern int Dsp_AnyFileOnCard(void), Dsp_UpdateFailed(void);
extern void CE_Update_DrawHint(void), CE_Update_DspFailNote(void);
#endif
void ArmUpdate_Start(void)
{
	u8 tries = 0;
	FIL_t fil;
	int res;
	g_stateFlags.b5.serviceHold = 1;
	LCD_Clear();
	g_msgRow = 2;
	while (g_invStatus.b46.sdFault && tries++ <= 3)
	{
		SD_Init();
		SoftDelay(1);
		Sd_ReadCsd();
	}
	SoftDelay(5);
	if (g_invStatus.b46.sdFault)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtSdFault[0][g_language], 0);
		return;
	}
#ifndef __CC_ARM
	/* Community Edition: 0 A, and wait for it, while nobody watches the battery
	 * (gcc/port/ce_menu.c). Not when a DSP update follows: that part then runs exactly as in the
	 * vendor's firmware, with nothing new on the link to the DSPs before it, and the DSPs stop
	 * the power stage themselves while they are programmed. */
	CE_Update_DrawHint();   /* rows 6..8: what to do when the screen stays dead after the restart */
	g_msgRow = 0;           /* "Start Update" on the top row: rows 1 and 2 are the Community Edition's */
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtStartUpdate[g_language], 0);   /* already now: the wait below shows nothing itself */
	if (!Dsp_AnyFileOnCard())
		CE_BatteryIdleBeforeReset(1, 0xFF);   /* 0xFF: no text about the battery current on this screen */
#endif
	EnergyStats_StampAll();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtStartUpdate[g_language], 0);
	GPIO0->FIOCLR = 1 << 8;
	GPIO0->FIOCLR = 1 << 22;
	GPIO0->FIOCLR = 1 << 9;
	Dsp_UpdateBothFromSd();
#ifndef __CC_ARM
	/* Text only, no wait: a DSP that did not take its file is a common sight (see
	 * docs/flashing.md), and the cure is to run the same update once more. The ARM part goes
	 * on exactly as before. */
	if (Dsp_UpdateFailed())
		CE_Update_DspFailNote();
#endif
	SoftDelay(100);
#ifndef __CC_ARM
	g_msgRow = 4;   /* Community Edition: below the two DSP rows (2, 3); row 5 stays empty above the hint */
#else
	g_msgRow = 5;
#endif
	res = f_open(&fil, k_pathArmHex, FA_READ);
	if (res != 0)
		res = f_open(&fil, k_pathArmBin, FA_READ);
	if (res == 0)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtUpdating[g_language], 0);
		g_armUpdateFlag = 0xAA;
		Eeprom_Write(&g_armUpdateFlag, 0x2000, 1);
		Eeprom_Write(&g_armUpdateFlag, 0x6000, 1);
		g_stateFlags.b5.serviceHold = 0;
	}
	else
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtUpdateArmFail[g_language], 0);
		g_stateFlags.b5.serviceHold = 0;
	}
	SoftDelay(5000);
	Key_HoldAction();
}