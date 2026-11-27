#ifndef USER_CONTROL_CONFIG_H
#define USER_CONTROL_CONFIG_H

/* 地图上选 MODE_TRACK；空地选 MODE_FOLLOW 或 MODE_AVOID。
 * MODE_AVOID_STOP 为额外的停车等待策略；MODE_MEASURE 仅测距。 */
#ifndef CONTROL_DEFAULT_MODE
//#define CONTROL_DEFAULT_MODE MODE_TRACK  //循迹
//#define CONTROL_DEFAULT_MODE MODE_FOLLOW  //跟随
//#define CONTROL_DEFAULT_MODE MODE_AVOID //转向避障
//#define CONTROL_DEFAULT_MODE MODE_AVOID_STOP //遇障只停车，移开后继续
//#define CONTROL_DEFAULT_MODE MODE_WIFI_TEST //联网测试，停车
#define CONTROL_DEFAULT_MODE MODE_WIFI_REMOTE //无线遥控
#endif


/* 跟随：20~30 cm 停车，远则前进，近则倒车；距离单位 mm。 */
#define FOLLOW_TARGET_MM     250
#define FOLLOW_DEADBAND_MM   50
#define FOLLOW_LOST_MM       1500u
#define FOLLOW_KP            2
#define FOLLOW_MIN_PWM       400
#define FOLLOW_FORWARD_MAX   550
#define FOLLOW_REVERSE_MAX   450

/* 下列参数只用于空地模式，不参与地图循迹。 */
#define STOP_MM              200u
#define RELEASE_MM           300u
#define EMERGENCY_MM         100u
#define SENSOR_STALE_MS      200u
#define CONTROL_PERIOD_MS    10u
#define MOVE_PWM             400
#define TURN_PWM             400
#define BRAKE_MS             200u
#define TURN_MS              450u
#define SETTLE_MS            150u
#define AVOID_RECOVER_MS     300u

#endif
