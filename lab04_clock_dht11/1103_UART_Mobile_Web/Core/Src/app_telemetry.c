#include "app_telemetry.h"

#include <stdio.h>

static const char *const s_weekdays[7] =
{
  "Monday", "Tuesday", "Wednesday", "Thursday",
  "Friday", "Saturday", "Sunday"
};

static int FormatClock(const AppDateTime *clock, char *line,
                       size_t line_size)
{
  const char *weekday = "Unknown";
  int length;

  if (clock->weekday >= 1U && clock->weekday <= 7U)
  {
    weekday = s_weekdays[clock->weekday - 1U];
  }

  length = snprintf(line, line_size, "%04u-%02u-%02u %s %02u:%02u:%02u",
                    clock->year, clock->month, clock->day, weekday,
                    clock->hour, clock->minute, clock->second);
  if (length < 0 || (size_t)length >= line_size)
  {
    return 0;
  }
  return length;
}

int AppTelemetry_FormatEnv(uint32_t sequence,
                           const volatile uint8_t raw[5],
                           const AppDateTime *clock, char *line,
                           size_t line_size)
{
  char clock_text[48];
  int humidity = (int)raw[0] * 10 + raw[1];
  int temperature = (int)raw[2] * 10 + (raw[3] & 0x7FU);
  int length;

  if ((raw[3] & 0x80U) != 0U)
  {
    temperature = -temperature;
  }
  if (FormatClock(clock, clock_text, sizeof(clock_text)) == 0)
  {
    return 0;
  }

  length = snprintf(line, line_size, "ENV,%lu,%d,%d,%s\r\n",
                    (unsigned long)sequence, humidity, temperature,
                    clock_text);
  if (length < 0 || (size_t)length >= line_size)
  {
    return 0;
  }
  return length;
}

int AppTelemetry_FormatErr(uint32_t sequence, uint8_t error_code,
                           const AppDateTime *clock, char *line,
                           size_t line_size)
{
  char clock_text[48];
  int length;

  if (FormatClock(clock, clock_text, sizeof(clock_text)) == 0)
  {
    return 0;
  }

  length = snprintf(line, line_size, "ERR,%lu,%u,%s\r\n",
                    (unsigned long)sequence, error_code, clock_text);
  if (length < 0 || (size_t)length >= line_size)
  {
    return 0;
  }
  return length;
}

int AppTelemetry_FormatAckProbe(char *line, size_t line_size)
{
  int length = snprintf(line, line_size, "ACK,PROBE\r\n");
  return (length < 0 || (size_t)length >= line_size) ? 0 : length;
}

int AppTelemetry_FormatAckTime(char *line, size_t line_size)
{
  int length = snprintf(line, line_size, "ACK,TIME\r\n");
  return (length < 0 || (size_t)length >= line_size) ? 0 : length;
}

int AppTelemetry_FormatTimeOk(const AppDateTime *clock, char *line,
                              size_t line_size)
{
  char clock_text[48];
  int length;

  if (FormatClock(clock, clock_text, sizeof(clock_text)) == 0)
  {
    return 0;
  }

  length = snprintf(line, line_size, "TIME,OK,%s\r\n", clock_text);
  if (length < 0 || (size_t)length >= line_size)
  {
    return 0;
  }
  return length;
}

int AppTelemetry_FormatTimeErr(char *line, size_t line_size)
{
  int length = snprintf(line, line_size, "TIME,ERR,INVALID\r\n");
  return (length < 0 || (size_t)length >= line_size) ? 0 : length;
}
