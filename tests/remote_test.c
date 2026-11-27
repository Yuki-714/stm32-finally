#include <assert.h>
#include <stdio.h>
#include "RemoteControl.h"
#include "RemoteConfig.h"

static void expect(uint32_t now, int a, int b, int c, int d)
{
    RemoteOutput out = RemoteControl_Update(1, now);
    assert(out.motor[0] == a && out.motor[1] == b);
    assert(out.motor[2] == c && out.motor[3] == d);
    for (unsigned i = 0; i < 4; ++i) assert(g_remote_pwm[i] == out.motor[i]);
}

int main(void)
{
    const int m = REMOTE_MOVE_PWM, t = REMOTE_TURN_PWM;
    const uint8_t commands[] = {'2','8','4','6','1','3'};
    const int signs[6][4] = {{1,1,1,1},{-1,-1,-1,-1},{1,-1,1,-1},
                             {-1,1,-1,1},{-1,1,1,-1},{1,-1,-1,1}};
    uint32_t now = 100;
    RemoteControl_Init(now); expect(now, 0, 0, 0, 0);
    for (unsigned j = 0; j < 6; ++j) {
        int pwm = j < 4 ? m : t;
        RemoteControl_ReceiveByte(commands[j], now);
        expect(now, signs[j][0]*pwm, signs[j][1]*pwm, signs[j][2]*pwm, signs[j][3]*pwm);
    }
    /* Every unsupported byte stops, including numeric 0x02 and CR/LF. */
    for (unsigned byte = 0; byte < 256; ++byte) {
        if (byte == '2' || byte == '8' || byte == '4' || byte == '6' || byte == '1' || byte == '3') continue;
        RemoteControl_ReceiveByte('2', now);
        RemoteControl_ReceiveByte((uint8_t)byte, now);
        expect(now, 0, 0, 0, 0);
    }
    RemoteControl_ReceiveByte('2', now);
    expect(now + REMOTE_COMMAND_TIMEOUT_MS - 1, m, m, m, m);
    expect(now + REMOTE_COMMAND_TIMEOUT_MS, 0, 0, 0, 0);
    assert(g_remote_timed_out && !g_remote_active);
    now += REMOTE_COMMAND_TIMEOUT_MS;
    for (unsigned j = 0; j < 30; ++j) {
        RemoteControl_ReceiveByte('2', now); now += 200;
        expect(now, m, m, m, m);
        assert(!g_remote_timed_out);
    }
    (void)RemoteControl_Update(0, now);
    expect(now, 0, 0, 0, 0);
    assert(!g_remote_active); /* Reconnect cannot resume old movement. */
    now = UINT32_MAX - 499u;
    RemoteControl_ReceiveByte('8', now);
    expect(now + REMOTE_COMMAND_TIMEOUT_MS - 1, -m, -m, -m, -m);
    expect(now + REMOTE_COMMAND_TIMEOUT_MS, 0, 0, 0, 0);
    puts("PASS: six mecanum commands, all unsupported bytes stop, refresh, timeout, disconnect, rollover");
    return 0;
}
