/*****************************************************************************
 * @file     n32g45x_it.h
 * @brief    中断服务函数声明
 ****************************************************************************/

#ifndef __N32G45X_IT_H__
#define __N32G45X_IT_H__

#include "n32g45x.h"

void NMI_Handler(void);
void HardFault_Handler(void);
void MemManage_Handler(void);
void BusFault_Handler(void);
void UsageFault_Handler(void);
void SVC_Handler(void);
void DebugMon_Handler(void);
void PendSV_Handler(void);
void SysTick_Handler(void);
void TIM5_IRQHandler(void);

#endif /* __N32G45X_IT_H__ */
