#include "Control.h"
#include "HCSR04.h"
#include "Car.h"
#include "Track.h"
#include "ESP8266.h"
#include "RemoteControl.h"

volatile uint8_t g_control_mode = CONTROL_DEFAULT_MODE;
volatile uint8_t g_control_restart;
volatile uint8_t g_avoid_phase;

static uint8_t previous_mode;
static uint8_t wifi_selected;
static uint8_t wait_new_sample;
static uint8_t obstacle_latched;
static uint8_t recovery_pending;
static uint32_t mode_started_ms;
static uint32_t last_control_ms;
static uint32_t phase_ms;
static uint32_t recovery_ms;

static void SetPhase(uint8_t phase, uint32_t now)
{
    Car_Stop();
    g_avoid_phase = phase;
    phase_ms = now;
    recovery_pending = 0;
}

void Control_Init(uint8_t mode)
{
    if (mode > MODE_WIFI_REMOTE)
        mode = MODE_MEASURE;
    g_control_mode = mode;
    previous_mode = mode;
    wifi_selected = 0;
    Track_Reset();
    g_control_restart = 0;
    mode_started_ms = HCSR04_Millis();
    last_control_ms = mode_started_ms;
    RemoteControl_Init(mode_started_ms);
    wait_new_sample = 1;
    obstacle_latched = 0;
    SetPhase(AVOID_CRUISE, mode_started_ms);
}

/* Single ASCII commands avoid collisions with the existing numeric keys.
 * CR/LF and whitespace are separators; they never renew a motion timeout. */
void Control_ReceiveByte(uint8_t byte, uint32_t now)
{
    uint8_t mode;
    const char *reply;
    if (!g_wifi_connected)
        return;
    switch (byte)
    {
    case '\r': case '\n': case ' ': case '\t': return;
    case 'T': mode = MODE_TRACK; reply = "MODE=TRACK\r\n"; break;
    case 'F': mode = MODE_FOLLOW; reply = "MODE=FOLLOW\r\n"; break;
    case 'A': mode = MODE_AVOID; reply = "MODE=AVOID\r\n"; break;
    case 'P': mode = MODE_AVOID_STOP; reply = "MODE=AVOID_STOP\r\n"; break;
    case 'S': mode = MODE_MEASURE; reply = "MODE=MEASURE STOP\r\n"; break;
    case 'W': mode = MODE_WIFI_TEST; reply = "MODE=WIFI_TEST STOP\r\n"; break;
    case 'M': case '0':
        mode = MODE_WIFI_REMOTE; reply = "MODE=MANUAL STOP\r\n"; break;
    case '2': case '8': case '4': case '6': case '1': case '3':
        /* Mode selection is explicit: numbers cannot interrupt autonomy. */
        if (g_control_mode == MODE_WIFI_REMOTE)
            RemoteControl_ReceiveByte(byte, now);
        return;
    default:
        Control_Init(MODE_WIFI_REMOTE);
        (void)ESP8266_QueueReply("ERR=COMMAND MODE=MANUAL STOP\r\n");
        return;
    }
    /* Repeated automatic-mode keys must not restart sonar/avoidance timers. */
    if (mode != g_control_mode || mode == MODE_WIFI_REMOTE ||
        mode == MODE_MEASURE || mode == MODE_WIFI_TEST)
        Control_Init(mode);
    wifi_selected = 1;
    (void)ESP8266_QueueReply(reply);
}

static int16_t FollowPWM(int32_t error, int16_t maximum)
{
    int32_t pwm = error * FOLLOW_KP;
    if (pwm < FOLLOW_MIN_PWM)
        pwm = FOLLOW_MIN_PWM;
    if (pwm > maximum)
        pwm = maximum;
    return (int16_t)pwm;
}

static void Follow(uint16_t distance)
{
    int32_t error = (int32_t)distance - FOLLOW_TARGET_MM;
    int16_t pwm;
    if (distance <= EMERGENCY_MM || distance > FOLLOW_LOST_MM)
    {
        Car_Stop();
    }
    else if (error > FOLLOW_DEADBAND_MM)
    {
        pwm = FollowPWM(error, FOLLOW_FORWARD_MAX);
        Car_SetSpeed(pwm, pwm);
    }
    else if (error < -FOLLOW_DEADBAND_MM)
    {
        pwm = FollowPWM(-error, FOLLOW_REVERSE_MAX);
        Car_SetSpeed(-pwm, -pwm);
    }
    else
    {
        Car_Stop();
    }
}

static void StopAvoid(uint16_t distance)
{
    if (distance <= STOP_MM)
        obstacle_latched = 1;
    else if (distance >= RELEASE_MM)
        obstacle_latched = 0;

    if (obstacle_latched)
        Car_Stop();
    else
        Car_SetSpeed(MOVE_PWM, MOVE_PWM);
}

