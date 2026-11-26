#ifndef USER_CAR_H
#define USER_CAR_H

#include "stm32f10x.h"

void Car_Stop(void);
void Car_Forward(uint16_t Speed);

void Car_TrackRightSmall(void);
void Car_TrackRightLarge(void);

void Car_TrackLeftSmall(void);
void Car_TrackLeftLarge(void);

#endif
