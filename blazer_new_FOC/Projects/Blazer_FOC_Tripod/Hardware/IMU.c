#include "IMU.h"
#include "uart.h"
#include "n32g45x_usart.h"

#define ATK_MS901M_UART_RX_FIFO_BUF_SIZE        512

static struct
{
    uint8_t buf[ATK_MS901M_UART_RX_FIFO_BUF_SIZE];
    uint16_t reader;
    uint16_t writer;
} g_uart_rx_fifo;

void atk_ms901m_uart_send(uint8_t dat)
{
    UART4_SendByte(dat);
}

uint8_t atk_ms901m_uart_rx_fifo_write(uint8_t dat)
{
    g_uart_rx_fifo.buf[g_uart_rx_fifo.writer] = dat;
    g_uart_rx_fifo.writer = (g_uart_rx_fifo.writer + 1) % ATK_MS901M_UART_RX_FIFO_BUF_SIZE;
    return 0;
}

uint16_t atk_ms901m_uart_rx_fifo_read(uint8_t *dat, uint16_t len)
{
    uint16_t fifo_usage;
    uint16_t i;

    if (g_uart_rx_fifo.writer >= g_uart_rx_fifo.reader)
        fifo_usage = g_uart_rx_fifo.writer - g_uart_rx_fifo.reader;
    else
        fifo_usage = ATK_MS901M_UART_RX_FIFO_BUF_SIZE - g_uart_rx_fifo.reader + g_uart_rx_fifo.writer;

    if (len > fifo_usage)
        len = fifo_usage;

    for (i = 0; i < len; i++)
    {
        dat[i] = g_uart_rx_fifo.buf[g_uart_rx_fifo.reader];
        g_uart_rx_fifo.reader = (g_uart_rx_fifo.reader + 1) % ATK_MS901M_UART_RX_FIFO_BUF_SIZE;
    }
    return len;
}

void UART4_IRQHandler(void)
{
    if (USART_GetIntStatus(UART4, USART_INT_RXDNE) != RESET)
    {
        uint8_t rx_data = USART_ReceiveData(UART4);
        atk_ms901m_uart_rx_fifo_write(rx_data);
        USART_ClrIntPendingBit(UART4, USART_INT_RXDNE);
    }
}

#define UART_IMU_RX_SIZE                256

#define ATK_MS901M_FRAME_HEAD_L             0x55
#define ATK_MS901M_FRAME_HEAD_UPLOAD_H      0x55
#define ATK_MS901M_FRAME_HEAD_ACK_H         0xAF

#define ATK_MS901M_READ_REG_ID(id)         (id | 0x80)
#define ATK_MS901M_WRITE_REG_ID(id)        (id)

typedef struct
{
    uint8_t head_l;
    uint8_t head_h;
    uint8_t id;
    uint8_t len;
    uint8_t dat[ATK_MS901M_FRAME_DAT_MAX_SIZE];
    uint8_t check_sum;
} atk_ms901m_frame_t;

typedef enum
{
    wait_for_head_l = 0x00,
    wait_for_head_h = 0x01,
    wait_for_id     = 0x02,
    wait_for_len    = 0x04,
    wait_for_dat    = 0x08,
    wait_for_sum    = 0x16,
} atk_ms901m_handle_state_t;

static const uint16_t g_atk_ms901m_gyro_fsr_table[4] = {250, 500, 1000, 2000};
static const uint8_t g_atk_ms901m_accelerometer_fsr_table[4] = {2, 4, 8, 16};

static struct
{
    uint8_t gyro;
    uint8_t accelerometer;
} g_atk_ms901m_fsr;

