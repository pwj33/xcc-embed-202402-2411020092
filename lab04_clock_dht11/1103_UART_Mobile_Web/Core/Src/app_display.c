#include "app_display.h"

#include <stddef.h>
#include <stdint.h>

#include "app_display_format.h"
#include "lcd.h"

#define DISPLAY_WIDTH 320U

static AppDateTime s_last_clock;
static uint8_t s_have_last;
static uint32_t s_last_attempts;
static uint8_t s_last_status;
static uint8_t s_last_valid;
static uint8_t s_last_raw[5];

static size_t StringLength(const char *text)
{
  size_t length = 0U;

  while (text[length] != '\0')
  {
    length++;
  }
  return length;
}

static void ShowCentered(uint16_t y, const char *text, uint16_t foreground,
                         uint16_t background, uint8_t size)
{
  size_t length = StringLength(text);
  uint16_t width = (uint16_t)(length * (size / 2U));
  uint16_t x = (width < DISPLAY_WIDTH) ? (uint16_t)((DISPLAY_WIDTH - width) / 2U) : 0U;

  LCD_ShowString(x, y, (const u8 *)text, foreground, background, size, 0U);
}

static uint8_t SameClock(const AppDateTime *left, const AppDateTime *right)
{
  return (uint8_t)(left->year == right->year &&
                   left->month == right->month &&
                   left->day == right->day &&
                   left->weekday == right->weekday &&
                   left->hour == right->hour &&
                   left->minute == right->minute &&
                   left->second == right->second);
}

static uint8_t SameDate(const AppDateTime *left, const AppDateTime *right)
{
  return (uint8_t)(left->year == right->year &&
                   left->month == right->month &&
                   left->day == right->day &&
                   left->weekday == right->weekday);
}

static uint8_t SameRaw(const volatile uint8_t *left,
                       const volatile uint8_t *right)
{
  uint8_t i;

  for (i = 0U; i < 5U; ++i)
  {
    if (left[i] != right[i])
    {
      return 0U;
    }
  }
  return 1U;
}

static void DrawMeasurementLine(uint16_t y, const char *text, uint8_t size)
{
  LCD_Fill(0U, y, DISPLAY_WIDTH, (uint16_t)(y + size), BLUE);
  LCD_ShowString(16U, y, (const u8 *)text, WHITE, BLUE, size, 0U);
}

void AppDisplay_Init(void)
{
  char text[48];

  LCD_Clear(WHITE);
  LCD_Fill(0U, 120U, DISPLAY_WIDTH, 240U, BLUE);
  ShowCentered(24U, "USART Clock + DHT11 Monitor", BLUE, WHITE, 16U);
  ShowCentered(100U, "2026-11-28 Saturday", BLUE, WHITE, 16U);

  AppDisplay_FormatTemperature(0U, 0U, 0U, text, sizeof(text));
  DrawMeasurementLine(120U, text, 24U);
  AppDisplay_FormatHumidity(0U, 0U, 0U, text, sizeof(text));
  DrawMeasurementLine(144U, text, 24U);
  AppDisplay_FormatDhtStatus(0U, 1U, 0U, text, sizeof(text));
  DrawMeasurementLine(208U, text, 16U);

  s_have_last = 0U;
  s_last_attempts = UINT32_MAX;
  s_last_status = 0xFFU;
  s_last_valid = 0xFFU;
}

void AppDisplay_Update(const AppDateTime *now,
                       const volatile DHT11_State *sensor)
{
  char text[48];
  uint8_t dht_changed;

  if (s_have_last == 0U || !SameClock(now, &s_last_clock))
  {
    LCD_Fill(0U, 64U, DISPLAY_WIDTH, 96U, GREEN);
    AppDisplay_FormatTime(now, text, sizeof(text));
    ShowCentered(64U, text, RED, GREEN, 32U);
  }

  if (s_have_last == 0U || !SameDate(now, &s_last_clock))
  {
    LCD_Fill(0U, 100U, DISPLAY_WIDTH, 116U, WHITE);
    AppDisplay_FormatDate(now, text, sizeof(text));
    ShowCentered(100U, text, BLUE, WHITE, 16U);
  }

  dht_changed = (uint8_t)(s_have_last == 0U ||
                          sensor->attempts != s_last_attempts ||
                          sensor->status != s_last_status ||
                          sensor->valid != s_last_valid ||
                          (sensor->valid != 0U &&
                           !SameRaw(sensor->raw, s_last_raw)));
  if (dht_changed)
  {
    AppDisplay_FormatTemperature(sensor->raw[2], sensor->raw[3],
                                 sensor->valid, text, sizeof(text));
    DrawMeasurementLine(120U, text, 24U);
    AppDisplay_FormatHumidity(sensor->raw[0], sensor->raw[1],
                              sensor->valid, text, sizeof(text));
    DrawMeasurementLine(144U, text, 24U);
    AppDisplay_FormatDhtStatus(sensor->attempts, sensor->status,
                               sensor->valid, text, sizeof(text));
    DrawMeasurementLine(208U, text, 16U);
  }

  s_last_clock = *now;
  s_last_attempts = sensor->attempts;
  s_last_status = sensor->status;
  s_last_valid = sensor->valid;
  for (uint8_t i = 0U; i < 5U; ++i)
  {
    s_last_raw[i] = sensor->raw[i];
  }
  s_have_last = 1U;
}
