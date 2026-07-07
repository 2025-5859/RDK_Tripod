/*****************************************************************************
 * @file     mt6701.h
 * @brief    MT6701 磁编码器驱动
 *           接口移植自 motor/Hardware/MT6701.h, SPI 层适配 N32G45x SPI3
 ****************************************************************************/

#ifndef __MT6701_H__
#define __MT6701_H__

#include <stdint.h>

/* 角度读取结果结构体 */
typedef struct {
    float angle_deg;         // 角度值, 范围 -180.0 ~ +180.0
    uint16_t raw_angle;      // 原始 14 位角度值
    uint16_t agc_value;      // AGC 值 (磁场强度)
    uint8_t is_valid;        // 通信及数据是否有效 (使用 uint8_t 替代 bool)
    uint8_t magnetic_weak;   // 磁场过弱
    uint8_t magnetic_strong; // 磁场过强
} MT6701_Angle_t;

/* 设备句柄 */
typedef struct {
    uint8_t cs_id;           // 片选: 1=PC12(CS1), 2=PB2(CS2)
} MT6701_Handle_t;

/* API */
void MT6701_Init(MT6701_Handle_t* handle, uint8_t cs_id);
MT6701_Angle_t MT6701_ReadAngle(MT6701_Handle_t* handle);
float MT6701_GetAngle(MT6701_Handle_t* handle);
uint8_t MT6701_IsConnected(MT6701_Handle_t* handle);

#endif /* __MT6701_H__ */
