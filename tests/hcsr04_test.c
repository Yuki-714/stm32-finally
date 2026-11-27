#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "HCSR04.h"

uint32_t SystemCoreClock = 72000000;
static uint32_t primask;
static uint16_t counter;
static int echo, trigger, enabled, overflow, exti;
static unsigned triggers;
void EXTI15_10_IRQHandler(void);
void TIM3_IRQHandler(void);

uint32_t __get_PRIMASK(void) { return primask; }
void __disable_irq(void) { primask = 1; }
void __set_PRIMASK(uint32_t value) { primask = value; }
void RCC_GetClocksFreq(RCC_ClocksTypeDef *v)
{ v->HCLK_Frequency = 72000000; v->PCLK1_Frequency = 36000000; }
void RCC_APB2PeriphClockCmd(uint32_t p, int e) { (void)p; (void)e; }
void RCC_APB1PeriphClockCmd(uint32_t p, int e) { (void)p; (void)e; }
void GPIO_ResetBits(int p, uint32_t pins) { (void)p; (void)pins; trigger = 0; }
void GPIO_SetBits(int p, uint32_t pins) { (void)p; (void)pins; trigger = 1; ++triggers; }
void GPIO_StructInit(GPIO_InitTypeDef *v) { memset(v, 0, sizeof(*v)); }
void GPIO_Init(int p, GPIO_InitTypeDef *v) { (void)p; (void)v; }
int GPIO_ReadInputDataBit(int p, uint32_t pins) { (void)p; (void)pins; return echo; }
void GPIO_EXTILineConfig(int p, int pin) { (void)p; (void)pin; }
void TIM_DeInit(int t) { (void)t; counter = 0; enabled = overflow = 0; }
void TIM_InternalClockConfig(int t) { (void)t; }
void TIM_TimeBaseStructInit(TIM_TimeBaseInitTypeDef *v) { memset(v, 0, sizeof(*v)); }
void TIM_TimeBaseInit(int t, TIM_TimeBaseInitTypeDef *v)
{ (void)t; assert(v->TIM_Prescaler == 143 && v->TIM_Period == 34999); }
void TIM_Cmd(int t, int e) { (void)t; enabled = e; }
void TIM_SetCounter(int t, uint16_t v) { (void)t; counter = v; }
uint16_t TIM_GetCounter(int t)
{ (void)t; if (trigger && enabled) ++counter; return counter; }
void TIM_ClearITPendingBit(int t, uint32_t f) { (void)t; (void)f; overflow = 0; }
void TIM_ITConfig(int t, uint32_t f, int e) { (void)t; (void)f; (void)e; }
int TIM_GetFlagStatus(int t, uint32_t f) { (void)t; (void)f; return overflow; }
int TIM_GetITStatus(int t, uint32_t f) { (void)t; (void)f; return overflow; }
void EXTI_StructInit(EXTI_InitTypeDef *v) { memset(v, 0, sizeof(*v)); }
void EXTI_Init(EXTI_InitTypeDef *v) { (void)v; }
void EXTI_ClearITPendingBit(uint32_t l) { (void)l; exti = 0; }
int EXTI_GetITStatus(uint32_t l) { (void)l; return exti; }
void NVIC_Init(NVIC_InitTypeDef *v) { (void)v; }
void NVIC_SetPriority(int c, uint32_t p) { (void)c; (void)p; }
uint32_t SysTick_Config(uint32_t ticks) { assert(ticks == 72000); return 0; }

static void tick(unsigned ms) { while (ms--) HCSR04_Tick1ms(); }
static void edge(int high, uint16_t ticks)
{
    echo = high; counter = ticks; exti = 1;
    EXTI15_10_IRQHandler();
}
static void init(void)
{
    echo = 0; triggers = 0;
    HCSR04_Init();
    assert(!g_hcsr04.valid && g_hcsr04.status == HCSR04_NO_DATA);
    HCSR04_Task();
    assert(triggers == 1 && !trigger && !enabled && !primask);
}

int main(void)
{
    init();
    tick(1); edge(1, 2345); assert(enabled && counter == 0);
    tick(2); edge(0, 735); assert(!enabled);
    tick(5); HCSR04_Task();
    assert(g_hcsr04.valid && g_hcsr04.distance_mm == 250);
    assert(g_hcsr04.pulse_us == 1470 && g_hcsr04.updated_ms == 3);
    assert(HCSR04_Millis() == 8); /* TIM3 resets do not affect time. */
    tick(71); HCSR04_Task(); assert(triggers == 1);
    tick(1); HCSR04_Task(); assert(triggers == 2);
    edge(1, 0); edge(0, 1471); HCSR04_Task();
    assert(g_hcsr04.valid && g_hcsr04.distance_mm == 500);

    init(); tick(74); HCSR04_Task(); assert(g_hcsr04.status == HCSR04_NO_DATA);
    tick(1); HCSR04_Task();
    assert(!g_hcsr04.valid && g_hcsr04.status == HCSR04_NO_RISE);
    tick(5); HCSR04_Task(); assert(triggers == 2);

    init(); tick(1); edge(1, 0); tick(66); edge(0, 33000); HCSR04_Task();
    assert(!g_hcsr04.valid && g_hcsr04.status == HCSR04_NO_TARGET);
    assert(g_hcsr04.distance_mm == 0 && g_hcsr04.pulse_us == 0);

    init(); edge(1, 0); tick(70); overflow = 1; TIM3_IRQHandler();
    edge(0, 0); HCSR04_Task();
    assert(!g_hcsr04.valid && g_hcsr04.status == HCSR04_HIGH_TIMEOUT);

    init(); edge(1, 0); overflow = 1; edge(0, 10); HCSR04_Task();
    assert(!g_hcsr04.valid && g_hcsr04.status == HCSR04_HIGH_TIMEOUT);

    init(); edge(1, 0); edge(0, 50); HCSR04_Task();
    assert(!g_hcsr04.valid && g_hcsr04.status == HCSR04_OUT_OF_RANGE);

    echo = 1; HCSR04_Init(); HCSR04_Task();
    assert(!g_hcsr04.valid && g_hcsr04.status == HCSR04_ECHO_BUSY);
    echo = 0; tick(80); HCSR04_Task(); edge(1, 0); edge(0, 735); HCSR04_Task();
    assert(g_hcsr04.valid && g_hcsr04.distance_mm == 250);

    puts("PASS: echo capture, trigger period, timeouts, 66ms rejection, overflow race, recovery");
    return 0;
}
