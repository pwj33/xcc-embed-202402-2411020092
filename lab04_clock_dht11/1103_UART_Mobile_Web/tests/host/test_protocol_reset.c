#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "app_protocol.h"

int main(void)
{
  AppProtocol parser;
  AppDateTime value;
  const uint8_t good[7] = {26U, 11U, 28U, 6U, 9U, 41U, 33U};

  AppProtocol_Init(&parser);
  assert(AppProtocol_Consume(&parser, 0x55U, &value) == APP_PROTOCOL_PENDING);
  AppProtocol_ResetPacket(&parser);
  assert(parser.packet_pos == 0U);

  for (uint8_t i = 0U; i < 7U; ++i)
  {
    AppProtocolResult result = AppProtocol_Consume(&parser, good[i], &value);
    assert(result == (i == 6U ? APP_PROTOCOL_ACCEPTED : APP_PROTOCOL_PENDING));
  }

  assert(value.year == 2026U && value.month == 11U && value.day == 28U);
  assert(value.weekday == 6U && value.hour == 9U);
  assert(value.minute == 41U && value.second == 33U);
  puts("protocol reset tests passed");
  return 0;
}
