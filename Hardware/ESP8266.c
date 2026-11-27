#include <stdio.h>
#include <string.h>
#include "ESP8266.h"
#include "WifiUart.h"
#include "WifiConfig.h"

#if WIFI_ECHO_LIMIT == 0u || WIFI_ECHO_LIMIT > 64u
#error WIFI_ECHO_LIMIT_must_be_between_1_and_64
#endif

volatile WifiState g_wifi_state;
volatile WifiError g_wifi_error;
volatile uint8_t g_wifi_ap_ready, g_wifi_connected;
volatile uint32_t g_wifi_rx_bytes;
volatile uint16_t g_wifi_rx_length;
volatile char g_wifi_rx_text[65];
volatile char g_wifi_last_command[160], g_wifi_last_response[160];

static uint32_t state_ms, payload_ms;
static char line[160], send_data[96], echo_data[WIFI_ECHO_LIMIT];
static uint16_t line_length, send_length, echo_length;
static uint16_t payload_left, payload_length, payload_saved;
static uint8_t connect_seen, connect_ok, greeting_pending;
static uint8_t swallow_prompt_space;
static WifiReceiveHandler receive_handler;
static char reply_data[65];
static uint16_t reply_length;

static void DebugText(volatile char *target, const char *source)
{
    unsigned i;
    for (i = 0; i < 159u && source[i] != '\0'; ++i)
        target[i] = source[i];
    target[i] = '\0';
}

static void SetState(WifiState state, uint32_t now)
{
    g_wifi_state = state;
    state_ms = now;
}

static void Restart(WifiError error, uint32_t now)
{
    g_wifi_error = error;
    g_wifi_ap_ready = g_wifi_connected = 0;
    greeting_pending = 0;
    reply_length = 0;
    payload_left = echo_length = line_length = 0;
    WifiUart_Stop();
    SetState(WIFI_SETUP_RETRY, now);
}

static void RetryTCP(WifiError error, uint32_t now)
{
    g_wifi_error = error;
    g_wifi_connected = 0;
    greeting_pending = 0;
    reply_length = 0;
    echo_length = payload_left = 0;
    SetState(WIFI_TCP_RETRY, now);
}

static void Command(const char *command, WifiState next, uint32_t now)
{
    DebugText(g_wifi_last_command, command);
    if (!WifiUart_Write(command, (uint16_t)strlen(command)))
        Restart(WIFI_ERROR_UART_TX, now);
    else
        SetState(next, now);
}

static void Connect(uint32_t now)
{
    char command[96];
    connect_seen = connect_ok = 0;
    snprintf(command, sizeof(command), "AT+CIPSTART=\"TCP\",\"%s\",%u\r\n",
             WIFI_SERVER_IP, (unsigned)WIFI_SERVER_PORT);
    Command(command, WIFI_CONNECTING, now);
}

static void Connected(uint32_t now)
{
    g_wifi_connected = 1;
    g_wifi_error = WIFI_ERROR_NONE;
    greeting_pending = 1;
    SetState(WIFI_CONNECTED, now);
}

static void StartSend(uint32_t now)
{
    char command[32];
    snprintf(command, sizeof(command), "AT+CIPSEND=%u\r\n", (unsigned)send_length);
    Command(command, WIFI_SEND_PROMPT, now);
}

