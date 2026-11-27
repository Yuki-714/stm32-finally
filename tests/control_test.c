#include <assert.h>
#include <stdio.h>
#include "Control.h"
#include "HCSR04.h"
#include "Track.h"
#include "RemoteControl.h"
#include "RemoteConfig.h"

volatile HCSR04_Data g_hcsr04;
volatile uint8_t g_wifi_connected;
uint8_t ESP8266_QueueReply(const char *text) { (void)text; return g_wifi_connected; }
static uint32_t now;
static int16_t left, right;
static int16_t motors[4];
static uint8_t line;
uint32_t HCSR04_Millis(void) { return now; }
void Car_Stop(void) { left = right = 0; for (unsigned i = 0; i < 4; ++i) motors[i] = 0; }
void Car_SetMotorSpeeds(int16_t a, int16_t b, int16_t c, int16_t d)
{ motors[0] = left = a; motors[1] = right = b; motors[2] = c; motors[3] = d; }
void Car_SetSpeed(int16_t l, int16_t r) { left = l; right = r; }
void Car_Forward(uint16_t speed) { Car_SetSpeed((int16_t)speed, (int16_t)speed); }
void Car_TrackLeftSmall(void) { Car_SetSpeed(220, 500); }
void Car_TrackLeftLarge(void) { Car_SetSpeed(0, 550); }
void Car_TrackRightSmall(void) { Car_SetSpeed(500, 220); }
void Car_TrackRightLarge(void) { Car_SetSpeed(550, 0); }
uint16_t GPIO_ReadInputData(int port)
{
    uint16_t pins = 0;
    (void)port;
    if (!(line & 8u)) pins |= GPIO_Pin_1;
    if (!(line & 4u)) pins |= GPIO_Pin_0;
    if (!(line & 2u)) pins |= GPIO_Pin_4;
    if (!(line & 1u)) pins |= GPIO_Pin_5;
    return pins;
}
int GPIO_ReadInputDataBit(int port, uint32_t pins)
{ return (GPIO_ReadInputData(port) & pins) != 0; }
void RCC_APB2PeriphClockCmd(uint32_t p, int e) { (void)p; (void)e; }
void GPIO_PinRemapConfig(int r, int e) { (void)r; (void)e; }
void GPIO_StructInit(GPIO_InitTypeDef *v) { (void)v; }
void GPIO_Init(int p, GPIO_InitTypeDef *v) { (void)p; (void)v; }

static void init(uint8_t mode)
{
    now = 1000;
    g_hcsr04.valid = 0;
    g_hcsr04.status = HCSR04_NO_DATA;
    g_hcsr04.updated_ms = now;
    line = 6;
    Track_Process(); /* Reset original last-direction memory by centering. */
    Control_Init(mode);
    assert(left == 0 && right == 0);
}
static void step(uint16_t mm, uint8_t valid, uint32_t elapsed)
{
    now += elapsed;
    g_hcsr04.distance_mm = mm;
    g_hcsr04.valid = valid;
    g_hcsr04.status = valid ? HCSR04_OK : HCSR04_NO_RISE;
    g_hcsr04.updated_ms = now;
    Control_Task();
}
static void stop(void) { assert(left == 0 && right == 0); }

static void original_tracking_test(void)
{
    /* Check every input combination with each possible previous direction. */
    for (unsigned previous = 0; previous < 3; ++previous) {
        for (unsigned state = 0; state < 16; ++state) {
            int16_t expected_l = 400, expected_r = 400;
            line = 6; Track_Process();
            if (previous == 1) { line = 8; Track_Process(); }
            if (previous == 2) { line = 1; Track_Process(); }
            line = (uint8_t)state;
            Track_Process();
            switch (state) {
            case 0:
                expected_l = previous == 2 ? 550 : 0;
                expected_r = previous == 1 ? 550 : 0;
                break;
            case 1: expected_l = 550; expected_r = 0; break;
            case 2: expected_l = 500; expected_r = 220; break;
            case 4: expected_l = 220; expected_r = 500; break;
            case 8: expected_l = 0; expected_r = 550; break;
            default: break;
            }
            assert(left == expected_l && right == expected_r);
        }
    }

    /* Actual Control + Track integration: losing and regaining the line. */
    init(MODE_TRACK);
    line = 2; step(500, 1, 10); assert(left == 500 && right == 220);
    line = 0; step(500, 1, 10); assert(left == 550 && right == 0);
    line = 6; step(500, 1, 10); assert(left == 400 && right == 400);
    line = 0; step(500, 1, 10); stop();
    line = 4; step(500, 1, 10); assert(left == 220 && right == 500);
    line = 0; step(500, 1, 10); assert(left == 0 && right == 550);
    Control_Init(MODE_WIFI_REMOTE);
    Control_Init(MODE_TRACK);
    line = 0; Control_Task(); stop(); /* No old direction after mode re-entry. */
    line = 15; step(500, 1, 10); assert(left == 400 && right == 400);
    line = 6; step(500, 1, 10); assert(left == 400 && right == 400);
    assert(g_avoid_phase == 0);
}


