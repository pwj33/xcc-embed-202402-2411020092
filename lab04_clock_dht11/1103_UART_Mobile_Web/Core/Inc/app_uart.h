#ifndef APP_UART_H
#define APP_UART_H

#include <stdint.h>

typedef struct
{
  volatile uint32_t received;
  volatile uint32_t overflows;
  volatile uint32_t errors;
} AppUartStats;

extern AppUartStats g_app_uart;

void AppUart_Init(void);
uint8_t AppUart_Push(uint8_t byte);
uint8_t AppUart_RxIRQ(uint8_t byte);
void AppUart_ErrorIRQ(void);
uint8_t AppUart_Pop(uint8_t *byte);

#endif
