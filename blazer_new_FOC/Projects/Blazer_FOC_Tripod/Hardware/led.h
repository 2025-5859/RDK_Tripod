/*****************************************************************************
 * @file     led.h
 * @brief    板载 LED (PC13) 驱动 — GPIO 推挽输出
 *           阴极接控制引脚: 低电平亮 (LED_ON), 高电平灭 (LED_OFF)
 ****************************************************************************/

#ifndef __LED_H__
#define __LED_H__

#include "n32g45x_gpio.h"
#include "n32g45x_rcc.h"

/* ========== LED 引脚定义 ========== */
#define LED_GPIO_PORT       GPIOC
#define LED_GPIO_PIN        GPIO_PIN_13
#define LED_GPIO_CLK        RCC_APB2_PERIPH_GPIOC

/* ========== LED 操作宏 ========== */
#define LED_ON()            do { (LED_GPIO_PORT)->PBC  = (LED_GPIO_PIN); } while(0)
#define LED_OFF()           do { (LED_GPIO_PORT)->PBSC = (LED_GPIO_PIN); } while(0)
#define LED_TOGGLE()        do { (LED_GPIO_PORT)->POD ^= (LED_GPIO_PIN); } while(0)

void LED_Init(void);

#endif /* __LED_H__ */
