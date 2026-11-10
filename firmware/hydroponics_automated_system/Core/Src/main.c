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
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "st7066u_lcd_controller/st7066u_lcd_controller.h"
#include "display_iface/display_iface.h"
#include "i2c_manager/i2c_manager.h"
#include "bh1750/bh1750.h"
#include "sht30/sht30.h"
#include "analog_manager/analog_manager.h"
#include "ec_sensor_iface/ec_sensor_iface.h"
#include "ph_sensor_iface/ph_sensor_iface.h"
#include "light_sensor_iface/light_sensor_iface.h"
#include "temp_hum_sensor_iface/temp_hum_sensor_iface.h"
#include "ky_040/ky_040.h"
#include <stdio.h>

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
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

I2C_HandleTypeDef hi2c1;

SPI_HandleTypeDef hspi2;

TIM_HandleTypeDef htim1;

UART_HandleTypeDef huart2;

/* Definitions for defaultTask */

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM1_Init(void);
static void MX_ADC1_Init(void);
static void MX_SPI2_Init(void);


/* USER CODE BEGIN PFP */

//volatile bool rtc_int_flag = false;
//void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){
//	if(GPIO_Pin == RTC_INT_Pin){
//		//Read alarm flags
//		rtc_int_flag = true;
//	}
//}
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

void display_task(void *pvParameters){
	st7066u_lcd_controller_t lcd = {	.db_line[ST7066U_DATA_BUS_LINE_1] = {.port = GPIOC, .pin = GPIO_PIN_5},
										.db_line[ST7066U_DATA_BUS_LINE_2] = {.port = GPIOC, .pin = GPIO_PIN_6},
										.db_line[ST7066U_DATA_BUS_LINE_3] = {.port = GPIOC, .pin = GPIO_PIN_8},
										.db_line[ST7066U_DATA_BUS_LINE_4] = {.port = GPIOC, .pin = GPIO_PIN_9},
										.enable 						  = {.port = GPIOB, .pin = GPIO_PIN_8},
										.rs 							  = {.port = GPIOB, .pin = GPIO_PIN_9},
										.is_initialized 				  = false									};

	display_iface_t iface = {.dev = &lcd};
	display_iface_status_t status;
	st7066u_init(&lcd);
	status = display_iface_init(&iface);

	status = display_iface_write_line(&iface, 0, "[ Monitoring ]");
	status = display_iface_write_line(&iface, 1, "  Control");
	status = display_iface_write_line(&iface, 2, "  Config");
	status = display_iface_write_line(&iface, 3, "  Logs");
	HAL_Delay(1000);
	status = display_iface_write_line(&iface, 0, "  Monitoring  ");
	status = display_iface_write_line(&iface, 1, "[ Control ]");
	status = display_iface_write_line(&iface, 2, "  Config");
	status = display_iface_write_line(&iface, 3, "  Logs");
	HAL_Delay(1000);
	status = display_iface_write_line(&iface, 0, "  Monitoring  ");
	status = display_iface_write_line(&iface, 1, "  Control  ");
	status = display_iface_write_line(&iface, 2, "[ Config ]");
	status = display_iface_write_line(&iface, 3, "  Logs");
	HAL_Delay(1000);
	status = display_iface_write_line(&iface, 0, "  Monitoring  ");
	status = display_iface_write_line(&iface, 1, "  Control  ");
	status = display_iface_write_line(&iface, 2, "  Config  ");
	status = display_iface_write_line(&iface, 3, "[ Logs ]");
	HAL_Delay(1000);
	status = display_iface_write_line(&iface, 0, "[ Monitoring ]");
	status = display_iface_write_line(&iface, 1, "  Control  ");
	status = display_iface_write_line(&iface, 2, "  Config  ");
	status = display_iface_write_line(&iface, 3, "  Logs  ");
	HAL_Delay(1000);
	status = display_iface_write_line(&iface, 0, "  Monitoring  ");
	HAL_Delay(200);
	status = display_iface_write_line(&iface, 0, "[ Monitoring ]");
	HAL_Delay(1000);
	status = display_iface_write_line(&iface, 0, "Temperature:   ");
	status = display_iface_write_line(&iface, 1, "Humidity: ");
	status = display_iface_write_line(&iface, 2, "pH:      ");
	status = display_iface_write_line(&iface, 3, "EC:     ");

	while(1){
		vTaskDelay(pdMS_TO_TICKS(10));
	}
}

