#include <math.h>
#include "arm_math.h"
#include "adc.h"
#include "FOC.h"
#include "pwm.h"

#define PI_3	 1.047197551f
#define SQRT_3				   1.7320508076f
#define TWO_SQRT_3			   1.1547005384f
#define ONE_SQRT_3			   0.5773502692f
#define VOLTAGE_COFFCIENT	0.0625f
//母线电压值
float voltage_power_supply = 24;


/* ========== 3. 核心工具函数 ========== */
/**
 * @brief 将任意角度归一化到[0, 2π)范围
 * @param angle_rad 输入角度（弧度），任意值
 * @return 归一化到[0, 2π)的角度（弧度）
 */
float normalize_angle(float angle) {
    /* 方法1：循环减法（适用于任意值，包括极大值） */
    while (angle >= 180) {
        angle -= 360;
    }
    while (angle < -180) {
        angle += 360;
    }
    return angle;
    
    /* 方法2：fmod函数（需要数学库，但更高效）
    #include <math.h>
    angle_rad = fmodf(angle_rad, _2PI);
    return (angle_rad >= 0.0f) ? angle_rad : (angle_rad + _2PI);
    */
}





//所有的PID控制统一调用这个函数
void PID_out(float error,PID_struct* pid_data ,PID_param* pid_param)
{
	float P_out = pid_param->Kp * error; //比例
	
	
	pid_data->integal += pid_param->Ki * error; //积分
	
	
	if(pid_data->integal > pid_data->integal_limit)//积分限幅
	{
		pid_data->integal = pid_data->integal_limit;
	}
	if(pid_data->integal < -(pid_data->integal_limit))
	{
		pid_data->integal = -(pid_data->integal_limit);
	}
	
	
	float d_out = pid_param->Kd * (error - pid_data->last_error);//微分
	pid_data->last_error = error;
	
	
	pid_data->output = P_out + pid_data->integal + d_out;
	
	/* 输出限幅 */
	if (pid_data->output_limit > 0.0f) {
	    if (pid_data->output > pid_data->output_limit)
	        pid_data->output = pid_data->output_limit;
	    if (pid_data->output < -pid_data->output_limit)
	        pid_data->output = -pid_data->output_limit;
	}
}

float angle_transform(float angle, float first_angle)
{
	float ele_angle;
	ele_angle = (angle - first_angle)*(-7);
	//由于编码器的极性相反这里必须加一个负号，之前就因为没考虑到这个就卡住好久
	return ele_angle;
}

//角度数据迭代。
void angle_data_update(Angle_struct* angle_data)
{
	//扇区宽度，为什么要定扇区，因为云台齿轮减速，而编码器直接连接电机，编码器测得的角度并不是机械角度
	//所以要给扇区计数来累加得到真正机械角度
	float sector_width = 360.0f / angle_data->reduction_ratio;
	//电角度，需要先减去零点对齐值
	float ele_angle = angle_transform(angle_data->angle,angle_data->first_angle);
	//角度限制在-180,180
	angle_data -> ele_angle = normalize_angle(ele_angle);
	
	//首次调用保护：last_angle=0 可能导致假扇区跳变，跳过扇区检测和速度计算
	uint8_t is_first = !(angle_data->first_update);  // 快照首次标志
	
	if(!is_first)
	{
		//扇区增减逻辑（仅非首次执行）
		if(angle_data->angle - angle_data->last_angle > 180.0f)
		{
			angle_data->sector -= 1;
		}
		if(angle_data->angle - angle_data->last_angle < -180.0f)
		{
			angle_data->sector += 1;
		}
	}
	else
	{
		//首次：标记已初始化，速度置零防止尖峰
		angle_data->first_update = 1;
		angle_data->velocity = 0.0f;
	}
	
	//计算三角函数（DSP 加速）
	arm_sin_cos_f32(angle_data->ele_angle, &angle_data->sin, &angle_data->cos);
	//机械角度（保持不变）
	angle_data ->mechaic_angle = -(angle_data->angle / angle_data->reduction_ratio + angle_data->sector *sector_width);
	angle_data ->mechaic_angle = normalize_angle(angle_data ->mechaic_angle);
	
	if(!is_first)
	{
		//速度计算（非首次）
		angle_data ->velocity = (angle_data ->mechaic_angle-angle_data ->last_mechaic_angle);
		if(angle_data ->velocity > 180.0f)
		{
			angle_data ->velocity -= 360.0f;
		}
		if(angle_data ->velocity < -180.0f)
		{
			angle_data ->velocity += 360.0f;
		}
		angle_data ->velocity *=  10000.0f;
	}
	
	angle_data ->last_mechaic_angle = angle_data -> mechaic_angle;
	angle_data ->last_angle = angle_data -> angle;
}


/* ========== 低通滤波 ========== */

