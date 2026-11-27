#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "Control.h"
#include "HCSR04.h"
#include "ESP8266.h"
#include "WifiUart.h"
#include "WifiConfig.h"
#include "RemoteControl.h"
#include "RemoteConfig.h"

volatile HCSR04_Data g_hcsr04;
static uint32_t now;
static int16_t motors[4];
static unsigned track_steps, track_resets, uart_starts;
static uint8_t rx[8192], fault;
static unsigned head, tail;
static char tx[16384];
static unsigned tx_length;

uint32_t HCSR04_Millis(void) { return now; }
void Car_SetMotorSpeeds(int16_t a, int16_t b, int16_t c, int16_t d)
{ motors[0] = a; motors[1] = b; motors[2] = c; motors[3] = d; }
void Car_Stop(void) { Car_SetMotorSpeeds(0, 0, 0, 0); }
void Car_SetSpeed(int16_t l, int16_t r) { Car_SetMotorSpeeds(l, r, r, l); }
void Track_Process(void) { ++track_steps; Car_SetSpeed(400, 400); }
void Track_Reset(void) { ++track_resets; }
void WifiUart_Init(void) { ++uart_starts; head = tail = 0; }
void WifiUart_Stop(void) { }
uint8_t WifiUart_Read(uint8_t *byte)
{ if (head == tail) return 0; *byte = rx[tail++]; return 1; }
uint8_t WifiUart_Write(const char *text, uint16_t size)
{
    assert(tx_length + size < sizeof(tx));
    memcpy(tx + tx_length, text, size); tx_length += size; tx[tx_length] = 0;
    return 1;
}
uint8_t WifiUart_TakeFault(void) { uint8_t value = fault; fault = 0; return value; }

static void task(void) { ESP8266_Task(now); Control_Task(); }
static void tick(uint32_t delta) { now += delta; task(); }
static void feed(const char *text)
{
    unsigned size = (unsigned)strlen(text);
    assert(head + size < sizeof(rx));
    memcpy(rx + head, text, size); head += size; task();
}
static void stopped(void)
{ for (unsigned i = 0; i < 4; ++i) assert(motors[i] == 0); }
static void sample(uint16_t mm)
{
    now += CONTROL_PERIOD_MS;
    g_hcsr04.distance_mm = mm; g_hcsr04.valid = 1;
    g_hcsr04.status = HCSR04_OK; g_hcsr04.updated_ms = now;
    task();
}
static void finish_send(const char *expected)
{
    unsigned start = tx_length;
    assert(g_wifi_state == WIFI_SEND_PROMPT);
    feed("> ");
    assert(tx_length - start == strlen(expected));
    assert(memcmp(tx + start, expected, strlen(expected)) == 0);
    feed("SEND OK\r\n");
}
static void flush_reply(const char *reply, const char *echo)
{
    finish_send(reply);
    /* The original RX diagnostic echo is sent after the mode status. */
    finish_send(echo);
    assert(g_wifi_state == WIFI_CONNECTED);
}
static void payload(const char *data)
{
    char header[32];
    snprintf(header, sizeof(header), "+IPD,%u:", (unsigned)strlen(data));
    feed(header); feed(data);
}
static void connect_peer(void)
{
    feed("CONNECT\r\nOK\r\n");
    finish_send("hello!!! I am ESP-01S\r\n");
    assert(g_wifi_connected && g_wifi_state == WIFI_CONNECTED);
}
static void setup(void)
{
    now = 1000;
    Control_Init(MODE_WIFI_REMOTE);
    ESP8266_Init(now); ESP8266_SetReceiveHandler(Control_ReceiveByte);
    tick(WIFI_BOOT_WAIT_MS); tick(WIFI_ESCAPE_GUARD_MS);
    tick(WIFI_LINE_SETTLE_MS); feed("OK\r\nready\r\n");
    for (unsigned i = 0; i < 5; ++i) feed("OK\r\n");
    assert(g_wifi_state == WIFI_CONNECTING);
    connect_peer(); stopped();
}