static uint8_t atk_ms901m_get_frame_by_id(atk_ms901m_frame_t *frame, uint8_t id, uint8_t id_type, uint32_t timeout)
{
    uint8_t dat;
    atk_ms901m_handle_state_t handle_state = wait_for_head_l;
    uint8_t dat_index = 0;
    uint16_t timeout_index = 0;

    while (1)
    {
        if (timeout == 0)
            return ATK_MS901M_ETIMEOUT;

        if (atk_ms901m_uart_rx_fifo_read(&dat, 1) == 0)
        {
            timeout_index++;
            if (timeout_index == 1000) { timeout_index = 0; timeout--; }
            continue;
        }

        switch (handle_state)
        {
            case wait_for_head_l:
                if (dat == ATK_MS901M_FRAME_HEAD_L)
                {
                    frame->head_l = dat;
                    frame->check_sum = frame->head_l;
                    handle_state = wait_for_head_h;
                }
                else { handle_state = wait_for_head_l; }
                break;
            case wait_for_head_h:
                switch (id_type)
                {
                    case ATK_MS901M_FRAME_ID_TYPE_UPLOAD:
                        if (dat == ATK_MS901M_FRAME_HEAD_UPLOAD_H)
                        {
                            frame->head_h = dat;
                            frame->check_sum += frame->head_h;
                            handle_state = wait_for_id;
                        }
                        else { handle_state = wait_for_head_l; }
                        break;
                    case ATK_MS901M_FRAME_ID_TYPE_ACK:
                        if (dat == ATK_MS901M_FRAME_HEAD_ACK_H)
                        {
                            frame->head_h = dat;
                            frame->check_sum += frame->head_h;
                            handle_state = wait_for_id;
                        }
                        else { handle_state = wait_for_head_l; }
                        break;
                    default: return ATK_MS901M_EINVAL;
                }
                break;
            case wait_for_id:
                if (dat == id)
                {
                    frame->id = dat;
                    frame->check_sum += frame->id;
                    handle_state = wait_for_len;
                }
                else { handle_state = wait_for_head_l; }
                break;
            case wait_for_len:
                if (dat > ATK_MS901M_FRAME_DAT_MAX_SIZE) { handle_state = wait_for_head_l; }
                else
                {
                    frame->len = dat;
                    frame->check_sum += frame->len;
                    handle_state = (frame->len == 0) ? wait_for_sum : wait_for_dat;
                }
                break;
            case wait_for_dat:
                frame->dat[dat_index] = dat;
                frame->check_sum += frame->dat[dat_index];
                dat_index++;
                if (dat_index == frame->len) { dat_index = 0; handle_state = wait_for_sum; }
                break;
            case wait_for_sum:
                if (dat == frame->check_sum) return ATK_MS901M_EOK;
                handle_state = wait_for_head_l;
                break;
            default: handle_state = wait_for_head_l; break;
        }

        timeout_index++;
        if (timeout_index == 1000) { timeout_index = 0; timeout--; }
    }
}

uint8_t atk_ms901m_read_reg_by_id(uint8_t id, uint8_t *dat, uint32_t timeout)
{
    uint8_t buf[7];
    uint8_t ret;
    atk_ms901m_frame_t frame = {0};
    uint8_t dat_index;

    buf[0] = ATK_MS901M_FRAME_HEAD_L;
    buf[1] = ATK_MS901M_FRAME_HEAD_ACK_H;
    buf[2] = ATK_MS901M_READ_REG_ID(id);
    buf[3] = 1;
    buf[4] = 0;
    buf[5] = buf[0] + buf[1] + buf[2] + buf[3] + buf[4];
    UART4_SendArray(buf, 6);
    ret = atk_ms901m_get_frame_by_id(&frame, id, ATK_MS901M_FRAME_ID_TYPE_ACK, timeout);
    if (ret != ATK_MS901M_EOK) return 0;

    for (dat_index = 0; dat_index < frame.len; dat_index++)
        dat[dat_index] = frame.dat[dat_index];
    return frame.len;
}

uint8_t atk_ms901m_write_reg_by_id(uint8_t id, uint8_t len, uint8_t *dat)
{
    uint8_t buf[7];
    buf[0] = ATK_MS901M_FRAME_HEAD_L;
    buf[1] = ATK_MS901M_FRAME_HEAD_ACK_H;
    buf[2] = ATK_MS901M_WRITE_REG_ID(id);
    buf[3] = len;
    if (len == 1)
    {
        buf[4] = dat[0];
        buf[5] = buf[0] + buf[1] + buf[2] + buf[3] + buf[4];
        UART4_SendArray(buf, 6);
    }
    else if (len == 2)
    {
        buf[4] = dat[0];
        buf[5] = dat[1];
        buf[6] = buf[0] + buf[1] + buf[2] + buf[3] + buf[4] + buf[5];
        UART4_SendArray(buf, 7);
    }
    else { return ATK_MS901M_EINVAL; }
    return ATK_MS901M_EOK;
}