static void follow_test(void)
{
    init(MODE_FOLLOW);
    step(500, 0, 10); stop();
    step(200, 1, 10); stop();
    step(250, 1, 10); stop();
    step(300, 1, 10); stop();
    step(301, 1, 10); assert(left > 0 && right == left);
    step(600, 1, 10); assert(left == FOLLOW_FORWARD_MAX);
    step(199, 1, 10); assert(left < 0 && right == left);
    step(101, 1, 10); assert(-left <= FOLLOW_REVERSE_MAX);
    step(100, 1, 10); stop();
    step(FOLLOW_LOST_MM + 1, 1, 10); stop();
    step(500, 1, 10); assert(left > 0);
    now += SENSOR_STALE_MS; Control_Task(); stop();

    for (line = 0; line < 16; ++line) {
        step(600, 1, 10); assert(left == FOLLOW_FORWARD_MAX && left == right);
    }

    now = UINT32_MAX - 15u;
    g_hcsr04.updated_ms = now;
    Control_Init(MODE_FOLLOW);
    step(500, 1, 20); assert(left > 0);
    now += SENSOR_STALE_MS; Control_Task(); stop();
}

static void mode_isolation_test(void)
{
    init(MODE_TRACK);
    /* No advancing clock or valid ultrasound is required to track. */
    g_hcsr04.updated_ms = UINT32_MAX;
    for (unsigned status = HCSR04_OK; status <= HCSR04_NO_TARGET; ++status) {
        g_hcsr04.valid = 0;
        g_hcsr04.status = (uint8_t)status;
        g_hcsr04.distance_mm = 0;
        g_avoid_phase = AVOID_BLOCKED;
        line = 6; Control_Task(); assert(left == 400 && right == 400);
        line = 2; Control_Task(); assert(left == 500 && right == 220);
        line = 0; Control_Task(); assert(left == 550 && right == 0);
        line = 6; Control_Task(); assert(left == 400 && right == 400);
        line = 0; Control_Task(); stop();
        line = 4; Control_Task(); assert(left == 220 && right == 500);
    }

    /* Switching to an open-ground mode stops, waits for a new echo, then
     * follows distance alone even with all IR sensors on white. */
    g_control_mode = MODE_FOLLOW; Control_Task(); stop();
    now += 10; Control_Task(); stop();
    line = 0; step(500, 1, 10); assert(left > 0 && left == right);
    g_control_mode = MODE_TRACK; Control_Task(); stop();
    g_hcsr04.valid = 0;
    line = 6; Control_Task(); assert(left == 400 && right == 400);

    g_control_mode = MODE_WIFI_TEST; Control_Task(); stop();
    for (line = 0; line < 16; ++line) {
        step(500, 1, 10); stop();
        step(0, 0, 10); stop();
    }

    g_control_mode = MODE_AVOID; Control_Task(); stop();
    now += 10; Control_Task(); stop();
    step(500, 1, 10); assert(left > 0);
    g_control_restart = 1; Control_Task(); stop();
    now += 10; Control_Task(); stop();
    step(500, 1, 10); assert(left > 0);
    Control_Init(255); assert(g_control_mode == MODE_MEASURE);
    step(500, 1, 10); stop();
}

static void stop_avoid_test(void)
{
    init(MODE_AVOID_STOP);
    for (line = 0; line < 16; ++line) {
        step(500, 1, 10); assert(left == MOVE_PWM && right == left);
    }
    step(STOP_MM, 1, 10); stop();
    step(250, 1, 10); stop();
    step(RELEASE_MM, 1, 10); assert(left > 0);
    step(500, 0, 10); stop();
}

