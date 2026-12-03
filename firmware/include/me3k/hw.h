/* include/me3k/hw.h - the application's calls with hardware types: its UART senders (src/app), the NXP
 * driver calls it makes (src/nxp) and the CAN message of this build.
 * The NXP calls are declared as the application was built: enum parameters (CAN_INT_EN_Type,
 * FunctionalState, ...) as uint32_t and Status results as uint32_t; the values are the same
 * (reviewed in config/proto_reviewed.txt). */
#ifndef ME3K_HW_H
#define ME3K_HW_H

#include <stdint.h>
/* the peripheral types of LPC17xx.h (tagged there, so both can be included) */
typedef struct LPC_UART_TypeDef LPC_UART_TypeDef;
typedef struct LPC_CAN_TypeDef LPC_CAN_TypeDef;
typedef struct LPC_CANAF_TypeDef LPC_CANAF_TypeDef;
typedef struct LPC_TIM_TypeDef LPC_TIM_TypeDef;

/* a CAN message as lpc17xx_can.c of this build has it (NXP v3.1's CAN_MSG_Type has dataB at +8) */
typedef struct {
	uint32_t id;
	uint8_t dataA[4];
	uint8_t unk8[2];
	uint8_t dataB[4];
	uint8_t len;
	uint8_t format;
	uint8_t type;
} CanMsg_t;

/* src/app/uart_ring.c, uart2.c: send / read buflen bytes; the number of bytes */
uint32_t Uart0_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen);
uint32_t Uart1_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen);
uint32_t Uart3_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen);
uint32_t Uart1_Read(LPC_UART_TypeDef *UARTPort, uint8_t *rxbuf, uint8_t buflen);

/* src/nxp */
void CAN_Init(LPC_CAN_TypeDef *CANx, uint32_t baudrate);
void CAN_SetAFMode(LPC_CANAF_TypeDef *CANAFx, uint32_t AFMode);
void CAN_IRQCmd(LPC_CAN_TypeDef *CANx, uint32_t arg, uint32_t NewState);
uint32_t CAN_SendMsg(LPC_CAN_TypeDef *CANx, CanMsg_t *msg);
uint32_t CAN_ReceiveMsg(LPC_CAN_TypeDef *CANx, CanMsg_t *msg);
uint32_t CAN_IntGetStatus(LPC_CAN_TypeDef *CANx);
uint32_t CAN_GetCTRLStatus(LPC_CAN_TypeDef *CANx, uint32_t arg);
void TIM_ClearIntPending(LPC_TIM_TypeDef *TIMx, uint32_t IntFlag);
void UART_SetupCbs(LPC_UART_TypeDef *UARTx, uint8_t CbType, void *pfnCbs);
void WDT_Feed(void);

#endif
