#ifndef __IMU_H__
#define __IMU_H__

#include <stdint.h>

/* ATK-MS901M UART通讯帧数据最大长度 */
#define ATK_MS901M_FRAME_DAT_MAX_SIZE       28

/* ATK-MS901M主动上传帧ID */
#define ATK_MS901M_FRAME_ID_ATTITUDE        0x01
#define ATK_MS901M_FRAME_ID_QUAT            0x02
#define ATK_MS901M_FRAME_ID_GYRO_ACCE       0x03
#define ATK_MS901M_FRAME_ID_MAG             0x04
#define ATK_MS901M_FRAME_ID_BARO            0x05
#define ATK_MS901M_FRAME_ID_PORT            0x06

/* ATK-MS901M应答帧ID */
#define ATK_MS901M_FRAME_ID_REG_SAVE        0x00
#define ATK_MS901M_FRAME_ID_REG_SENCAL      0x01
#define ATK_MS901M_FRAME_ID_REG_SENSTA      0x02
#define ATK_MS901M_FRAME_ID_REG_GYROFSR     0x03
#define ATK_MS901M_FRAME_ID_REG_ACCFSR      0x04
#define ATK_MS901M_FRAME_ID_REG_GYROBW      0x05
#define ATK_MS901M_FRAME_ID_REG_ACCBW       0x06
#define ATK_MS901M_FRAME_ID_REG_BAUD        0x07
#define ATK_MS901M_FRAME_ID_REG_RETURNSET   0x08
#define ATK_MS901M_FRAME_ID_REG_RETURNSET2  0x09
#define ATK_MS901M_FRAME_ID_REG_RETURNRATE  0x0A
#define ATK_MS901M_FRAME_ID_REG_ALG         0x0B
#define ATK_MS901M_FRAME_ID_REG_ASM         0x0C
#define ATK_MS901M_FRAME_ID_REG_GAUCAL      0x0D
#define ATK_MS901M_FRAME_ID_REG_BAUCAL      0x0E
#define ATK_MS901M_FRAME_ID_REG_LEDOFF      0x0F
#define ATK_MS901M_FRAME_ID_REG_D0MODE      0x10
#define ATK_MS901M_FRAME_ID_REG_D1MODE      0x11
#define ATK_MS901M_FRAME_ID_REG_D2MODE      0x12
#define ATK_MS901M_FRAME_ID_REG_D3MODE      0x13
#define ATK_MS901M_FRAME_ID_REG_D1PULSE     0x16
#define ATK_MS901M_FRAME_ID_REG_D3PULSE     0x1A
#define ATK_MS901M_FRAME_ID_REG_D1PERIOD    0x1F
#define ATK_MS901M_FRAME_ID_REG_D3PERIOD    0x23
#define ATK_MS901M_FRAME_ID_REG_RESET       0x7F

#define ATK_MS901M_FRAME_ID_TYPE_UPLOAD     0
#define ATK_MS901M_FRAME_ID_TYPE_ACK        1

typedef struct { float roll; float pitch; float yaw; } atk_ms901m_attitude_data_t;
typedef struct { float q0; float q1; float q2; float q3; } atk_ms901m_quaternion_data_t;
typedef struct { struct { int16_t x, y, z; } raw; float x, y, z; } atk_ms901m_gyro_data_t;
typedef struct { struct { int16_t x, y, z; } raw; float x, y, z; } atk_ms901m_accelerometer_data_t;
typedef struct { int16_t x, y, z; float temperature; } atk_ms901m_magnetometer_data_t;
typedef struct { int32_t pressure, altitude; float temperature; } atk_ms901m_barometer_data_t;
typedef struct { uint16_t d0, d1, d2, d3; } atk_ms901m_port_data_t;

typedef enum { ATK_MS901M_LED_STATE_ON = 0x00, ATK_MS901M_LED_STATE_OFF = 0x01 } atk_ms901m_led_state_t;
typedef enum { ATK_MS901M_PORT_D0 = 0x00, ATK_MS901M_PORT_D1 = 0x01, ATK_MS901M_PORT_D2 = 0x02, ATK_MS901M_PORT_D3 = 0x03 } atk_ms901m_port_t;
typedef enum { ATK_MS901M_PORT_MODE_ANALOG_INPUT = 0x00, ATK_MS901M_PORT_MODE_INPUT = 0x01,
               ATK_MS901M_PORT_MODE_OUTPUT_HIGH = 0x02, ATK_MS901M_PORT_MODE_OUTPUT_LOW = 0x03,
               ATK_MS901M_PORT_MODE_OUTPUT_PWM = 0x04 } atk_ms901m_port_mode_t;

#define ATK_MS901M_EOK      0
#define ATK_MS901M_ERROR    1
#define ATK_MS901M_EINVAL   2
#define ATK_MS901M_ETIMEOUT 3

uint8_t atk_ms901m_init(void);
uint8_t atk_ms901m_get_attitude(atk_ms901m_attitude_data_t *attitude_dat, uint32_t timeout);
uint8_t atk_ms901m_get_quaternion(atk_ms901m_quaternion_data_t *quaternion_dat, uint32_t timeout);
uint8_t atk_ms901m_get_gyro_accelerometer(atk_ms901m_gyro_data_t *gyro_dat,
                                           atk_ms901m_accelerometer_data_t *accelerometer_dat, uint32_t timeout);
uint8_t atk_ms901m_get_magnetometer(atk_ms901m_magnetometer_data_t *magnetometer_dat, uint32_t timeout);
uint8_t atk_ms901m_get_barometer(atk_ms901m_barometer_data_t *barometer_dat, uint32_t timeout);

#endif
