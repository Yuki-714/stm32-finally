#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ESP8266.h"
#include "WifiUart.h"
#include "WifiConfig.h"
#include "RemoteControl.h"
#include "RemoteConfig.h"

static char tx[16384];
static uint8_t rx[16384];
static unsigned rx_head, rx_tail, tx_length, uart_starts;
static uint8_t uart_active, rx_fault, tx_fault;
static uint32_t now;
static unsigned delivered;

static void remote_receive(uint8_t byte, uint32_t time)
{ assert(time == now); ++delivered; RemoteControl_ReceiveByte(byte, time); }

void WifiUart_Init(void)
{ rx_head = rx_tail = 0; uart_active = 1; ++uart_starts; }
void WifiUart_Stop(void) { uart_active = 0; }
uint8_t WifiUart_Read(uint8_t *byte)
{
    if (rx_tail == rx_head) return 0;
    *byte = rx[rx_tail++]; return 1;
}
uint8_t WifiUart_Write(const char *text, uint16_t size)
{
    if (tx_fault) return 0;
    assert(uart_active && tx_length + size < sizeof(tx));
    memcpy(tx + tx_length, text, size);
    tx_length += size; tx[tx_length] = 0;
    return 1;
}
uint8_t WifiUart_TakeFault(void)
{ uint8_t value = rx_fault; rx_fault = 0; return value; }

static void tick(uint32_t delta) { now += delta; ESP8266_Task(now); }
static void feed_bytes(const void *data, unsigned size)
{
    assert(rx_head + size < sizeof(rx));
    memcpy(rx + rx_head, data, size); rx_head += size;
    ESP8266_Task(now);
}
static void feed(const char *text) { feed_bytes(text, (unsigned)strlen(text)); }
static void expect_command(const char *command)
{ assert(strcmp((const char *)g_wifi_last_command, command) == 0); }
static void init(uint32_t time)
{
    now = time; tx_length = rx_head = rx_tail = 0;
    tx[0] = 0; tx_fault = rx_fault = 0;
    ESP8266_Init(now);
    assert(g_wifi_state == WIFI_BOOT && !g_wifi_connected && !g_wifi_ap_ready);
}
static void start_reset(void)
{
    tick(WIFI_BOOT_WAIT_MS - 1); assert(tx_length == 0);
    tick(1); expect_command("+++");
    tick(WIFI_ESCAPE_GUARD_MS); expect_command("\r\n");
    feed("ERROR\r\n"); /* +++ terminated while already in AT mode. */
    assert(g_wifi_state == WIFI_SYNC_LINE && g_wifi_error == WIFI_ERROR_NONE);
    tick(WIFI_LINE_SETTLE_MS); expect_command("AT\r\n");
    feed("OK\r\n"); expect_command("AT+RST\r\n");
    assert(strcmp(tx, "+++\r\nAT\r\nAT+RST\r\n") == 0);
}
static void finish_ap_setup(void)
{
    char command[160];
    feed("OK\r\n"); expect_command("AT+CWMODE=2\r\n");
    feed("OK\r\n");
    snprintf(command, sizeof(command), "AT+CWSAP=\"%s\",\"%s\",%u,3\r\n",
             WIFI_AP_SSID, WIFI_AP_PASSWORD, WIFI_AP_CHANNEL);
    expect_command(command);
    feed("OK\r\n"); expect_command("AT+CIPMUX=0\r\n");
    feed("OK\r\n"); expect_command("AT+CIPMODE=0\r\n");
    feed("OK\r\n");
    assert(g_wifi_ap_ready && !g_wifi_connected && g_wifi_state == WIFI_CONNECTING);
    snprintf(command, sizeof(command), "AT+CIPSTART=\"TCP\",\"%s\",%u\r\n",
             WIFI_SERVER_IP, WIFI_SERVER_PORT);
    expect_command(command);
}
static void setup_ap(void)
{
    start_reset();
    rx_fault = 1;
    feed("\x90\x85\r\nOK\r\nready\r\n"); expect_command("ATE0\r\n");
    finish_ap_setup();
}
static void finish_send(const char *expected, unsigned size)
{
    unsigned start;
    char command[40];
    assert(g_wifi_state == WIFI_SEND_PROMPT);
    snprintf(command, sizeof(command), "AT+CIPSEND=%u\r\n", size);
    expect_command(command);
    start = tx_length;
    feed("> ");
    assert(g_wifi_state == WIFI_SEND_RESULT);
    assert(tx_length == start + size && memcmp(tx + start, expected, size) == 0);
    feed("\r\nRecv 23 bytes\r\nSEND OK\r\n");
    assert(g_wifi_state == WIFI_CONNECTED);
}
static void connect_peer(void)
{
    static const char hello[] = "hello!!! I am ESP-01S\r\n";
    feed("CONNECT\r\nOK\r\n");
    assert(g_wifi_connected);
    finish_send(hello, sizeof(hello) - 1u);
}
static void payload(const void *data, unsigned size)
{
    char header[32];
    snprintf(header, sizeof(header), "+IPD,%u:", size);
    feed(header); feed_bytes(data, size);
}

