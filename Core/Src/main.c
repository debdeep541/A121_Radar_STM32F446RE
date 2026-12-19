/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body (Test M3: Distance-Threshold & Trigger Logic)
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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include "acc_config.h"
#include "acc_detector_distance.h"
#include "acc_hal_definitions_a121.h"
#include "acc_hal_integration_a121.h"
#include "acc_processing.h"
#include "acc_rss_a121.h"
#include "acc_sensor.h"
#include "acc_version.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define SENSOR_ID              (1U)
#define SENSOR_TIMEOUT_MS      (1000U)

#define TRIGGER_MIN_M          (0.25f)
#define TRIGGER_MAX_M          (0.80f)
#define RELEASE_MAX_M          (0.90f)
#define MIN_STRENGTH_DB        (-25.0f)
#define CONFIRM_FRAMES         (3U)
#define RELEASE_FRAMES         (2U)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
static void run_m3_trigger(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
int _write(int file, char *ptr, int len)
{
  (void)file;
  HAL_UART_Transmit(&huart2, (uint8_t *)ptr, (uint16_t)len, HAL_MAX_DELAY);
  return len;
}

static void set_trigger_outputs(bool active)
{
  GPIO_PinState state = active ? GPIO_PIN_SET : GPIO_PIN_RESET;
  HAL_GPIO_WritePin(DETR_EN_GPIO_Port, DETR_EN_Pin, state);
  HAL_GPIO_WritePin(RELAY_EN_GPIO_Port, RELAY_EN_Pin, state);
}

static void run_m3_trigger(void)
{
  /* Flush printf immediately over USART2 */
  setvbuf(stdout, NULL, _IONBF, 0);

  /* Hold simulated safety/firing debug outputs strictly LOW at boot */
  set_trigger_outputs(false);

  printf("\r\n=== Test M3: Distance-Threshold & Trigger Logic ===\r\n");

  const acc_hal_a121_t *hal = acc_hal_rss_integration_get_implementation();
  if (!acc_rss_hal_register(hal))
  {
    printf("FAIL: acc_rss_hal_register()\r\n");
    return;
  }
  printf("RSS init OK (version: %s)\r\n", acc_version_get());

  acc_detector_distance_config_t *config = acc_detector_distance_config_create();
  if (config == NULL)
  {
    printf("FAIL: acc_detector_distance_config_create()\r\n");
    return;
  }

  /* Tuned M3 config: closest peak first + higher sensitivity for steady lock */
  acc_detector_distance_config_start_set(config, 0.20f);
  acc_detector_distance_config_end_set(config, 3.00f);
  acc_detector_distance_config_max_step_length_set(config, 0U);
  acc_detector_distance_config_close_range_leakage_cancellation_set(config, true);
  acc_detector_distance_config_peak_sorting_set(config, ACC_DETECTOR_DISTANCE_PEAK_SORTING_CLOSEST);
  acc_detector_distance_config_signal_quality_set(config, 20.0f);
  acc_detector_distance_config_threshold_sensitivity_set(config, 0.3f);

  acc_detector_distance_handle_t *handle = acc_detector_distance_create(config);
  if (handle == NULL)
  {
    printf("FAIL: acc_detector_distance_create()\r\n");
    acc_detector_distance_config_destroy(config);
    return;
  }

  uint32_t buffer_size = 0U;
  uint32_t cal_static_size = 0U;
  if (!acc_detector_distance_get_sizes(handle, &buffer_size, &cal_static_size))
  {
    printf("FAIL: acc_detector_distance_get_sizes()\r\n");
    acc_detector_distance_destroy(handle);
    acc_detector_distance_config_destroy(config);
    return;
  }

  void    *buffer     = malloc(buffer_size);
  uint8_t *cal_static = malloc(cal_static_size);
  if ((buffer == NULL) || (cal_static == NULL))
  {
    printf("FAIL: malloc (need %lu + %lu bytes - increase _Min_Heap_Size)\r\n",
           (unsigned long)buffer_size, (unsigned long)cal_static_size);
    free(buffer);
    free(cal_static);
    acc_detector_distance_destroy(handle);
    acc_detector_distance_config_destroy(config);
    return;
  }

  /* Power & enable Sensor 1 */
  acc_hal_integration_sensor_supply_on(SENSOR_ID);
  acc_hal_integration_sensor_enable(SENSOR_ID);

  acc_sensor_t *sensor = acc_sensor_create(SENSOR_ID);
  if (sensor == NULL)
  {
    printf("FAIL: acc_sensor_create()\r\n");
    goto cleanup;
  }

  /* 1. Sensor calibration */
  acc_cal_result_t sensor_cal_result;
  bool status = false;
  bool cal_complete = false;
  do
  {
    status = acc_sensor_calibrate(sensor, &cal_complete, &sensor_cal_result, buffer, buffer_size);
    if (status && !cal_complete)
    {
      status = acc_hal_integration_wait_for_sensor_interrupt(SENSOR_ID, SENSOR_TIMEOUT_MS);
    }
  } while (status && !cal_complete);

  if (!status)
  {
    printf("FAIL: acc_sensor_calibrate()\r\n");
    acc_sensor_status(sensor);
    goto cleanup;
  }

  /* 2. Detector calibration */
  acc_detector_cal_result_dynamic_t cal_dynamic;
  cal_complete = false;
  do
  {
    status = acc_detector_distance_calibrate(sensor, handle, &sensor_cal_result,
                                             buffer, buffer_size,
                                             cal_static, cal_static_size,
                                             &cal_dynamic, &cal_complete);
    if (status && !cal_complete)
    {
      status = acc_hal_integration_wait_for_sensor_interrupt(SENSOR_ID, SENSOR_TIMEOUT_MS);
    }
  } while (status && !cal_complete);

  if (!status)
  {
    printf("FAIL: acc_detector_distance_calibrate()\r\n");
    acc_sensor_status(sensor);
    goto cleanup;
  }

  printf("M3 Cal PASS | Window: %.2f-%.2f m | Confirm: %u frames\r\n",
         TRIGGER_MIN_M, TRIGGER_MAX_M, CONFIRM_FRAMES);

  /* 3. Continuous trigger state machine (~5 Hz) */
  uint32_t frame = 0U;
  uint8_t  hit_count = 0U;
  uint8_t  miss_count = 0U;
  bool     triggered = false;

  while (1)
  {
    bool result_available = false;
    bool io_ok = true;
    acc_detector_distance_result_t result;

    do
    {
      if (!acc_detector_distance_prepare(handle, config, sensor, &sensor_cal_result, buffer, buffer_size) ||
          !acc_sensor_measure(sensor) ||
          !acc_hal_integration_wait_for_sensor_interrupt(SENSOR_ID, SENSOR_TIMEOUT_MS) ||
          !acc_sensor_read(sensor, buffer, buffer_size) ||
          !acc_detector_distance_process(handle, buffer, cal_static, &cal_dynamic, &result_available, &result))
      {
        io_ok = false;
        break;
      }
    } while (!result_available);

    /* Fault guard: force outputs LOW on I/O error or impossible die temp */
    if (!io_ok || (result.temperature < -10) || (result.temperature > 85))
    {
      triggered = false;
      hit_count = 0U;
      miss_count = 0U;
      set_trigger_outputs(false);
      printf("F%04lu | FAULT (io=%u, temp=%d C) -> OUTPUTS LOW\r\n",
             (unsigned long)frame++, (unsigned)io_ok, (int)result.temperature);
      HAL_Delay(200);
      continue;
    }

    bool in_trigger_zone = false;
    bool in_hold_zone = false;
    float d0 = 0.0f;
    float s0 = -100.0f;

    if (result.num_distances > 0U)
    {
      d0 = result.distances[0];
      s0 = result.strengths[0];
      if ((d0 >= TRIGGER_MIN_M) && (d0 <= TRIGGER_MAX_M) && (s0 >= MIN_STRENGTH_DB))
      {
        in_trigger_zone = true;
      }
      if ((d0 >= TRIGGER_MIN_M) && (d0 <= RELEASE_MAX_M) && (s0 >= MIN_STRENGTH_DB))
      {
        in_hold_zone = true;
      }
    }

    if (!triggered)
    {
      if (in_trigger_zone)
      {
        if (++hit_count >= CONFIRM_FRAMES)
        {
          triggered = true;
          miss_count = 0U;
          set_trigger_outputs(true);
        }
      }
      else
      {
        hit_count = 0U;
      }
    }
    else
    {
      if (!in_hold_zone)
      {
        if (++miss_count >= RELEASE_FRAMES)
        {
          triggered = false;
          hit_count = 0U;
          set_trigger_outputs(false);
        }
      }
      else
      {
        miss_count = 0U;
      }
    }

    printf("F%04lu | T:%2dC | D0:%.3fm (%5.1fdB) | Hit:%u | State:%s\r\n",
           (unsigned long)frame++,
           (int)result.temperature,
           d0,
           s0,
           (unsigned)hit_count,
           triggered ? "TRIGGERED [OUT=1]" : "IDLE      [OUT=0]");

    HAL_Delay(200);
  }

cleanup:
  set_trigger_outputs(false);
  if (sensor != NULL)
  {
    acc_sensor_destroy(sensor);
  }
  acc_hal_integration_sensor_disable(SENSOR_ID);
  acc_hal_integration_sensor_supply_off(SENSOR_ID);
  free(buffer);
  free(cal_static);
  acc_detector_distance_destroy(handle);
  acc_detector_distance_config_destroy(config);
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
  MX_SPI1_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  run_m3_trigger();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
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
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, DETR_EN_Pin|RELAY_EN_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, SPI_SEL2_Pin|SPI_SEL1_Pin|SPI_SEL0_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(ENABLE_GPIO_Port, ENABLE_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(SPI_SS_GPIO_Port, SPI_SS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : DETR_EN_Pin RELAY_EN_Pin */
  GPIO_InitStruct.Pin = DETR_EN_Pin|RELAY_EN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : SPI_SEL2_Pin SPI_SEL1_Pin SPI_SEL0_Pin */
  GPIO_InitStruct.Pin = SPI_SEL2_Pin|SPI_SEL1_Pin|SPI_SEL0_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : ENABLE_Pin SPI_SS_Pin */
  GPIO_InitStruct.Pin = ENABLE_Pin|SPI_SS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : INTERRUPT_Pin */
  GPIO_InitStruct.Pin = INTERRUPT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(INTERRUPT_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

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
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
