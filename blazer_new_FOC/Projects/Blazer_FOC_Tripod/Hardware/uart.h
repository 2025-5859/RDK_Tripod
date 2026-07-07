/*****************************************************************************
 * @file     uart.h
 * @brief    UART2 驱动 — 上位机调试口 (VOFA+)
 *           TX=PA2, RX=PA3, 500000-8N1
 *           目前仅实现发送功能
 ****************************************************************************/

#ifndef __UART_H__
#define __UART_H__

#include <stdint.h>

void UART2_Init(void);
void UART_SendByte(uint8_t data);
void UART4_Init(void);
void UART4_SendByte(uint8_t data);
void UART4_SendArray(uint8_t *buf, uint16_t len);

#endif /* __UART_H__ */