uint8_t atk_ms901m_init(void)
{
    uint8_t ret;
    ret = atk_ms901m_read_reg_by_id(ATK_MS901M_FRAME_ID_REG_GYROFSR, &g_atk_ms901m_fsr.gyro, 100);
    if (ret == 0) return ATK_MS901M_ERROR;
    ret = atk_ms901m_read_reg_by_id(ATK_MS901M_FRAME_ID_REG_ACCFSR, &g_atk_ms901m_fsr.accelerometer, 100);
    if (ret == 0) return ATK_MS901M_ERROR;
    return ATK_MS901M_EOK;
}

uint8_t atk_ms901m_get_attitude(atk_ms901m_attitude_data_t *attitude_dat, uint32_t timeout)
{
    uint8_t ret;
    atk_ms901m_frame_t frame = {0};
    if (attitude_dat == 0) return ATK_MS901M_ERROR;

    ret = atk_ms901m_get_frame_by_id(&frame, ATK_MS901M_FRAME_ID_ATTITUDE, ATK_MS901M_FRAME_ID_TYPE_UPLOAD, timeout);
    if (ret != ATK_MS901M_EOK) return ATK_MS901M_EINVAL;

    attitude_dat->roll  = (float)((int16_t)(frame.dat[1] << 8) | frame.dat[0]) / 32768 * 180;
    attitude_dat->pitch = (float)((int16_t)(frame.dat[3] << 8) | frame.dat[2]) / 32768 * 180;
    attitude_dat->yaw   = (float)((int16_t)(frame.dat[5] << 8) | frame.dat[4]) / 32768 * 180;
    return ATK_MS901M_EOK;
}

uint8_t atk_ms901m_get_quaternion(atk_ms901m_quaternion_data_t *quaternion_dat, uint32_t timeout)
{
    uint8_t ret;
    atk_ms901m_frame_t frame = {0};
    if (quaternion_dat == 0) return ATK_MS901M_ERROR;
    ret = atk_ms901m_get_frame_by_id(&frame, ATK_MS901M_FRAME_ID_QUAT, ATK_MS901M_FRAME_ID_TYPE_UPLOAD, timeout);
    if (ret != ATK_MS901M_EOK) return ATK_MS901M_ERROR;
    quaternion_dat->q0 = (float)((int16_t)(frame.dat[1] << 8) | frame.dat[0]) / 32768;
    quaternion_dat->q1 = (float)((int16_t)(frame.dat[3] << 8) | frame.dat[2]) / 32768;
    quaternion_dat->q2 = (float)((int16_t)(frame.dat[5] << 8) | frame.dat[4]) / 32768;
    quaternion_dat->q3 = (float)((int16_t)(frame.dat[7] << 8) | frame.dat[6]) / 32768;
    return ATK_MS901M_EOK;
}

