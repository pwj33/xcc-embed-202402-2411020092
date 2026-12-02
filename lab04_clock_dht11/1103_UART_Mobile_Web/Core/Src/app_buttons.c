#include "app_buttons.h"

#include "main.h"
#include "app_buttons_logic.h"

static AppButtons s_buttons;

void AppButtons_Init(void)
{
  AppButtons_Reset(&s_buttons);
}

void AppButtons_EdgeIRQ(uint16_t pin)
{
  AppButtons_EdgeAt(&s_buttons, pin, HAL_GetTick());
}

void AppButtons_Task(AppClock *clock)
{
  uint8_t low_mask = 0U;
  uint8_t field;

  if (HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_0) == GPIO_PIN_RESET)
  {
    low_mask |= 0x01U;
  }
  if (HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_1) == GPIO_PIN_RESET)
  {
    low_mask |= 0x02U;
  }
  if (HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_2) == GPIO_PIN_RESET)
  {
    low_mask |= 0x04U;
  }

  if (AppButtons_Process(&s_buttons, HAL_GetTick(), low_mask, &field))
  {
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    AppClock_Adjust(clock, field);
    if (primask == 0U)
    {
      __enable_irq();
    }
  }
}
