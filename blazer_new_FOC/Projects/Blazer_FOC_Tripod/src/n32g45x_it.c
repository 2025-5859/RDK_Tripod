/*****************************************************************************
 * @file     n32g45x_it.c
 * @brief    中断服务函数实现
 ****************************************************************************/

#include "n32g45x_it.h"
#include "tim.h"

/* ========== Cortex-M4 系统异常 ========== */

void NMI_Handler(void)            { }
void HardFault_Handler(void)      { while (1); }
void MemManage_Handler(void)      { while (1); }
void BusFault_Handler(void)       { while (1); }
void UsageFault_Handler(void)     { while (1); }
void SVC_Handler(void)            { }
void DebugMon_Handler(void)       { }
void PendSV_Handler(void)         { }
void SysTick_Handler(void)        { }

/* ========== 外设中断 ========== */

void TIM5_IRQHandler(void)
{
    TIM5_IRQHandler_Callback();
}
