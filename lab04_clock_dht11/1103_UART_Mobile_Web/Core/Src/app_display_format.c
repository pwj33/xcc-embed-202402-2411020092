#include "app_display_format.h"

static void AppendChar(char *text, size_t text_size, size_t *pos, char value)
{
  if (*pos + 1U < text_size)
  {
    text[*pos] = value;
    *pos += 1U;
    text[*pos] = '\0';
  }
}

static void AppendString(char *text, size_t text_size, size_t *pos,
                         const char *value)
{
  while (*value != '\0')
  {
    AppendChar(text, text_size, pos, *value++);
  }
}

static void AppendTwoDigits(char *text, size_t text_size, size_t *pos,
                            uint8_t value)
{
  AppendChar(text, text_size, pos, (char)('0' + value / 10U));
  AppendChar(text, text_size, pos, (char)('0' + value % 10U));
}

static void AppendMeasurementWhole(char *text, size_t text_size, size_t *pos,
                                   uint8_t value)
{
  if (value >= 10U)
  {
    AppendChar(text, text_size, pos, (char)('0' + value / 10U));
  }
  AppendChar(text, text_size, pos, (char)('0' + value % 10U));
}

void AppDisplay_FormatTime(const AppDateTime *value, char *text,
                           size_t text_size)
{
  size_t pos = 0U;

  if (text_size == 0U)
  {
    return;
  }
  text[0] = '\0';
  AppendTwoDigits(text, text_size, &pos, value->hour);
  AppendChar(text, text_size, &pos, ':');
  AppendTwoDigits(text, text_size, &pos, value->minute);
  AppendChar(text, text_size, &pos, ':');
  AppendTwoDigits(text, text_size, &pos, value->second);
}

void AppDisplay_FormatDate(const AppDateTime *value, char *text,
                           size_t text_size)
{
  static const char *const weekdays[7] =
  {
    "Monday", "Tuesday", "Wednesday", "Thursday",
    "Friday", "Saturday", "Sunday"
  };
  size_t pos = 0U;

  if (text_size == 0U)
  {
    return;
  }
  text[0] = '\0';
  AppendChar(text, text_size, &pos, (char)('0' + value->year / 1000U));
  AppendChar(text, text_size, &pos, (char)('0' + (value->year / 100U) % 10U));
  AppendChar(text, text_size, &pos, (char)('0' + (value->year / 10U) % 10U));
  AppendChar(text, text_size, &pos, (char)('0' + value->year % 10U));
  AppendChar(text, text_size, &pos, '-');
  AppendTwoDigits(text, text_size, &pos, value->month);
  AppendChar(text, text_size, &pos, '-');
  AppendTwoDigits(text, text_size, &pos, value->day);
  AppendChar(text, text_size, &pos, ' ');
  if (value->weekday >= 1U && value->weekday <= 7U)
  {
    AppendString(text, text_size, &pos, weekdays[value->weekday - 1U]);
  }
}

void AppDisplay_FormatTemperature(uint8_t whole, uint8_t decimal,
                                  uint8_t valid, char *text, size_t text_size)
{
  size_t pos = 0U;

  if (text_size == 0U)
  {
    return;
  }
  text[0] = '\0';
  AppendString(text, text_size, &pos, "Temp: ");
  if (valid == 0U)
  {
    AppendString(text, text_size, &pos, "--.- C");
    return;
  }
  if ((decimal & 0x80U) != 0U)
  {
    AppendChar(text, text_size, &pos, '-');
  }
  AppendMeasurementWhole(text, text_size, &pos, whole);
  AppendChar(text, text_size, &pos, '.');
  AppendChar(text, text_size, &pos, (char)('0' + (decimal & 0x0FU)));
  AppendString(text, text_size, &pos, " C");
}

void AppDisplay_FormatHumidity(uint8_t whole, uint8_t decimal,
                               uint8_t valid, char *text, size_t text_size)
{
  size_t pos = 0U;

  if (text_size == 0U)
  {
    return;
  }
  text[0] = '\0';
  AppendString(text, text_size, &pos, "Hum: ");
  if (valid == 0U)
  {
    AppendString(text, text_size, &pos, "--.- %");
    return;
  }
  AppendMeasurementWhole(text, text_size, &pos, whole);
  AppendChar(text, text_size, &pos, '.');
  AppendChar(text, text_size, &pos, (char)('0' + (decimal & 0x0FU)));
  AppendString(text, text_size, &pos, " %");
}

void AppDisplay_FormatDhtStatus(uint32_t attempts, uint8_t status,
                                uint8_t valid, char *text, size_t text_size)
{
  size_t pos = 0U;

  if (text_size == 0U)
  {
    return;
  }
  text[0] = '\0';
  AppendString(text, text_size, &pos, "DHT11: ");
  if (attempts == 0U)
  {
    AppendString(text, text_size, &pos, "waiting 2s");
  }
  else if (status == 0U)
  {
    AppendString(text, text_size, &pos, "OK");
  }
  else if (valid != 0U)
  {
    AppendString(text, text_size, &pos, "ERROR - keep last");
  }
  else
  {
    AppendString(text, text_size, &pos, "ERROR");
  }
}
