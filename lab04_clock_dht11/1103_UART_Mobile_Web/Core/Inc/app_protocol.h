#ifndef APP_PROTOCOL_H
#define APP_PROTOCOL_H

#include <stdint.h>

#include "app_types.h"

#define APP_PROTOCOL_PACKET_SIZE 7U

typedef enum
{
  APP_PROTOCOL_PENDING = 0,
  APP_PROTOCOL_ACCEPTED,
  APP_PROTOCOL_REJECTED
} AppProtocolResult;

typedef struct
{
  uint8_t packet[APP_PROTOCOL_PACKET_SIZE];
  uint8_t packet_pos;
  uint32_t bytes_received;
  uint32_t frames_accepted;
  uint32_t frames_rejected;
} AppProtocol;

void AppProtocol_Init(AppProtocol *parser);
void AppProtocol_ResetPacket(AppProtocol *parser);
AppProtocolResult AppProtocol_Consume(AppProtocol *parser, uint8_t byte,
                                      AppDateTime *accepted);
uint8_t AppProtocol_DaysInMonth(uint16_t year, uint8_t month);

#endif
