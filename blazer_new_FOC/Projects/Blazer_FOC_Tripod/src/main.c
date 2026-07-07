/*****************************************************************************
 * @file     main.c
 * @brief    Blazer_FOC_Tripod — 全外设 + FOC 电流环 + VOFA
 ****************************************************************************/

#include "main.h"
#include "led.h"
#include "tim.h"
#include "uart.h"
#include "pwm.h"
#include "adc.h"
#include "spi.h"
#include "mt6701.h"
#include "vofa.h"
#include "FOC.h"
#include "IMU.h"

/* ========== 电流 ========== */
ABCPhaseData cur_m1 = {0.0f, 0.0f, 0.0f};
ABCPhaseData cur_m2 = {0.0f, 0.0f, 0.0f};

/* ========== DQ 电流反馈 ========== */
DQPhaseData idq_fb_m1 = {0.0f, 0.0f};
DQPhaseData idq_fb_m2 = {0.0f, 0.0f};
/* 注意: idq_ref_m1.q 即为 pid_v_m1.output, 无需额外变量 */

/* ========== DQ 电压 ========== */
DQPhaseData v_dq_m1 = {0.0f, 0.0f};
DQPhaseData v_dq_m2 = {0.0f, 0.0f};

/* ========== αβ 电压 ========== */
AlphaBetaData v_ab_m1 = {0.0f, 0.0f};
AlphaBetaData v_ab_m2 = {0.0f, 0.0f};

/* ========== ABC 电压 ========== */
ABCPhaseData v_abc_m1 = {0.0f, 0.0f, 0.0f};
ABCPhaseData v_abc_m2 = {0.0f, 0.0f, 0.0f};

/* ========== PID 状态与参数 ========== */
PID_struct pid_iq_m1 = {0.0f, 13.0f, 0.0f, 0.0f, 13.0f};
PID_struct pid_iq_m2 = {0.0f, 13.0f, 0.0f, 0.0f, 13.0f};
PID_struct pid_id_m1 = {0.0f, 13.0f, 0.0f, 0.0f, 13.0f};
PID_struct pid_id_m2 = {0.0f, 13.0f, 0.0f, 0.0f, 13.0f};
PID_param  pid_i_m1  = {0.5f, 0.03f, 0.0f};//为避免齿轮摩擦导致的啸叫，这里将带宽放低
PID_param  pid_i_m2  = {0.5f, 0.03f, 0.0f};

PID_struct pid_v_m1 = {0.0f, 1.0f, 0.0f, 0.0f, 0.8f};
PID_struct pid_v_m2 = {0.0f, 1.0f, 0.0f, 0.0f, 0.8f};
PID_param  pid_param_v_m1 = {0.04f, 0.0004f, 0.0f};
PID_param  pid_param_v_m2 = {0.025f, 0.0000f, 0.0f};

/* ========== 速度滑动平均滤波 ========== */
float vel_buf_m1[8];
float vel_buf_m2[8];
MovingAvg_struct vel_ma_m1, vel_ma_m2;

PID_struct pid_angle_m1 = {0.0f, 0.0f, 0.0f, 0.0f, 1500.0f};   /* M1 角度环输出限幅 ±180000 (≈ ±18°/s 速度参考) */
PID_struct pid_angle_m2 = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};         /* M2 不限幅 */
PID_param  pid_param_angle_m1 = {30.0f, 0.0f, 80.0f};
PID_param  pid_param_angle_m2 = {15.0f, 0.0f, 0.0f};

/* ========== 参考值 ========== */
float expect_angle_m1 = 0.0f;
float expect_angle_m2 = 0.0f;
float yaw_ref   = 0.0f;
float pitch_ref = 0.0f;

float count = 0.0000f;

/* ========== 编码器 ========== */
Angle_struct motor1_angle_data = {0.0, 0.0, 20.00, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 8.0, 0.0, 0.0, 0.0, 0};
Angle_struct motor2_angle_data = {0.0, 0.0, 16.00, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 2.5, 0.0, 0.0, 0.0, 0};
MT6701_Handle_t enc_m1, enc_m2;
float enc1_agc = 0.0f;
float enc2_agc = 0.0f;

/* ========== IMU ========== */
atk_ms901m_attitude_data_t imu_att = {0};
float imu_yaw = 0.0f, imu_pitch = 0.0f;

/* ========== 视觉跟踪 ========== */
float pixel_u = 320.0f;      /* 上位机写入的实时像素值 */
float pixel_v = 240.0f;
float track_u = 320.0f;      /* 跟踪用像素值，衰减时不受上位机覆写 */
float track_v = 240.0f;
float distance_D = 1.0f;
float is_founded = 0.0f;
float last_is_founded = 0.0f;
float last_yaw_target = 0.0f;
float last_pitch_target = 0.0f;