static void HandleLine(const char *text, uint32_t now)
{
    char command[160];
    if (text[0] == '\0')
        return;
    DebugText(g_wifi_last_response, text);
    if (strcmp(text, "ready") == 0)
    {
        if (g_wifi_state == WIFI_RESET || g_wifi_state == WIFI_RESET_CHECK)
            Command("ATE0\r\n", WIFI_ECHO_OFF, now);
        else if (g_wifi_state == WIFI_PROBE)
            Command("AT\r\n", WIFI_PROBE, now);
        else if (g_wifi_state != WIFI_BOOT && g_wifi_state != WIFI_ESCAPE &&
                 g_wifi_state != WIFI_SYNC_LINE)
            Restart(WIFI_ERROR_AT, now);
        return;
    }
    if (strcmp(text, "CLOSED") == 0)
    {
        if (g_wifi_ap_ready && g_wifi_state != WIFI_TCP_RETRY)
            RetryTCP(WIFI_ERROR_TCP, now);
        return;
    }
    if (strcmp(text, "ERROR") == 0 || strcmp(text, "FAIL") == 0 ||
        strcmp(text, "SEND FAIL") == 0 || strncmp(text, "busy", 4) == 0 ||
        strncmp(text, "+CIPERROR:", 10) == 0)
    {
        if (g_wifi_state == WIFI_TCP_RETRY)
            return; /* ERROR from closing an already-closed socket is expected. */
        if (g_wifi_ap_ready)
        {
            /* Explicitly close any half-established connection before retry. */
            (void)WifiUart_Write("AT+CIPCLOSE\r\n", 13u);
            RetryTCP(WIFI_ERROR_TCP, now);
        }
        else if (g_wifi_state != WIFI_RESET && g_wifi_state != WIFI_BOOT &&
                 g_wifi_state != WIFI_ESCAPE && g_wifi_state != WIFI_SYNC_LINE &&
                 g_wifi_state != WIFI_SETUP_RETRY)
            Restart(WIFI_ERROR_AT, now);
        return;
    }
    if (g_wifi_state == WIFI_CONNECTING)
    {
        if (strcmp(text, "CONNECT") == 0 || strcmp(text, "ALREADY CONNECTED") == 0)
            connect_seen = 1;
        if (strcmp(text, "OK") == 0)
            connect_ok = 1;
        if (connect_seen && connect_ok)
            Connected(now);
        return;
    }
    if (g_wifi_state == WIFI_SEND_RESULT && strcmp(text, "SEND OK") == 0)
    {
        SetState(WIFI_CONNECTED, now);
        return;
    }
    if (strcmp(text, "OK") != 0)
        return;
    switch (g_wifi_state)
    {
    case WIFI_PROBE:
        Command("AT+RST\r\n", WIFI_RESET, now); break;
    case WIFI_RESET_CHECK:
        Command("ATE0\r\n", WIFI_ECHO_OFF, now); break;
    case WIFI_ECHO_OFF:
        Command("AT+CWMODE=2\r\n", WIFI_SET_MODE, now); break;
    case WIFI_SET_MODE:
        snprintf(command, sizeof(command), "AT+CWSAP=\"%s\",\"%s\",%u,3\r\n",
                 WIFI_AP_SSID, WIFI_AP_PASSWORD, (unsigned)WIFI_AP_CHANNEL);
        Command(command, WIFI_SET_AP, now); break;
    case WIFI_SET_AP:
        Command("AT+CIPMUX=0\r\n", WIFI_SINGLE_LINK, now); break;
    case WIFI_SINGLE_LINK:
        Command("AT+CIPMODE=0\r\n", WIFI_NORMAL_MODE, now); break;
    case WIFI_NORMAL_MODE:
        g_wifi_ap_ready = 1;
        SetState(WIFI_AP_READY, now); break;
    default: break;
    }
}

static void CompletePayload(void)
{
    unsigned i;
    g_wifi_rx_length = payload_length;
    g_wifi_rx_text[payload_saved] = '\0';
    if (echo_length == 0u && payload_saved != 0u)
    {
        echo_length = payload_saved;
        for (i = 0; i < payload_saved; ++i)
            echo_data[i] = g_wifi_rx_text[i];
    }
}