static void TurnAvoid(uint16_t distance, uint32_t now)
{
    if (distance <= EMERGENCY_MM)
    {
        SetPhase(AVOID_BLOCKED, now);
        return;
    }

    if (g_avoid_phase == AVOID_BLOCKED)
    {
        Car_Stop();
        if (distance < RELEASE_MM)
        {
            recovery_pending = 0;
        }
        else if (!recovery_pending)
        {
            recovery_pending = 1;
            recovery_ms = now;
        }
        else if ((uint32_t)(now - recovery_ms) >= AVOID_RECOVER_MS)
        {
            SetPhase(AVOID_CRUISE, now);
        }
        return;
    }

    switch (g_avoid_phase)
    {
    case AVOID_CRUISE:
        if (distance <= STOP_MM)
            SetPhase(AVOID_BRAKE, now);
        else
            Car_SetSpeed(MOVE_PWM, MOVE_PWM);
        break;

    case AVOID_BRAKE:
        Car_Stop();
        if ((uint32_t)(now - phase_ms) >= BRAKE_MS)
        {
            SetPhase(AVOID_TURN, now);
            Car_SetSpeed(TURN_PWM, -TURN_PWM);
        }
        break;

    case AVOID_TURN:
        if ((uint32_t)(now - phase_ms) >= TURN_MS)
            SetPhase(AVOID_SETTLE, now);
        else
            Car_SetSpeed(TURN_PWM, -TURN_PWM);
        break;

    case AVOID_SETTLE:
        Car_Stop();
        /* Require an echo completed after the new heading has settled. */
        if ((uint32_t)(now - phase_ms) >= SETTLE_MS &&
            (int32_t)(g_hcsr04.updated_ms - phase_ms) >= (int32_t)SETTLE_MS)
        {
            if (distance >= RELEASE_MM)
                SetPhase(AVOID_CRUISE, now);
            else
            {
                SetPhase(AVOID_TURN, now);
                Car_SetSpeed(TURN_PWM, -TURN_PWM);
            }
        }
        break;

    default:
        SetPhase(AVOID_BLOCKED, now);
        break;
    }
}

void Control_Task(void)
{
    uint32_t now = HCSR04_Millis();
    uint16_t distance = g_hcsr04.distance_mm;
    uint8_t no_target;
    /* A remotely selected autonomous mode stops on disconnect. Reconnection
     * waits in manual mode for a fresh command instead of resuming motion. */
    if (wifi_selected && !g_wifi_connected)
    {
        Control_Init(MODE_WIFI_REMOTE);
        return;
    }
    if (g_control_restart || g_control_mode != previous_mode)
    {
        Control_Init(g_control_mode);
        return;
    }

    /* Map mode runs the user's original tracking on every loop. Ultrasound
     * readings, target distance and avoidance phases cannot stop tracking. */
    if (g_control_mode == MODE_TRACK)
    {
        Track_Process();
        return;
    }

    if (g_control_mode == MODE_WIFI_TEST)
    {
        Car_Stop();
        return;
    }

    if (g_control_mode == MODE_WIFI_REMOTE)
    {
        RemoteOutput output = RemoteControl_Update(g_wifi_connected, now);
        Car_SetMotorSpeeds(output.motor[0], output.motor[1],
                           output.motor[2], output.motor[3]);
        return;
    }

    if ((uint32_t)(now - last_control_ms) < CONTROL_PERIOD_MS)
        return;
    last_control_ms = now;

    if (g_control_mode == MODE_MEASURE)
    {
        Car_Stop();
        return;
    }

    if (wait_new_sample)
    {
        if ((int32_t)(g_hcsr04.updated_ms - mode_started_ms) <= 0)
        {
            Car_Stop();
            return;
        }
        wait_new_sample = 0;
    }

    /* A completed long echo (including the handbook's 66 ms no-target
     * pulse) is distinct from a disconnected sensor or a stuck-high echo.
     * Avoidance can treat it as clear; following must stop on target loss. */
    no_target = (uint8_t)(g_hcsr04.status == HCSR04_NO_TARGET &&
        (g_control_mode == MODE_AVOID || g_control_mode == MODE_AVOID_STOP));
    if ((!g_hcsr04.valid && !no_target) ||
        (uint32_t)(now - g_hcsr04.updated_ms) >= SENSOR_STALE_MS)
    {
        Car_Stop();
        if (g_control_mode == MODE_AVOID && g_avoid_phase != AVOID_CRUISE)
            SetPhase(AVOID_BLOCKED, now);
        return;
    }

    /* Internal comparison sentinel, never published as a measured distance. */
    if (no_target)
        distance = 0xffffu;
    switch (g_control_mode)
    {
    case MODE_FOLLOW: Follow(distance); break;
    case MODE_AVOID_STOP: StopAvoid(distance); break;
    case MODE_AVOID: TurnAvoid(distance, now); break;
    default: Car_Stop(); break;
    }
}
