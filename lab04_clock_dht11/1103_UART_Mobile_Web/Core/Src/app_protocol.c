#include "app_protocol.h"

static uint8_t AppProtocol_IsLeapYear(uint16_t year)
{
  return (uint8_t)(((year % 4U) == 0U && (year % 100U) != 0U) ||
                   ((year % 400U) == 0U));
}

void AppProtocol_Init(AppProtocol *parser)
{
  parser->bytes_received = 0U;
  parser->frames_accepted = 0U;
  parser->frames_rejected = 0U;
  AppProtocol_ResetPacket(parser);
}

void AppProtocol_ResetPacket(AppProtocol *parser)
{
  uint8_t i;

  parser->packet_pos = 0U;
  for (i = 0U; i < APP_PROTOCOL_PACKET_SIZE; ++i)
  {
    parser->packet[i] = 0U;
  }
}

uint8_t AppProtocol_DaysInMonth(uint16_t year, uint8_t month)
{
  static const uint8_t days[12] =
  {
    31U, 28U, 31U, 30U, 31U, 30U,
    31U, 31U, 30U, 31U, 30U, 31U
  };

  if (month < 1U || month > 12U)
  {
    return 0U;
  }

  if (month == 2U && AppProtocol_IsLeapYear(year))
  {
    return 29U;
  }

  return days[month - 1U];
}

AppProtocolResult AppProtocol_Consume(AppProtocol *parser, uint8_t byte,
                                      AppDateTime *accepted)
{
  AppDateTime candidate;
  uint8_t month_days;

  parser->packet[parser->packet_pos++] = byte;
  parser->bytes_received++;

  if (parser->packet_pos < APP_PROTOCOL_PACKET_SIZE)
  {
    return APP_PROTOCOL_PENDING;
  }

  parser->packet_pos = 0U;
  candidate.year = (uint16_t)(2000U + parser->packet[0]);
  candidate.month = parser->packet[1];
  candidate.day = parser->packet[2];
  candidate.weekday = parser->packet[3];
  candidate.hour = parser->packet[4];
  candidate.minute = parser->packet[5];
  candidate.second = parser->packet[6];

  month_days = AppProtocol_DaysInMonth(candidate.year, candidate.month);

  if (month_days == 0U ||
      candidate.day < 1U || candidate.day > month_days ||
      candidate.weekday < 1U || candidate.weekday > 7U ||
      candidate.hour > 23U ||
      candidate.minute > 59U ||
      candidate.second > 59U)
  {
    parser->frames_rejected++;
    return APP_PROTOCOL_REJECTED;
  }

  parser->frames_accepted++;
  *accepted = candidate;
  return APP_PROTOCOL_ACCEPTED;
}
