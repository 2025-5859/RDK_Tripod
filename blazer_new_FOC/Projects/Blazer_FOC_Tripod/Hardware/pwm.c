/*****************************************************************************
 * @file     pwm.c
 * @brief    TIM1/TIM8 互补 PWM 驱动 (20kHz, ~500ns 死区, 7200 步分辨率)
 *           参考: FirmWare/TIM/6Steps 例程的 N32G45x 标准库 API
 *           M1(TIM1) 引脚: PA8(1) PB13(1N)  PA9(2) PB14(2N)  PA10(3) PB15(3N)
 *           M2(TIM8) 引脚: PC6(1) PA7(1N)   PC7(2) PB0(2N)   PC8(3) PB1(3N)
 ****************************************************************************/

#include "pwm.h"
#include "n32g45x_tim.h"
#include "n32g45x_gpio.h"
#include "n32g45x_rcc.h"

/* TIM1/TIM8 时钟 = APB2 = 144MHz, PSC=0
   中心对齐模式: 144MHz / 2 / (3599+1) = 20kHz
   3600 步分辨率, 约 11.8 位 */
#define PWM_PERIOD      3600UL
#define PWM_ARR         (PWM_PERIOD - 1)

/* 死区: DTG=0x1D → 29×6.94ns ≈ 201ns @ 144MHz (DTG[7:5]=000) */
#define PWM_DTG         0x1D

/* ========== GPIO 初始化 ========== */

static void GPIO_M1_Init(void)
{
    GPIO_InitType gi;

    RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOA | RCC_APB2_PERIPH_GPIOB
                            | RCC_APB2_PERIPH_AFIO, ENABLE);

    /* M1 高侧: PA8(1/U), PA9(2/V), PA10(3/W) */
    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10;
    gi.GPIO_Mode  = GPIO_Mode_AF_PP;
    gi.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOA, &gi);

    /* M1 低侧: PB13(1N/U), PB14(2N/V), PB15(3N/W) */
    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    gi.GPIO_Mode  = GPIO_Mode_AF_PP;
    gi.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOB, &gi);
}

static void GPIO_M2_Init(void)
{
    GPIO_InitType gi;

    RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOC | RCC_APB2_PERIPH_GPIOA
                            | RCC_APB2_PERIPH_GPIOB | RCC_APB2_PERIPH_AFIO, ENABLE);

    /* M2 高侧: PC6(1/U), PC7(2/V), PC8(3/W) */
    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_6 | GPIO_PIN_7 | GPIO_PIN_8;
    gi.GPIO_Mode  = GPIO_Mode_AF_PP;
    gi.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOC, &gi);

    /* M2 低侧: PA7(1N/U), PB0(2N/V), PB1(3N/W) */
    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_7;
    gi.GPIO_Mode  = GPIO_Mode_AF_PP;
    gi.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOA, &gi);

    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_0 | GPIO_PIN_1;
    gi.GPIO_Mode  = GPIO_Mode_AF_PP;
    gi.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOB, &gi);
}

/* ========== 单定时器初始化 ========== */