uint8_t atk_ms901m_get_gyro_accelerometer(atk_ms901m_gyro_data_t *gyro_dat,
                                          atk_ms901m_accelerometer_data_t *accelerometer_dat, uint32_t timeout)
{
    uint8_t ret;
    atk_ms901m_frame_t frame = {0};
    if ((gyro_dat == 0) && (accelerometer_dat == 0)) return ATK_MS901M_ERROR;
    ret = atk_ms901m_get_frame_by_id(&frame, ATK_MS901M_FRAME_ID_GYRO_ACCE, ATK_MS901M_FRAME_ID_TYPE_UPLOAD, timeout);
    if (ret != ATK_MS901M_EOK) return ATK_MS901M_ERROR;

    if (gyro_dat != 0)
    {
        gyro_dat->raw.x = (int16_t)(frame.dat[7] << 8) | frame.dat[6];
        gyro_dat->raw.y = (int16_t)(frame.dat[9] << 8) | frame.dat[8];
        gyro_dat->raw.z = (int16_t)(frame.dat[11] << 8) | frame.dat[10];
        gyro_dat->x = (float)gyro_dat->raw.x / 32768 * g_atk_ms901m_gyro_fsr_table[g_atk_ms901m_fsr.gyro];
        gyro_dat->y = (float)gyro_dat->raw.y / 32768 * g_atk_ms901m_gyro_fsr_table[g_atk_ms901m_fsr.gyro];
        gyro_dat->z = (float)gyro_dat->raw.z / 32768 * g_atk_ms901m_gyro_fsr_table[g_atk_ms901m_fsr.gyro];
    }
    if (accelerometer_dat != 0)
    {
        accelerometer_dat->raw.x = (int16_t)(frame.dat[1] << 8) | frame.dat[0];
        accelerometer_dat->raw.y = (int16_t)(frame.dat[3] << 8) | frame.dat[2];
        accelerometer_dat->raw.z = (int16_t)(frame.dat[5] << 8) | frame.dat[4];
        accelerometer_dat->x = (float)accelerometer_dat->raw.x / 32768 * g_atk_ms901m_accelerometer_fsr_table[g_atk_ms901m_fsr.accelerometer] * 9.8f;
        accelerometer_dat->y = (float)accelerometer_dat->raw.y / 32768 * g_atk_ms901m_accelerometer_fsr_table[g_atk_ms901m_fsr.accelerometer] * 9.8f;
        accelerometer_dat->z = (float)accelerometer_dat->raw.z / 32768 * g_atk_ms901m_accelerometer_fsr_table[g_atk_ms901m_fsr.accelerometer] * 9.8f;
    }
    return ATK_MS901M_EOK;
}

uint8_t atk_ms901m_get_magnetometer(atk_ms901m_magnetometer_data_t *magnetometer_dat, uint32_t timeout)
{
    uint8_t ret;
    atk_ms901m_frame_t frame = {0};
    if (magnetometer_dat == 0) return ATK_MS901M_ERROR;
    ret = atk_ms901m_get_frame_by_id(&frame, ATK_MS901M_FRAME_ID_MAG, ATK_MS901M_FRAME_ID_TYPE_UPLOAD, timeout);
    if (ret != ATK_MS901M_EOK) return ATK_MS901M_ERROR;
    magnetometer_dat->x = (int16_t)(frame.dat[1] << 8) | frame.dat[0];
    magnetometer_dat->y = (int16_t)(frame.dat[3] << 8) | frame.dat[2];
    magnetometer_dat->z = (int16_t)(frame.dat[5] << 8) | frame.dat[4];
    magnetometer_dat->temperature = (float)((int16_t)(frame.dat[7] << 8) | frame.dat[6]) / 100;
    return ATK_MS901M_EOK;
}

uint8_t atk_ms901m_get_barometer(atk_ms901m_barometer_data_t *barometer_dat, uint32_t timeout)
{
    uint8_t ret;
    atk_ms901m_frame_t frame = {0};
    if (barometer_dat == 0) return ATK_MS901M_ERROR;
    ret = atk_ms901m_get_frame_by_id(&frame, ATK_MS901M_FRAME_ID_BARO, ATK_MS901M_FRAME_ID_TYPE_UPLOAD, timeout);
    if (ret != ATK_MS901M_EOK) return ATK_MS901M_ERROR;
    barometer_dat->pressure    = (int32_t)(frame.dat[3] << 24) | (frame.dat[2] << 16) | (frame.dat[1] << 8) | frame.dat[0];
    barometer_dat->altitude    = (int32_t)(frame.dat[7] << 24) | (frame.dat[6] << 16) | (frame.dat[5] << 8) | frame.dat[4];
    barometer_dat->temperature = (float)((int16_t)(frame.dat[9] << 8) | frame.dat[8]) / 100;
    return ATK_MS901M_EOK;
}
