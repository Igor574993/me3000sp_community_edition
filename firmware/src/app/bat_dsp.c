/* 0x23D7C: read the battery parameter block from the DSP (parameter 0x3B, 19 big-endian u16)
 * into g_bms and derive the battery type from the brand table. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern u8 DspParam_Read(u8 id, u8 *buf);
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);
extern void BatType_Save(void), Uart2_Setup(void), BmsCan_Init(void);

typedef struct {
	u16 type;          /* +0x00 */
	u8 b02[4];
	u16 f06;           /* +0x06 */
	u8 b08[4];
	u16 f0c;           /* +0x0C */
	u8 b0e[0x0E];
	u16 f1c;           /* +0x1C */
	u8 b1e[6];
	u16 f24;           /* +0x24 brand code from the DSP */
} BmsDsp_t;
extern BmsDsp_t g_bms;

typedef struct {
	u8 b0[0x22];
	u16 code;          /* +0x22 */
} BatBrand_t;
extern const BatBrand_t k_batTypes[7];   /* 0x62E8C */

u8 maybe_BatType_FromDsp(u8 keep)
{
	u8 i, j;
	u8 r;
	u16 oldType;
	u16 a, b, c;
	u8 buf[0x40];
	u8 t[2];
	a = g_bms.f1c;
	b = g_bms.f06;
	c = g_bms.f0c;
	r = DspParam_Read(0x3B, buf);
	if (r == 0)
	{
		oldType = g_bms.type;
		for (i = 0; i < 19; i++)
		{
			t[1] = buf[i * 2];
			t[0] = buf[1 + i * 2];
			MemCopy16((u8 *)&g_bms + i * 2, t, 2);
		}
		g_bms.f24 = g_bms.type;
		g_bms.type = BATTYPE_PYLON;
		for (j = 0; j < 7; j++)
		{
			if (k_batTypes[j].code == g_bms.f24)
			{
				g_bms.type = j;
				break;
			}
		}
		BatType_Save();
		if (g_bms.type != oldType || g_bms.type != BATTYPE_GENERAL)
		{
			Uart2_Setup();
			BmsCan_Init();
		}
	}
	g_bms.f1c = a;
	if (!keep)
	{
		g_bms.f06 = b;
		g_bms.f0c = c;
	}
	return r;
}
