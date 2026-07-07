/*****************************************************************************
 * @file     uart.c
 * @brief    UART2 驱动实现
 *           参照 Firmware 例程: USART/Printf
 *           UART2 时钟 = APB1(36MHz), 波特率 500000
 ****************************************************************************/

#include "uart.h"
#include "n32g45x_usart.h"
#include "n32g45x_gpio.h"
#include "n32g45x_rcc.h"
#include "misc.h"

void UART2_Init(void)
{
    USART_InitType USART_InitStructure;
    GPIO_InitType GPIO_InitStructure;

    /* 1. 使能 GPIOA + AFIO + USART2 时钟 */
    RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOA | RCC_APB2_PERIPH_AFIO, ENABLE);
    RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_USART2, ENABLE);

    /* 2. 配置 PA2(TX) 为复用推挽输出 */
    GPIO_InitStructure.Pin        = GPIO_PIN_2;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOA, &GPIO_InitStructure);

    /* 2b. 配置 PA3(RX) 为浮空输入 (复用接收) */
    GPIO_InitStructure.Pin        = GPIO_PIN_3;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitPeripheral(GPIOA, &GPIO_InitStructure);

    /* 3. 配置 USART2: 500000-8N1, TX+RX */
    USART_InitStructure.BaudRate            = 500000;
    USART_InitStructure.WordLength          = USART_WL_8B;
    USART_InitStructure.StopBits            = USART_STPB_1;
    USART_InitStructure.Parity              = USART_PE_NO;
    USART_InitStructure.HardwareFlowControl = USART_HFCTRL_NONE;
    USART_InitStructure.Mode                = USART_MODE_TX | USART_MODE_RX;
    USART_Init(USART2, &USART_InitStructure);

    /* 4. 使能 USART2 */
    USART_Enable(USART2, ENABLE);
}

void UART_SendByte(uint8_t data)
{
    while (USART_GetFlagStatus(USART2, USART_FLAG_TXDE) == RESET)
        ;
    USART_SendData(USART2, data);
}

/* ========== UART4 — IMU (ATK-MS901M) ========== */

void UART4_Init(void)
{
    USART_InitType us;
    GPIO_InitType gi;

    RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOC | RCC_APB2_PERIPH_AFIO, ENABLE);
    RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_UART4, ENABLE);

    /* PC10(TX) 复用推挽 */
    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_10;
    gi.GPIO_Mode  = GPIO_Mode_AF_PP;
    gi.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOC, &gi);

    /* PC11(RX) 上拉输入 */
    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_11;
    gi.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitPeripheral(GPIOC, &gi);

    USART_StructInit(&us);
    us.BaudRate            = 115200;
    us.WordLength          = USART_WL_8B;
    us.StopBits            = USART_STPB_1;
    us.Parity              = USART_PE_NO;
    us.HardwareFlowControl = USART_HFCTRL_NONE;
    us.Mode                = USART_MODE_TX | USART_MODE_RX;
    USART_Init(UART4, &us);

    USART_ConfigInt(UART4, USART_INT_RXDNE, ENABLE);

    {
        NVIC_InitType nvic;
        nvic.NVIC_IRQChannel                   = UART4_IRQn;
        nvic.NVIC_IRQChannelPreemptionPriority  = 1;
        nvic.NVIC_IRQChannelSubPriority         = 0;
        nvic.NVIC_IRQChannelCmd                 = ENABLE;
        NVIC_Init(&nvic);
    }

    USART_Enable(UART4, ENABLE);
}

void UART4_SendByte(uint8_t data)
{
    while (USART_GetFlagStatus(UART4, USART_FLAG_TXDE) == RESET)
        ;
    USART_SendData(UART4, data);
}

void UART4_SendArray(uint8_t *buf, uint16_t len)
{
    for (uint16_t i = 0; i < len; i++)
        UART4_SendByte(buf[i]);
}
