#ifndef USER_WIFI_UART_H
#define USER_WIFI_UART_H
#include <stdint.h>

void WifiUart_Init(void);
void WifiUart_Stop(void);
uint8_t WifiUart_Read(uint8_t *byte);
uint8_t WifiUart_Write(const char *data, uint16_t size);
uint8_t WifiUart_TakeFault(void);

#endif
