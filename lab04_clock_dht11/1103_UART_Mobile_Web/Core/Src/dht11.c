/*
 * Nonblocking PC13 DHT11 acquisition.
 *
 * The line is driven open-drain for 20 ms, released, then sampled by
 * EXTI15_10. DWT timestamps the high pulses without masking interrupts.
 * pulse_us[0] is the sensor response; pulse_us[1..40] are the data bits.
 */
#include "dht11.h"

#include "dht11_decode.h"
#include "dht11_state.h"

#define DHT11_STARTUP_DELAY_MS 2100U
#define DHT11_START_LOW_MS 20U
#define DHT11_CAPTURE_WINDOW_MS 10U
#define DHT11_DATA_PULSES 41U

#define DQ_OUT (*(volatile uint32_t *)(0x42000000UL + \
               ((GPIOC_BASE + 0x14UL - 0x40000000UL) * 32UL) + 13UL * 4UL))

volatile DHT11_State dht11;

static volatile uint32_t s_pulses[DHT11_DATA_PULSES];
static volatile uint32_t s_rise;
static volatile uint8_t s_count;
static volatile uint8_t s_armed;
static volatile uint8_t s_saw_rise;
static volatile uint8_t s_saw_low;
static uint8_t s_phase;
static uint32_t s_stamp;

static void DHT11_SetLineMode(uint32_t mode)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Pin = GPIO_PIN_13;
  gpio.Mode = mode;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &gpio);
}

void DHT11_Init(void)
{
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_SYSCFG_CLK_ENABLE();

  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  DQ_OUT = 1U;
  DHT11_SetLineMode(GPIO_MODE_OUTPUT_OD);
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 1U, 0U);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  s_count = 0U;
  s_armed = 0U;
  s_saw_rise = 0U;
  s_saw_low = 0U;
  s_phase = 0U;
  s_stamp = HAL_GetTick();

  DHT11_ResetState(&dht11);
}

void DHT11_EdgeIRQ(void)
{
  uint32_t now = DWT->CYCCNT;

  if (s_armed == 0U)
  {
    return;
  }

  if ((GPIOC->IDR & GPIO_PIN_13) != 0U)
  {
    if (s_saw_low != 0U)
    {
      s_rise = now;
      s_saw_rise = 1U;
    }
  }
  else
  {
    s_saw_low = 1U;
    if (s_saw_rise != 0U && s_count < DHT11_DATA_PULSES)
    {
      s_pulses[s_count++] = now - s_rise;
      s_saw_rise = 0U;
    }
  }
}

void DHT11_Task(void)
{
  uint32_t now = HAL_GetTick();
  uint16_t pulse_us[DHT11_DATA_PULSES];
  uint8_t raw[5];
  uint8_t status;
  uint8_t i;

  if (s_phase == 0U)
  {
    if ((uint32_t)(now - s_stamp) < DHT11_STARTUP_DELAY_MS)
    {
      return;
    }

    EXTI->IMR &= ~GPIO_PIN_13;
    s_armed = 0U;
    DQ_OUT = 0U;
    DHT11_SetLineMode(GPIO_MODE_OUTPUT_OD);
    s_stamp = now;
    s_phase = 1U;
    dht11.attempts++;
    return;
  }

  if (s_phase == 1U)
  {
    if ((uint32_t)(now - s_stamp) < DHT11_START_LOW_MS)
    {
      return;
    }

    s_count = 0U;
    s_saw_low = 0U;
    s_saw_rise = 0U;
    s_armed = 1U;
    __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_13);
    DHT11_SetLineMode(GPIO_MODE_IT_RISING_FALLING);
    DQ_OUT = 1U;
    s_stamp = now;
    s_phase = 2U;
    return;
  }

  if (s_count < DHT11_DATA_PULSES &&
      (uint32_t)(now - s_stamp) < DHT11_CAPTURE_WINDOW_MS)
  {
    return;
  }

  s_armed = 0U;
  EXTI->IMR &= ~GPIO_PIN_13;
  DHT11_SetLineMode(GPIO_MODE_OUTPUT_OD);
  DQ_OUT = 1U;

  for (i = 0U; i < s_count; ++i)
  {
    uint32_t cycles = s_pulses[i] / (SystemCoreClock / 1000000UL);
    pulse_us[i] = (cycles > 0xFFFFUL) ? 0xFFFFU : (uint16_t)cycles;
  }

  status = DHT11_DecodeMicroseconds(pulse_us, s_count, raw);
  DHT11_ApplyResult(&dht11, status, raw);
  s_stamp = HAL_GetTick();
  s_phase = 0U;
}
