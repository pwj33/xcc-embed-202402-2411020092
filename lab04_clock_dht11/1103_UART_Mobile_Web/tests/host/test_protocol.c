#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "app_protocol.h"

static void feed(AppProtocol *parser, const uint8_t *bytes, size_t count,
                 AppProtocolResult *last, AppDateTime *accepted)
{
  size_t i;

  for (i = 0U; i < count; ++i)
  {
    *last = AppProtocol_Consume(parser, bytes[i], accepted);
  }
}

int main(void)
{
  const uint8_t good[7] = {0x1AU, 0x0BU, 0x1CU, 0x06U, 0x09U, 0x29U, 0x21U};
  const uint8_t bad_month[7] = {0x1AU, 0x0DU, 0x1CU, 0x06U, 0x09U, 0x29U, 0x21U};
  const uint8_t bad_day[7] = {0x1AU, 0x02U, 0x1EU, 0x01U, 0x09U, 0x29U, 0x21U};
  const uint8_t bad_weekday[7] = {0x1AU, 0x0BU, 0x1CU, 0x00U, 0x09U, 0x29U, 0x21U};
  AppProtocol parser;
  AppDateTime value = {0};
  AppProtocolResult result = APP_PROTOCOL_PENDING;

  AppProtocol_Init(&parser);
  feed(&parser, good, sizeof(good), &result, &value);
  assert(result == APP_PROTOCOL_ACCEPTED);
  assert(value.year == 2026U && value.month == 11U && value.day == 28U);
  assert(value.weekday == 6U && value.hour == 9U);
  assert(value.minute == 41U && value.second == 33U);
  assert(parser.frames_accepted == 1U);

  AppProtocol_Init(&parser);
  feed(&parser, bad_month, sizeof(bad_month), &result, &value);
  assert(result == APP_PROTOCOL_REJECTED);
  assert(parser.frames_rejected == 1U);

  AppProtocol_Init(&parser);
  feed(&parser, bad_day, sizeof(bad_day), &result, &value);
  assert(result == APP_PROTOCOL_REJECTED);

  AppProtocol_Init(&parser);
  feed(&parser, bad_weekday, sizeof(bad_weekday), &result, &value);
  assert(result == APP_PROTOCOL_REJECTED);

  assert(AppProtocol_DaysInMonth(2000U, 2U) == 29U);
  assert(AppProtocol_DaysInMonth(1900U, 2U) == 28U);
  assert(AppProtocol_DaysInMonth(2024U, 2U) == 29U);
  assert(AppProtocol_DaysInMonth(2026U, 2U) == 28U);
  assert(AppProtocol_DaysInMonth(2026U, 4U) == 30U);
  assert(AppProtocol_DaysInMonth(2026U, 13U) == 0U);

  AppProtocol_Init(&parser);
  assert(AppProtocol_Consume(&parser, 0x1AU, &value) == APP_PROTOCOL_PENDING);
  assert(parser.packet_pos == 1U);
  puts("protocol tests passed");
  return 0;
}