//低通滤波
void lowpass_filter(float * value, Lowpass_struct* data)
{
	*value = (1-data->filter_param)*(*value) + data->filter_param * data->the_last_value;
	data->the_last_value = *value;
}

/* ========== 滑动平均滤波 ========== */

void MovingAvg_Init(MovingAvg_struct* ma, float* buf, uint16_t window)
{
    ma->buffer = buf;
    ma->window = window;
    ma->index  = 0;
    ma->sum    = 0.0f;
    ma->filled = 0;
    for (uint16_t i = 0; i < window; i++) buf[i] = 0.0f;
}

float MovingAvg_Update(MovingAvg_struct* ma, float input)
{
    ma->sum -= ma->buffer[ma->index];
    ma->buffer[ma->index] = input;
    ma->sum += input;
    ma->index++;
    if (ma->index >= ma->window) {
        ma->index = 0;
        ma->filled = 1;
    }
    return ma->sum / (float)(ma->filled ? ma->window : ma->index);
}






void Clarke_Park_Transform(ABCPhaseData* abcphasedata, 
                           Angle_struct* angle_data, 
                           AlphaBetaData* alphabetadata,
                           DQPhaseData* dqphasedata) {
    // 修正后的等幅值克拉克变换 (系数 K = 2/3)
    // I_alpha = (2/3) * [I_a - 0.5*I_b - 0.5*I_c]
    // I_beta  = (2/3) * [ (sqrt(3)/2)*I_b - (sqrt(3)/2)*I_c ]
    // 由于 Ia + Ib + Ic = 0，可化简，但直接计算更通用。
    const float k = 2.0f / 3.0f; // 等幅值变换系数
    const float sqrt3_2 = 0.86602540378f; // sqrt(3)/2

    alphabetadata->alpha = k * (abcphasedata->a 
                              - 0.5f * abcphasedata->b 
                              - 0.5f * abcphasedata->c);
    alphabetadata->beta  = k * sqrt3_2 * (abcphasedata->b - abcphasedata->c);

    // Park变换部分保持不变（公式正确）
    dqphasedata->d = alphabetadata->alpha * angle_data->cos + alphabetadata->beta * angle_data->sin;
    dqphasedata->q = -alphabetadata->alpha * angle_data->sin + alphabetadata->beta * angle_data->cos;
}
						 

/**
 * @brief 反变换 (Inverse Park Transform)
 * @param p_v_dq 指向DQ轴电压结构体的指针
 * @param p_trig 指向已预计算好的三角函数结构体的指针
 * @param p_valpha_beta 指向Alpha-Beta轴电压结构体的指针，用于存储结果
 */
void Inverse_Clarke_Park_Transform(DQPhaseData* dqphasedata, 
							AlphaBetaData* alphabetadata,
                           Angle_struct* angle_data,
                           ABCPhaseData* abcphasedata) {
    /* 
     * 反帕克变换公式：
     * Valpha = Vd * cosθ - Vq * sinθ
     * Vbeta  = Vd * sinθ + Vq * cosθ
     */
    alphabetadata->alpha = (dqphasedata->d * angle_data->cos) - (dqphasedata->q * angle_data->sin);
    alphabetadata->beta  = (dqphasedata->d * angle_data->sin) + (dqphasedata->q * angle_data->cos);
							   
	// 2. 反克拉克变换 (Inverse Clarke Transformation): Alpha-Beta -> ABC
    //    Va = V_alpha
    //    Vb = -0.5 * V_alpha + (sqrt(3)/2) * V_beta
    //    Vc = -0.5 * V_alpha - (sqrt(3)/2) * V_beta
    abcphasedata->a = alphabetadata->alpha;
    abcphasedata->b = -0.5f * alphabetadata->alpha + 0.8660254038f * alphabetadata->beta; // sqrt(3)/2
    abcphasedata->c = -0.5f * alphabetadata->alpha - 0.8660254038f * alphabetadata->beta;

}



