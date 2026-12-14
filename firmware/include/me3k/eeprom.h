/* include/me3k/eeprom.h - EEPROM access (I2C, bit-banged).
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_EEPROM_H
#define ME3K_EEPROM_H

#include <stdint.h>

/* ---- src/app/ee_u32.c ---- */
/* step the record ring index back and save it */
void EeRing_StepBack(void);

/* ---- src/app/eeprom.c ---- */
/* read len bytes from addr */
uint8_t Eeprom_ReadRaw(uint8_t *dst, uint16_t addr, uint16_t len);
/* read with 3 tries; 0 = ok */
uint8_t Eeprom_Read(void *dst, uint16_t addr, uint16_t len);
/* fill len bytes from addr with v, page by page */
uint8_t Eeprom_Fill(uint16_t addr, uint16_t len, uint8_t v);
/* write n bytes inside one page */
uint8_t Eeprom_WritePage(const uint8_t *src, uint16_t addr, uint8_t n);
/* check the EEPROM marker 0xAA55 at 0x7FFE (write it once); 1 = not working */
uint8_t Eeprom_CheckMarker(void);
/* write page by page and verify; up to 3 tries; 0 = ok */
uint8_t Eeprom_Write(const void *src, uint16_t addr, uint16_t len);
/* fill n bytes inside one page with v */
uint8_t Eeprom_FillPage(uint16_t addr, uint8_t n, uint8_t v);

/* ---- src/app/eeprom_verify.c ---- */
/* compare len bytes at addr with src; 1 = different or bus error */
int Eeprom_VerifyWrite(const uint8_t *src, uint16_t addr, uint16_t len);

/* ---- src/app/i2c_soft.c ---- */
/* ACK: SDA low, one SCL pulse */
void I2cEe_Ack(void);
/* read a byte, MSB first */
int I2cEe_ReadByte(void);
/* NACK: SDA high, one SCL pulse */
void I2cEe_Nack(void);
/* write a byte, MSB first, then clock the ACK bit (not checked: returns 0) */
int I2cEe_WriteByte(uint8_t b);
/* START: SDA falls while SCL is high */
void I2cEe_Start(void);
/* STOP: SDA rises while SCL is high */
void I2cEe_Stop(void);
/* STOP, delay, START */
void I2cEe_Restart(void);

/* ---- src/app/checks_defaults.c ---- */
/* 1 when the 8-byte signature at EEPROM addr is not "P0165195" */
uint8_t EeSig_Bad(uint16_t addr);
/* no valid signature in any of the three copies: write all defaults */
void EeSig_WriteDefaults(void);

/* ---- src/app/events_defaults.c ---- */
/* write the 8-byte firmware signature to its three copies */
void Eeprom_WriteFwStamp(void);

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* event name "unrecoverWRITEEEPROM" */
extern const char k_ev_unrecoverWRITEEEPROM[];   /* 0x62962 */
/* event name "unrecoverREADEEPROM" */
extern const char k_ev_unrecoverREADEEPROM[];   /* 0x62977 */

#endif
