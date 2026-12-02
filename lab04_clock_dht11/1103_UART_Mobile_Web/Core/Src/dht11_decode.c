#include "dht11_decode.h"

uint8_t DHT11_DecodeMicroseconds(const uint16_t *pulse_us, uint8_t pulse_count,
                                 uint8_t raw[5])
{
  uint8_t i;
  uint8_t checksum;

  for (i = 0U; i < 5U; ++i)
  {
    raw[i] = 0U;
  }

  if (pulse_count != 41U)
  {
    return 1U;
  }

  for (i = 0U; i < 40U; ++i)
  {
    if (pulse_us[i + 1U] < 15U || pulse_us[i + 1U] > 100U)
    {
      return 2U;
    }

    raw[i / 8U] = (uint8_t)((raw[i / 8U] << 1U) |
                            (pulse_us[i + 1U] > 48U ? 1U : 0U));
  }

  checksum = (uint8_t)(raw[0] + raw[1] + raw[2] + raw[3]);
  if (checksum != raw[4])
  {
    return 3U;
  }

  return 0U;
}