static void Receive(uint8_t byte, uint32_t now)
{
    uint32_t length;
    unsigned index;
    /* ESP8266 boot ROM uses 74880 baud. Ignore its undecodable bytes while
     * waiting for the AT firmware's normal-baud "ready" line. */
    if ((g_wifi_state == WIFI_BOOT || g_wifi_state == WIFI_ESCAPE || g_wifi_state == WIFI_SYNC_LINE ||
         g_wifi_state == WIFI_RESET) &&
        (byte >= 0x80u || (byte < ' ' && byte != '\r' && byte != '\n')))
    {
        line_length = 0;
        return;
    }
    if (payload_left != 0u)
    {
        ++g_wifi_rx_bytes;
        if (payload_saved < WIFI_ECHO_LIMIT)
            g_wifi_rx_text[payload_saved++] = (char)byte;
        payload_ms = now;
        if (g_wifi_connected && receive_handler != NULL)
            receive_handler(byte, now);
        if (--payload_left == 0u)
            CompletePayload();
        return;
    }
    if (g_wifi_state == WIFI_SEND_PROMPT && byte == '>')
    {
        line_length = 0;
        swallow_prompt_space = 1;
        if (!WifiUart_Write(send_data, send_length))
            Restart(WIFI_ERROR_UART_TX, now);
        else
            SetState(WIFI_SEND_RESULT, now);
        return;
    }
    if (swallow_prompt_space)
    {
        swallow_prompt_space = 0;
        if (byte == ' ')
            return;
    }
    if (byte == '\r' || byte == 0u)
        return;
    if (byte == '\n')
    {
        line[line_length] = '\0';
        HandleLine(line, now);
        line_length = 0;
        return;
    }
    if (line_length >= sizeof(line) - 1u)
    {
        if (g_wifi_state == WIFI_BOOT || g_wifi_state == WIFI_ESCAPE || g_wifi_state == WIFI_SYNC_LINE ||
            g_wifi_state == WIFI_RESET)
        {
            line_length = 0;
            return;
        }
        Restart(WIFI_ERROR_PROTOCOL, now);
        return;
    }
    line[line_length++] = (char)byte;
    line[line_length] = '\0';
    if (byte != ':' || strncmp(line, "+IPD,", 5) != 0)
        return;
    length = 0;
    index = 5;
    while (line[index] >= '0' && line[index] <= '9')
    {
        length = length * 10u + (unsigned)(line[index++] - '0');
        if (length > WIFI_MAX_FRAME)
        {
            Restart(WIFI_ERROR_PROTOCOL, now);
            return;
        }
    }
    /* Single-link +IPD may optionally contain remote-address metadata. */
    if (index == 5u || (line[index] != ':' && line[index] != ',') ||
        (!g_wifi_connected && !(g_wifi_state == WIFI_CONNECTING && connect_seen)))
    {
        Restart(WIFI_ERROR_PROTOCOL, now);
        return;
    }
    payload_left = payload_length = (uint16_t)length;
    payload_saved = 0;
    payload_ms = now;
    g_wifi_rx_text[0] = '\0';
    line_length = 0;
    if (length == 0u)
        CompletePayload();
}

void ESP8266_Init(uint32_t now)
{
    receive_handler = NULL;
    reply_length = 0;
    WifiUart_Init();
    g_wifi_ap_ready = g_wifi_connected = 0;
    g_wifi_error = WIFI_ERROR_NONE;
    g_wifi_rx_bytes = g_wifi_rx_length = 0;
    g_wifi_rx_text[0] = '\0';
    g_wifi_last_command[0] = g_wifi_last_response[0] = '\0';
    line_length = payload_left = payload_saved = echo_length = send_length = 0;
    connect_seen = connect_ok = greeting_pending = swallow_prompt_space = 0;
    SetState(WIFI_BOOT, now);
}

void ESP8266_Stop(void)
{
    receive_handler = NULL;
    reply_length = 0;
    WifiUart_Stop();
    g_wifi_ap_ready = g_wifi_connected = 0;
    SetState(WIFI_OFF, 0);
}

void ESP8266_SetReceiveHandler(WifiReceiveHandler handler)
{
    receive_handler = handler;
}

uint8_t ESP8266_QueueReply(const char *text)
{
    size_t length = strlen(text);
    if (!g_wifi_connected || length == 0u || length >= sizeof(reply_data))
        return 0;
    memcpy(reply_data, text, length);
    reply_length = (uint16_t)length;
    return 1;
}

