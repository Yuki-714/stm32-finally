#include "stm32f10x.h"
#include "Motor.h"
#include "Car.h"
#include "Track.h"

int main(void)
{
    SystemCoreClockUpdate();

    Motor_PWM_Init();
    TrackSensor_Init();

    Car_Stop();

    while (1)
    {
        Track_Process();
    }
}