#include "Track.h"
#include "Car.h"

#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"

/* 保持用户原有循迹规则和丢线方向记忆。 */
#define FORWARD_SPEED 400
#define LAST_UNKNOWN  0
#define LAST_LEFT     1
#define LAST_RIGHT    2
static uint8_t LastDirection = LAST_UNKNOWN;

void Track_Reset(void)
{
    LastDirection = LAST_UNKNOWN;
}

void TrackSensor_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(
        RCC_APB2Periph_GPIOB |
        RCC_APB2Periph_AFIO,
        ENABLE
    );

    /* 释放PB4，保留SWD */
    GPIO_PinRemapConfig(
        GPIO_Remap_SWJ_JTAGDisable,
        ENABLE
    );

    GPIO_StructInit(&gpio);

    gpio.GPIO_Pin =
        GPIO_Pin_0 |
        GPIO_Pin_1 |
        GPIO_Pin_4 |
        GPIO_Pin_5;

    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_Init(GPIOB, &gpio);
}

uint8_t Track_ReadBlack(void)
{
    uint16_t port;
    uint8_t line;

    port = GPIO_ReadInputData(GPIOB);
    line = 0;

    /*
     * 从左到右：
     * S1=PB1，S2=PB0，S3=PB4，S4=PB5。
     *
     * 原始输出黑0白1，
     * 转换后黑1白0。
     */
    if (!(port & GPIO_Pin_1))
        line |= 0x08;

    if (!(port & GPIO_Pin_0))
        line |= 0x04;

    if (!(port & GPIO_Pin_4))
        line |= 0x02;

    if (!(port & GPIO_Pin_5))
        line |= 0x01;

    return line;
}

void Track_Process(void)
{
    uint8_t S1;
    uint8_t S2;
    uint8_t S3;
    uint8_t S4;

    /*
     * S1：PB1，左外
     * S2：PB0，左内
     * S3：PB4，右内
     * S4：PB5，右外
     */
    S1 = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_1);
    S2 = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0);
    S3 = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_4);
    S4 = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_5);

    /* 1白 2黑 3黑 4白：小车居中，前进 */
    if (S1 == 1 && S2 == 0 && S3 == 0 && S4 == 1)
    {
        LastDirection = LAST_UNKNOWN;
        Car_Forward(FORWARD_SPEED);
    }

    /* 1白 2白 3黑 4白：小车稍偏左，向右小弯 */
    else if (S1 == 1 && S2 == 1 && S3 == 0 && S4 == 1)
    {
        LastDirection = LAST_RIGHT;
        Car_TrackRightSmall();
    }

    /* 1白 2白 3白 4黑：小车很偏左，向右大弯 */
    else if (S1 == 1 && S2 == 1 && S3 == 1 && S4 == 0)
    {
        LastDirection = LAST_RIGHT;
        Car_TrackRightLarge();
    }

    /* 1白 2黑 3白 4白：小车稍偏右，向左小弯 */
    else if (S1 == 1 && S2 == 0 && S3 == 1 && S4 == 1)
    {
        LastDirection = LAST_LEFT;
        Car_TrackLeftSmall();
    }

    /* 1黑 2白 3白 4白：小车很偏右，向左大弯 */
    else if (S1 == 0 && S2 == 1 && S3 == 1 && S4 == 1)
    {
        LastDirection = LAST_LEFT;
        Car_TrackLeftLarge();
    }

    /*
     * 1白 2白 3白 4白：没有检测到黑线。
     * 根据前一次偏离方向，继续向对应方向找线。
     */
    else if (S1 == 1 && S2 == 1 && S3 == 1 && S4 == 1)
    {
        if (LastDirection == LAST_RIGHT)
        {
            Car_TrackRightLarge();
        }
        else if (LastDirection == LAST_LEFT)
        {
            Car_TrackLeftLarge();
        }
        else
        {
            Car_Stop();
        }
    }

    /*
     * 其他情况通常是压线过宽、十字路口或传感器同时压线。
     * 先直行通过。
     */
    else
    {
        Car_Forward(FORWARD_SPEED);
    }
}
