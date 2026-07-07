/*****************************************************************************
 * @file     vofa.c
 * @brief    VOFA+ 驱动 — DMA 自主轮转发送 + USART2 中断接收
 *           DMA1_CH7: 由 TC 中断驱动, 每次传输完成自动更新变量缓冲并重载
 *           无需主循环调用发送函数
 ****************************************************************************/

#include "vofa.h"
#include "n32g45x_usart.h"
#include "n32g45x_dma.h"
#include "n32g45x_rcc.h"
#include "misc.h"
#include <string.h>

/* ============ 发送器 ============ */

#define VOFA_MAX_VARS_INTERNAL  40
#define USART2_DR_ADDR          (USART2_BASE + 0x04)
#define VOFA_DMA_TX_CH          DMA1_CH7

static const uint8_t VOFA_FRAME_TAIL[4] = {0x00, 0x00, 0x80, 0x7F};

typedef struct {
    float* var_ptrs[VOFA_MAX_VARS_INTERNAL];
    uint8_t  frame_buffer[VOFA_MAX_VARS_INTERNAL * 4 + 4];
    uint16_t var_count;
    uint16_t bytes_per_frame;
    uint8_t  is_active;
    uint32_t frame_counter;
    uint32_t update_counter;
    uint32_t error_count;
} VofaAutoSync_t;

static VofaAutoSync_t vofa_auto = {0};

static void Vofa_UpdateBuffer(void)
{
    uint8_t* buffer = vofa_auto.frame_buffer;
    for (uint16_t i = 0; i < vofa_auto.var_count; i++) {
        float* value_ptr = vofa_auto.var_ptrs[i];
        if (value_ptr != 0) {
            union { float f; uint8_t b[4]; } conv;
            conv.f = *value_ptr;
            buffer[0] = conv.b[0];
            buffer[1] = conv.b[1];
            buffer[2] = conv.b[2];
            buffer[3] = conv.b[3];
        } else {
            buffer[0] = 0xFE; buffer[1] = 0xFE;
            buffer[2] = 0xFE; buffer[3] = 0xFE;
            vofa_auto.error_count++;
        }
        buffer += 4;
    }
    vofa_auto.update_counter++;
}

static void Vofa_DMA_StartFrame(void)
{
    DMA_InitType dma;

    DMA_DeInit(VOFA_DMA_TX_CH);
    DMA_StructInit(&dma);

    dma.PeriphAddr     = USART2_DR_ADDR;
    dma.MemAddr        = (uint32_t)vofa_auto.frame_buffer;
    dma.Direction      = DMA_DIR_PERIPH_DST;
    dma.BufSize        = vofa_auto.bytes_per_frame;
    dma.PeriphInc      = DMA_PERIPH_INC_DISABLE;
    dma.DMA_MemoryInc  = DMA_MEM_INC_ENABLE;
    dma.PeriphDataSize = DMA_PERIPH_DATA_SIZE_BYTE;
    dma.MemDataSize    = DMA_MemoryDataSize_Byte;
    dma.CircularMode   = DMA_MODE_NORMAL;
    dma.Priority       = DMA_PRIORITY_HIGH;
    dma.Mem2Mem        = DMA_M2M_DISABLE;
    DMA_Init(VOFA_DMA_TX_CH, &dma);

    /* 使能 TC 中断并启动 */
    DMA_ConfigInt(VOFA_DMA_TX_CH, DMA_INT_TXC, ENABLE);
    DMA_EnableChannel(VOFA_DMA_TX_CH, ENABLE);
}

/* ============ DMA1_CH7 TC 中断服务 ============ */

void DMA1_Channel7_IRQHandler(void)
{
    if (DMA_GetIntStatus(DMA1_INT_TXC7, DMA1) != RESET) {
        DMA_ClrIntPendingBit(DMA1_INT_TXC7, DMA1);

        if (vofa_auto.is_active && vofa_auto.var_count > 0) {
            /* 更新缓冲区: 扫描所有注册变量指针, 读取当前值 */
            Vofa_UpdateBuffer();
            vofa_auto.frame_counter++;

            /* 重载计数器 → 立即开始下一帧传输 */
            DMA_SetCurrDataCounter(VOFA_DMA_TX_CH, vofa_auto.bytes_per_frame);
            DMA_EnableChannel(VOFA_DMA_TX_CH, ENABLE);
        }
    }
}

/* ============ 发送器接口 ============ */

int VofaAuto_Init(float* var_ptr_list[], uint16_t var_count)
{
    if (var_count == 0 || var_count > VOFA_MAX_VARS_INTERNAL) return -1;
    vofa_auto.var_count = var_count;
    for (uint16_t i = 0; i < var_count; i++) {
        if (var_ptr_list[i] == 0) return -2;
        vofa_auto.var_ptrs[i] = var_ptr_list[i];
    }
    vofa_auto.bytes_per_frame = var_count * 4 + 4;

    /* 帧尾预填充 */
    uint8_t* tail = &vofa_auto.frame_buffer[var_count * 4];
    for (int i = 0; i < 4; i++) tail[i] = VOFA_FRAME_TAIL[i];

    vofa_auto.is_active    = 1;
    vofa_auto.frame_counter  = 0;
    vofa_auto.update_counter = 0;
    vofa_auto.error_count    = 0;

    /* 初始缓冲 → 启动 DMA 轮转 */
    Vofa_UpdateBuffer();
    Vofa_DMA_StartFrame();
    return 0;
}

