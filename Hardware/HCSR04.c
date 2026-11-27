#include "HCSR04.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_tim.h"
#include "stm32f10x_exti.h"
#include "misc.h"

#define CAP_IDLE             0u
#define CAP_WAIT_RISE        1u
#define CAP_WAIT_FALL        2u
#define CAP_DONE             3u
#define MEASURE_PERIOD_MS    80u
#define WAIT_RISE_MS         75u
#define TIMER_HZ             500000u
#define TIMER_COUNTS         35000u

volatile HCSR04_Data g_hcsr04;
static volatile uint32_t clock_ms;
static volatile uint8_t capture_state;
static volatile uint8_t result_status;
static volatile uint16_t result_ticks;
static volatile uint32_t result_ms;
static uint32_t last_trigger_ms;
static uint8_t have_triggered;

void HCSR04_Tick1ms(void)
{
    ++clock_ms;
}

uint32_t HCSR04_Millis(void)
{
    return clock_ms;
}

static uint32_t Get_TimerClock(void)
{
    RCC_ClocksTypeDef clocks;
    RCC_GetClocksFreq(&clocks);
    return clocks.PCLK1_Frequency == clocks.HCLK_Frequency ?
        clocks.PCLK1_Frequency : clocks.PCLK1_Frequency * 2u;
}

/* Called with interrupts masked, or from equal-preemption-priority IRQs. */
static void Finish(uint8_t status, uint16_t ticks)
{
    TIM_Cmd(TIM3, DISABLE);
    TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    result_ticks = ticks;
    result_status = status;
    result_ms = clock_ms;
    capture_state = CAP_DONE;
}

void HCSR04_Init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef timer;
    EXTI_InitTypeDef exti;
    NVIC_InitTypeDef irq;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB |
        RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    GPIO_ResetBits(GPIOB, GPIO_Pin_15);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_15;
    /* Push-pull provides a defined trigger without an external pull-up.
     * The handbook's open-drain alternative requires that pull-up. */
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOB, &gpio);
    gpio.GPIO_Mode = GPIO_Mode_IPD;
    GPIO_Init(GPIOC, &gpio);

    TIM_DeInit(TIM3);
    TIM_InternalClockConfig(TIM3);
    TIM_TimeBaseStructInit(&timer);
    timer.TIM_Prescaler = (uint16_t)(Get_TimerClock() / TIMER_HZ - 1u);
    timer.TIM_Period = TIMER_COUNTS - 1u;
    TIM_TimeBaseInit(TIM3, &timer);
    TIM_Cmd(TIM3, DISABLE);
    TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    TIM_ITConfig(TIM3, TIM_IT_Update, ENABLE);

    GPIO_EXTILineConfig(GPIO_PortSourceGPIOC, GPIO_PinSource15);
    EXTI_StructInit(&exti);
    exti.EXTI_Line = EXTI_Line15;
    exti.EXTI_Mode = EXTI_Mode_Interrupt;
    exti.EXTI_Trigger = EXTI_Trigger_Rising_Falling;
    exti.EXTI_LineCmd = ENABLE;
    EXTI_ClearITPendingBit(EXTI_Line15);
    EXTI_Init(&exti);

    capture_state = CAP_IDLE;
    result_status = HCSR04_NO_DATA;
    result_ticks = 0;
    result_ms = 0;
    clock_ms = 0;
    have_triggered = 0;
    last_trigger_ms = 0;
    g_hcsr04.distance_mm = 0;
    g_hcsr04.pulse_us = 0;
    g_hcsr04.valid = 0;
    g_hcsr04.status = HCSR04_NO_DATA;
    g_hcsr04.updated_ms = 0;

    irq.NVIC_IRQChannelPreemptionPriority = 1;
    irq.NVIC_IRQChannelSubPriority = 0;
    irq.NVIC_IRQChannelCmd = ENABLE;
    irq.NVIC_IRQChannel = EXTI15_10_IRQn;
    NVIC_Init(&irq);
    irq.NVIC_IRQChannelSubPriority = 1;
    irq.NVIC_IRQChannel = TIM3_IRQn;
    NVIC_Init(&irq);

    /* Independent milliseconds: resetting TIM3 must not reset control time. */
    SysTick_Config(SystemCoreClock / 1000u);
    NVIC_SetPriority(SysTick_IRQn, 0);
}

