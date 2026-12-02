#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "dht11_state.h"

int main(void)
{
  DHT11_State state = {0};
  const uint8_t first[5] = {40U, 0U, 22U, 0U, 62U};
  const uint8_t second[5] = {55U, 0U, 24U, 1U, 80U};
  const uint8_t rejected[5] = {99U, 9U, 99U, 9U, 99U};

  DHT11_ResetState(&state);
  DHT11_ApplyResult(&state, 0U, first);
  assert(state.valid == 1U && state.status == 0U);
  assert(state.successes == 1U && state.failures == 0U);
  assert(state.raw[0] == 40U && state.raw[2] == 22U);

  DHT11_ApplyResult(&state, 0U, second);
  assert(state.successes == 2U && state.raw[0] == 55U && state.raw[3] == 1U);

  DHT11_ApplyResult(&state, 3U, rejected);
  assert(state.failures == 1U && state.status == 3U);
  assert(state.valid == 1U);
  assert(state.raw[0] == 55U && state.raw[1] == 0U);
  assert(state.raw[2] == 24U && state.raw[3] == 1U && state.raw[4] == 80U);
  puts("dht11 state tests passed");
  return 0;
}
