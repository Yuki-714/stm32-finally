#ifndef USER_ESP8266_H
#define USER_ESP8266_H
#include <stdint.h>

typedef enum {
    WIFI_OFF = 0, WIFI_BOOT, WIFI_ESCAPE, WIFI_RESET,
    WIFI_ECHO_OFF, WIFI_SET_MODE, WIFI_SET_AP,
    WIFI_SINGLE_LINK, WIFI_NORMAL_MODE, WIFI_AP_READY,
    WIFI_CONNECTING, WIFI_CONNECTED, WIFI_SEND_PROMPT,
    WIFI_SEND_RESULT, WIFI_TCP_RETRY, WIFI_SETUP_RETRY,
    WIFI_SYNC_LINE, WIFI_PROBE, WIFI_RESET_CHECK
} WifiState;

typedef enum {
    WIFI_ERROR_NONE = 0, WIFI_ERROR_TIMEOUT, WIFI_ERROR_AT,
    WIFI_ERROR_TCP, WIFI_ERROR_UART_RX, WIFI_ERROR_UART_TX,
    WIFI_ERROR_PROTOCOL
} WifiError;

/* Invoked by Task in the main loop, only for connected +IPD payload bytes. */
typedef void (*WifiReceiveHandler)(uint8_t byte, uint32_t now_ms);

extern volatile WifiState g_wifi_state;
extern volatile WifiError g_wifi_error;
extern volatile uint8_t g_wifi_ap_ready;
extern volatile uint8_t g_wifi_connected;
extern volatile uint32_t g_wifi_rx_bytes;
extern volatile uint16_t g_wifi_rx_length;
extern volatile char g_wifi_rx_text[65];
extern volatile char g_wifi_last_command[160];
extern volatile char g_wifi_last_response[160];

void ESP8266_Init(uint32_t now_ms);
void ESP8266_Task(uint32_t now_ms);
void ESP8266_Stop(void);
void ESP8266_SetReceiveHandler(WifiReceiveHandler handler);
/* Queue the latest short status reply (up to 64 bytes), ahead of RX echo. */
uint8_t ESP8266_QueueReply(const char *text);

#endif
