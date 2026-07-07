/*****************************************************************************
 * @file     adc.c
 * @brief    ADC 驱动 — 双 ADC 同步规则模式 + DMA 循环采样
 *           参考: FirmWare/examples/ADC/TIMTrigger_AutoInjection
 *
 *   M1: ADC1+ADC2(REG_SIMULT)  TIM1 CC1 触发  DMA1_CH1 → adc_buf_m1
 *     ADC1_IN1(PA0)=M1-A, ADC2_IN1(PA4)=M1-B
 *   M2: ADC3+ADC4(REG_SIMULT)  TIM8 CC1 触发  DMA2_CH5 → adc_buf_m2
 *     ADC3_IN1(PB11)=M2-A, ADC4_IN3(PB12)=M2-B
 *
 *   转换: I = ADC_value × 0.0040283 ? 8.25  [A]
 ****************************************************************************/

#include "adc.h"
#include "n32g45x_adc.h"
#include "n32g45x_dma.h"
#include "n32g45x_gpio.h"
#include "n32g45x_rcc.h"

#define ADC_CLK_DIV     RCC_ADCHCLK_DIV16
#define ADC_SMP_TIME    ADC_SAMP_TIME_28CYCLES5

#define ADC_TO_CURRENT  0.0040283f
#define ADC_OFFSET      8.25f

static volatile uint32_t adc_buf_m1 = 0;
static volatile uint32_t adc_buf_m2 = 0;

/* ========== GPIO ========== */

static void GPIO_ADC_Init(void)
{
    GPIO_InitType gi;
    GPIO_InitStruct(&gi);

    RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOA | RCC_APB2_PERIPH_GPIOB, ENABLE);

    gi.Pin       = GPIO_PIN_0 | GPIO_PIN_4;
    gi.GPIO_Mode = GPIO_Mode_AIN;
    GPIO_InitPeripheral(GPIOA, &gi);

    gi.Pin       = GPIO_PIN_11 | GPIO_PIN_12;
    GPIO_InitPeripheral(GPIOB, &gi);
}

/* ========== DMA ========== */

static void ADC_SyncPair_Init(ADC_Module* master, ADC_Module* slave,
                              uint32_t ext_trig,
                              uint8_t ch_master, uint8_t ch_slave)
{
    ADC_InitType ai;

    /* 主 ADC: 双同步模式, 外部触发, 单通道 */
    ADC_InitStruct(&ai);
    ai.WorkMode       = ADC_WORKMODE_REG_SIMULT;
    ai.MultiChEn      = DISABLE;
    ai.ContinueConvEn = DISABLE;
    ai.ExtTrigSelect  = ext_trig;
    ai.DatAlign       = ADC_DAT_ALIGN_R;
    ai.ChsNumber      = 1;
    ADC_Init(master, &ai);
    ADC_ConfigRegularChannel(master, ch_master, 1, ADC_SMP_TIME);
    ADC_EnableExternalTrigConv(master, ENABLE);

    /* 从 ADC: 独立模式, 同一外部触发, 各自独立通道 */
    ADC_InitStruct(&ai);
    ai.WorkMode       = ADC_WORKMODE_INDEPENDENT;
    ai.MultiChEn      = DISABLE;
    ai.ContinueConvEn = DISABLE;
    ai.ExtTrigSelect  = ext_trig;
    ai.DatAlign       = ADC_DAT_ALIGN_R;
    ai.ChsNumber      = 1;
    ADC_Init(slave, &ai);
    ADC_ConfigRegularChannel(slave, ch_slave, 1, ADC_SMP_TIME);
    ADC_EnableExternalTrigConv(slave, ENABLE);
}

static void ADC_Calib(ADC_Module* ADCx)
{
    ADC_Enable(ADCx, ENABLE);
    while (ADC_GetFlagStatusNew(ADCx, ADC_FLAG_RDY) == RESET) { }
    ADC_StartCalibration(ADCx);
    while (ADC_GetCalibrationStatus(ADCx)) { }
}

/* ========== 对外接口 ========== */

