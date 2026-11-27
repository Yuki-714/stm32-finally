#include "stm32f10x.h"
#include "misc.h"
#include "Motor.h"
#include "Car.h"
#include "Track.h"
#include "HCSR04.h"
#include "Control.h"
#include "ESP8266.h"

int main(void)
{
    SystemCoreClockUpdate();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    Motor_PWM_Init();
    TrackSensor_Init();
    Car_Stop();
    HCSR04_Init();
    Control_Init(CONTROL_DEFAULT_MODE);

    /* Keep the same connection alive in every mode so commands can always
     * switch back to remote control or stop autonomous motion. */
    ESP8266_Init(HCSR04_Millis());
    ESP8266_SetReceiveHandler(Control_ReceiveByte);
    while (1)
    {
        ESP8266_Task(HCSR04_Millis());
        /* Tracking and manual driving remain independent of ultrasound. */
        if (g_control_mode == MODE_MEASURE || g_control_mode == MODE_FOLLOW ||
            g_control_mode == MODE_AVOID || g_control_mode == MODE_AVOID_STOP)
            HCSR04_Task();
        Control_Task();
    }
}
