#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "app_buttons_logic.h"

int main(void)
{
  AppButtons buttons;
  uint8_t field = 0xFFU;

  AppButtons_Reset(&buttons);
  AppButtons_EdgeAt(&buttons, 0U, 100U);
  assert(AppButtons_Process(&buttons, 119U, 0x01U, &field) == 0U);
  assert(AppButtons_Process(&buttons, 120U, 0x00U, &field) == 0U);
  assert(AppButtons_Process(&buttons, 121U, 0x01U, &field) == 0U);

  AppButtons_EdgeAt(&buttons, 0U, 200U);
  AppButtons_EdgeAt(&buttons, 1U, 200U);
  AppButtons_EdgeAt(&buttons, 2U, 200U);
  assert(AppButtons_Process(&buttons, 220U, 0x07U, &field) == 1U);
  assert(field == APP_CLOCK_HOUR);
  assert(AppButtons_Process(&buttons, 220U, 0x07U, &field) == 1U);
  assert(field == APP_CLOCK_MINUTE);
  assert(AppButtons_Process(&buttons, 220U, 0x07U, &field) == 1U);
  assert(field == APP_CLOCK_SECOND);
  assert(AppButtons_Process(&buttons, 220U, 0x07U, &field) == 0U);

  AppButtons_EdgeAt(&buttons, 2U, 0xFFFFFFF0UL);
  assert(AppButtons_Process(&buttons, 0x00000005UL, 0x07U, &field) == 1U);
  assert(field == APP_CLOCK_SECOND);
  puts("button logic tests passed");
  return 0;
}
