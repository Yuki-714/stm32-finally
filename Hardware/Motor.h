#ifndef USER_MOTOR_H
#define USER_MOTOR_H

#include "stm32f10x.h"

#define MOTOR_PWM_MAX    1000
#define MOTOR_FORWARD    1
#define MOTOR_REVERSE    0

void Motor_PWM_Init(void);

void Motor1_SetSpeed(uint8_t Dir, uint16_t Speed);
void Motor2_SetSpeed(uint8_t Dir, uint16_t Speed);
void Motor3_SetSpeed(uint8_t Dir, uint16_t Speed);
void Motor4_SetSpeed(uint8_t Dir, uint16_t Speed);

#endif
