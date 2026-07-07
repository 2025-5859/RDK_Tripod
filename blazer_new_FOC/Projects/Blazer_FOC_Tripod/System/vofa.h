/*****************************************************************************
 * @file     vofa.h
 * @brief    VOFA+ 上位机通信驱动 — DMA 自主轮转发送
 *           发送: DMA1_CH7 TC 中断驱动, 每帧完成自动更新缓冲并重载
 *           接收: USART2 RX 中断 → FIFO → 状态机解析
 ****************************************************************************/

#ifndef __VOFA_H__
#define __VOFA_H__

#include <stdint.h>

#define VOFA_REC_LEN      256
#define VOFA_MAX_VARS     30

/* ---- 接收状态机 ---- */
typedef enum {
    STATE_IDIE,
    STATE_HEADER,
    STATE_CMD,
    STATE_LEN,
    STATE_DATA,
    STATE_TAIL,
} VOFAState;

typedef struct {
    VOFAState state;
    uint8_t complete_frame[4];
    uint8_t frame_cmd;
    uint8_t data_length;
    uint8_t data_index;
} Complete_frame_struct;

typedef struct {
    uint8_t rxbuff[VOFA_REC_LEN];
    uint8_t write_ptr;
    uint8_t read_ptr;
    uint8_t current_length;
} VOFA_FIFO;

/* ---- 发送器接口（DMA 自主轮转） ---- */
int  VofaAuto_Init(float* var_ptr_list[], uint16_t var_count);
void VofaAuto_SetEnable(uint8_t enable);
void VofaAuto_ForceUpdate(void);
void VofaAuto_GetStats(uint32_t* frames, uint32_t* updates, uint32_t* errors);

/* ---- 接收接口 ---- */
uint8_t VOFA_FIFO_write(VOFA_FIFO* queue, uint8_t data_to_write);
uint8_t VOFA_FIFO_read(VOFA_FIFO* queue, uint8_t* data_to_read);
void processing_rx_buff(Complete_frame_struct* frame, float* cmd_table[]);
void processing_single_byte(Complete_frame_struct* frame, float* cmd_table[], uint8_t byte);
void VOFA_RX_init(Complete_frame_struct* frame);
int  get_the_rx_data(Complete_frame_struct* frame, float* cmd_table[]);

/* ---- 整体初始化 ---- */
void VOFA_DMA_Init(void);

#endif /* __VOFA_H__ */
