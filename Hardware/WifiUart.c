#include "stm32f10x.h"
#include "WifiUart.h"
#include "WifiConfig.h"

#define UART_BUFFER_SIZE 512u
#define UART_BUFFER_MASK (UART_BUFFER_SIZE - 1u)

static volatile uint16_t rx_head, rx_tail, tx_head, tx_tail;
static volatile uint8_t uart_fault;
static uint8_t rx_buffer[UART_BUFFER_SIZE];
static uint8_t tx_buffer[UART_BUFFER_SIZE];

void WifiUart_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef uart;
    NVIC_InitTypeDef irq;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);
    USART_Cmd(USART1, DISABLE);
    USART_DeInit(USART1);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_9;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &gpio);

    rx_head = rx_tail = tx_head = tx_tail = 0;
    uart_fault = 0;
    USART_StructInit(&uart);
    uart.USART_BaudRate = WIFI_UART_BAUD;
    uart.USART_WordLength = USART_WordLength_8b;
    uart.USART_StopBits = USART_StopBits_1;
    uart.USART_Parity = USART_Parity_No;
    uart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    uart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &uart);
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_ITConfig(USART1, USART_IT_ERR, ENABLE);
    USART_ITConfig(USART1, USART_IT_TXE, DISABLE);
    irq.NVIC_IRQChannel = USART1_IRQn;
    irq.NVIC_IRQChannelPreemptionPriority = 2;
    irq.NVIC_IRQChannelSubPriority = 0;
    irq.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&irq);
    USART_Cmd(USART1, ENABLE);
}

void WifiUart_Stop(void)
{
    NVIC_DisableIRQ(USART1_IRQn);
    USART_ITConfig(USART1, USART_IT_RXNE, DISABLE);
    USART_ITConfig(USART1, USART_IT_ERR, DISABLE);
    USART_ITConfig(USART1, USART_IT_TXE, DISABLE);
    USART_Cmd(USART1, DISABLE);
}

uint8_t WifiUart_Read(uint8_t *byte)
{
    if (rx_head == rx_tail)
        return 0;
    *byte = rx_buffer[rx_tail];
    rx_tail = (uint16_t)((rx_tail + 1u) & UART_BUFFER_MASK);
    return 1;
}

uint8_t WifiUart_Write(const char *data, uint16_t size)
{
    uint32_t mask = __get_PRIMASK();
    uint16_t i, available;
    __disable_irq();
    available = (uint16_t)((tx_tail - tx_head - 1u) & UART_BUFFER_MASK);
    if (size > available)
    {
        __set_PRIMASK(mask);
        return 0;
    }
    for (i = 0; i < size; ++i)
    {
        tx_buffer[tx_head] = (uint8_t)data[i];
        tx_head = (uint16_t)((tx_head + 1u) & UART_BUFFER_MASK);
    }
    if (size != 0u)
        USART_ITConfig(USART1, USART_IT_TXE, ENABLE);
    __set_PRIMASK(mask);
    return 1;
}

uint8_t WifiUart_TakeFault(void)
{
    uint32_t mask = __get_PRIMASK();
    uint8_t fault;
    __disable_irq();
    fault = uart_fault;
    uart_fault = 0;
    __set_PRIMASK(mask);
    return fault;
}

void USART1_IRQHandler(void)
{
    uint32_t status = USART1->SR;
    uint16_t next;
    uint8_t data;
    if (status & (USART_SR_RXNE | USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE))
    {
        /* Reading SR then DR clears RXNE and the error flags. */
        data = (uint8_t)USART_ReceiveData(USART1);
        if (status & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE))
            uart_fault = 1;
        else if (status & USART_SR_RXNE)
        {
            next = (uint16_t)((rx_head + 1u) & UART_BUFFER_MASK);
            if (next == rx_tail)
                uart_fault = 1;
            else
            {
                rx_buffer[rx_head] = data;
                rx_head = next;
            }
        }
    }
    if (USART_GetITStatus(USART1, USART_IT_TXE) != RESET)
    {
        if (tx_head == tx_tail)
            USART_ITConfig(USART1, USART_IT_TXE, DISABLE);
        else
        {
            USART_SendData(USART1, tx_buffer[tx_tail]);
            tx_tail = (uint16_t)((tx_tail + 1u) & UART_BUFFER_MASK);
        }
    }
}
