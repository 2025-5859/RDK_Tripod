/*****************************************************************************
 * @file     mt6701.c
 * @brief    MT6701 磁编码器驱动 — 逻辑移植自 motor/Hardware/MT6701.c
 *           SPI 层适配 N32G45x SPI3 (16-bit, 软件片选)
 ****************************************************************************/

#include "mt6701.h"
#include "spi.h"

#define MT6701_RAW_MAX     16384.0f
#define MT6701_ANGLE_MAX   360.0f

/* 简单微秒延时 (144MHz → 约 144 个循环 ≈ 1μs) */
static void Delay_us(uint32_t us)
{
    for (volatile uint32_t i = 0; i < us * 144; i++) {
        /* 空转等待 */
    }
}

/**
 * @brief 从 SPI 读取 24 位原始数据 (14 位角度 + 4 位状态 + 6 位 CRC)
 */
static uint32_t MT6701_ReadRaw24(MT6701_Handle_t* handle)
{
    uint16_t data1, data2;
    uint32_t raw24 = 0;

    /* 片选 */
    if (handle->cs_id == 1)
        SPI3_CS1_Clr();
    else
        SPI3_CS2_Clr();
    Delay_us(1);

    /* 两帧 16-bit: data1=高16位, data2=低16位(含填充) */
    data1 = SPI3_ReadWrite16(0xFFFF);
    data2 = SPI3_ReadWrite16(0xFFFF);

    /* 合并: data1[15:0]<<8 + data2[15:8] → 24-bit */
    raw24 = ((uint32_t)data1 << 8) | ((data2 >> 8) & 0xFF);

    /* 释放片选 */
    if (handle->cs_id == 1)
        SPI3_CS1_Set();
    else
        SPI3_CS2_Set();

    return raw24;
}

void MT6701_Init(MT6701_Handle_t* handle, uint8_t cs_id)
{
    if (handle == 0) return;
    handle->cs_id = cs_id;
}

MT6701_Angle_t MT6701_ReadAngle(MT6701_Handle_t* handle)
{
    MT6701_Angle_t result = {0};
    uint32_t raw24;
    uint16_t raw_angle_temp;
    uint8_t status;

    if (handle == 0) {
        result.is_valid = 0;
        return result;
    }

    raw24 = MT6701_ReadRaw24(handle);

    /* 14 位角度 (bit 23-10) */
    raw_angle_temp  = (uint16_t)((raw24 >> 10) & 0x3FFF);
    result.raw_angle = raw_angle_temp;

    /* 4 位磁场状态 (bit 17-14) */
    status = (uint8_t)((raw24 >> 6) & 0x0F);
    switch (status & 0x03) {
        case 0x01: result.magnetic_strong = 1; break;
        case 0x02: result.magnetic_weak   = 1; break;
        default: break;
    }

    /* 转浮点角度 -180~180 */
    float angle_0_360 = (result.raw_angle * MT6701_ANGLE_MAX) / MT6701_RAW_MAX;
    result.angle_deg  = (angle_0_360 > 180.0f) ? (angle_0_360 - 360.0f) : angle_0_360;

    result.is_valid = 1;
    return result;
}

float MT6701_GetAngle(MT6701_Handle_t* handle)
{
    MT6701_Angle_t angle = MT6701_ReadAngle(handle);
    return angle.is_valid ? angle.angle_deg : 0.0f;
}

uint8_t MT6701_IsConnected(MT6701_Handle_t* handle)
{
    MT6701_Angle_t angle = MT6701_ReadAngle(handle);
    return angle.is_valid;
}