//Prueba
void sensor_task(void *pvParameter){
	i2c_manager_t mgr;
	static analog_manager_t analog_mgr;

	i2c_manager_init(&mgr, &hi2c1, 10);

	bool is_data_ready;

	//SHT30 configuration
	sht30_config_t sht30_cfg = {.mgr = &mgr, .clk_stretching = SHT30_CLK_STRETCHING_DISABLED,
								.repeatability = SHT30_HIGH_REPEATABILITY, .dev_address = 0x44 << 1	};
	sht30_t sht30_sensor;

	//BH1750 configuration
	bh1750_config_t bh1750_cfg = {.mgr = &mgr, .res_mode = BH1750_RESOLUTION_HIGH, .dev_address = 0x23 << 1};
	bh1750_t bh1750_sensor;

	//Analog manager config
	analog_manager_config_t analog_cfg = {.hadc = &hadc1, .adc_resolution = 4096, .vref = 3.3f, .channel_count = 3,
										  .signal_map = {ANALOG_SIGNAL_EC, ANALOG_SIGNAL_PH, ANALOG_SIGNAL_CT_CIRCULATION}};
	//EC sensor
	ec_sensor_iface_t ec_sensor;
	ec_sensor_iface_data_t ec_data;
	ec_sensor_iface_calibration_t calibration = {.slope = 2.0f, .offset = 0.0f};

	//PH sensor
	ph_sensor_iface_t ph_sensor;
	ph_sensor_iface_data_t ph_data;
	ph_sensor_iface_calibration_t ph_calib = {.slope_25 = 1.0f, .offset = 0.0f};

	//Light sensor
	light_sensor_iface_t light_sensor;
	light_sensor_iface_data_t light_data;

	//Temperature and hum sensor
	temp_hum_sensor_iface_t temp_hum_sensor;
	temp_hum_sensor_iface_data_t temp_hum_data;



	//Middleware init
	analog_manager_init(&analog_mgr, &analog_cfg);

	//Driver init
	sht30_init(&sht30_sensor, &sht30_cfg);
	bh1750_init(&bh1750_sensor, &bh1750_cfg);

	//Iface init
	ec_sensor_iface_init(&ec_sensor, &analog_mgr, ANALOG_SIGNAL_EC);
	ph_sensor_iface_init(&ph_sensor, &analog_mgr, ANALOG_SIGNAL_PH);
	light_sensor_iface_init(&light_sensor, &bh1750_sensor);
	temp_hum_sensor_iface_init(&temp_hum_sensor, &sht30_sensor);

	//Set calibration constants
	ec_sensor_iface_set_calibration(&ec_sensor, calibration);
	ph_sensor_iface_set_calibration(&ph_sensor, ph_calib);

	//Start analog manager
	analog_manager_start(&analog_mgr);

	float ec_voltage = 0.0f;
	float ph_voltage = 0.0f;
	float ct_voltage = 0.0f;
	TickType_t last_print_tick = xTaskGetTickCount();

	while(1){
		analog_manager_process(&analog_mgr);
		ec_sensor_iface_process(&ec_sensor, 25.0f);
		ph_sensor_iface_process(&ph_sensor, 25.0f);
		light_sensor_iface_process(&light_sensor);
		temp_hum_sensor_iface_process(&temp_hum_sensor);

		if(ec_sensor_iface_is_ready(&ec_sensor)){
			ec_sensor_iface_get_data(&ec_sensor, &ec_data);
		}

		if(ph_sensor_iface_is_ready(&ph_sensor)){
			ph_sensor_iface_get_data(&ph_sensor, &ph_data);
		}

		if(analog_manager_is_filter_ready(&analog_mgr, ANALOG_SIGNAL_CT_CIRCULATION)){
			ct_voltage = analog_manager_get_filtered_voltage(&analog_mgr, ANALOG_SIGNAL_CT_CIRCULATION);
		}

		if(light_sensor_iface_is_ready(&light_sensor)){
			light_sensor_iface_get_data(&light_sensor, &light_data);
		}

		if(temp_hum_sensor_iface_is_ready(&temp_hum_sensor)){
			temp_hum_sensor_iface_get_data(&temp_hum_sensor, &temp_hum_data);
		}

		TickType_t now = xTaskGetTickCount();
		if((now - last_print_tick) >= pdMS_TO_TICKS(5000)){
			printf("EC value: %.3f uS/cm\r\n", ec_data.ec_value);
			printf("pH value: %.3f V\r\n", ph_data.ph_value);
			printf("CT voltage: %.3f V\r\n", ct_voltage);
			printf("Temp value: %.2f C\r\n", temp_hum_data.temperature);
			printf("HR value: %.2f %%\r\n", temp_hum_data.humidity);
			printf("Lux value: %.2f %%\r\n", light_data.lux);
			printf("\r\n");
			last_print_tick = now;
		}

		light_sensor_iface_start_measurement(&light_sensor);
		temp_hum_sensor_iface_start_measurement(&temp_hum_sensor);
		vTaskDelay(pdMS_TO_TICKS(10));
	}
}