void ESP8266_Task(uint32_t now)
{
    uint8_t byte;
    unsigned budget = WIFI_RX_BUDGET;
    uint32_t timeout;
    if (g_wifi_state == WIFI_OFF)
        return;
    if (g_wifi_state == WIFI_SETUP_RETRY)
    {
        if ((uint32_t)(now - state_ms) >= WIFI_RETRY_MS)
        {
            WifiUart_Init();
            line_length = payload_left = echo_length = 0;
            swallow_prompt_space = 0;
            SetState(WIFI_BOOT, now);
        }
        return;
    }
    if (WifiUart_TakeFault())
    {
        if (g_wifi_state == WIFI_BOOT || g_wifi_state == WIFI_ESCAPE || g_wifi_state == WIFI_SYNC_LINE ||
            g_wifi_state == WIFI_RESET)
            line_length = 0;
        else
        {
            Restart(WIFI_ERROR_UART_RX, now);
            return;
        }
    }
    while (budget-- != 0u && WifiUart_Read(&byte))
    {
        Receive(byte, now);
        if (g_wifi_state == WIFI_SETUP_RETRY)
            return;
    }
    if (payload_left != 0u && (uint32_t)(now - payload_ms) >= WIFI_PAYLOAD_TIMEOUT_MS)
    {
        Restart(WIFI_ERROR_PROTOCOL, now);
        return;
    }
    switch (g_wifi_state)
    {
    case WIFI_BOOT:
        if ((uint32_t)(now - state_ms) >= WIFI_BOOT_WAIT_MS)
            Command("+++", WIFI_ESCAPE, now);
        return;
    case WIFI_ESCAPE:
        if ((uint32_t)(now - state_ms) >= WIFI_ESCAPE_GUARD_MS)
            /* In command mode +++ is an unfinished line. Terminate it before
             * the next AT command; otherwise +++AT+RST may be rejected. */
            Command("\r\n", WIFI_SYNC_LINE, now);
        return;
    case WIFI_SYNC_LINE:
        if ((uint32_t)(now - state_ms) >= WIFI_LINE_SETTLE_MS)
            Command("AT\r\n", WIFI_PROBE, now);
        return;
    case WIFI_AP_READY: Connect(now); return;
    case WIFI_TCP_RETRY:
        if ((uint32_t)(now - state_ms) >= WIFI_RETRY_MS)
            Connect(now);
        return;
    case WIFI_CONNECTED:
        if (greeting_pending)
        {
            greeting_pending = 0;
            strcpy(send_data, "hello!!! I am ESP-01S\r\n");
            send_length = (uint16_t)strlen(send_data);
            StartSend(now);
        }
        else if (reply_length != 0u)
        {
            memcpy(send_data, reply_data, reply_length);
            send_length = reply_length;
            reply_length = 0;
            StartSend(now);
        }
        else if (echo_length != 0u)
        {
            memcpy(send_data, "RX:", 3);
            memcpy(send_data + 3, echo_data, echo_length);
            memcpy(send_data + 3 + echo_length, "\r\n", 2);
            send_length = echo_length + 5u;
            echo_length = 0;
            StartSend(now);
        }
        return;
    default: break;
    }
    timeout = WIFI_AT_TIMEOUT_MS;
    if (g_wifi_state == WIFI_RESET)
        timeout = WIFI_RESET_TIMEOUT_MS;
    else if (g_wifi_state == WIFI_SET_AP)
        timeout = WIFI_AP_TIMEOUT_MS;
    else if (g_wifi_state == WIFI_CONNECTING)
        timeout = WIFI_CONNECT_TIMEOUT_MS;
    if ((uint32_t)(now - state_ms) >= timeout)
    {
        if (g_wifi_state == WIFI_RESET)
        {
            /* Some AT firmwares omit ready or emit it at another baud rate.
             * An explicit AT/OK exchange is enough to verify readiness. */
            Command("AT\r\n", WIFI_RESET_CHECK, now);
            return;
        }
        /* A partially accepted CIPSEND might still be waiting for raw bytes.
         * Reset that case; sending another AT command would corrupt the stream. */
        if (g_wifi_state == WIFI_SEND_PROMPT || g_wifi_state == WIFI_SEND_RESULT)
            Restart(WIFI_ERROR_TIMEOUT, now);
        else if (g_wifi_ap_ready)
        {
            (void)WifiUart_Write("AT+CIPCLOSE\r\n", 13u);
            RetryTCP(WIFI_ERROR_TIMEOUT, now);
        }
        else
            Restart(WIFI_ERROR_TIMEOUT, now);
    }
}