//扇区控制，将变换得到的电压调制成相应占空比给到PWM输出
float Sector_Control(uint8_t motor, AlphaBetaData* alphabetavoltage)
{
	
    ABCPhaseData dutycycle;


	float Tx, Ty;
	uint8_t sector;

	float Ualpha = alphabetavoltage->alpha;
	float Ubeta = alphabetavoltage->beta;
	float abs_alpha = fabs(Ualpha);

	if (Ubeta > SQRT_3 * abs_alpha) {
		sector = 2;  // 扇区II：60°~120°
	} else if (Ubeta < -SQRT_3 * abs_alpha) {
		sector = 5;  // 扇区V：240°~300°
	} else if (Ubeta > 0) {
		// Uβ > 0 且 |Uβ| ≤ √3|Uα|
		if (Ualpha > 0) {
			sector = 1;  // 扇区I：0°~60°
		} else {
			sector = 3;  // 扇区III：120°~180°
		}
	} else {
		// Uβ ≤ 0 且 |Uβ| ≤ √3|Uα|
		if (Ualpha < 0) {
			sector = 4;  // 扇区IV：180°~240°
		} else {
			sector = 6;  // 扇区VI：300°~360°
		}
	}
	
	float T0;
	
    switch(sector) {
        case 1: // 扇区 I (0°-60°)
            Tx = (Ualpha - ONE_SQRT_3*Ubeta) * VOLTAGE_COFFCIENT; 
			Ty = TWO_SQRT_3 * Ubeta * VOLTAGE_COFFCIENT;
			T0 = (1.0f - Tx - Ty) * 0.5f;
			
			dutycycle.a = Tx + Ty + T0;
			dutycycle.b = Ty + T0;
			dutycycle.c = T0;
            break;
        case 2: // 扇区 II (60°-120°)
            Tx = (Ualpha + ONE_SQRT_3*Ubeta) * VOLTAGE_COFFCIENT; 
			Ty = (-Ualpha + ONE_SQRT_3*Ubeta) * VOLTAGE_COFFCIENT;
			T0 = (1.0f - Tx - Ty) * 0.5f;
			
			dutycycle.a = Tx + T0;
			dutycycle.b = Tx + Ty + T0;
			dutycycle.c = T0;
			break;
        case 3: // 扇区 III (120°-180°)
            Tx = TWO_SQRT_3 * Ubeta * VOLTAGE_COFFCIENT; 
			Ty = (-Ualpha - ONE_SQRT_3*Ubeta) * VOLTAGE_COFFCIENT;
			T0 = (1.0f - Tx - Ty) * 0.5f;
			
			dutycycle.a = T0;
			dutycycle.b = Tx + Ty + T0;
			dutycycle.c = Ty + T0;
			break;
        case 4: // 扇区 IV (180°-240°)
            Tx = -TWO_SQRT_3 * Ubeta * VOLTAGE_COFFCIENT; 
			Ty = (-Ualpha + ONE_SQRT_3*Ubeta) * VOLTAGE_COFFCIENT;
			T0 = (1.0f - Tx - Ty) * 0.5f;
			
			dutycycle.a = T0;
			dutycycle.b = Ty + T0;
			dutycycle.c = Tx + Ty + T0;
			break;
        case 5: // 扇区 V (240°-300°)
            Tx = (-Ualpha - ONE_SQRT_3*Ubeta) * VOLTAGE_COFFCIENT; 
			Ty = (Ualpha - ONE_SQRT_3*Ubeta) * VOLTAGE_COFFCIENT; 
			T0 = (1.0f - Tx - Ty) * 0.5f;
			
			dutycycle.a = Ty + T0;
			dutycycle.b = T0;
			dutycycle.c = Tx + Ty +T0;
			break;
        case 6: // 扇区 VI (300°-360°)
            Tx = (Ualpha + ONE_SQRT_3*Ubeta) * VOLTAGE_COFFCIENT; 
			Ty = - TWO_SQRT_3 * Ubeta * VOLTAGE_COFFCIENT;
			T0 = (1.0f - Tx - Ty) * 0.5f;
			
			dutycycle.a = Tx + Ty + T0;
			dutycycle.b = T0;
			dutycycle.c = Ty +T0;
			break;
        default: // 错误处理，输出50%占空比安全状态
            dutycycle.a = dutycycle.b = dutycycle.c = 0.5f;
            break;
    }
	
	motor_update(motor,1,dutycycle.a);
	motor_update(motor,2,dutycycle.b);
	motor_update(motor,3,dutycycle.c);
	
	return (float)sector;
}

/* ========== 完整电流环（============ */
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
                      float voltage_coeff)
{
    /* 1. 角度更新（来自旧算法） */
    angle_data_update(angle);

    /* 2. 电流采样 → 坐标变换（来自旧算法） */
    get_phase_current(motor, cur);
    Clarke_Park_Transform(cur, angle, v_ab, idq_fb);

    /* 3. DQ 轴 PID（来自旧算法） */
    PID_out(idq_ref->d - idq_fb->d, pid_d_out, pid_d);
    PID_out(idq_ref->q - idq_fb->q, pid_q_out, pid_q);

    v_dq->d = pid_d_out->output; v_dq->q = pid_q_out->output; 

    /* 4. 逆变换 → SVPWM */
    Inverse_Clarke_Park_Transform(v_dq, v_ab, angle, v_abc);

    /* 5. 应用电压系数后调至 PWM（电压系数由用户自行修改） */
    //v_ab->alpha *= voltage_coeff;
    //v_ab->beta  *= voltage_coeff;

    Sector_Control(motor, v_ab);
}
