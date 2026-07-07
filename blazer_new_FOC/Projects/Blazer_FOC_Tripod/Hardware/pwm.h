/*****************************************************************************
 * @file     pwm.h
 * @brief    高级定时器 TIM1/TIM8 互补 PWM 驱动
 *           M1:  TIM1  (PA8/9/10  +  PB13/14/15)
 *           M2:  TIM8  (PC6/7/8   +  PA7/PB0/PB1)
 *           频率: 20kHz, 死区 ~500ns
 ****************************************************************************/

#ifndef __PWM_H__
#define __PWM_H__

#include <stdint.h>

/**
 * @brief  初始化 TIM1(M1) 和 TIM8(M2) 互补 PWM 输出
 *         每路 3 相 (U/V/W) + 3 互补, 共 12 个 PWM 信号
 *         频率 20kHz, 死区 ~500ns, 初始占空比 0
 */
void PWM_Init(void);

/**
 * @brief  更新指定电机指定相的占空比
 * @param  motor      电机号: 1(M1/TIM1) 或 2(M2/TIM8)
 * @param  channel    相号: 1(U), 2(V), 3(W)
 * @param  duty_cycles 占空比 0.0 ~ 1.0 (百分比, 1.0 = 100%)
 */
void motor_update(uint8_t motor, uint8_t channel, float duty_cycles);

#endif /* __PWM_H__ */
