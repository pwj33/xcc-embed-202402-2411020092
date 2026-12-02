#ifndef APP_TELEMETRY_H
#define APP_TELEMETRY_H

#include <stddef.h>
#include <stdint.h>

#include "app_types.h"

int AppTelemetry_FormatEnv(uint32_t sequence,
                           const volatile uint8_t raw[5],
                           const AppDateTime *clock, char *line,
                           size_t line_size);
int AppTelemetry_FormatErr(uint32_t sequence, uint8_t error_code,
                           const AppDateTime *clock, char *line,
                           size_t line_size);
int AppTelemetry_FormatAckProbe(char *line, size_t line_size);
int AppTelemetry_FormatAckTime(char *line, size_t line_size);
int AppTelemetry_FormatTimeOk(const AppDateTime *clock, char *line,
                              size_t line_size);
int AppTelemetry_FormatTimeErr(char *line, size_t line_size);

#endif