void rotary_encoder_task(void *pvParameters){
	ky_040_config_t cfg = {.clk = {ROTARY_ENCODER_CLK_GPIO_Port, ROTARY_ENCODER_CLK_Pin},
						   .dt  = {ROTARY_ENCODER_DT_GPIO_Port, ROTARY_ENCODER_DT_Pin}};
	ky_040_t rotary_encoder;
	int16_t steps = 0;
	int16_t last_step = 0;
	ky_040_init(&rotary_encoder, &cfg);

	while(1){
		ky_040_process(&rotary_encoder);
		steps = ky_040_get_delta_steps(&rotary_encoder);
		if(steps != last_step){
			printf("Steps: %d \r\n", steps);
			last_step = steps;
		}
		vTaskDelay(pdMS_TO_TICKS(1));
	}
}


//void FatFsTask(void *pvParameters)
//{
//	logger_err_t err;
//	err = logger_start();
//
//	//Add logs
//	logger_data_t data = {
//							.environment_temp = 24.5,
//							.environment_hum  = 80.0,
//							.environment_lux  = 2000.0,
//							.solution_temp    = 23.5,
//							.solution_ph      = 7.0,
//							.solution_ec      = 100.0,
//							.is_solution_level_low = false,
//							.timestamp             = 1000
//						};
//
//	err = logger_log_data(&data);
//	data.environment_temp = 25.0;
//	err = logger_log_data(&data);
//
//	//Flush
//	err = logger_flush();
//
//	//Read
//	logger_data_t buffer[2] = {0};
//	uint32_t read_count;
//	err = logger_read_last_n_logs(2, buffer, &read_count);
//	err = logger_stop();
//    for(;;)
//    {
//        vTaskDelay(pdMS_TO_TICKS(1000));
//    }
//}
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
  MX_USART2_UART_Init();
  MX_I2C1_Init();
  MX_TIM1_Init();
  MX_ADC1_Init();
  MX_SPI2_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_Base_Start(&htim1);
  printf("Inicio \n");
  //xTaskCreate(FatFsTask, "Fatfstask", 1024, NULL, tskIDLE_PRIORITY + 2, NULL);
  /* USER CODE END 2 */

  /* Init scheduler */


  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */

  /* USER CODE BEGIN RTOS_THREADS */
  xTaskCreate(rotary_encoder_task,"rotary_sensor_task" , 10 * configMINIMAL_STACK_SIZE, NULL, tskIDLE_PRIORITY + 1, NULL);
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  vTaskStartScheduler();

  /* We should never get here as control is now taken by the scheduler */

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
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 84;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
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
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = ENABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 3;
  hadc1.Init.DMAContinuousRequests = ENABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SEQ_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_6;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_144CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_7;
  sConfig.Rank = 2;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_14;
  sConfig.Rank = 3;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 400000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief SPI2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI2_Init(void)
{

  /* USER CODE BEGIN SPI2_Init 0 */

  /* USER CODE END SPI2_Init 0 */

  /* USER CODE BEGIN SPI2_Init 1 */

  /* USER CODE END SPI2_Init 1 */
  /* SPI2 parameter configuration*/
  hspi2.Instance = SPI2;
  hspi2.Init.Mode = SPI_MODE_MASTER;
  hspi2.Init.Direction = SPI_DIRECTION_2LINES;
  hspi2.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi2.Init.NSS = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_4;
  hspi2.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi2.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi2.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi2.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI2_Init 2 */

  /* USER CODE END SPI2_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 83;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */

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
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA2_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);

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
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, CS_SD_Pin|GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : PC5 PC6 PC8 PC9 */
  GPIO_InitStruct.Pin = GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_8|GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : CS_SD_Pin */
  GPIO_InitStruct.Pin = CS_SD_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(CS_SD_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : RTC_INT_Pin */
  GPIO_InitStruct.Pin = RTC_INT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(RTC_INT_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : ROTARY_ENCODER_CLK_Pin ROTARY_ENCODER_DT_Pin DS18B20_Pin */
  GPIO_InitStruct.Pin = ROTARY_ENCODER_CLK_Pin|ROTARY_ENCODER_DT_Pin|DS18B20_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PB8 PB9 */
  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
int _write(int file, char *ptr, int len)
{
  (void)file;
  int DataIdx;

  for (DataIdx = 0; DataIdx < len; DataIdx++)
  {
    ITM_SendChar(*ptr++);
  }
  return len;
}
/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN 5 */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END 5 */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM3 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM3)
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
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
