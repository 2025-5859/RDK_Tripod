/*****************************************************************************
 * @file     Var_definition.h
 * @brief    云台项目通用数据类型定义
 *           包含 FOC 坐标变换、PID、角度、滤波等结构体
 ****************************************************************************/

#ifndef __VAR_DEFINITION_H__
#define __VAR_DEFINITION_H__

#include <stdint.h>

/* ========== 三相电流 ========== */
typedef struct
{
	float a;
	float b;
	float c;
}ABCPhaseData;
//三相

typedef struct
{
	float alpha;
	float beta;
}AlphaBetaData;
//ALHPABETA坐标系的量

typedef struct
{
	float q;
	float d;
}DQPhaseData;
//DQ坐标系下的量


typedef struct
{
	float cos;
	float sin;
}TrigonometricFunctions;
//三角函数结构体

typedef struct
{
	float Kp;
	float Ki;
	float Kd;
} PID_param;
//PID三个参数

typedef struct
{
	
	float integal;
	float integal_limit;
	float last_error;
	float output;
	float output_limit;  //输出限幅, 0=不限幅
} PID_struct;
//PID结构体，积分、积分限幅、上一次误差、PID输出

typedef struct
{
	float the_last_value; //上一时刻值
	float filter_param;  //低通滤波参数
} Lowpass_struct;

/* ========== 滑动平均滤波 ========== */
typedef struct
{
	float* buffer;       // 循环缓冲区（由外部提供）
	uint16_t window;     // 滑动窗口长度
	uint16_t index;      // 当前写入位置
	float    sum;        // 窗口内总和
	uint8_t  filled;     // 缓冲区是否已填满
} MovingAvg_struct;

typedef struct
{
	float angle;   //编码器测得的角度
	float last_angle; //上一时刻角度
	float first_angle;//电角度对齐
	float ele_angle; //电角度，等于编码器测得角度乘以极对数，本电机为7 
	float velocity;  //原始速度（滤波前）
	float velocity_filtered;  //滤波后速度
	float angle_smmoth;  //目前无用的参数
	float sin;        //电角度正弦
	float cos;        //余弦
	float mechaic_angle;//云台的机械角度
	float reduction_ratio;//齿轮减速比，目前航向轴是8，俯仰轴一坤
	float angle_align;//云台欧拉角对齐，
	float sector;    //扇区次数
	float last_mechaic_angle;  //上一时刻机械角度
	uint8_t first_update;    //首次更新标志: 0=首次(跳过扇区检测), 1=已初始化
}Angle_struct;

#endif /* __VAR_DEFINITION_H__ */