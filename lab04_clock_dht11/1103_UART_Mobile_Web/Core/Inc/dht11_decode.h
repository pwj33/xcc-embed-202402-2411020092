#ifndef DHT11_DECODE_H
#define DHT11_DECODE_H

#include <stdint.h>

uint8_t DHT11_DecodeMicroseconds(const uint16_t *pulse_us, uint8_t pulse_count,
                                 uint8_t raw[5]);

#endif
