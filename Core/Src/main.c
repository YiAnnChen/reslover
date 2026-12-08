/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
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
#include "adc.h"
#include "dac.h"
#include "dma.h"
#include "spi.h"
#include "tim.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>

#include "resolver.h"
#include "rtt.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* Delay the first ADC trigger by this many TIM2 updates (2 us each).
   Adjust from 1 through 25 for the board's analog carrier phase. */
#define FIRST_ADC_TRIGGER_UPDATE 13U
#define REPORT_INTERVAL_MS 250U
#define SAMPLE_TIMEOUT_MS 5U

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static volatile uint32_t adcDmaSamples[2];
static volatile uint32_t positivePeak;
static volatile uint32_t negativePeak;
static volatile uint32_t sampleSequence;
static volatile bool acquisitionError;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void StartResolver(void)
{
  const uint32_t halfCycleUpdates = __HAL_TIM_GET_AUTORELOAD(&htim3) + 1U;
  if (FIRST_ADC_TRIGGER_UPDATE == 0U || FIRST_ADC_TRIGGER_UPDATE > halfCycleUpdates)
  {
    Error_Handler();
  }

  __HAL_TIM_SET_COUNTER(&htim3, halfCycleUpdates - FIRST_ADC_TRIGGER_UPDATE);
  DAC_StartSineDMA();
  if (HAL_ADC_Start(&hadc2) != HAL_OK ||
      HAL_ADCEx_MultiModeStart_DMA(&hadc1, (uint32_t *)adcDmaSamples, 2U) != HAL_OK)
  {
    Error_Handler();
  }
  __HAL_ADC_ENABLE_IT(&hadc2, ADC_IT_OVR);
  __HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, DMA_IT_HT);

  /* Arm the receiving side before the first shared timer event. */
  if (HAL_TIM_Base_Start(&htim3) != HAL_OK || HAL_TIM_Base_Start(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
}

static void PrintAngle(float angle, bool wrap)
{
  const float magnitude = angle < 0.0f ? -angle : angle;
  unsigned hundredths = (unsigned)(magnitude * 100.0f + 0.5f);
  if (wrap && hundredths == 36000U)
  {
    hundredths = 0U;
  }
  SEGGER_RTT_printf(0U, "%s%u.%u%u", angle < 0.0f && hundredths != 0U ? "-" : "",
                    hundredths / 100U, (hundredths / 10U) % 10U, hundredths % 10U);
}

static void ReportResolver(const ResolverReading *reading)
{
  SEGGER_RTT_printf(0U, "PA0 SIN (+/-)=%u/%u mV, PA1 COS (+/-)=%u/%u mV",
                    (unsigned)reading->sin_positive_mv, (unsigned)reading->sin_negative_mv,
                    (unsigned)reading->cos_positive_mv, (unsigned)reading->cos_negative_mv);
  if (reading->status == RESOLVER_OK)
  {
    RTT_WriteString(", rotor=");
    PrintAngle(reading->rotor_deg, false);
    RTT_WriteString(" deg, absolute=");
    PrintAngle(reading->absolute_deg, true);
    RTT_WriteString(" deg\r\n");
  }
  else
  {
    RTT_WriteString(reading->status == RESOLVER_ADC_CLIPPED ?
                    ", angle invalid (ADC at rail)\r\n" : ", angle invalid (low signal)\r\n");
  }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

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
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_ADC2_Init();
  MX_DAC_Init();
  MX_SPI1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */
  StartResolver();
  RTT_WriteString("Resolver: PA4 excitation 10 kHz, PA0 SIN, PA1 COS\r\n");
  ResolverReading reading = {0};
  uint32_t lastSequence = 0U;
  uint32_t lastSampleTime = HAL_GetTick();
  uint32_t lastReportTime = lastSampleTime;

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    const uint32_t now = HAL_GetTick();
    if (sampleSequence != lastSequence)
    {
      const uint32_t primask = __get_PRIMASK();
      __disable_irq();
      const uint32_t positive = positivePeak;
      const uint32_t negative = negativePeak;
      lastSequence = sampleSequence;
      __set_PRIMASK(primask);

      reading = Resolver_Decode(positive, negative);
      lastSampleTime = now;
    }

    if (now - lastReportTime >= REPORT_INTERVAL_MS)
    {
      lastReportTime = now;
      if (acquisitionError || now - lastSampleTime >= SAMPLE_TIMEOUT_MS)
      {
        RTT_WriteString("Resolver acquisition error (ADC/DAC/DMA or missing samples)\r\n");
      }
      else
      {
        ReportResolver(&reading);
      }
    }
    __WFI();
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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 180;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Activate the Over-Drive mode
  */
  if (HAL_PWREx_EnableOverDrive() != HAL_OK)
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
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc == &hadc1)
  {
    /* The negative peak just completed. The DMA will next write the
       positive peak, one half carrier cycle later. */
    positivePeak = adcDmaSamples[0];
    negativePeak = adcDmaSamples[1];
    ++sampleSequence;
  }
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc == &hadc1 || hadc == &hadc2)
  {
    acquisitionError = true;
  }
}

void HAL_DAC_ErrorCallbackCh1(DAC_HandleTypeDef *dac)
{
  if (dac == &hdac)
  {
    acquisitionError = true;
  }
}

void HAL_DAC_DMAUnderrunCallbackCh1(DAC_HandleTypeDef *dac)
{
  HAL_DAC_ErrorCallbackCh1(dac);
}

/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM1 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM1)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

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
#ifdef USE_FULL_ASSERT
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

  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
