#include "RemoteControl.h"
#include "RemoteConfig.h"

#if REMOTE_MOVE_PWM < 0 || REMOTE_MOVE_PWM > 1000 || REMOTE_TURN_PWM < 0 || REMOTE_TURN_PWM > 1000
#error Remote_PWM_must_be_between_0_and_1000
#endif
#if REMOTE_STRAFE_SIGN != 1 && REMOTE_STRAFE_SIGN != -1
#error REMOTE_STRAFE_SIGN_must_be_1_or_minus_1
#endif
#if REMOTE_COMMAND_TIMEOUT_MS == 0u || REMOTE_COMMAND_TIMEOUT_MS > 60000u
#error Remote_timeout_must_be_between_1_and_60000_ms
#endif
#if REMOTE_REAR_LEFT_MOTOR < 1 || REMOTE_REAR_LEFT_MOTOR > 4 || \
    REMOTE_REAR_RIGHT_MOTOR < 1 || REMOTE_REAR_RIGHT_MOTOR > 4 || \
    REMOTE_FRONT_RIGHT_MOTOR < 1 || REMOTE_FRONT_RIGHT_MOTOR > 4 || \
    REMOTE_FRONT_LEFT_MOTOR < 1 || REMOTE_FRONT_LEFT_MOTOR > 4
#error Remote_motor_IDs_must_be_between_1_and_4
#endif
#if REMOTE_REAR_LEFT_MOTOR == REMOTE_REAR_RIGHT_MOTOR || \
    REMOTE_REAR_LEFT_MOTOR == REMOTE_FRONT_RIGHT_MOTOR || \
    REMOTE_REAR_LEFT_MOTOR == REMOTE_FRONT_LEFT_MOTOR || \
    REMOTE_REAR_RIGHT_MOTOR == REMOTE_FRONT_RIGHT_MOTOR || \
    REMOTE_REAR_RIGHT_MOTOR == REMOTE_FRONT_LEFT_MOTOR || \
    REMOTE_FRONT_RIGHT_MOTOR == REMOTE_FRONT_LEFT_MOTOR
#error Remote_motor_IDs_must_be_unique
#endif

volatile uint8_t g_remote_command;
volatile uint8_t g_remote_active;
volatile uint8_t g_remote_timed_out;
volatile uint32_t g_remote_last_command_ms;
volatile int16_t g_remote_pwm[4];

void RemoteControl_Init(uint32_t now)
{
    unsigned i;
    g_remote_command = '0';
    g_remote_active = g_remote_timed_out = 0;
    g_remote_last_command_ms = now;
    for (i = 0; i < 4; ++i)
        g_remote_pwm[i] = 0;
}

void RemoteControl_ReceiveByte(uint8_t byte, uint32_t now)
{
    g_remote_command = byte;
    g_remote_last_command_ms = now;
    g_remote_timed_out = 0;
    switch (byte)
    {
    case '2': case '8': case '4': case '6': case '1': case '3':
        g_remote_active = 1;
        break;
    default:
        /* Includes ASCII '0', line endings and raw numeric 0x02. */
        g_remote_active = 0;
        break;
    }
}

RemoteOutput RemoteControl_Update(uint8_t connected, uint32_t now)
{
    RemoteOutput output = {{0, 0, 0, 0}};
    int16_t rl = 0, rr = 0, fr = 0, fl = 0;
    int16_t move = REMOTE_MOVE_PWM;
    int16_t turn = REMOTE_TURN_PWM;
    unsigned i;
    if (!connected)
    {
        /* Reconnecting cannot resurrect a previous movement command. */
        RemoteControl_Init(now);
        return output;
    }
    if (g_remote_active &&
        (uint32_t)(now - g_remote_last_command_ms) >= REMOTE_COMMAND_TIMEOUT_MS)
    {
        g_remote_active = 0;
        g_remote_timed_out = 1;
    }
    if (g_remote_active)
    {
        switch (g_remote_command)
        {
        case '2': rl = rr = fr = fl = move; break;
        case '8': rl = rr = fr = fl = -move; break;
        case '4':
            rl = fr = (int16_t)(move * REMOTE_STRAFE_SIGN);
            rr = fl = -rl;
            break;
        case '6':
            rr = fl = (int16_t)(move * REMOTE_STRAFE_SIGN);
            rl = fr = -rr;
            break;
        case '1': rl = fl = -turn; rr = fr = turn; break;
        case '3': rl = fl = turn; rr = fr = -turn; break;
        default: break;
        }
    }
    output.motor[REMOTE_REAR_LEFT_MOTOR - 1] = rl;
    output.motor[REMOTE_REAR_RIGHT_MOTOR - 1] = rr;
    output.motor[REMOTE_FRONT_RIGHT_MOTOR - 1] = fr;
    output.motor[REMOTE_FRONT_LEFT_MOTOR - 1] = fl;
    for (i = 0; i < 4; ++i)
        g_remote_pwm[i] = output.motor[i];
    return output;
}
