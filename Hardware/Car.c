#include "Car.h"
#include "Motor.h"

/* 转弯速度参数 */
#define SMALL_FAST_SPEED    500
#define SMALL_SLOW_SPEED    220

#define LARGE_FAST_SPEED    550
#define LARGE_SLOW_SPEED    0

/*
 * 左侧：电机1、电机4
 * 右侧：电机2、电机3
 */

void Car_Stop(void)
{
    Motor1_SetSpeed(MOTOR_FORWARD, 0);
    Motor2_SetSpeed(MOTOR_FORWARD, 0);
    Motor3_SetSpeed(MOTOR_FORWARD, 0);
    Motor4_SetSpeed(MOTOR_FORWARD, 0);
}

void Car_Forward(uint16_t Speed)
{
    Motor1_SetSpeed(MOTOR_FORWARD, Speed);
    Motor2_SetSpeed(MOTOR_FORWARD, Speed);
    Motor3_SetSpeed(MOTOR_FORWARD, Speed);
    Motor4_SetSpeed(MOTOR_FORWARD, Speed);
}

/* 右小弯：左侧快，右侧慢 */
void Car_TrackRightSmall(void)
{
    Motor1_SetSpeed(MOTOR_FORWARD, SMALL_FAST_SPEED);
    Motor4_SetSpeed(MOTOR_FORWARD, SMALL_FAST_SPEED);

    Motor2_SetSpeed(MOTOR_FORWARD, SMALL_SLOW_SPEED);
    Motor3_SetSpeed(MOTOR_FORWARD, SMALL_SLOW_SPEED);
}

/* 右大弯：左侧前进，右侧停止 */
void Car_TrackRightLarge(void)
{
    Motor1_SetSpeed(MOTOR_FORWARD, LARGE_FAST_SPEED);
    Motor4_SetSpeed(MOTOR_FORWARD, LARGE_FAST_SPEED);

    Motor2_SetSpeed(MOTOR_FORWARD, LARGE_SLOW_SPEED);
    Motor3_SetSpeed(MOTOR_FORWARD, LARGE_SLOW_SPEED);
}

/* 左小弯：左侧慢，右侧快 */
void Car_TrackLeftSmall(void)
{
    Motor1_SetSpeed(MOTOR_FORWARD, SMALL_SLOW_SPEED);
    Motor4_SetSpeed(MOTOR_FORWARD, SMALL_SLOW_SPEED);

    Motor2_SetSpeed(MOTOR_FORWARD, SMALL_FAST_SPEED);
    Motor3_SetSpeed(MOTOR_FORWARD, SMALL_FAST_SPEED);
}

/* 左大弯：左侧停止，右侧前进 */
void Car_TrackLeftLarge(void)
{
    Motor1_SetSpeed(MOTOR_FORWARD, LARGE_SLOW_SPEED);
    Motor4_SetSpeed(MOTOR_FORWARD, LARGE_SLOW_SPEED);

    Motor2_SetSpeed(MOTOR_FORWARD, LARGE_FAST_SPEED);
    Motor3_SetSpeed(MOTOR_FORWARD, LARGE_FAST_SPEED);
}