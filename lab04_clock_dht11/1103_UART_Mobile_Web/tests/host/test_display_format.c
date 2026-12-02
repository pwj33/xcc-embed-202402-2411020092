#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "app_display_format.h"

int main(void)
{
  AppDateTime value = {2026U, 11U, 28U, 3U, 9U, 41U, 33U};
  char text[48];

  AppDisplay_FormatTime(&value, text, sizeof(text));
  assert(strcmp(text, "09:41:33") == 0);
  AppDisplay_FormatDate(&value, text, sizeof(text));
  assert(strcmp(text, "2026-11-28 Wednesday") == 0);
  value.weekday = 1U;
  AppDisplay_FormatDate(&value, text, sizeof(text));
  assert(strcmp(text, "2026-11-28 Monday") == 0);

  AppDisplay_FormatTemperature(23U, 4U, 1U, text, sizeof(text));
  assert(strcmp(text, "Temp: 23.4 C") == 0);
  AppDisplay_FormatTemperature(5U, 0x80U, 1U, text, sizeof(text));
  assert(strcmp(text, "Temp: -5.0 C") == 0);
  AppDisplay_FormatTemperature(0U, 0U, 0U, text, sizeof(text));
  assert(strcmp(text, "Temp: --.- C") == 0);

  AppDisplay_FormatHumidity(45U, 0U, 1U, text, sizeof(text));
  assert(strcmp(text, "Hum: 45.0 %") == 0);
  AppDisplay_FormatHumidity(0U, 0U, 0U, text, sizeof(text));
  assert(strcmp(text, "Hum: --.- %") == 0);

  AppDisplay_FormatDhtStatus(0U, 1U, 0U, text, sizeof(text));
  assert(strcmp(text, "DHT11: waiting 2s") == 0);
  AppDisplay_FormatDhtStatus(1U, 0U, 1U, text, sizeof(text));
  assert(strcmp(text, "DHT11: OK") == 0);
  AppDisplay_FormatDhtStatus(2U, 3U, 0U, text, sizeof(text));
  assert(strcmp(text, "DHT11: ERROR") == 0);
  AppDisplay_FormatDhtStatus(3U, 1U, 1U, text, sizeof(text));
  assert(strcmp(text, "DHT11: ERROR - keep last") == 0);

  puts("display format tests passed");
  return 0;
}
