#include "dht11_state.h"

void DHT11_ResetState(volatile DHT11_State *state)
{
  uint8_t i;

  state->attempts = 0U;
  state->successes = 0U;
  state->failures = 0U;
  state->valid = 0U;
  state->status = 1U;
  for (i = 0U; i < 5U; ++i)
  {
    state->raw[i] = 0U;
  }
}

void DHT11_ApplyResult(volatile DHT11_State *state, uint8_t status,
                       const uint8_t raw[5])
{
  uint8_t i;

  state->status = status;
  if (status == 0U)
  {
    for (i = 0U; i < 5U; ++i)
    {
      state->raw[i] = raw[i];
    }
    state->valid = 1U;
    state->successes++;
  }
  else
  {
    state->failures++;
  }
}