static void TIMx_Init(TIM_Module* TIMx)
{
    TIM_TimeBaseInitType ti;
    OCInitType oi;
    TIM_BDTRInitType bdtr;

    /* ---- 时基: 144MHz, PSC=0, ARR=7199, 向上计数 ---- */
    /* 中心对齐模式: 144MHz, PSC=0, ARR=3599 → 20kHz */
    TIM_InitTimBaseStruct(&ti);
    ti.Prescaler = 0;
    ti.CntMode   = TIM_CNT_MODE_CENTER_ALIGN3;
    ti.Period    = PWM_ARR;
    ti.ClkDiv    = 0;
    ti.RepetCnt  = 0;
    TIM_InitTimeBase(TIMx, &ti);

    /* ---- 通道 1 (U 相): PWM1, 互补输出使能, 初始占空比 0 ---- */
    TIM_InitOcStruct(&oi);
    oi.OcMode       = TIM_OCMODE_PWM1;
    oi.OutputState  = TIM_OUTPUT_STATE_ENABLE;
    oi.OutputNState = TIM_OUTPUT_NSTATE_ENABLE;
    oi.Pulse        = 0;
    oi.OcPolarity   = TIM_OC_POLARITY_HIGH;
    oi.OcNPolarity  = TIM_OCN_POLARITY_HIGH;
    oi.OcIdleState  = TIM_OC_IDLE_STATE_SET;
    oi.OcNIdleState = TIM_OCN_IDLE_STATE_SET;
    TIM_InitOc1(TIMx, &oi);

    /* ---- 通道 2 (V 相) ---- */
    TIM_InitOcStruct(&oi);
    oi.OcMode       = TIM_OCMODE_PWM1;
    oi.OutputState  = TIM_OUTPUT_STATE_ENABLE;
    oi.OutputNState = TIM_OUTPUT_NSTATE_ENABLE;
    oi.Pulse        = 0;
    oi.OcPolarity   = TIM_OC_POLARITY_HIGH;
    oi.OcNPolarity  = TIM_OCN_POLARITY_HIGH;
    oi.OcIdleState  = TIM_OC_IDLE_STATE_SET;
    oi.OcNIdleState = TIM_OCN_IDLE_STATE_SET;
    TIM_InitOc2(TIMx, &oi);

    /* ---- 通道 3 (W 相) ---- */
    TIM_InitOcStruct(&oi);
    oi.OcMode       = TIM_OCMODE_PWM1;
    oi.OutputState  = TIM_OUTPUT_STATE_ENABLE;
    oi.OutputNState = TIM_OUTPUT_NSTATE_ENABLE;
    oi.Pulse        = 0;
    oi.OcPolarity   = TIM_OC_POLARITY_HIGH;
    oi.OcNPolarity  = TIM_OCN_POLARITY_HIGH;
    oi.OcIdleState  = TIM_OC_IDLE_STATE_SET;
    oi.OcNIdleState = TIM_OCN_IDLE_STATE_SET;
    TIM_InitOc3(TIMx, &oi);

    /* ---- 死区/刹车/自动输出 ---- */
    TIM_InitBkdtStruct(&bdtr);
    bdtr.OssrState       = TIM_OSSR_STATE_ENABLE;
    bdtr.OssiState       = TIM_OSSI_STATE_ENABLE;
    bdtr.LockLevel       = TIM_LOCK_LEVEL_OFF;
    bdtr.DeadTime        = PWM_DTG;
    bdtr.Break           = TIM_BREAK_IN_DISABLE;
    bdtr.BreakPolarity   = TIM_BREAK_POLARITY_HIGH;
    bdtr.AutomaticOutput = TIM_AUTO_OUTPUT_ENABLE;
    TIM_ConfigBkdt(TIMx, &bdtr);

    /* 使能预装载控制 */
    TIM_EnableCapCmpPreloadControl(TIMx, ENABLE);

    /* 使能主输出 (MOE) 并启动 */
    TIM_Enable(TIMx, ENABLE);
    TIM_EnableCtrlPwmOutputs(TIMx, ENABLE);
}

/* ========== 对外接口 ========== */

void PWM_Init(void)
{
    RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_TIM1 | RCC_APB2_PERIPH_TIM8, ENABLE);

    GPIO_M1_Init();
    GPIO_M2_Init();

    TIMx_Init(TIM1);
    TIMx_Init(TIM8);
}

void motor_update(uint8_t motor, uint8_t channel, float duty_cycles)
{
    TIM_Module* tim;
    volatile uint16_t* ccr;

    if (motor == 1)
        tim = TIM1;
    else if (motor == 2)
        tim = TIM8;
    else
        return;

    if (duty_cycles < 0.0f)  duty_cycles = 0.0f;
    if (duty_cycles > 1.0f)  duty_cycles = 1.0f;
    uint32_t cmp = (uint32_t)(duty_cycles * (float)PWM_PERIOD);

    switch (channel) {
        case 1:  ccr = &tim->CCDAT1; break;
        case 2:  ccr = &tim->CCDAT2; break;
        case 3:  ccr = &tim->CCDAT3; break;
        default: return;
    }

    *ccr = cmp;
}
