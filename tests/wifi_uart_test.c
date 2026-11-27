#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "stm32f10x.h"
#include "WifiUart.h"
#include "WifiConfig.h"

USART_TypeDef test_usart1;
static uint32_t mask;
static int tx_irq, rx_irq, error_irq, irq_enabled, enabled;
static uint8_t sent[2048];
static unsigned sent_count, gpio_seen;
void USART1_IRQHandler(void);

uint32_t __get_PRIMASK(void) { return mask; }
void __disable_irq(void) { mask = 1; }
void __set_PRIMASK(uint32_t value) { mask = value; }
void RCC_APB2PeriphClockCmd(uint32_t peripheral, int enable)
{ (void)peripheral; assert(enable); }
void GPIO_StructInit(GPIO_InitTypeDef *v) { memset(v, 0, sizeof(*v)); }
void GPIO_Init(int port, GPIO_InitTypeDef *v)
{
    assert(port == GPIOA);
    if (v->GPIO_Pin == GPIO_Pin_9) { assert(v->GPIO_Mode == GPIO_Mode_AF_PP); gpio_seen |= 1; }
    else { assert(v->GPIO_Pin == GPIO_Pin_10 && v->GPIO_Mode == GPIO_Mode_IPU); gpio_seen |= 2; }
}
void NVIC_Init(NVIC_InitTypeDef *v)
{ assert(v->NVIC_IRQChannel == USART1_IRQn); irq_enabled = v->NVIC_IRQChannelCmd; }
void NVIC_DisableIRQ(int channel) { assert(channel == USART1_IRQn); irq_enabled = 0; }
void USART_Cmd(USART_TypeDef *u, int value) { (void)u; enabled = value; }
void USART_DeInit(USART_TypeDef *u)
{ u->SR = USART_SR_TXE; u->DR = 0; tx_irq = rx_irq = error_irq = 0; }
void USART_StructInit(USART_InitTypeDef *v) { memset(v, 0, sizeof(*v)); }
void USART_Init(USART_TypeDef *u, USART_InitTypeDef *v)
{
    (void)u;
    assert(v->USART_BaudRate == WIFI_UART_BAUD && v->USART_WordLength == USART_WordLength_8b);
    assert(v->USART_StopBits == USART_StopBits_1 && v->USART_Parity == USART_Parity_No);
    assert(v->USART_Mode == (USART_Mode_Rx | USART_Mode_Tx));
}
void USART_ITConfig(USART_TypeDef *u, uint16_t interrupt, int value)
{
    (void)u;
    if (interrupt == USART_IT_TXE) tx_irq = value;
    if (interrupt == USART_IT_RXNE) rx_irq = value;
    if (interrupt == USART_IT_ERR) error_irq = value;
}
uint16_t USART_ReceiveData(USART_TypeDef *u)
{
    uint16_t value = (uint16_t)u->DR;
    u->SR &= ~(USART_SR_RXNE | USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE);
    return value;
}
int USART_GetITStatus(USART_TypeDef *u, uint16_t interrupt)
{ return interrupt == USART_IT_TXE && tx_irq && (u->SR & USART_SR_TXE); }
void USART_SendData(USART_TypeDef *u, uint16_t value)
{ (void)u; assert(sent_count < sizeof(sent)); sent[sent_count++] = (uint8_t)value; }
static void receive(uint8_t value, uint32_t error)
{
    test_usart1.DR = value;
    test_usart1.SR |= USART_SR_RXNE | error;
    USART1_IRQHandler();
}
static void drain(void)
{
    unsigned guard = 0;
    while (tx_irq) { USART1_IRQHandler(); assert(++guard <= 512); }
}
int main(void)
{
    char data[511];
    uint8_t value;
    WifiUart_Init();
    assert(gpio_seen == 3 && enabled && irq_enabled && rx_irq && error_irq && !tx_irq);
    assert(!WifiUart_Read(&value) && !WifiUart_TakeFault());
    for (unsigned i = 0; i < 511; ++i) receive((uint8_t)i, 0);
    receive(99, 0); assert(WifiUart_TakeFault() && !WifiUart_TakeFault());
    for (unsigned i = 0; i < 511; ++i) {
        assert(WifiUart_Read(&value) && value == (uint8_t)i);
    }
    assert(!WifiUart_Read(&value));
    for (unsigned i = 0; i < 1500; ++i) {
        receive((uint8_t)i, 0); assert(WifiUart_Read(&value) && value == (uint8_t)i);
    }
    receive(42, USART_SR_ORE); assert(WifiUart_TakeFault() && !WifiUart_Read(&value));
    receive(42, USART_SR_FE); assert(WifiUart_TakeFault());
    receive(42, USART_SR_NE); assert(WifiUart_TakeFault());
    receive(42, USART_SR_PE); assert(WifiUart_TakeFault());
    receive(7, 0); assert(WifiUart_Read(&value) && value == 7);

    for (unsigned i = 0; i < sizeof(data); ++i) data[i] = (char)i;
    assert(WifiUart_Write(data, sizeof(data)));
    assert(!WifiUart_Write("x", 1));
    for (unsigned i = 0; i < 100; ++i) USART1_IRQHandler();
    assert(WifiUart_Write(data, 100));
    drain();
    assert(sent_count == 611 && memcmp(sent, data, 511) == 0 && memcmp(sent + 511, data, 100) == 0);
    assert(mask == 0 && !WifiUart_TakeFault());
    mask = 1; assert(WifiUart_Write("z", 1)); assert(mask == 1); mask = 0;
    drain(); assert(sent[sent_count - 1] == 'z');
    WifiUart_Stop(); assert(!enabled && !irq_enabled && !tx_irq && !rx_irq && !error_irq);
    puts("PASS: USART1 pin/baud setup, RX/TX FIFO wrap, overflow, error flags, interrupt masking");
    return 0;
}
