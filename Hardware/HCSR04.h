#ifndef USER_HCSR04_H
#define USER_HCSR04_H

#include "stm32f10x.h"

#define HCSR04_OK             0u
#define HCSR04_NO_RISE        1u
#define HCSR04_HIGH_TIMEOUT   2u
#define HCSR04_OUT_OF_RANGE   3u
#define HCSR04_ECHO_BUSY      4u
#define HCSR04_NO_DATA        5u
/* 长回波表示超出量程/无目标，不作为实际距离使用。 */
#define HCSR04_NO_TARGET      6u

typedef struct
{
    uint16_t distance_mm;
    uint16_t pulse_us;

    uint8_t valid;
    uint8_t status;

    uint32_t updated_ms;
} HCSR04_Data;

extern volatile HCSR04_Data g_hcsr04;

void HCSR04_Init(void);
void HCSR04_Task(void);

uint32_t HCSR04_Millis(void);
/* 仅由 SysTick_Handler 每 1 ms 调用。 */
void HCSR04_Tick1ms(void);

#endif