static void connection_and_data(void)
{
    static const char status_like_data[] = "CLOSED\r\nERROR\r\nready\r\n";
    char reply[96];
    init(0); setup_ap(); connect_peer();
    feed("+IP"); feed("D,5:he");
    assert(g_wifi_rx_bytes == 2);
    feed("llo");
    assert(g_wifi_rx_bytes == 5 && g_wifi_rx_length == 5);
    assert(strcmp((const char *)g_wifi_rx_text, "hello") == 0);
    finish_send("RX:hello\r\n", 10);

    payload(status_like_data, sizeof(status_like_data) - 1u);
    assert(g_wifi_connected && g_wifi_ap_ready);
    memcpy(reply, "RX:", 3);
    memcpy(reply + 3, status_like_data, sizeof(status_like_data) - 1u);
    memcpy(reply + 3 + sizeof(status_like_data) - 1u, "\r\n", 2);
    finish_send(reply, sizeof(status_like_data) - 1u + 5u);

    /* Optional remote-address metadata and binary content are length framed. */
    feed("+IPD,3,\"192.168.4.2\",8080:");
    feed_bytes("A\0B", 3);
    finish_send("RX:A\0B\r\n", 8);

    /* Full frame is consumed, while the test reply is bounded to 64 bytes. */
    memset(reply, 'x', 90); payload(reply, 90);
    assert(g_wifi_rx_length == 90 && strlen((const char *)g_wifi_rx_text) == WIFI_ECHO_LIMIT);
    memcpy(reply, "RX:", 3); memset(reply + 3, 'x', WIFI_ECHO_LIMIT);
    memcpy(reply + 3 + WIFI_ECHO_LIMIT, "\r\n", 2);
    finish_send(reply, WIFI_ECHO_LIMIT + 5u);
}

static void failure_and_retry(void)
{
    init(0); setup_ap();
    feed("ERROR\r\n");
    assert(g_wifi_state == WIFI_TCP_RETRY && g_wifi_ap_ready && !g_wifi_connected);
    tick(100); feed("ERROR\r\nCLOSED\r\n");
    tick(WIFI_RETRY_MS - 100);
    assert(g_wifi_state == WIFI_CONNECTING); /* Closing ERROR cannot loop forever. */
    connect_peer();
    feed("CLOSED\r\n"); assert(!g_wifi_connected && g_wifi_ap_ready);
    tick(WIFI_RETRY_MS); connect_peer();

    rx_fault = 1; ESP8266_Task(now);
    assert(g_wifi_state == WIFI_SETUP_RETRY && g_wifi_error == WIFI_ERROR_UART_RX);
    assert(!uart_active && !g_wifi_connected && !g_wifi_ap_ready);
    unsigned starts = uart_starts;
    tick(WIFI_RETRY_MS);
    assert(uart_starts == starts + 1 && g_wifi_state == WIFI_BOOT);

    init(0); start_reset();
    tick(WIFI_RESET_TIMEOUT_MS); assert(g_wifi_state == WIFI_RESET_CHECK);
    tick(WIFI_AT_TIMEOUT_MS);
    assert(g_wifi_state == WIFI_SETUP_RETRY && g_wifi_error == WIFI_ERROR_TIMEOUT);

    init(0); setup_ap(); tick(WIFI_CONNECT_TIMEOUT_MS);
    assert(g_wifi_state == WIFI_TCP_RETRY && g_wifi_error == WIFI_ERROR_TIMEOUT);
    tick(WIFI_RETRY_MS); connect_peer();
    payload("x", 1); assert(g_wifi_state == WIFI_SEND_PROMPT);
    tick(WIFI_AT_TIMEOUT_MS);
    assert(g_wifi_state == WIFI_SETUP_RETRY && !g_wifi_connected);

    init(0); setup_ap(); connect_peer();
    feed("+IPD,4097:"); assert(g_wifi_error == WIFI_ERROR_PROTOCOL);
    init(0); setup_ap(); connect_peer();
    feed("+IPD,5:ab"); tick(WIFI_PAYLOAD_TIMEOUT_MS);
    assert(g_wifi_state == WIFI_SETUP_RETRY && g_wifi_error == WIFI_ERROR_PROTOCOL);

    init(0); tx_fault = 1; tick(WIFI_BOOT_WAIT_MS);
    assert(g_wifi_state == WIFI_SETUP_RETRY && g_wifi_error == WIFI_ERROR_UART_TX);
}