static void turn_avoid_test(void)
{
    init(MODE_AVOID);
    for (line = 0; line < 16; ++line) {
        step(500, 1, 10); assert(left == MOVE_PWM && left == right);
    }
    line = 0; /* No black line anywhere on open ground. */
    step(180, 1, 10); stop(); assert(g_avoid_phase == AVOID_BRAKE);
    step(180, 1, BRAKE_MS); assert(left > 0 && right < 0);
    assert(g_avoid_phase == AVOID_TURN);
    step(180, 1, TURN_MS); stop(); assert(g_avoid_phase == AVOID_SETTLE);
    now += SETTLE_MS; Control_Task(); stop();
    assert(g_avoid_phase == AVOID_SETTLE); /* Old-heading echo is rejected. */
    step(500, 1, 10); stop(); assert(g_avoid_phase == AVOID_CRUISE);
    step(500, 1, 10); assert(left == MOVE_PWM && right == left);

    /* Still obstructed after a turn: turn again, without searching for IR. */
    step(180, 1, 10); step(180, 1, BRAKE_MS);
    step(180, 1, TURN_MS); step(250, 1, SETTLE_MS);
    assert(g_avoid_phase == AVOID_TURN && left > 0 && right < 0);
    step(500, 0, 10); stop(); assert(g_avoid_phase == AVOID_BLOCKED);
    step(299, 1, 10); step(299, 1, AVOID_RECOVER_MS); stop();
    assert(g_avoid_phase == AVOID_BLOCKED);
    step(500, 1, 10);
    step(500, 1, AVOID_RECOVER_MS - 10); stop();
    assert(g_avoid_phase == AVOID_BLOCKED);
    step(500, 1, 10); stop(); assert(g_avoid_phase == AVOID_CRUISE);
    step(500, 1, 10); assert(left > 0 && right == left);

    step(100, 1, 10); stop(); assert(g_avoid_phase == AVOID_BLOCKED);
    step(500, 1, 10);
    now += SENSOR_STALE_MS; Control_Task(); stop();
    step(500, 1, 10);
    step(500, 1, AVOID_RECOVER_MS - 10); assert(g_avoid_phase == AVOID_BLOCKED);
    step(500, 1, 10); assert(g_avoid_phase == AVOID_CRUISE);
}

static void no_target(uint32_t elapsed)
{
    now += elapsed;
    g_hcsr04.valid = 0;
    g_hcsr04.status = HCSR04_NO_TARGET;
    g_hcsr04.distance_mm = 0;
    g_hcsr04.updated_ms = now;
    Control_Task();
}

static void no_target_test(void)
{
    init(MODE_FOLLOW); no_target(80); stop(); /* Never chase a missing target. */
    init(MODE_AVOID_STOP); step(180, 1, 10); stop();
    no_target(80); assert(left > 0 && left == right);
    now += SENSOR_STALE_MS; Control_Task(); stop();

    init(MODE_AVOID); line = 0;
    no_target(80); assert(left > 0 && left == right);
    step(180, 1, 10); step(180, 1, BRAKE_MS);
    step(180, 1, TURN_MS); no_target(SETTLE_MS);
    assert(g_avoid_phase == AVOID_CRUISE);
    no_target(80); assert(left > 0 && left == right);
    /* A missing rising edge is a fault, not an explicit no-target result. */
    step(0, 0, 10); stop();
}

static void wireless_remote_test(void)
{
    init(MODE_WIFI_REMOTE);
    g_wifi_connected = 0;
    RemoteControl_ReceiveByte('2', now); Control_Task(); stop();
    g_wifi_connected = 1; Control_Task(); stop();
    RemoteControl_ReceiveByte('2', now);
    for (line = 0; line < 16; ++line) {
        /* Even invalid/stale sonar or all-white IR cannot stop remote driving. */
        Control_Task();
        for (unsigned i = 0; i < 4; ++i) assert(motors[i] == REMOTE_MOVE_PWM);
    }
    RemoteControl_ReceiveByte('4', now); Control_Task();
    assert(motors[0] > 0 && motors[1] < 0 && motors[2] > 0 && motors[3] < 0);
    RemoteControl_ReceiveByte('0', now); Control_Task(); stop();
    for (unsigned i = 0; i < 4; ++i) assert(motors[i] == 0);
    RemoteControl_ReceiveByte('2', now); Control_Task();
    now += REMOTE_COMMAND_TIMEOUT_MS; Control_Task(); stop();
    assert(g_remote_timed_out);
    RemoteControl_ReceiveByte('2', now); Control_Task(); assert(left > 0);
    g_wifi_connected = 0; Control_Task(); stop();
    g_wifi_connected = 1; Control_Task(); stop();
    RemoteControl_ReceiveByte('2', now); Control_Task(); assert(left > 0);
    g_control_mode = MODE_WIFI_TEST; Control_Task(); stop();
    RemoteControl_ReceiveByte('2', now); Control_Task(); stop();
    g_control_mode = MODE_WIFI_REMOTE; Control_Task(); stop();
    Control_Task(); stop(); /* Mode entry requires a fresh command. */
    RemoteControl_ReceiveByte('2', now); Control_Task(); assert(left > 0);
    g_control_mode = MODE_TRACK; Control_Task(); stop();
    line = 6; Control_Task(); assert(left == 400 && right == 400);
}

int main(void)
{
    original_tracking_test(); mode_isolation_test();
    follow_test(); stop_avoid_test(); turn_avoid_test(); no_target_test();
    wireless_remote_test();
    puts("PASS: original tracking, sonar-independent map mode, IR-independent open-ground modes, avoidance, faults, rollover");
    return 0;
}
