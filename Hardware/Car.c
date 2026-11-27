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

void Car_SetSpeed(int16_t left, int16_t right)
{
    uint8_t left_dir;
    uint8_t right_dir;
    uint16_t left_speed;
    uint16_t right_speed;

    if (left > 1000)
        left = 1000;
    else if (left < -1000)
        left = -1000;

    if (right > 1000)
        right = 1000;
    else if (right < -1000)
        right = -1000;

    left_dir = left >= 0 ? MOTOR_FORWARD : MOTOR_REVERSE;
    right_dir = right >= 0 ? MOTOR_FORWARD : MOTOR_REVERSE;

    left_speed = (uint16_t)(left >= 0 ? left : -left);
    right_speed = (uint16_t)(right >= 0 ? right : -right);

    /* 左侧：电机1、电机4 */
    Motor1_SetSpeed(left_dir, left_speed);
    Motor4_SetSpeed(left_dir, left_speed);

    /* 右侧：电机2、电机3 */
    Motor2_SetSpeed(right_dir, right_speed);
    Motor3_SetSpeed(right_dir, right_speed);
}

/* Independent signed speeds for the wireless mecanum mode. */
static void SetMotor(void (*set_speed)(uint8_t, uint16_t), int16_t speed)
{
    if (speed > 1000) speed = 1000;
    else if (speed < -1000) speed = -1000;
    set_speed(speed >= 0 ? MOTOR_FORWARD : MOTOR_REVERSE,
              (uint16_t)(speed >= 0 ? speed : -speed));
}

void Car_SetMotorSpeeds(int16_t m1, int16_t m2, int16_t m3, int16_t m4)
{
    SetMotor(Motor1_SetSpeed, m1);
    SetMotor(Motor2_SetSpeed, m2);
    SetMotor(Motor3_SetSpeed, m3);
    SetMotor(Motor4_SetSpeed, m4);
}
