#ifndef USER_TRACK_H
#define USER_TRACK_H

#include "stm32f10x.h"

void TrackSensor_Init(void);

/* 转换后的结果：黑1、白0 */
uint8_t Track_ReadBlack(void);

/* Clear old lost-line direction when starting a new mode. */
void Track_Reset(void);
void Track_Process(void);

#endif
