#include "Motor.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_tim.h"

void Motor_PWM_Init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef timer;
    TIM_OCInitTypeDef pwm;

    RCC_APB2PeriphClockCmd(
        RCC_APB2Periph_GPIOA |
        RCC_APB2Periph_GPIOB,
        ENABLE
    );

    RCC_APB1PeriphClockCmd(
        RCC_APB1Periph_TIM2 |
        RCC_APB1Periph_TIM4,
        ENABLE
    );

    GPIO_ResetBits(
        GPIOA,
        GPIO_Pin_0 | GPIO_Pin_1 |
        GPIO_Pin_2 | GPIO_Pin_3
    );

    GPIO_ResetBits(
        GPIOB,
        GPIO_Pin_6 | GPIO_Pin_7 |
        GPIO_Pin_8 | GPIO_Pin_9
    );

    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;

    gpio.GPIO_Pin =
        GPIO_Pin_0 | GPIO_Pin_1 |
        GPIO_Pin_2 | GPIO_Pin_3;

    GPIO_Init(GPIOA, &gpio);

    gpio.GPIO_Pin =
        GPIO_Pin_6 | GPIO_Pin_7 |
        GPIO_Pin_8 | GPIO_Pin_9;

    GPIO_Init(GPIOB, &gpio);

    TIM_DeInit(TIM2);
    TIM_DeInit(TIM4);

    TIM_InternalClockConfig(TIM2);
    TIM_InternalClockConfig(TIM4);

    TIM_TimeBaseStructInit(&timer);

    timer.TIM_ClockDivision = TIM_CKD_DIV1;
    timer.TIM_CounterMode = TIM_CounterMode_Up;
    timer.TIM_Period = MOTOR_PWM_MAX - 1;
    timer.TIM_Prescaler = 720 - 1;
    timer.TIM_RepetitionCounter = 0;

    TIM_TimeBaseInit(TIM2, &timer);
    TIM_TimeBaseInit(TIM4, &timer);

    TIM_OCStructInit(&pwm);

    pwm.TIM_OCMode = TIM_OCMode_PWM1;
    pwm.TIM_OCPolarity = TIM_OCPolarity_High;
    pwm.TIM_OutputState = TIM_OutputState_Enable;
    pwm.TIM_Pulse = 0;

    TIM_OC1Init(TIM2, &pwm);
    TIM_OC2Init(TIM2, &pwm);
    TIM_OC3Init(TIM2, &pwm);
    TIM_OC4Init(TIM2, &pwm);

    TIM_OC1Init(TIM4, &pwm);
    TIM_OC2Init(TIM4, &pwm);
    TIM_OC3Init(TIM4, &pwm);
    TIM_OC4Init(TIM4, &pwm);

    TIM_Cmd(TIM2, ENABLE);
    TIM_Cmd(TIM4, ENABLE);
}

void Motor1_SetSpeed(uint8_t Dir, uint16_t Speed)
{
    if (Speed > MOTOR_PWM_MAX)
        Speed = MOTOR_PWM_MAX;

    if (Dir == MOTOR_FORWARD)
    {
        TIM_SetCompare2(TIM2, 0);
        TIM_SetCompare1(TIM2, Speed);
    }
    else
    {
        TIM_SetCompare1(TIM2, 0);
        TIM_SetCompare2(TIM2, Speed);
    }
}

void Motor2_SetSpeed(uint8_t Dir, uint16_t Speed)
{
    if (Speed > MOTOR_PWM_MAX)
        Speed = MOTOR_PWM_MAX;

    if (Dir == MOTOR_FORWARD)
    {
        TIM_SetCompare3(TIM2, 0);
        TIM_SetCompare4(TIM2, Speed);
    }
    else
    {
        TIM_SetCompare4(TIM2, 0);
        TIM_SetCompare3(TIM2, Speed);
    }
}

void Motor3_SetSpeed(uint8_t Dir, uint16_t Speed)
{
    if (Speed > MOTOR_PWM_MAX)
        Speed = MOTOR_PWM_MAX;

    if (Dir == MOTOR_FORWARD)
    {
        TIM_SetCompare1(TIM4, 0);
        TIM_SetCompare2(TIM4, Speed);
    }
    else
    {
        TIM_SetCompare2(TIM4, 0);
        TIM_SetCompare1(TIM4, Speed);
    }
}

void Motor4_SetSpeed(uint8_t Dir, uint16_t Speed)
{
    if (Speed > MOTOR_PWM_MAX)
        Speed = MOTOR_PWM_MAX;

    if (Dir == MOTOR_FORWARD)
    {
        TIM_SetCompare4(TIM4, 0);
        TIM_SetCompare3(TIM4, Speed);
    }
    else
    {
        TIM_SetCompare3(TIM4, 0);
        TIM_SetCompare4(TIM4, Speed);
    }
}
