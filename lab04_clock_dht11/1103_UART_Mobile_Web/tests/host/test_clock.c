#include <assert.h>
#include <stdio.h>

#include "app_clock.h"

int main(void)
{
  AppClock clock;
  AppDateTime now;
  const AppDateTime set_value = {2026U, 11U, 28U, 6U, 23U, 59U, 59U};
  const AppDateTime midnight = {2026U, 11U, 28U, 6U, 23U, 59U, 59U};

  AppClock_Reset(&clock);
  AppClock_Get(&clock, &now);
  assert(now.year == 2026U && now.month == 11U && now.day == 28U);
  assert(now.weekday == 6U && now.hour == 9U);
  assert(now.minute == 41U && now.second == 33U);

  AppClock_Set(&clock, &set_value);
  AppClock_TickOneSecond(&clock);
  AppClock_Get(&clock, &now);
  assert(now.day == 28U && now.hour == 0U);
  assert(now.minute == 0U && now.second == 0U);

  AppClock_Adjust(&clock, APP_CLOCK_HOUR);
  AppClock_Adjust(&clock, APP_CLOCK_MINUTE);
  AppClock_Adjust(&clock, APP_CLOCK_SECOND);
  AppClock_Get(&clock, &now);
  assert(now.hour == 1U && now.minute == 1U && now.second == 1U);

  AppClock_Set(&clock, &midnight);
  AppClock_TickOneSecond(&clock);
  AppClock_Get(&clock, &now);
  assert(now.year == 2026U && now.month == 11U && now.day == 28U);
  assert(now.weekday == 6U && now.hour == 0U);
  assert(now.minute == 0U && now.second == 0U);

  puts("clock tests passed");
  return 0;
}
