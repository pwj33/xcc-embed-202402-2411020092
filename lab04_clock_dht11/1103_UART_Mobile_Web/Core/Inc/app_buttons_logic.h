#ifndef APP_BUTTONS_LOGIC_H
#define APP_BUTTONS_LOGIC_H

#include <stdint.h>

#include "app_clock.h"

#define APP_BUTTON_DEBOUNCE_MS 20U

typedef struct
{
  volatile uint8_t pending;
  volatile uint32_t edge_tick[3];
} AppButtons;

void AppButtons_Reset(AppButtons *buttons);
void AppButtons_EdgeAt(AppButtons *buttons, uint16_t pin, uint32_t now);
uint8_t AppButtons_Process(AppButtons *buttons, uint32_t now,
                           uint8_t low_mask, uint8_t *field);

#endif
