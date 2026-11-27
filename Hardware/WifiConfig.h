#ifndef USER_WIFI_CONFIG_H
#define USER_WIFI_CONFIG_H

/* ESP-01S hotspot. The phone/PC must join this network first. */
#define WIFI_AP_SSID             "ESP01_CAR"
#define WIFI_AP_PASSWORD         "12345678"
#define WIFI_AP_CHANNEL          1

/* The PHONE/PC running TCP Server, not the ESP hotspot's own address.
 * Read the actual address after joining the hotspot and change this value. */
#define WIFI_SERVER_IP           "192.168.4.2"
#define WIFI_SERVER_PORT         8080
#define WIFI_UART_BAUD           115200u

#define WIFI_BOOT_WAIT_MS        1200u
#define WIFI_ESCAPE_GUARD_MS     1200u
#define WIFI_LINE_SETTLE_MS      100u
#define WIFI_AT_TIMEOUT_MS       3000u
#define WIFI_RESET_TIMEOUT_MS    10000u
#define WIFI_AP_TIMEOUT_MS       6000u
#define WIFI_CONNECT_TIMEOUT_MS  12000u
#define WIFI_RETRY_MS            3000u
#define WIFI_PAYLOAD_TIMEOUT_MS  5000u
#define WIFI_RX_BUDGET           256u
#define WIFI_MAX_FRAME           4096u
#define WIFI_ECHO_LIMIT          64u

#endif
