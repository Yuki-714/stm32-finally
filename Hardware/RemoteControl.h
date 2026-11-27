#ifndef USER_REMOTE_CONTROL_H
#define USER_REMOTE_CONTROL_H
#include <stdint.h>

typedef struct {
    int16_t motor[4]; /* Physical motor IDs 1,2,3,4; positive = forward. */
} RemoteOutput;

extern volatile uint8_t g_remote_command;
extern volatile uint8_t g_remote_active;
extern volatile uint8_t g_remote_timed_out;
extern volatile uint32_t g_remote_last_command_ms;
extern volatile int16_t g_remote_pwm[4];

void RemoteControl_Init(uint32_t now_ms);
void RemoteControl_ReceiveByte(uint8_t byte, uint32_t now_ms);
RemoteOutput RemoteControl_Update(uint8_t connected, uint32_t now_ms);

#endif
