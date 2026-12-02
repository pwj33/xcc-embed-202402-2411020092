#include "app_clock.h"

void AppClock_Reset(AppClock *clock)
{
  const AppDateTime initial = {2026U, 11U, 28U, 6U, 9U, 41U, 33U};

  clock->date_time = initial;
}

void AppClock_Get(const AppClock *clock, AppDateTime *snapshot)
{
  *snapshot = clock->date_time;
}

void AppClock_Set(AppClock *clock, const AppDateTime *value)
{
  clock->date_time = *value;
}

void AppClock_TickOneSecond(AppClock *clock)
{
  AppDateTime *now = &clock->date_time;

  if (++now->second < 60U)
  {
    return;
  }

  now->second = 0U;
  if (++now->minute < 60U)
  {
    return;
  }

  now->minute = 0U;
  if (++now->hour >= 24U)
  {
    now->hour = 0U;
  }
}

void AppClock_Adjust(AppClock *clock, uint8_t field)
{
  AppDateTime *now = &clock->date_time;

  switch (field)
  {
    case APP_CLOCK_HOUR:
      if (++now->hour >= 24U)
      {
        now->hour = 0U;
      }
      break;

    case APP_CLOCK_MINUTE:
      if (++now->minute >= 60U)
      {
        now->minute = 0U;
      }
      break;

    case APP_CLOCK_SECOND:
      if (++now->second >= 60U)
      {
        now->second = 0U;
      }
      break;

    default:
      break;
  }
}
