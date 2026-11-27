#include "stm32f10x.h"
#include "misc.h"
#include "Motor.h"
#include "Car.h"
#include "Track.h"
#include "HCSR04.h"
#include "Control.h"
#include "ESP8266.h"
#include "RemoteControl.h"

int main(void)
{
    uint8_t wifi_active = 0;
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
     * MODE_WIFI_REMOTE 独立无线遥控，1秒无运动指令停车
     * MODE_WIFI_TEST  只联网和回显，电机保持停车
     */
    Control_Init(CONTROL_DEFAULT_MODE);

    while (1)
    {
        if (g_control_mode == MODE_WIFI_TEST || g_control_mode == MODE_WIFI_REMOTE)
        {
            if (g_control_mode == MODE_WIFI_TEST)
                Car_Stop();
            if (!wifi_active)
            {
                ESP8266_Init(HCSR04_Millis());
                wifi_active = 1;
            }
            ESP8266_SetReceiveHandler(g_control_mode == MODE_WIFI_REMOTE ?
                                      RemoteControl_ReceiveByte : 0);
            ESP8266_Task(HCSR04_Millis());
        }
        else
        {
            if (wifi_active)
            {
                ESP8266_Stop();
                wifi_active = 0;
            }
            /* 地图循迹不触发测距；空地功能按原程序运行。 */
            if (g_control_mode != MODE_TRACK)
                HCSR04_Task();
        }
        Control_Task();
    }
}
