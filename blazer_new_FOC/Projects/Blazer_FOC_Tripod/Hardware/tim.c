/*****************************************************************************
 * @file     tim.c
 * @brief    TIM5(1ms 滴答) + TIM3(可调频 FOC 电流环) + TIM4(1kHz 速度环)
 *           TIM5_CLK=72MHz → PSC=71→1MHz → ARR=ms×1000?1
 *           TIM3_CLK=72MHz → PSC=71→1MHz → ARR=1e6/freq_hz?1
 *           TIM4_CLK=72MHz → PSC=71→1MHz → ARR=999→1kHz
 ****************************************************************************/

#include "tim.h"
#include "n32g45x_tim.h"
#include "n32g45x_rcc.h"
#include "misc.h"

static volatile uint32_t uwTick = 0;

/**
 * @brief  初始化 TIM5, 设定毫秒中断间隔
 * @param  ms  中断间隔 (毫秒), 例如 ms=1 为 1ms, ms=10 为 10ms
 */
void TIM5_Init(uint16_t ms)
{
    TIM_TimeBaseInitType TIM_InitStructure;
    NVIC_InitType NVIC_InitStructure;

    RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_TIM5, ENABLE);

    /* TIM5_CLK = APB1(36MHz)×2 = 72MHz, PSC=71 → 1MHz 计数, ARR=ms×1000 → 溢出周期=ms */
    TIM_InitStructure.Period    = (uint32_t)ms * 1000 - 1;
    TIM_InitStructure.Prescaler = 72 - 1;
    TIM_InitStructure.ClkDiv    = TIM_CLK_DIV1;
    TIM_InitStructure.CntMode   = TIM_CNT_MODE_UP;
    TIM_InitStructure.RepetCnt  = 0;
    TIM_InitStructure.CapCh1FromCompEn    = false;
    TIM_InitStructure.CapCh2FromCompEn    = false;
    TIM_InitStructure.CapCh3FromCompEn    = false;
    TIM_InitStructure.CapCh4FromCompEn    = false;
    TIM_InitStructure.CapEtrClrFromCompEn = false;
    TIM_InitStructure.CapEtrSelFromTscEn  = false;
    TIM_InitTimeBase(TIM5, &TIM_InitStructure);

    TIM_ConfigInt(TIM5, TIM_INT_UPDATE, ENABLE);

    NVIC_InitStructure.NVIC_IRQChannel                   = TIM5_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority  = 0;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority         = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd                 = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    TIM_Enable(TIM5, ENABLE);
}

/**
 * @brief  初始化 TIM3, 设定 FOC 电流环频率
 * @param  freq_hz  电流环频率 (Hz), 例如 5000=5kHz, 10000=10kHz
 *                   TIM3_CLK=72MHz, PSC=71→1MHz, ARR=1e6/freq_hz-1
 */
void TIM3_Init_FOC(uint16_t freq_hz)
{
    TIM_TimeBaseInitType ti;
    uint32_t period;

    if (freq_hz == 0) freq_hz = 1000;  /* 安全默认值 */

    RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_TIM3, ENABLE);

    period = (1000000UL / freq_hz) - 1;
    if (period > 0xFFFF) period = 0xFFFF;  /* 限幅到 16-bit */

    TIM_InitTimBaseStruct(&ti);
    ti.Prescaler = 72 - 1;
    ti.Period    = (uint16_t)period;
    ti.ClkDiv    = 0;
    ti.CntMode   = TIM_CNT_MODE_UP;
    ti.RepetCnt  = 0;
    TIM_InitTimeBase(TIM3, &ti);

    TIM_ConfigInt(TIM3, TIM_INT_UPDATE, ENABLE);

    {
        NVIC_InitType nvic;
        nvic.NVIC_IRQChannel                   = TIM3_IRQn;
        nvic.NVIC_IRQChannelPreemptionPriority  = 2;
        nvic.NVIC_IRQChannelSubPriority         = 0;
        nvic.NVIC_IRQChannelCmd                 = ENABLE;
        NVIC_Init(&nvic);
    }

    TIM_Enable(TIM3, ENABLE);
}

void TIM4_Init_Velocity(void)
{
    TIM_TimeBaseInitType ti;

    RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_TIM4, ENABLE);

    TIM_InitTimBaseStruct(&ti);
    ti.Prescaler = 72 - 1;
    ti.Period    = 1000 - 1;   /* 1MHz / 1000 = 4kHz */
    ti.ClkDiv    = 0;
    ti.CntMode   = TIM_CNT_MODE_UP;
    ti.RepetCnt  = 0;
    TIM_InitTimeBase(TIM4, &ti);

    TIM_ConfigInt(TIM4, TIM_INT_UPDATE, ENABLE);

    {
        NVIC_InitType nvic;
        nvic.NVIC_IRQChannel                   = TIM4_IRQn;
        nvic.NVIC_IRQChannelPreemptionPriority  = 3;
        nvic.NVIC_IRQChannelSubPriority         = 0;
        nvic.NVIC_IRQChannelCmd                 = ENABLE;
        NVIC_Init(&nvic);
    }

    TIM_Enable(TIM4, ENABLE);
}

__weak void TIM4_IRQHandler_Callback(void)
{
    /* 由用户在 main 中重新定义 */
}

void TIM4_IRQHandler(void)
{
    if (TIM_GetIntStatus(TIM4, TIM_INT_UPDATE) != RESET) {
        TIM_ClrIntPendingBit(TIM4, TIM_INT_UPDATE);
        TIM4_IRQHandler_Callback();
    }
}

__weak void TIM3_IRQHandler_Callback(void)
{
    /* 由用户在 main 中重新定义 */
}

void TIM3_IRQHandler(void)
{
    if (TIM_GetIntStatus(TIM3, TIM_INT_UPDATE) != RESET) {
        TIM_ClrIntPendingBit(TIM3, TIM_INT_UPDATE);
        TIM3_IRQHandler_Callback();
    }
}

uint32_t GetTick(void)
{
    uint32_t tick;
    __disable_irq();
    tick = uwTick;
    __enable_irq();
    return tick;
}

void TIM5_IRQHandler_Callback(void)
{
    if (TIM_GetIntStatus(TIM5, TIM_INT_UPDATE) != RESET)
    {
        TIM_ClrIntPendingBit(TIM5, TIM_INT_UPDATE);
        uwTick++;
    }
}
