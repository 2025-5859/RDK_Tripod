#ifndef __FOC_H__
#define __FOC_H__

#include <math.h>
#include "Var_definition.h"

/******************************************************************************/


// utility defines
#define _2_SQRT3 1.15470053838
#define _SQRT3 1.73205080757
#define _1_SQRT3 0.57735026919
#define _SQRT3_2 0.86602540378
#define _SQRT2 1.41421356237
#define _120_D2R 2.09439510239
#define _PI 3.14159265359
#define _PI_2 1.57079632679
#define _PI_3 1.0471975512
#define _2PI 6.28318530718
#define _3PI_2 4.71238898038
#define _PI_6 0.52359877559
#define DEG_TO_RAD 0.01745329252f
#define RAD_TO_DEG 57.295779513f



#define PWM_Period  0.00005
/******************************************************************************/

/* ========== 函数声明 ========== */

float normalize_angle(float angle);


void PID_out(float error,PID_struct* pid_data ,PID_param* pid_param);


float angle_transform(float angle, float first_angle);

//得到电角度
void angle_data_update(Angle_struct* angle_data);


void lowpass_filter(float * value, Lowpass_struct* data);

void MovingAvg_Init(MovingAvg_struct* ma, float* buf, uint16_t window);
float MovingAvg_Update(MovingAvg_struct* ma, float input);

void Clarke_Park_Transform(ABCPhaseData* abcphasedata, 
                           Angle_struct* angle_data, 
                           AlphaBetaData* alphabetadata,
                           DQPhaseData* dqphasedata);				 

/**
 * @brief 反变换 (Inverse Park Transform)
 * @param p_v_dq 指向DQ轴电压结构体的指针
 * @param p_trig 指向已预计算好的三角函数结构体的指针
 * @param p_valpha_beta 指向Alpha-Beta轴电压结构体的指针，用于存储结果
 */
void Inverse_Clarke_Park_Transform(DQPhaseData* dqphasedata, 
							AlphaBetaData* alphabetadata,
                           Angle_struct* angle_data,
                           ABCPhaseData* abcphasedata);

float Sector_Control(uint8_t motor, AlphaBetaData* alphabetavoltage);

void FOC_current_loop(uint8_t motor,
                      ABCPhaseData* cur,
                      Angle_struct* angle,
                      DQPhaseData* idq_ref,
                      DQPhaseData* idq_fb,
                      PID_param* pid_d,
                      PID_param* pid_q,
                      PID_struct* pid_d_out,
                      PID_struct* pid_q_out,
                      AlphaBetaData* v_ab,
                      DQPhaseData* v_dq,
                      ABCPhaseData* v_abc,
                      float voltage_coeff);

#endif
