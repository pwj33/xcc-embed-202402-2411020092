#ifndef DHT11_H
#define DHT11_H

#include "main.h"
#include "dht11_state.h"

extern volatile DHT11_State dht11;

void DHT11_Init(void);
void DHT11_Task(void);
void DHT11_EdgeIRQ(void);

#endif