void VofaAuto_SetEnable(uint8_t enable)
{
    vofa_auto.is_active = enable ? 1 : 0;
    if (enable && vofa_auto.var_count > 0) {
        Vofa_UpdateBuffer();
        Vofa_DMA_StartFrame();
    } else {
        DMA_EnableChannel(VOFA_DMA_TX_CH, DISABLE);
    }
}

void VofaAuto_ForceUpdate(void)
{
    if (vofa_auto.var_count > 0) Vofa_UpdateBuffer();
}

void VofaAuto_GetStats(uint32_t* frames, uint32_t* updates, uint32_t* errors)
{
    if (frames)  *frames  = vofa_auto.frame_counter;
    if (updates) *updates = vofa_auto.update_counter;
    if (errors)  *errors  = vofa_auto.error_count;
}

/* ============ 接收 (中断式 FIFO) ============ */

static VOFA_FIFO the_queue;

uint8_t VOFA_FIFO_write(VOFA_FIFO* queue, uint8_t data_to_write)
{
    if (queue->current_length >= VOFA_REC_LEN) return 0;
    queue->rxbuff[queue->write_ptr] = data_to_write;
    if (queue->write_ptr >= VOFA_REC_LEN - 1)
        queue->write_ptr = 0;
    else
        queue->write_ptr++;
    queue->current_length++;
    return 1;
}

uint8_t VOFA_FIFO_read(VOFA_FIFO* queue, uint8_t* data_to_read)
{
    if (queue->current_length == 0) return 0;
    *data_to_read = queue->rxbuff[queue->read_ptr];
    if (queue->read_ptr >= VOFA_REC_LEN - 1)
        queue->read_ptr = 0;
    else
        queue->read_ptr++;
    queue->current_length--;
    return 1;
}

/* ============ USART2 中断服务 ============ */

void USART2_IRQHandler(void)
{
    if (USART_GetIntStatus(USART2, USART_INT_RXDNE) != RESET) {
        uint8_t rx_data = USART_ReceiveData(USART2);
        VOFA_FIFO_write(&the_queue, rx_data);
        USART_ClrIntPendingBit(USART2, USART_INT_RXDNE);
    }
}

/* ============ 解析状态机 ============ */

void processing_rx_buff(Complete_frame_struct* frame, float* cmd_table[])
{
    uint8_t byte;
    while (VOFA_FIFO_read(&the_queue, &byte)) {
        processing_single_byte(frame, cmd_table, byte);
    }
}

void processing_single_byte(Complete_frame_struct* frame, float* cmd_table[], uint8_t byte)
{
    switch (frame->state) {
        case STATE_IDIE:
            if (byte == 0xAA) {
                frame->state = STATE_HEADER;
                frame->data_index = 0;
            }
            break;
        case STATE_HEADER:
            frame->frame_cmd = byte;
            frame->state = STATE_CMD;
            break;
        case STATE_CMD:
            frame->data_length = byte;
            frame->state = STATE_DATA;
            break;
        case STATE_DATA:
            frame->complete_frame[frame->data_index] = byte;
            if (frame->data_index >= frame->data_length - 1) {
                frame->state = STATE_TAIL;
            } else {
                frame->data_index++;
            }
            break;
        case STATE_TAIL:
            if (byte == 0x0D) {
                get_the_rx_data(frame, cmd_table);
                frame->state = STATE_IDIE;
            } else {
                frame->state = STATE_IDIE;
            }
            frame->data_index = 0;
            break;
    }
}

int get_the_rx_data(Complete_frame_struct* frame, float* cmd_table[])
{
    if (cmd_table == 0 || cmd_table[frame->frame_cmd] == 0) return -1;
    union { float f; uint8_t b[4]; } conv;
    conv.b[0] = frame->complete_frame[0];
    conv.b[1] = frame->complete_frame[1];
    conv.b[2] = frame->complete_frame[2];
    conv.b[3] = frame->complete_frame[3];
    *cmd_table[frame->frame_cmd] = conv.f;
    return 0;
}

void VOFA_RX_init(Complete_frame_struct* frame)
{
    memset(&the_queue, 0, sizeof(the_queue));
    frame->data_index  = 0;
    frame->data_length = 0;
    frame->state = STATE_IDIE;
}

/* ============ USART2 + DMA 整体初始化 ============ */

void VOFA_DMA_Init(void)
{
    /* 使能 DMA1 时钟 */
    RCC_EnableAHBPeriphClk(RCC_AHB_PERIPH_DMA1, ENABLE);

    /* 使能 USART2 DMA TX 请求 */
    USART_EnableDMA(USART2, USART_DMAREQ_TX, ENABLE);

    /* 使能 USART2 RX 中断 */
    USART_ConfigInt(USART2, USART_INT_RXDNE, ENABLE);

    /* NVIC: USART2 RX 中断 */
    {
        NVIC_InitType nvic;
        nvic.NVIC_IRQChannel                   = USART2_IRQn;
        nvic.NVIC_IRQChannelPreemptionPriority  = 1;
        nvic.NVIC_IRQChannelSubPriority         = 0;
        nvic.NVIC_IRQChannelCmd                 = ENABLE;
        NVIC_Init(&nvic);
    }

    /* NVIC: DMA1_CH7 TC 中断 */
    {
        NVIC_InitType nvic;
        nvic.NVIC_IRQChannel                   = DMA1_Channel7_IRQn;
        nvic.NVIC_IRQChannelPreemptionPriority  = 0;
        nvic.NVIC_IRQChannelSubPriority         = 0;
        nvic.NVIC_IRQChannelCmd                 = ENABLE;
        NVIC_Init(&nvic);
    }
}
