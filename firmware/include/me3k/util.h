/* include/me3k/util.h - memory, BCD / hex conversion, checksums, delays.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_UTIL_H
#define ME3K_UTIL_H

#include <stdint.h>

/* ---- src/app/ascii_num.c ---- */
/* decimal value of n characters, skipping '.' and ' ' */
int DecStrToInt(const uint8_t *s, uint8_t n);
/* convert n hex digits ('0'-'9', 'A'-'F') of g_hexText[] in place to 0..15 */
void HexCharsToNibbles(uint8_t i, uint8_t n);

/* ---- src/app/crc16_ccitt.c ---- */
/* CRC-16/KERMIT style (init 0, reflected in and out) */
short unsigned int CRC16_CCITT(unsigned char *puchMsg, unsigned int usDataLen);
/* the same with a caller-given start value and no output reflection */
short unsigned int CRC16_CCITT_Seed(unsigned char *puchMsg, unsigned int usDataLen, short unsigned int wCRCin);
/* fill n bytes. */
void MemFill(void *dst, uint8_t v, uint16_t n);

/* ---- src/app/crc16_invert.c ---- */
/* reverse the bits of a byte */
void InvertUint8(unsigned char *dBuf, unsigned char *srcBuf);
/* reverse the bits of a halfword */
void InvertUint16(short unsigned int *dBuf, short unsigned int *srcBuf);

/* ---- src/app/date_dow.c ---- */
uint8_t BcdToBin(uint8_t b);

/* ---- src/app/delay_loop.c ---- */
void DelayLoop(unsigned int n);
/* The three fixed delays of the bit-banged I2C buses (0x537C8, 0x53C26, 0x53C32). */
void Delay5us_b(void);
void Delay1ms(void);
void Delay5us(void);

/* ---- src/app/ee_default.c ---- */
/* 1 if all n bytes at p equal v */
int MemAllEqual(const uint8_t *p, uint16_t n, uint8_t v);

/* ---- src/app/ee_misc.c ---- */
/* 8 hex digits of v ('0' + nibble, no A-F) into s[0..7], s[8] = 0 */
void Hex8_ToText(uint32_t v, char *s);
/* lowest set bit of *mask (24 bits): clear it and return its number (1..24) + 24 k; 0 when none */
uint16_t BitMask_PopLowest(uint8_t k, uint32_t *mask);
/* CRC-16/CCITT (poly 0x1021, init 0) */
uint16_t Crc16Ccitt(const uint8_t *p, uint32_t n);
/* 4-digit binary to BCD */
void BinToBcd16(void *dst, const void *src);

/* ---- src/app/format_fixed.c ---- */
uint8_t FormatFixed(char *buf, int size, int v, int dec);

/* ---- src/app/hex_ascii.c ---- */
/* low nibble -> '0'..'F' */
uint8_t HexNibbleToAscii(uint8_t n);

/* ---- src/app/hex_parse.c ---- */
/* '0'..'9', 'A'..'F', 'a'..'f' -> 0..15. */
uint8_t AsciiToHexNibble(uint8_t c);

/* ---- src/app/misc_small.c ---- */
/* sum of n 32-bit words */
uint32_t SumWords(const void *words, int8_t n);
/* 0..99 to BCD */
uint8_t BinToBcd(int v);
/* b ** n */
uint32_t PowU32(uint32_t b, uint8_t n);
/* n hex nibble pairs of g_hexText[src..] into bytes of g_dspUpgPacket[dst..] */
void HexPairs_ToBytes(uint8_t dst, uint8_t src, uint8_t n);

/* ---- src/app/modbus_crc.c ---- */
/* byte copy with 16-bit length. */
void MemCopy16(void *dst, const void *src, uint16_t len);

/* ---- src/app/pct_format.c ---- */
void Pct_Format(uint32_t v, char *out);

/* ---- src/app/soft_delay.c ---- */
void SoftDelay(uint16_t n);

/* ---- src/app/checks_defaults.c ---- */
/* 1 when a byte is not valid BCD */
uint8_t Bcd_IsInvalid(uint8_t b);
/* 1 when any of n bytes is not valid BCD */
uint8_t Bcd_AnyInvalid(const uint8_t *p, uint16_t n);

/* ---- src/app/counters.c ---- */
/* byte sum */
uint16_t ByteSum(const uint8_t *p, uint16_t n);

/* ---- src/app/uart_getbyte.c ---- */
/* frame check: CRC-16/CCITT (big-endian after the data) or an 8-bit sum; 1 = ok */
uint8_t FrameCheck(uint8_t crcMode, uint8_t *p, uint32_t n);

/* ---- src/app/util_bcd.c ---- */
/* add 1 to a little-endian BCD counter of n bytes */
uint8_t Bcd_IncN(uint8_t *p, uint8_t n);
/* BCD byte to binary (a second copy of BcdToBin) */
uint8_t BcdToBin2(uint8_t b);
/* compare n bytes from the end; no return statement after the loop (r0 is then 0) */
int MemCmp(const uint8_t *a, const uint8_t *b, uint16_t n);
/* copy n halfwords */
void MemCopyHalf(void *dst, const void *src, uint16_t n);
/* zero n bytes */
void MemZero(uint8_t *p, uint16_t n);
/* two's complement of the byte sum */
uint8_t ByteSum_Neg(const uint8_t *p, uint16_t n);
/* byte sum plus 1 */
uint8_t ByteSum_Plus1(const uint8_t *p, uint16_t n);

/* ---- runtime (gcc/me3k.ld, libgcc) ---- */
/* = memcpy (an alias in gcc/me3k.ld) */
void MemCopy(void *dst, const void *src, unsigned int n);
/* the ARM EABI helper: n bytes at p = 0 */
void __aeabi_memclr(void *p, unsigned int n);

/* a soft timer (src/app/uart0_timeout.c): Timeout_Tick counts it; at the end it calls onTimeout */
typedef struct {
	uint32_t enabled;               /* +0 set by Uart0_Setup */
	uint32_t count;                 /* +4 */
	void (*onTimeout2)(void);       /* +8 */
	void (*onTimeout)(void);        /* +0xC */
} Timeout_t;
void Timeout_Tick(Timeout_t *t);
void Timeout_Clear(Timeout_t *t);
void Timeout_Enable(Timeout_t *t);

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* "0123456789ABCDEF"; "0123456789ABCDEF" at 0x0005A0EE */
extern const char g_hexDigits[];   /* 0x5A0EE */
extern uint8_t g_bcdScratch[4];   /* 0x10000E38 BCD digits scratch (BinToBcd16 output) */
/* hex text being converted (DSP upgrade file); g_dspEnergyAtHello + 0x122: hex text being
 * converted; hex text buffer */
extern uint8_t g_hexText[];   /* 0x100053EE */
extern Timeout_t g_uart0Timeout;   /* 0x2007E868 UART0 transmit time-out */

/* the C library's sprintf under its armcc name (placed by gcc/gen/symbols.ld) */
int __2sprintf(char *buf, const char *fmt, ...);

/* the bits of a byte, for views of flag bytes */
typedef struct { uint8_t b0 : 1, b1 : 1, b2 : 1, b3 : 1, b4 : 1, b5 : 1, b6 : 1, b7 : 1; } Bits8_t;

/* copy a string literal into a buffer of sizeof(d) bytes: armcc reads past the literal like
 * the original; gcc/compat.h defines it to zero-fill the rest instead (never read) */
#ifndef ME3K_COPY_LIT
#define ME3K_COPY_LIT(d, s) memcpy(d, s, sizeof(d))
#endif

#endif
