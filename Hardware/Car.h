#ifndef USER_CAR_H
#define USER_CAR_H

#include "stm32f10x.h"

void Car_Stop(void);
void Car_Forward(uint16_t Speed);

void Car_TrackRightSmall(void);
void Car_TrackRightLarge(void);

void Car_TrackLeftSmall(void);
void Car_TrackLeftLarge(void);

/* 左右侧速度：-1000～1000，正数前进，负数后退 */
void Car_SetSpeed(int16_t left, int16_t right);

void Car_SetMotorSpeeds(int16_t m1, int16_t m2, int16_t m3, int16_t m4);

#endif
