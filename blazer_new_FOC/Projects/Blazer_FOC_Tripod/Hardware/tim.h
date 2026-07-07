/*****************************************************************************
 * @file     tim.h
 * @brief    通用定时器 TIM5 驱动 — 可配置毫秒滴答, 非阻塞计时
 ****************************************************************************/

#ifndef __TIM_H__
#define __TIM_H__

#include <stdint.h>

void TIM5_Init(uint16_t ms);
void TIM3_Init_FOC(uint16_t freq_hz);
void TIM4_Init_Velocity(void);
uint32_t GetTick(void);
void TIM5_IRQHandler_Callback(void);
void TIM3_IRQHandler_Callback(void);
void TIM4_IRQHandler_Callback(void);

#endif /* __TIM_H__ */