PID_struct pid_pixel_m1 = {0.00f, 50.0f, 0.0f, 0.0f, 100.0f};
PID_struct pid_pixel_m2 = {0.00f, 50.0f, 0.0f, 0.0f, 100.0f};
PID_param  pid_param_pixel_m1 = {0.5f, 0.000f, 5.0f};
PID_param  pid_param_pixel_m2 = {0.5f, 0.000f, 5.0f};

float vel_ref_m1 = 0.0f, vel_ref_m2 = 0.0f;
float err_u = 0.0f, err_v = 0.0f;

/* ========== FOC 调度标志 ========== */
volatile uint32_t foc_flag = 0;
volatile uint32_t vel_flag = 0;

#define VOLTAGE_COEFF    0.0625f
#define PIXEL_DECAY      0.0f    /* 像素误差衰减系数，每 10ms */

int main(void)
{
    uint32_t tick;

    LED_Init();
    UART2_Init();
    PWM_Init();
    ADC_Module_Init();
    SPI3_Init();

    MT6701_Init(&enc_m1, 1);
    MT6701_Init(&enc_m2, 2);

    UART4_Init();                /* IMU 串口 */
    atk_ms901m_init();           /* IMU 初始化 */

    TIM5_Init(1);
    TIM3_Init_FOC(10000);     /* 10kHz FOC 电流环 */
    TIM4_Init_Velocity();    /* 1kHz 速度环 */

    /* 初始化速度滑动平均滤波（窗口 16，对应 ~1.6ms @10kHz） */
    MovingAvg_Init(&vel_ma_m1, vel_buf_m1, 4);
    MovingAvg_Init(&vel_ma_m2, vel_buf_m2, 4);

    /* ---- VOFA 发送 22 个变量 ---- */
    float* tx_vars[21] = {
        &idq_fb_m1.d, &idq_fb_m1.q,                 /*  0-1  M1 DQ 电流 */
        &idq_fb_m2.d, &idq_fb_m2.q,                 /*  2-3  M2 DQ 电流 */
        &v_dq_m1.d, &v_dq_m1.q,                     /*  4-5  M1 DQ 电压 */
        &v_dq_m2.d, &v_dq_m2.q,                     /*  6-7  M2 DQ 电压 */
        &motor1_angle_data.mechaic_angle,           /*  8 M1 机械角度 */
        &motor1_angle_data.velocity_filtered,         /*  9 M1 滤波后速度 */
        &motor2_angle_data.mechaic_angle,            /* 10 M2 机械角度 */
        &motor2_angle_data.velocity_filtered,         /* 11 M2 滤波后速度 */
        &count,                                       /* 12 时间计数 */
        &enc1_agc,                                    /* 13 M1 磁场 AGC */
        &enc2_agc,                                    /* 14 M2 磁场 AGC */
        &imu_yaw,                                     /* 15 IMU 偏航角 */
        &imu_pitch,                                   /* 16 IMU 俯仰角 */
        &pixel_u,                                     /* 17 像素 u */
        &pixel_v,                                     /* 18 像素 v */
        &distance_D,                                  /* 19 距离 D */
        &is_founded,                                  /* 20 目标标志 */
    };

    float* cmd_table[36] = {
        &pid_v_m1.output,
        &motor1_angle_data.first_angle,
        &pid_i_m1.Kp, &pid_i_m1.Ki,
        &pid_param_v_m1.Kp, &pid_param_v_m1.Ki, &pid_param_v_m1.Kd,
        &pid_angle_m1.output,
        &pid_param_angle_m1.Kp, &pid_param_angle_m1.Ki, &pid_param_angle_m1.Kd,
        &expect_angle_m1,
        &motor2_angle_data.first_angle,
        &pid_v_m2.output,
        &pid_i_m2.Kp, &pid_i_m2.Ki,
        &pid_param_v_m2.Kp, &pid_param_v_m2.Ki, &pid_param_v_m2.Kd,
        &pid_angle_m2.output,
        &pid_param_angle_m2.Kp, &pid_param_angle_m2.Ki, &pid_param_angle_m2.Kd,
        &expect_angle_m2, &yaw_ref, &pitch_ref,
        &count, &count, &count, &count, &count, &count,  /* 填充 6 个无效位 (0x1A~0x1F) */
        &pixel_u, &pixel_v, &distance_D, &is_founded      /* 0x20~0x23 */
    };

    Complete_frame_struct vofa_frame;
    VOFA_RX_init(&vofa_frame);
    VOFA_DMA_Init();
    VofaAuto_Init(tx_vars, 21);

    /* FOC 在主循环中由标志位触发, 主循环调度 FOC + 速度环 + 角度环 + VOFA + LED */
    {
        uint32_t tick_led = GetTick();
        uint32_t tick_ang = GetTick();
        while (1)
        {
            if (foc_flag) {
                foc_flag = 0;
				
				{
				    MT6701_Angle_t a1 = MT6701_ReadAngle(&enc_m1);
				    MT6701_Angle_t a2 = MT6701_ReadAngle(&enc_m2);
				    motor1_angle_data.angle = a1.angle_deg;
				    motor2_angle_data.angle = a2.angle_deg;
				    enc1_agc = (float)a1.agc_value;
				    enc2_agc = (float)a2.agc_value;
				}

                {
                    DQPhaseData idq_ref_m1 = { pid_v_m1.output, 0.0f };
                    DQPhaseData idq_ref_m2 = { pid_v_m2.output, 0.0f };
                    FOC_current_loop(1, &cur_m1, &motor1_angle_data,
                                     &idq_ref_m1, &idq_fb_m1,
                                     &pid_i_m1, &pid_i_m1,
                                     &pid_id_m1, &pid_iq_m1,
                                     &v_ab_m1, &v_dq_m1, &v_abc_m1,
                                     VOLTAGE_COEFF);

                    FOC_current_loop(2, &cur_m2, &motor2_angle_data,
                                     &idq_ref_m2, &idq_fb_m2,
                                     &pid_i_m2, &pid_i_m2,
                                     &pid_id_m2, &pid_iq_m2,
                                     &v_ab_m2, &v_dq_m2, &v_abc_m2,
                                     VOLTAGE_COEFF);

                    /* 速度滑动平均滤波（与电流环同步），结果存入 velocity_filtered */
                    motor1_angle_data.velocity_filtered = MovingAvg_Update(&vel_ma_m1, motor1_angle_data.velocity);
                    motor2_angle_data.velocity_filtered = MovingAvg_Update(&vel_ma_m2, motor2_angle_data.velocity);
                }
            }

            /* 100Hz 角度环（每 10ms 执行一次） */
            if (GetTick() - tick_ang >= 10) {
                tick_ang = GetTick();

                /* 读取 IMU 姿态角 */
                if (atk_ms901m_get_attitude(&imu_att, 1) == ATK_MS901M_EOK) {
                    imu_yaw   = imu_att.yaw;
                    imu_pitch = imu_att.pitch;
                }

                /* 像素误差环始终接管外环控制 */
                {
                    float target_v = 240.0f - 11.54f / 1.0f;

                    
                   

                    if (is_founded > 0.5f) {
                        /* === 发现目标：实时像素误差 === */
                        err_u = pixel_u - 320.0f;
                        err_v = pixel_v - target_v;
                        last_is_founded = 1.0f;
                    } else {
                        /* === 未发现目标：保持最后误差并衰减至 0 === */
                        if (last_is_founded > 0.5f) {
                            last_is_founded = 0.0f;
                        }
                        err_u *= PIXEL_DECAY;
                        err_v *= PIXEL_DECAY;
                    }

                    PID_out(err_u, &pid_pixel_m1, &pid_param_pixel_m1);
                    PID_out(err_v, &pid_pixel_m2, &pid_param_pixel_m2);

                    vel_ref_m1 = pid_pixel_m1.output;
                    vel_ref_m2 = pid_pixel_m2.output;

                    /* Pitch 限位：只阻止继续朝极限方向运动，允许回中 */
                    if (imu_pitch > 10.0f && vel_ref_m2 > 0.0f) vel_ref_m2 = 0.0f;
                    if (imu_pitch < -55.0f && vel_ref_m2 < 0.0f) vel_ref_m2 = 0.0f;
                }

                /* 角度环（暂时注释，后续可能启用） */
                /*  ── Yaw (M1): 就近原则 ──
                {
                    float err = expect_angle_m1 - motor1_angle_data.mechaic_angle;
                    err = normalize_angle(err);
                    PID_out(err, &pid_angle_m1, &pid_param_angle_m1);
                }
                ── Pitch (M2): IMU 姿态角闭环 ──
                {
                    float err = expect_angle_m2 - imu_pitch;
                    err = normalize_angle(err);
                    PID_out(err, &pid_angle_m2, &pid_param_angle_m2);
                } */
            }

            if (vel_flag) {
                vel_flag = 0;
				count += 0.001f;
                /* 速度环：在追踪模式下像素 PID 直接驱动，否则由角度环驱动 */
                PID_out(vel_ref_m1 - motor1_angle_data.velocity_filtered, &pid_v_m1, &pid_param_v_m1);
                PID_out(vel_ref_m2 - motor2_angle_data.velocity_filtered, &pid_v_m2, &pid_param_v_m2);
            }

            processing_rx_buff(&vofa_frame, cmd_table);

            if (GetTick() - tick_led >= 500) {
                tick_led = GetTick();
                LED_TOGGLE();
            }
        }
    }
}

/* TIM3 中断 — 仅置 FOC 标志 */
void TIM3_IRQHandler_Callback(void)
{
    foc_flag = 1;
}

/* TIM4 1kHz 中断 — 仅置速度环标志 */
void TIM4_IRQHandler_Callback(void)
{
    vel_flag = 1;
}
