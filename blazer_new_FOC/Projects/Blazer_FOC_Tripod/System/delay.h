/*****************************************************************************
 * @file     delay.h
 * @brief    阻塞延时 (软件循环, 调试或初始化阶段备用)
 ****************************************************************************/

#ifndef __DELAY_H__
#define __DELAY_H__

#include <stdint.h>

/**
 * @brief  软件阻塞延时
 * @param  count  循环次数 (144MHz 下 0x2FFFFF ≈ 0.28s)
 */
void Delay(uint32_t count);

#endif /* __DELAY_H__ */
