/*****************************************************************************
 * @file     spi.h
 * @brief    SPI3 驱动 — 主模式, 软件片选, 16-bit 数据宽度
 *           引脚: SCK=PB3, MISO=PB4 (禁用 JTAG 释放)
 *           片选: CS1=PC12(软件), CS2=PB2(软件)
 ****************************************************************************/

#ifndef __SPI_H__
#define __SPI_H__

#include <stdint.h>

/* ---- SPI3 底层读写 ---- */
void SPI3_Init(void);
uint16_t SPI3_ReadWrite16(uint16_t data);

/* ---- 软件片选 ---- */
void SPI3_CS1_Set(void);
void SPI3_CS1_Clr(void);
void SPI3_CS2_Set(void);
void SPI3_CS2_Clr(void);

#endif /* __SPI_H__ */
