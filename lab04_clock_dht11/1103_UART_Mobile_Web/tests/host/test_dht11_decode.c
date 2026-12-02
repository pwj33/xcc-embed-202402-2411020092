#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "dht11_decode.h"

static void put_bit(uint16_t *pulse_us, uint8_t bit_index, uint8_t value)
{
  pulse_us[(uint8_t)(bit_index + 1U)] = value ? 70U : 26U;
}

static void encode_byte(uint16_t *pulse_us, uint8_t byte_index, uint8_t value)
{
  uint8_t bit;

  for (bit = 0U; bit < 8U; ++bit)
  {
    put_bit(pulse_us, (uint8_t)(byte_index * 8U + bit),
            (uint8_t)((value >> (7U - bit)) & 1U));
  }
}

int main(void)
{
  uint16_t pulse_us[41] = {0};
  uint8_t raw[5] = {0};
  const uint8_t expected[5] = {45U, 0U, 23U, 0U, 68U};

  pulse_us[0] = 80U;
  encode_byte(pulse_us, 0U, expected[0]);
  encode_byte(pulse_us, 1U, expected[1]);
  encode_byte(pulse_us, 2U, expected[2]);
  encode_byte(pulse_us, 3U, expected[3]);
  encode_byte(pulse_us, 4U, expected[4]);

  assert(DHT11_DecodeMicroseconds(pulse_us, 41U, raw) == 0U);
  for (uint8_t i = 0U; i < 5U; ++i)
  {
    assert(raw[i] == expected[i]);
  }

  pulse_us[5] = 120U;
  assert(DHT11_DecodeMicroseconds(pulse_us, 41U, raw) == 2U);
  pulse_us[5] = 26U;

  pulse_us[40] = (uint16_t)(pulse_us[40] == 26U ? 70U : 26U);
  assert(DHT11_DecodeMicroseconds(pulse_us, 41U, raw) == 3U);
  assert(DHT11_DecodeMicroseconds(pulse_us, 40U, raw) == 1U);
  puts("dht11 decode tests passed");
  return 0;
}
