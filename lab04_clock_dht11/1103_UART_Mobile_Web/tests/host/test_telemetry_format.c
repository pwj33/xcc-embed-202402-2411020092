#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "app_telemetry.h"

int main(void)
{
  char line[96];
  const AppDateTime clock = {2026U, 11U, 28U, 6U, 13U, 2U, 22U};
  const uint8_t raw[5] = {63U, 0U, 20U, 8U, 91U};

  assert(AppTelemetry_FormatEnv(42U, raw, &clock, line, sizeof(line)) > 0);
  assert(strcmp(line, "ENV,42,630,208,2026-11-28 Saturday 13:02:22\r\n") == 0);

  assert(AppTelemetry_FormatErr(43U, 3U, &clock, line, sizeof(line)) > 0);
  assert(strcmp(line, "ERR,43,3,2026-11-28 Saturday 13:02:22\r\n") == 0);

  assert(AppTelemetry_FormatTimeOk(&clock, line, sizeof(line)) > 0);
  assert(strcmp(line, "TIME,OK,2026-11-28 Saturday 13:02:22\r\n") == 0);

  assert(AppTelemetry_FormatTimeErr(line, sizeof(line)) > 0);
  assert(strcmp(line, "TIME,ERR,INVALID\r\n") == 0);

  assert(AppTelemetry_FormatAckProbe(line, sizeof(line)) > 0);
  assert(strcmp(line, "ACK,PROBE\r\n") == 0);
  assert(AppTelemetry_FormatAckTime(line, sizeof(line)) > 0);
  assert(strcmp(line, "ACK,TIME\r\n") == 0);

  puts("telemetry format tests passed");
  return 0;
}
