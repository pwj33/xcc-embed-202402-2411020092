#ifndef APP_DISPLAY_FORMAT_H
#define APP_DISPLAY_FORMAT_H

#include <stddef.h>
#include <stdint.h>

#include "app_types.h"

void AppDisplay_FormatTime(const AppDateTime *value, char *text,
                           size_t text_size);
void AppDisplay_FormatDate(const AppDateTime *value, char *text,
                           size_t text_size);
void AppDisplay_FormatTemperature(uint8_t whole, uint8_t decimal,
                                  uint8_t valid, char *text, size_t text_size);
void AppDisplay_FormatHumidity(uint8_t whole, uint8_t decimal,
                               uint8_t valid, char *text, size_t text_size);
void AppDisplay_FormatDhtStatus(uint32_t attempts, uint8_t status,
                                uint8_t valid, char *text, size_t text_size);

#endif
