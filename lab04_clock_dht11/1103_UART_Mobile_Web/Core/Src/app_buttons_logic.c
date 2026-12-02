#include "app_buttons_logic.h"

void AppButtons_Reset(AppButtons *buttons)
{
  uint8_t i;

  buttons->pending = 0U;
  for (i = 0U; i < 3U; ++i)
  {
    buttons->edge_tick[i] = 0U;
  }
}

void AppButtons_EdgeAt(AppButtons *buttons, uint16_t pin, uint32_t now)
{
  if (pin > 2U)
  {
    return;
  }

  buttons->edge_tick[pin] = now;
  buttons->pending |= (uint8_t)(1U << pin);
}

uint8_t AppButtons_Process(AppButtons *buttons, uint32_t now,
                           uint8_t low_mask, uint8_t *field)
{
  static const uint8_t fields[3] =
  {
    APP_CLOCK_HOUR, APP_CLOCK_MINUTE, APP_CLOCK_SECOND
  };
  uint8_t pin;
  uint8_t bit;

  for (pin = 0U; pin < 3U; ++pin)
  {
    bit = (uint8_t)(1U << pin);
    if ((buttons->pending & bit) == 0U ||
        (uint32_t)(now - buttons->edge_tick[pin]) < APP_BUTTON_DEBOUNCE_MS)
    {
      continue;
    }

    buttons->pending &= (uint8_t)~bit;
    if ((low_mask & bit) != 0U)
    {
      *field = fields[pin];
      return 1U;
    }
  }

  return 0U;
}
