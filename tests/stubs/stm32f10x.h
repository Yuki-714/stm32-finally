#ifndef TEST_STM32F10X_H
#define TEST_STM32F10X_H
#include <stdint.h>
typedef struct { uint32_t HCLK_Frequency, PCLK1_Frequency; } RCC_ClocksTypeDef;
typedef struct { uint32_t GPIO_Pin, GPIO_Mode, GPIO_Speed; } GPIO_InitTypeDef;
typedef struct { uint32_t TIM_Prescaler, TIM_Period; } TIM_TimeBaseInitTypeDef;
typedef struct { uint32_t EXTI_Line, EXTI_Mode, EXTI_Trigger, EXTI_LineCmd; } EXTI_InitTypeDef;
typedef struct {
    uint32_t NVIC_IRQChannelPreemptionPriority, NVIC_IRQChannelSubPriority;
    uint32_t NVIC_IRQChannelCmd, NVIC_IRQChannel;
} NVIC_InitTypeDef;
extern uint32_t SystemCoreClock;
#define ENABLE 1
#define DISABLE 0
#define RESET 0
#define GPIOB 2
#define GPIOC 3
#define TIM3 3
#define GPIO_Pin_15 (1u << 15)
#define GPIO_Pin_0 (1u << 0)
#define GPIO_Pin_1 (1u << 1)
#define GPIO_Pin_4 (1u << 4)
#define GPIO_Pin_5 (1u << 5)
#define GPIO_Mode_IPU 3
#define GPIO_Speed_50MHz 50
#define GPIO_Remap_SWJ_JTAGDisable 1
#define GPIO_Mode_Out_PP 1
#define GPIO_Mode_IPD 2
#define GPIO_Speed_2MHz 2
#define RCC_APB2Periph_GPIOB 1
#define RCC_APB2Periph_GPIOC 2
#define RCC_APB2Periph_AFIO 4
#define RCC_APB1Periph_TIM3 1
#define TIM_IT_Update 1
#define TIM_FLAG_Update 1
#define GPIO_PortSourceGPIOC 2
#define GPIO_PinSource15 15
#define EXTI_Line15 (1u << 15)
#define EXTI_Mode_Interrupt 1
#define EXTI_Trigger_Rising_Falling 3
#define EXTI15_10_IRQn 40
#define TIM3_IRQn 29
#define SysTick_IRQn 15
uint32_t __get_PRIMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t value);
void RCC_GetClocksFreq(RCC_ClocksTypeDef *value);
void RCC_APB2PeriphClockCmd(uint32_t peripheral, int enable);
void RCC_APB1PeriphClockCmd(uint32_t peripheral, int enable);
void GPIO_ResetBits(int port, uint32_t pins);
void GPIO_SetBits(int port, uint32_t pins);
void GPIO_StructInit(GPIO_InitTypeDef *value);
void GPIO_Init(int port, GPIO_InitTypeDef *value);
int GPIO_ReadInputDataBit(int port, uint32_t pins);
uint16_t GPIO_ReadInputData(int port);
void GPIO_PinRemapConfig(int remap, int enable);
void GPIO_EXTILineConfig(int port, int pin);
void TIM_DeInit(int timer);
void TIM_InternalClockConfig(int timer);
void TIM_TimeBaseStructInit(TIM_TimeBaseInitTypeDef *value);
void TIM_TimeBaseInit(int timer, TIM_TimeBaseInitTypeDef *value);
void TIM_Cmd(int timer, int enable);
void TIM_SetCounter(int timer, uint16_t value);
uint16_t TIM_GetCounter(int timer);
void TIM_ClearITPendingBit(int timer, uint32_t flags);
void TIM_ITConfig(int timer, uint32_t flags, int enable);
int TIM_GetFlagStatus(int timer, uint32_t flags);
int TIM_GetITStatus(int timer, uint32_t flags);
void EXTI_StructInit(EXTI_InitTypeDef *value);
void EXTI_Init(EXTI_InitTypeDef *value);
void EXTI_ClearITPendingBit(uint32_t line);
int EXTI_GetITStatus(uint32_t line);
void NVIC_Init(NVIC_InitTypeDef *value);
void NVIC_SetPriority(int channel, uint32_t priority);
uint32_t SysTick_Config(uint32_t ticks);
#endif
