#ifndef APP_BUTTONS_H
#define APP_BUTTONS_H

#include <stdint.h>

#include "app_clock.h"

void AppButtons_Init(void);
void AppButtons_EdgeIRQ(uint16_t pin);
void AppButtons_Task(AppClock *clock);

#endif