void ADC_Module_Init(void)
{
    RCC_EnableAHBPeriphClk(RCC_AHB_PERIPH_DMA1 | RCC_AHB_PERIPH_DMA2, ENABLE);
    RCC_EnableAHBPeriphClk(RCC_AHB_PERIPH_ADC1 | RCC_AHB_PERIPH_ADC2
                           | RCC_AHB_PERIPH_ADC3 | RCC_AHB_PERIPH_ADC4, ENABLE);
    ADC_ConfigClk(ADC_CTRL3_CKMOD_AHB, ADC_CLK_DIV);
    RCC_ConfigAdc1mClk(RCC_ADC1MCLK_SRC_HSE, RCC_ADC1MCLK_DIV8);

    GPIO_ADC_Init();

    /* M1: ADC1(主)+ADC2(从), TIM1 CC1 触发 */
    ADC_SyncPair_Init(ADC1, ADC2, ADC_EXT_TRIGCONV_T1_CC1,
                      ADC1_Channel_01_PA0, ADC2_Channel_01_PA4);

    /* M2: ADC3(主)+ADC4(从), TIM8 CC1 触发 */
    ADC_SyncPair_Init(ADC3, ADC4, ADC_EXT_TRIGCONV_T8_CC1,
                      ADC3_Channel_01_PB11, ADC4_Channel_03_PB12);

    /* 校准所有 ADC */
    ADC_Calib(ADC1);  ADC_Calib(ADC2);
    ADC_Calib(ADC3);  ADC_Calib(ADC4);

    /* DMA: 注意 PeriphAddr 需指向各自 ADC 的 DAT 寄存器 */
    /* DMA: 读 ADC1->DAT (32-bit, 低半字=ADC1, 高半字=ADC2) */
    DMA_DeInit(DMA1_CH1);
    {
        DMA_InitType di;
        DMA_StructInit(&di);
        di.PeriphAddr     = (uint32_t)&ADC1->DAT;
        di.MemAddr        = (uint32_t)&adc_buf_m1;
        di.Direction      = DMA_DIR_PERIPH_SRC;
        di.BufSize        = 1;
        di.PeriphInc      = DMA_PERIPH_INC_DISABLE;
        di.DMA_MemoryInc  = DMA_MEM_INC_DISABLE;
        di.PeriphDataSize = DMA_PERIPH_DATA_SIZE_WORD;
        di.MemDataSize    = DMA_MemoryDataSize_Word;
        di.CircularMode   = DMA_MODE_CIRCULAR;
        di.Priority       = DMA_PRIORITY_HIGH;
        di.Mem2Mem        = DMA_M2M_DISABLE;
        DMA_Init(DMA1_CH1, &di);
        DMA_EnableChannel(DMA1_CH1, ENABLE);
    }

    DMA_DeInit(DMA2_CH5);
    {
        DMA_InitType di;
        DMA_StructInit(&di);
        di.PeriphAddr     = (uint32_t)&ADC3->DAT;
        di.MemAddr        = (uint32_t)&adc_buf_m2;
        di.Direction      = DMA_DIR_PERIPH_SRC;
        di.BufSize        = 1;
        di.PeriphInc      = DMA_PERIPH_INC_DISABLE;
        di.DMA_MemoryInc  = DMA_MEM_INC_DISABLE;
        di.PeriphDataSize = DMA_PERIPH_DATA_SIZE_WORD;
        di.MemDataSize    = DMA_MemoryDataSize_Word;
        di.CircularMode   = DMA_MODE_CIRCULAR;
        di.Priority       = DMA_PRIORITY_HIGH;
        di.Mem2Mem        = DMA_M2M_DISABLE;
        DMA_Init(DMA2_CH5, &di);
        DMA_EnableChannel(DMA2_CH5, ENABLE);
    }

    ADC_EnableDMA(ADC1, ENABLE);
    ADC_EnableDMA(ADC3, ENABLE);
}

void get_phase_current(uint8_t motor, ABCPhaseData* phasecurrent)
{
    uint32_t raw;
    uint16_t val_a, val_b;

    if (phasecurrent == 0) return;

    if (motor == 1) {
        raw   = adc_buf_m1;
        val_a = (uint16_t)(raw & 0xFFFF);
        val_b = (uint16_t)(raw >> 16);
    } else if (motor == 2) {
        raw   = adc_buf_m2;
        val_a = (uint16_t)(raw & 0xFFFF);
        val_b = (uint16_t)(raw >> 16);
    } else {
        phasecurrent->a = 0.0f;
        phasecurrent->b = 0.0f;
        phasecurrent->c = 0.0f;
        return;
    }

    phasecurrent->a = (float)val_a * ADC_TO_CURRENT - ADC_OFFSET;
    phasecurrent->b = (float)val_b * ADC_TO_CURRENT - ADC_OFFSET;
    phasecurrent->c = -(phasecurrent->a + phasecurrent->b);
}
