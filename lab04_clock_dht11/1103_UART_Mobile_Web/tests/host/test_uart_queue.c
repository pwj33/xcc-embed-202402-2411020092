#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "app_uart.h"

int main(void)
{
  uint8_t value;
  uint16_t i;

  AppUart_Init();
  assert(AppUart_Pop(&value) == 0U);

  for (i = 0U; i < 127U; ++i)
  {
    assert(AppUart_Push((uint8_t)i) == 1U);
  }
  assert(AppUart_Push(0xAAU) == 0U);
  assert(g_app_uart.overflows == 1U);

  for (i = 0U; i < 127U; ++i)
  {
    assert(AppUart_Pop(&value) == 1U);
    assert(value == (uint8_t)i);
  }
  assert(AppUart_Pop(&value) == 0U);

  AppUart_ErrorIRQ();
  AppUart_ErrorIRQ();
  assert(g_app_uart.errors == 2U);
  puts("uart queue tests passed");
  return 0;
}
