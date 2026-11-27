#ifndef USER_CONTROL_H
#define USER_CONTROL_H

#include "stm32f10x.h"

#define MODE_MEASURE       0u /* 只测距，电机停转 */
#define MODE_FOLLOW        1u /* 空地跟随 */
#define MODE_AVOID_STOP    2u /* 空地停车避障 */
#define MODE_AVOID         3u /* 空地转向避障 */
#define MODE_TRACK         4u /* 地图只循迹，使用用户原程序 */
#define MODE_WIFI_TEST     5u /* 只测试Wi-Fi联网和回显，电机始终停车 */

#define MODE_WIFI_REMOTE   6u /* Independent wireless remote control */

#define AVOID_CRUISE       0u
#define AVOID_BRAKE        1u
#define AVOID_TURN         2u
#define AVOID_SETTLE       3u
#define AVOID_BLOCKED      9u

#include "ControlConfig.h"

extern volatile uint8_t g_control_mode;
extern volatile uint8_t g_control_restart;
extern volatile uint8_t g_avoid_phase;

void Control_Init(uint8_t mode);
void Control_Task(void);
/* Connected TCP payload only; called from the main loop, never from IRQ. */
void Control_ReceiveByte(uint8_t byte, uint32_t now_ms);

#endif
