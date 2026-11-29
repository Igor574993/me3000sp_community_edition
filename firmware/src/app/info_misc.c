/* System information helpers 0x1F964, 0x1FE28. */
#include <stdint.h>
#include <stdio.h>

#define u8  uint8_t
#define u16 uint16_t

extern void LCD_Image24(u8 x, u8 y, const u8 *img);

typedef struct {
	u8 b0[0x58];
	u16 f58;          /* +0x58 */
} Status14d6_t;
extern Status14d6_t g_invStatus;   /* 0x100014D6 */
extern const u8 k_batLevelIcon0[], k_batLevelIcon1[], k_batLevelIcon2[], k_batLevelIcon3[], k_batLevelIcon4[];   /* 0x63BCC 0x63C47 0x63CC2 0x63D3D 0x63DB8 */

/* 0x1F964 - level icon (5 steps of 20) at (1, 0x5A) */
void Info_DrawLevelIcon(void)
{
	if (g_invStatus.f58 <= 20)
		LCD_Image24(1, 0x5A, k_batLevelIcon0);
	else if (g_invStatus.f58 <= 40)
		LCD_Image24(1, 0x5A, k_batLevelIcon1);
	else if (g_invStatus.f58 <= 60)
		LCD_Image24(1, 0x5A, k_batLevelIcon2);
	else if (g_invStatus.f58 <= 80)
		LCD_Image24(1, 0x5A, k_batLevelIcon3);
	else
		LCD_Image24(1, 0x5A, k_batLevelIcon4);
}

extern u8 g_ctDirection;
extern u8 g_language;
extern const char *g_unk_2007ca08[][2];

/* 0x1FE28 - CT direction text (language 0/1) into buf */
void CtDir_Text(char *buf)
{
	if (g_ctDirection)
		sprintf(buf, g_unk_2007ca08[g_language > 1 ? 1 : g_language][1]);
	else
		sprintf(buf, g_unk_2007ca08[g_language > 1 ? 1 : g_language][0]);
}
