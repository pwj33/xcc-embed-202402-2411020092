#ifndef APP_DISPLAY_H
#define APP_DISPLAY_H

#include "app_types.h"
#include "dht11.h"

void AppDisplay_Init(void);
void AppDisplay_Update(const AppDateTime *now,
                       const volatile DHT11_State *sensor);

#endif
