/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2022 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"
#include "fsmc.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "app_buttons.h"
#include "app_clock.h"
#include "app_display.h"
#include "app_protocol.h"
#include "app_telemetry.h"
#include "app_uart.h"
#include "dht11.h"
#include "lcd.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
uint16_t *SEG_ADDR = (uint16_t *)(0x68000000U);
const uint8_t smgduan[10] =
{
  0xC0U, 0xF9U, 0xA4U, 0xB0U, 0x99U,
  0x92U, 0x82U, 0xF8U, 0x80U, 0x90U
};
const uint8_t smgwei[6] = {0xFEU, 0xFDU, 0xFBU, 0xF7U, 0xEFU, 0xDFU};
uint8_t ShowBuff[6];
uint8_t RxData;
AppClock g_app_clock;
AppProtocol g_app_protocol;
volatile uint32_t g_uart_rx_callbacks;
volatile uint32_t g_uart_rearm_failures;
volatile HAL_StatusTypeDef g_uart_rearm_last;
volatile uint8_t g_uart_rearm_pending;
static uint8_t s_probe_active;
static uint32_t s_last_completed_dht;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void RefreshSegmentBuffer(const AppDateTime *now);
static HAL_StatusTypeDef UartRearmReceive(void);
static void UartServiceRearm(void);
static void UartSendText(const char *text, int length);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */
  AppDateTime now;
  AppDateTime accepted;
  AppProtocolResult result;
  uint32_t primask;
  uint8_t rx_byte;
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_FSMC_Init();
  MX_TIM6_Init();
  MX_TIM7_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  LCD_Init();
  AppClock_Reset(&g_app_clock);
  AppProtocol_Init(&g_app_protocol);
  AppUart_Init();
  AppButtons_Init();
  DHT11_Init();
  AppDisplay_Init();
  g_uart_rx_callbacks = 0U;
  g_uart_rearm_failures = 0U;
  g_uart_rearm_last = HAL_OK;
  g_uart_rearm_pending = 0U;
  s_probe_active = 0U;
  s_last_completed_dht = 0U;

  primask = __get_PRIMASK();
  __disable_irq();
  AppClock_Get(&g_app_clock, &now);
  if (primask == 0U)
  {
    __enable_irq();
  }
  RefreshSegmentBuffer(&now);
  AppDisplay_Update(&now, &dht11);

  HAL_TIM_Base_Start_IT(&htim6);
  HAL_TIM_Base_Start_IT(&htim7);
  (void)UartRearmReceive();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    UartServiceRearm();

    if (AppUart_Pop(&rx_byte) != 0U)
    {
      if (rx_byte == 0xFFU)
      {
        AppProtocol_ResetPacket(&g_app_protocol);
        if (s_probe_active == 0U)
        {
          char line[24];
          int length = AppTelemetry_FormatAckProbe(line, sizeof(line));
          UartSendText(line, length);
        }
        s_probe_active = 1U;
      }
      else
      {
        char line[64];
        int length;

        s_probe_active = 0U;
        result = AppProtocol_Consume(&g_app_protocol, rx_byte, &accepted);
        if (result == APP_PROTOCOL_ACCEPTED)
        {
          primask = __get_PRIMASK();
          __disable_irq();
          AppClock_Set(&g_app_clock, &accepted);
          if (primask == 0U)
          {
            __enable_irq();
          }

          length = AppTelemetry_FormatAckTime(line, sizeof(line));
          UartSendText(line, length);
          length = AppTelemetry_FormatTimeOk(&accepted, line, sizeof(line));
          UartSendText(line, length);
        }
        else if (result == APP_PROTOCOL_REJECTED)
        {
          length = AppTelemetry_FormatAckTime(line, sizeof(line));
          UartSendText(line, length);
          length = AppTelemetry_FormatTimeErr(line, sizeof(line));
          UartSendText(line, length);
        }
      }
      UartServiceRearm();
    }

    AppButtons_Task(&g_app_clock);
    DHT11_Task();

    primask = __get_PRIMASK();
    __disable_irq();
    AppClock_Get(&g_app_clock, &now);
    if (primask == 0U)
    {
      __enable_irq();
    }

    {
      uint32_t completed = dht11.successes + dht11.failures;
      if (completed != s_last_completed_dht)
      {
        char line[96];
        int length;
        s_last_completed_dht = completed;
        if (dht11.status == 0U && dht11.valid != 0U)
        {
          length = AppTelemetry_FormatEnv(
              dht11.successes, dht11.raw, &now, line, sizeof(line));
        }
        else
        {
          length = AppTelemetry_FormatErr(
              completed, dht11.status, &now, line, sizeof(line));
        }
        UartSendText(line, length);
      }
    }

    RefreshSegmentBuffer(&now);
    AppDisplay_Update(&now, &dht11);
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

static HAL_StatusTypeDef UartRearmReceive(void)
{
  HAL_StatusTypeDef status =
      HAL_UART_Receive_IT(&huart1, &RxData, 1U);

  g_uart_rearm_last = status;
  if (status == HAL_OK)
  {
    g_uart_rearm_pending = 0U;
  }
  else
  {
    g_uart_rearm_pending = 1U;
    g_uart_rearm_failures++;
  }
  return status;
}

static void UartServiceRearm(void)
{
  if (g_uart_rearm_pending != 0U)
  {
    (void)UartRearmReceive();
  }
}

static void UartSendText(const char *text, int length)
{
  if (length > 0)
  {
    if (HAL_UART_Transmit(&huart1, (const uint8_t *)text,
                          (uint16_t)length, 50U) != HAL_OK)
    {
      g_app_uart.errors++;
    }
    UartServiceRearm();
  }
}

static void RefreshSegmentBuffer(const AppDateTime *now)
{
  ShowBuff[0] = now->hour / 10U;
  ShowBuff[1] = now->hour % 10U;
  ShowBuff[2] = now->minute / 10U;
  ShowBuff[3] = now->minute % 10U;
  ShowBuff[4] = now->second / 10U;
  ShowBuff[5] = now->second % 10U;
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  AppButtons_EdgeIRQ(GPIO_Pin);
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  static uint8_t freshen_index = 0U;

  if (htim->Instance == TIM6)
  {
    AppClock_TickOneSecond(&g_app_clock);
  }
  else if (htim->Instance == TIM7)
  {
    uint16_t digit = smgduan[ShowBuff[freshen_index]];
    if (freshen_index == 1U || freshen_index == 3U)
    {
      digit &= 0x7FU;
    }
    *SEG_ADDR = (uint16_t)((smgwei[freshen_index] << 8U) + digit);
    if (++freshen_index >= 6U)
    {
      freshen_index = 0U;
    }
  }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    g_uart_rx_callbacks++;
    AppUart_RxIRQ(RxData);
    (void)UartRearmReceive();
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    AppUart_ErrorIRQ();
    (void)UartRearmReceive();
  }
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
