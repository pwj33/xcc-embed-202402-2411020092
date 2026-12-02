#include "app_uart.h"

#define APP_UART_QUEUE_SIZE 128U
#define APP_UART_QUEUE_MASK (APP_UART_QUEUE_SIZE - 1U)

static uint8_t s_queue[APP_UART_QUEUE_SIZE];
static volatile uint8_t s_head;
static volatile uint8_t s_tail;

AppUartStats g_app_uart;

void AppUart_Init(void)
{
  s_head = 0U;
  s_tail = 0U;
  g_app_uart.received = 0U;
  g_app_uart.overflows = 0U;
  g_app_uart.errors = 0U;
}

uint8_t AppUart_Push(uint8_t byte)
{
  uint8_t next = (uint8_t)((s_head + 1U) & APP_UART_QUEUE_MASK);

  if (next == s_tail)
  {
    g_app_uart.overflows++;
    return 0U;
  }

  s_queue[s_head] = byte;
  s_head = next;
  g_app_uart.received++;
  return 1U;
}

uint8_t AppUart_RxIRQ(uint8_t byte)
{
  return AppUart_Push(byte);
}

void AppUart_ErrorIRQ(void)
{
  g_app_uart.errors++;
}

uint8_t AppUart_Pop(uint8_t *byte)
{
  if (s_tail == s_head)
  {
    return 0U;
  }

  *byte = s_queue[s_tail];
  s_tail = (uint8_t)((s_tail + 1U) & APP_UART_QUEUE_MASK);
  return 1U;
}