static void reset_ready_fallback(void)
{
    /* A valid AT/OK response must permit setup even if ready was not seen. */
    init(0); start_reset(); feed("OK\r\n");
    tick(WIFI_RESET_TIMEOUT_MS);
    assert(g_wifi_state == WIFI_RESET_CHECK);
    expect_command("AT\r\n");
    feed("OK\r\n"); expect_command("ATE0\r\n");
    finish_ap_setup(); connect_peer();

    /* Missing initial AT reply still reports timeout; it cannot claim AP ready. */
    init(0); tick(WIFI_BOOT_WAIT_MS); tick(WIFI_ESCAPE_GUARD_MS);
    tick(WIFI_LINE_SETTLE_MS); tick(WIFI_AT_TIMEOUT_MS);
    assert(g_wifi_state == WIFI_SETUP_RETRY && !g_wifi_ap_ready);
}

static void remote_delivery(void)
{
    char long_data[90], reply[69];
    RemoteOutput out;
    init(0); RemoteControl_Init(now); setup_ap(); connect_peer();
    payload("2", 1); assert(!g_remote_active); /* Test mode has no callback. */
    finish_send("RX:2\r\n", 6);
    delivered = 0;
    ESP8266_SetReceiveHandler(remote_receive);
    feed("4\r\n"); assert(delivered == 0); /* AT line is never a command. */
    feed("+IP"); feed("D,1:"); assert(delivered == 0);
    feed("2"); assert(delivered == 1 && g_remote_command == '2');
    out = RemoteControl_Update(g_wifi_connected, now);
    for (unsigned i = 0; i < 4; ++i) assert(out.motor[i] == REMOTE_MOVE_PWM);
    finish_send("RX:2\r\n", 6);
    payload("0", 1); assert(!g_remote_active);
    finish_send("RX:0\r\n", 6);

    /* Stop bytes beyond the diagnostic/echo limit must still be delivered. */
    memset(long_data, '2', sizeof(long_data)); long_data[89] = '0';
    payload(long_data, sizeof(long_data));
    assert(delivered == 92 && !g_remote_active && g_remote_command == '0');
    memcpy(reply, "RX:", 3); memset(reply + 3, '2', 64); memcpy(reply + 67, "\r\n", 2);
    finish_send(reply, sizeof(reply));
    payload("2\r\n", 3); assert(!g_remote_active); /* Automatic line ending stops. */
    finish_send("RX:2\r\n\r\n", 8);
    payload("2", 1); finish_send("RX:2\r\n", 6);
    assert(g_remote_active);
    feed("CLOSED\r\n");
    out = RemoteControl_Update(g_wifi_connected, now);
    for (unsigned i = 0; i < 4; ++i) assert(out.motor[i] == 0);
    assert(!g_remote_active);
    tick(WIFI_RETRY_MS); connect_peer();
    out = RemoteControl_Update(g_wifi_connected, now);
    for (unsigned i = 0; i < 4; ++i) assert(out.motor[i] == 0);
    payload("8", 1); assert(g_remote_command == '8' && g_remote_active);
    finish_send("RX:8\r\n", 6);
    rx_fault = 1; ESP8266_Task(now);
    out = RemoteControl_Update(g_wifi_connected, now);
    for (unsigned i = 0; i < 4; ++i) assert(out.motor[i] == 0);
    /* A new init clears the handler even if the previous mode was remote. */
    init(0); RemoteControl_Init(now); setup_ap(); connect_peer();
    payload("2", 1); assert(!g_remote_active);
    finish_send("RX:2\r\n", 6);
}

int main(void)
{
    connection_and_data(); failure_and_retry(); reset_ready_fallback();
    remote_delivery();
    init(UINT32_MAX - 500u); setup_ap(); connect_peer();
    ESP8266_Stop(); assert(!g_wifi_connected && !g_wifi_ap_ready && !uart_active);
    tick(10000); assert(g_wifi_state == WIFI_OFF);
    puts("PASS: ESP8266 setup, connect, framed echo, reconnect, boot noise, AT line sync, missing-ready fallback, faults, rollover");
    return 0;
}
