#include "stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"

#include "Track.h"
#include "Car.h"

#define FORWARD_SPEED    400

#define LAST_UNKNOWN     0
#define LAST_LEFT        1
#define LAST_RIGHT       2

static uint8_t LastDirection = LAST_UNKNOWN;

/*
 * 从车头方向看，由左到右：
 *
 * S1 -> PB1，左外
 * S2 -> PB0，左内
 * S3 -> PB4，右内
 * S4 -> PB5，右外
 *
 * 高电平1：白色
 * 低电平0：黑色
 */

void TrackSensor_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(
        RCC_APB2Periph_GPIOB |
        RCC_APB2Periph_AFIO,
        ENABLE
    );

    /* 释放PB4，关闭JTAG，保留SWD */
    GPIO_PinRemapConfig(
        GPIO_Remap_SWJ_JTAGDisable,
        ENABLE
    );

    GPIO_InitStructure.GPIO_Pin =
        GPIO_Pin_0 |
        GPIO_Pin_1 |
        GPIO_Pin_4 |
        GPIO_Pin_5;

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_Init(GPIOB, &GPIO_InitStructure);
}

void Track_Process(void)
{
    uint8_t S1;
    uint8_t S2;
    uint8_t S3;
    uint8_t S4;

    S1 = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_1);
    S2 = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0);
    S3 = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_4);
    S4 = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_5);

    /* 1001：白黑黑白，居中 */
    if (S1 == 1 && S2 == 0 &&
        S3 == 0 && S4 == 1)
    {
        LastDirection = LAST_UNKNOWN;
        Car_Forward(FORWARD_SPEED);
    }

    /* 1101：白白黑白，右小弯 */
    else if (S1 == 1 && S2 == 1 &&
             S3 == 0 && S4 == 1)
    {
        LastDirection = LAST_RIGHT;
        Car_TrackRightSmall();
    }

    /* 1110：白白白黑，右大弯 */
    else if (S1 == 1 && S2 == 1 &&
             S3 == 1 && S4 == 0)
    {
        LastDirection = LAST_RIGHT;
        Car_TrackRightLarge();
    }

    /* 1011：白黑白白，左小弯 */
    else if (S1 == 1 && S2 == 0 &&
             S3 == 1 && S4 == 1)
    {
        LastDirection = LAST_LEFT;
        Car_TrackLeftSmall();
    }

    /* 0111：黑白白白，左大弯 */
    else if (S1 == 0 && S2 == 1 &&
             S3 == 1 && S4 == 1)
    {
        LastDirection = LAST_LEFT;
        Car_TrackLeftLarge();
    }

    /* 1111：全白，按上次方向找线 */
    else if (S1 == 1 && S2 == 1 &&
             S3 == 1 && S4 == 1)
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

    /* 其他组合：沿用原代码，直行通过 */
    else
    {
        Car_Forward(FORWARD_SPEED);
    }
}