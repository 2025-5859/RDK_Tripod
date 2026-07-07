/*****************************************************************************
 * @file     adc.h
 * @brief    ADC 驱动 — 双 ADC 同步规则模式 + DMA 循环读取
 *           M1: ADC1+ADC2 同步, TIM1 CC1 触发
 *           M2: ADC3+ADC4 同步, TIM8 CC1 触发
 ****************************************************************************/

#ifndef __ADC_H__
#define __ADC_H__

#include <stdint.h>
#include "Var_definition.h"

/**
 * @brief  初始化 ADC 双同步对 + DMA 循环模式
 *         ADC1+ADC2(M1): 触发源=TIM1 CC1, 通道=ADC1_IN1+ADC2_IN1
 *         ADC3+ADC4(M2): 触发源=TIM8 CC1, 通道=ADC3_IN1+ADC4_IN3
 */
void ADC_Module_Init(void);

/**
 * @brief  读取指定电机的三相电流
 * @param  motor       电机号: 1(M1) 或 2(M2)
 * @param  phasecurrent 输出三相电流 (A/B/C)
 *         C 相由 KCL 计算: iC = -(iA + iB)
 */
void get_phase_current(uint8_t motor, ABCPhaseData* phasecurrent);

#endif /* __ADC_H__ */