static void modes_and_motion(void)
{
    unsigned resets, steps;
    setup();
    payload("2\r\n");
    for (unsigned i = 0; i < 4; ++i) assert(motors[i] == REMOTE_MOVE_PWM);
    finish_send("RX:2\r\n\r\n");
    tick(REMOTE_COMMAND_TIMEOUT_MS - 1); assert(motors[0] > 0);
    payload("\r\n"); finish_send("RX:\r\n\r\n");
    tick(1); stopped(); assert(g_remote_timed_out);

    payload("T\r\n"); assert(g_control_mode == MODE_TRACK && track_steps);
    flush_reply("MODE=TRACK\r\n", "RX:T\r\n\r\n");
    assert(!g_remote_active);
    resets = track_resets;
    payload("T"); assert(track_resets == resets);
    flush_reply("MODE=TRACK\r\n", "RX:T\r\n");
    payload("8"); assert(g_control_mode == MODE_TRACK);
    finish_send("RX:8\r\n"); /* Numbers do not change autonomous modes. */
    payload("F"); assert(g_control_mode == MODE_FOLLOW); stopped();
    steps = track_steps;
    flush_reply("MODE=FOLLOW\r\n", "RX:F\r\n");
    tick(20); stopped(); /* Old/no echo cannot start following. */
    sample(500); assert(motors[0] > 0);
    sample(150); assert(motors[0] < 0);
    sample(250); stopped();
    assert(track_steps == steps);

    payload("A"); assert(g_control_mode == MODE_AVOID); stopped();
    flush_reply("MODE=AVOID\r\n", "RX:A\r\n");
    sample(500); assert(motors[0] == MOVE_PWM);
    sample(180); stopped(); assert(g_avoid_phase == AVOID_BRAKE);
    now += BRAKE_MS; sample(180);
    assert(g_avoid_phase == AVOID_TURN && motors[0] > 0 && motors[1] < 0);
    payload("0"); stopped(); assert(g_control_mode == MODE_WIFI_REMOTE);
    assert(g_avoid_phase == AVOID_CRUISE && !g_remote_active);
    flush_reply("MODE=MANUAL STOP\r\n", "RX:0\r\n");
    task(); stopped();

    payload("P"); assert(g_control_mode == MODE_AVOID_STOP); stopped();
    flush_reply("MODE=AVOID_STOP\r\n", "RX:P\r\n");
    sample(500); assert(motors[0] > 0);
    sample(180); stopped(); sample(250); stopped();
    sample(300); assert(motors[0] > 0);
    payload("S"); assert(g_control_mode == MODE_MEASURE); stopped();
    flush_reply("MODE=MEASURE STOP\r\n", "RX:S\r\n");
    sample(500); stopped();
    payload("W"); assert(g_control_mode == MODE_WIFI_TEST); stopped();
    flush_reply("MODE=WIFI_TEST STOP\r\n", "RX:W\r\n");
    payload("2"); stopped(); finish_send("RX:2\r\n");

    payload("M2"); assert(g_control_mode == MODE_WIFI_REMOTE && motors[0] > 0);
    flush_reply("MODE=MANUAL STOP\r\n", "RX:M2\r\n");
    /* Multiple keys in one TCP packet keep ordering; M does not lose '2'. */
    payload("1"); assert(motors[0] < 0 && motors[1] > 0); finish_send("RX:1\r\n");
    payload("3"); assert(motors[0] > 0 && motors[1] < 0); finish_send("RX:3\r\n");
    payload("8"); assert(motors[0] < 0 && motors[1] < 0); finish_send("RX:8\r\n");
    payload("4"); assert(motors[0] > 0 && motors[1] < 0 && motors[2] > 0);
    finish_send("RX:4\r\n");
    payload("6"); assert(motors[0] < 0 && motors[1] > 0 && motors[2] < 0);
    finish_send("RX:6\r\n");
    payload("M"); stopped(); flush_reply("MODE=MANUAL STOP\r\n", "RX:M\r\n");

    payload("T"); flush_reply("MODE=TRACK\r\n", "RX:T\r\n");
    payload("?"); stopped(); assert(g_control_mode == MODE_WIFI_REMOTE);
    flush_reply("ERR=COMMAND MODE=MANUAL STOP\r\n", "RX:?\r\n");
    {
        char data[91], echo[70];
        memset(data, 'T', 89); data[89] = '0'; data[90] = 0;
        payload(data); stopped(); assert(g_control_mode == MODE_WIFI_REMOTE);
        memcpy(echo, "RX:", 3); memset(echo + 3, 'T', 64);
        memcpy(echo + 67, "\r\n", 3);
        flush_reply("MODE=MANUAL STOP\r\n", echo);
    }
    assert(uart_starts == 1); /* No mode switch restarts/stops the UART. */
}

static void disconnects_and_frames(void)
{
    const char commands[] = "TFAP";
    for (unsigned i = 0; i < sizeof(commands) - 1; ++i) {
        char key[2] = {commands[i], 0};
        char reply[48], echo[16];
        const char *names[] = {"TRACK", "FOLLOW", "AVOID", "AVOID_STOP"};
        payload(key);
        snprintf(reply, sizeof(reply), "MODE=%s\r\n", names[i]);
        snprintf(echo, sizeof(echo), "RX:%c\r\n", key[0]);
        flush_reply(reply, echo);
        sample(500); assert(motors[0] > 0);
        feed("CLOSED\r\n"); stopped();
        assert(g_control_mode == MODE_WIFI_REMOTE && !g_wifi_connected);
        Control_ReceiveByte('T', now); assert(g_control_mode == MODE_WIFI_REMOTE);
        tick(WIFI_RETRY_MS); connect_peer(); stopped();
    }
    feed("T\r\n+IPD,1"); stopped();
    assert(g_control_mode == MODE_WIFI_REMOTE); /* AT text is not payload. */
    feed(":"); stopped(); feed("T"); assert(g_control_mode == MODE_TRACK);
    flush_reply("MODE=TRACK\r\n", "RX:T\r\n");
    fault = 1; task(); stopped(); assert(g_control_mode == MODE_WIFI_REMOTE);

    /* A status queued behind an active send cannot leak into a new session. */
    tick(WIFI_RETRY_MS); tick(WIFI_BOOT_WAIT_MS); tick(WIFI_ESCAPE_GUARD_MS);
    tick(WIFI_LINE_SETTLE_MS); feed("OK\r\nready\r\n");
    for (unsigned i = 0; i < 5; ++i) feed("OK\r\n");
    connect_peer();
    payload("2"); /* Echo send is in progress when the mode command arrives. */
    payload("F"); assert(g_control_mode == MODE_FOLLOW);
    feed("CLOSED\r\n"); stopped();
    tick(WIFI_RETRY_MS); connect_peer(); stopped();
    assert(g_wifi_state == WIFI_CONNECTED);
}

int main(void)
{
    modes_and_motion(); disconnects_and_frames();
    puts("PASS: TCP mode switching, status replies, all motion keys, global stop, new echo, CR/LF timeout, AT isolation, disconnect/reconnect");
    return 0;
}
