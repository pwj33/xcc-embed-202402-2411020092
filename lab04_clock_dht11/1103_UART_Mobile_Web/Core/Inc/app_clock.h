#ifndef APP_CLOCK_H
#define APP_CLOCK_H

#include <stdint.h>

#include "app_types.h"

typedef enum
{
  APP_CLOCK_HOUR = 0,
  APP_CLOCK_MINUTE,
  APP_CLOCK_SECOND
} AppClockField;

typedef struct
{
  AppDateTime date_time;
} AppClock;

void AppClock_Reset(AppClock *clock);
void AppClock_Get(const AppClock *clock, AppDateTime *snapshot);
void AppClock_Set(AppClock *clock, const AppDateTime *value);
void AppClock_TickOneSecond(AppClock *clock);
void AppClock_Adjust(AppClock *clock, uint8_t field);

#endif
