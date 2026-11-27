#include "stm32f10x.h"
#include "misc.h"
#include "Motor.h"
#include "Car.h"
#include "Track.h"
#include "HCSR04.h"
#include "Control.h"

int main(void)
{
    SystemCoreClockUpdate();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    Motor_PWM_Init();
    TrackSensor_Init();
    Car_Stop();
    HCSR04_Init();

    /* 修改 Hardware/ControlConfig.h 的 CONTROL_DEFAULT_MODE：
     * MODE_TRACK      地图只循迹，保留原来的循迹规则
     * MODE_FOLLOW     空地跟随，保持 20~30 cm
     * MODE_AVOID      空地遇障停车、右转，前方清空后继续走
     * MODE_AVOID_STOP 空地遇障停车，障碍移开后继续走
     * MODE_MEASURE    只测距，不启动电机
     */
    Control_Init(CONTROL_DEFAULT_MODE);

    while (1)
    {
        /* 地图循迹时不触发测距，控制也不受超声波读数影响。 */
        if (g_control_mode != MODE_TRACK)
            HCSR04_Task();
        Control_Task();
    }
}
