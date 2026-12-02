#ifndef DHT11_STATE_H
#define DHT11_STATE_H

#include <stdint.h>

typedef struct
{
  volatile uint32_t attempts;
  volatile uint32_t successes;
  volatile uint32_t failures;
  uint8_t raw[5];
  uint8_t valid;
  volatile uint8_t status;
} DHT11_State;

void DHT11_ResetState(volatile DHT11_State *state);
void DHT11_ApplyResult(volatile DHT11_State *state, uint8_t status,
                       const uint8_t raw[5]);

#endif