void EXTI15_10_IRQHandler(void)
{
    uint16_t ticks;
    if (EXTI_GetITStatus(EXTI_Line15) == RESET)
        return;
    EXTI_ClearITPendingBit(EXTI_Line15);

    if (GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_15))
    {
        if (capture_state == CAP_WAIT_RISE)
        {
            /* 2 us/count; one measurement can last 70 ms without wrapping. */
            TIM_SetCounter(TIM3, 0);
            TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
            capture_state = CAP_WAIT_FALL;
            TIM_Cmd(TIM3, ENABLE);
        }
    }
    else if (capture_state == CAP_WAIT_FALL)
    {
        TIM_Cmd(TIM3, DISABLE);
        ticks = TIM_GetCounter(TIM3);
        /* Do not mistake a falling edge at overflow for a short valid echo. */
        if (TIM_GetFlagStatus(TIM3, TIM_FLAG_Update) != RESET)
            Finish(HCSR04_HIGH_TIMEOUT, 0);
        else
            Finish(HCSR04_OK, ticks);
    }
}

void TIM3_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM3, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
        if (capture_state == CAP_WAIT_FALL)
            Finish(HCSR04_HIGH_TIMEOUT, 0);
    }
}

void HCSR04_Task(void)
{
    uint32_t mask, now, distance;
    uint16_t ticks;
    uint8_t status;

    mask = __get_PRIMASK();
    __disable_irq();
    now = clock_ms;

    if (capture_state == CAP_WAIT_RISE &&
        (uint32_t)(now - last_trigger_ms) >= WAIT_RISE_MS)
        Finish(HCSR04_NO_RISE, 0);

    if (capture_state == CAP_DONE)
    {
        ticks = result_ticks;
        status = result_status;
        /* Distance = echo_time * 340 m/s / 2, rounded to millimetres. */
        distance = ((uint32_t)ticks * 34u + 50u) / 100u;
        if (status == HCSR04_OK)
        {
            if (distance < 20u)
                status = HCSR04_OUT_OF_RANGE;
            else if (distance > 6000u)
                status = HCSR04_NO_TARGET;
        }
        g_hcsr04.status = status;
        g_hcsr04.valid = (uint8_t)(status == HCSR04_OK);
        g_hcsr04.distance_mm = g_hcsr04.valid ? (uint16_t)distance : 0;
        g_hcsr04.pulse_us = g_hcsr04.valid ? (uint16_t)(ticks * 2u) : 0;
        /* Time of the actual echo/timeout, even if the main loop was late. */
        g_hcsr04.updated_ms = result_ms;
        capture_state = CAP_IDLE;
    }

    if (capture_state == CAP_IDLE && (!have_triggered ||
        (uint32_t)(now - last_trigger_ms) >= MEASURE_PERIOD_MS))
    {
        have_triggered = 1;
        last_trigger_ms = now;
        EXTI_ClearITPendingBit(EXTI_Line15);
        if (GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_15))
        {
            g_hcsr04.valid = 0;
            g_hcsr04.distance_mm = 0;
            g_hcsr04.pulse_us = 0;
            g_hcsr04.status = HCSR04_ECHO_BUSY;
            g_hcsr04.updated_ms = now;
        }
        else
        {
            /* Reuse TIM3 only for the 16 us trigger pulse. Interrupts stay
             * masked until measurement state is armed; no other busy wait. */
            TIM_SetCounter(TIM3, 0);
            TIM_Cmd(TIM3, ENABLE);
            GPIO_SetBits(GPIOB, GPIO_Pin_15);
            while (TIM_GetCounter(TIM3) < 8u) { }
            GPIO_ResetBits(GPIOB, GPIO_Pin_15);
            TIM_Cmd(TIM3, DISABLE);
            TIM_SetCounter(TIM3, 0);
            TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
            capture_state = CAP_WAIT_RISE;
        }
    }
    __set_PRIMASK(mask);
}
