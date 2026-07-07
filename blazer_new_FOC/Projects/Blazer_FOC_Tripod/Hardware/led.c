/*****************************************************************************
 * @file     led.c
 * @brief    ∞Â‘ÿ LED (PC13) «˝∂Ø µœ÷
 ****************************************************************************/

#include "led.h"

void LED_Init(void)
{
    GPIO_InitType GPIO_InitStructure;

    RCC_EnableAPB2PeriphClk(LED_GPIO_CLK, ENABLE);

    GPIO_InitStructure.Pin        = LED_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(LED_GPIO_PORT, &GPIO_InitStructure);

    LED_OFF();
}
