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

/* 0x27164 - "Start Update BMS": check the SD card, then flash the BMS application and core */
void Menu_StartBmsUpdate(void)
{
	u8 tries = 0;
	u8 err = 0;
	DIR_t dir;
	int res;
	g_stateFlags.b5.serviceHold = 1;
	LCD_Clear();
	g_msgRow = 2;
	while (tries++ <= 3)
	{
		res = f_opendir(&dir, "0:/");
		if (res != 0 || Sd_ReadCsd() != 0)
		{
			g_invStatus.b46.sdFault = 1;
			Sd_Mount();
		}
		else
		{
			g_invStatus.b46.sdFault = 0;
			break;
		}
	}
	SoftDelay(50);
	if (g_invStatus.b46.sdFault)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtSdFault[0][g_language], 0);
		return;
	}
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtBmsUpdate[0][g_language], 0);
	GPIO0->FIOCLR = 1 << 22;
	GPIO0->FIOCLR = 1 << 8;
	GPIO0->FIOCLR = 1 << 9;
	g_bmsUpdateStarted = 1;
	err = BatUpg_FlashApp();
	if (err == 0)
		err = BatUpg_FlashCore();
	LCD_Clear();
	g_bmsUpdateStarted = 0;
	if (err)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtBmsUpdateOk2[g_language], 0);
		return;
	}
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtBmsUpdateOk[g_language], 0);
}
