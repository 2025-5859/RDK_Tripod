/*****************************************************************************
 * @file     spi.c
 * @brief    SPI3 驱动 — 主模式, 软件片选, 16-bit 数据宽度
 *           参考: FirmWare/SPI/FullDuplex_SoftNSS
 *           SCK=PB3, MISO=PB4 (禁用 JTAG 释放 PB3/PB4)
 *           CS1=PC12, CS2=PB2 (软件 GPIO)
 ****************************************************************************/

#include "spi.h"
#include "n32g45x_spi.h"
#include "n32g45x_gpio.h"
#include "n32g45x_rcc.h"

/* ========== SPI3 初始化 ========== */

void SPI3_Init(void)
{
    SPI_InitType si;
    GPIO_InitType gi;

    /* 时钟: SPI3(APB1=36MHz), GPIOA/B/C/D(APB2), AFIO */
    RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_SPI3, ENABLE);
    RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_GPIOA | RCC_APB2_PERIPH_GPIOB
                            | RCC_APB2_PERIPH_GPIOC | RCC_APB2_PERIPH_GPIOD
                            | RCC_APB2_PERIPH_AFIO, ENABLE);

    /* 禁用 JTAG, 保留 SWD: 释放 PB3(JTDO)/PB4(NJTRST) 给 SPI3 */
    GPIO_ConfigPinRemap(GPIO_RMP_SW_JTAG_SW_ENABLE, ENABLE);

    /* ---- PB3(SCK) 复用推挽, PB4(MISO) 浮空输入 ---- */
    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_3;
    gi.GPIO_Mode  = GPIO_Mode_AF_PP;
    gi.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOB, &gi);

    gi.Pin        = GPIO_PIN_4;
    gi.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_InitPeripheral(GPIOB, &gi);

    /* ---- CS1(PC12), CS2(PD2) 推挽输出, 初始高电平(释放) ---- */
    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_12;
    gi.GPIO_Mode  = GPIO_Mode_Out_PP;
    gi.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOC, &gi);
    GPIOC->POD |= GPIO_PIN_12;   /* 初始高: 释放 */

    GPIO_InitStruct(&gi);
    gi.Pin        = GPIO_PIN_2;
    gi.GPIO_Mode  = GPIO_Mode_Out_PP;
    gi.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitPeripheral(GPIOD, &gi);
    GPIOD->POD |= GPIO_PIN_2;    /* 初始高: 释放 */

    /* ---- SPI3 配置: 主模式, 16-bit, 软件 NSS, CPOL=0 CPHA=1, /8=4.5MHz ---- */
    SPI_InitStruct(&si);
    si.DataDirection = SPI_DIR_DOUBLELINE_FULLDUPLEX;
    si.SpiMode       = SPI_MODE_MASTER;
    si.DataLen       = SPI_DATA_SIZE_16BITS;
    si.CLKPOL        = SPI_CLKPOL_LOW;
    si.CLKPHA        = SPI_CLKPHA_SECOND_EDGE;
    si.NSS           = SPI_NSS_SOFT;
    si.BaudRatePres  = SPI_BR_PRESCALER_8;
    si.FirstBit      = SPI_FB_MSB;
    si.CRCPoly       = 7;
    SPI_Init(SPI3, &si);

    SPI_Enable(SPI3, ENABLE);
}

/* ========== 16-bit 读写 ========== */

uint16_t SPI3_ReadWrite16(uint16_t data)
{
    while (SPI_I2S_GetStatus(SPI3, SPI_I2S_TE_FLAG) == RESET) { }
    SPI_I2S_TransmitData(SPI3, data);
    while (SPI_I2S_GetStatus(SPI3, SPI_I2S_RNE_FLAG) == RESET) { }
    return SPI_I2S_ReceiveData(SPI3);
}

/* ========== 软件片选 ========== */

void SPI3_CS1_Set(void) { GPIOC->POD |=  GPIO_PIN_12; }
void SPI3_CS1_Clr(void) { GPIOC->POD &= ~GPIO_PIN_12; }
void SPI3_CS2_Set(void) { GPIOD->POD |=  GPIO_PIN_2;  }
void SPI3_CS2_Clr(void) { GPIOD->POD &= ~GPIO_PIN_2;  }
