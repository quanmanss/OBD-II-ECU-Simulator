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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "bme68x.h"
#include <string.h>
#include "can_matrix.h"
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
CAN_HandleTypeDef hcan;

I2C_HandleTypeDef hi2c1;

/* USER CODE BEGIN PV */
static volatile uint16_t dtc = 0;
struct bme68x_dev bme;
struct bme68x_conf conf;

CAN_TxHeaderTypeDef txHeader;
CAN_RxHeaderTypeDef rxHeader;

uint8_t rxData[8];
uint8_t txData[8];

uint32_t txMailbox;
uint32_t lastRead = 0;

volatile float temperature = 0;
volatile uint8_t sensor_ok = 0;
volatile uint32_t rx_count = 0;
volatile uint32_t tx_count = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_CAN_Init(void);
static void MX_I2C1_Init(void);
/* USER CODE BEGIN PFP */
uint8_t CAN_ReportError(uint8_t status, uint16_t code);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define BME_ADDR (0x76 << 1)



static int8_t BME_Read(uint8_t reg, uint8_t *data,
                       uint32_t len, void *ptr)
{
    return HAL_I2C_Mem_Read(&hi2c1, BME_ADDR,
                           reg, I2C_MEMADD_SIZE_8BIT,
                           data, len, 100) == HAL_OK ? 0 : -1;
}

static int8_t BME_Write(uint8_t reg, const uint8_t *data,
                        uint32_t len, void *ptr)
{
    return HAL_I2C_Mem_Write(&hi2c1, BME_ADDR,
                            reg, I2C_MEMADD_SIZE_8BIT,
                            (uint8_t *)data, len, 100)
                            == HAL_OK ? 0 : -1;
}

static void BME_Delay(uint32_t us, void *ptr)
{
    HAL_Delay((us + 999) / 1000);
}

void BME680_Init(void)

{
    bme.intf = BME68X_I2C_INTF;
    bme.read = BME_Read;
    bme.write = BME_Write;
    bme.delay_us = BME_Delay;
    bme.amb_temp = 25;

    if (bme68x_init(&bme) != BME68X_OK)
        Error_Handler();

    conf.os_temp = BME68X_OS_2X;
    conf.os_pres = BME68X_OS_NONE;
    conf.os_hum = BME68X_OS_NONE;
    conf.filter = BME68X_FILTER_OFF;
    conf.odr = BME68X_ODR_NONE;

    if (bme68x_set_conf(&conf, &bme) != BME68X_OK)
        Error_Handler();
}

void BME680_Update(void)
{
    struct bme68x_data data;
    uint8_t n = 0;

    sensor_ok = 0;

    if (bme68x_set_op_mode(BME68X_FORCED_MODE,
                          &bme) != BME68X_OK)
        return;

    BME_Delay(bme68x_get_meas_dur(
              BME68X_FORCED_MODE, &conf, &bme), NULL);

    if (bme68x_get_data(BME68X_FORCED_MODE,
                        &data, &n, &bme) == BME68X_OK
        && n > 0 && (data.status & BME68X_NEW_DATA_MSK))
    {
#ifdef BME68X_USE_FPU
        temperature = data.temperature;
#else
        temperature = data.temperature / 100.0f;
#endif
        sensor_ok = 1;
    }
}

void CAN_Start(void)
{
    CAN_FilterTypeDef filter = {0};

    filter.FilterBank = 0;
    filter.FilterMode = CAN_FILTERMODE_IDMASK;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterFIFOAssignment = CAN_RX_FIFO0;
    filter.FilterActivation = ENABLE;

    if (HAL_CAN_ConfigFilter(&hcan, &filter) != HAL_OK)
        Error_Handler();

    if (HAL_CAN_Start(&hcan) != HAL_OK)
        Error_Handler();
}
void DTC_Update(void)
{
	 static uint16_t last_error = 0;
	    uint16_t current_error = 0;

	    if (!sensor_ok)
	        current_error = DTC_SENSOR_FAULT;

	    else if (temperature > 100.0f)
	        current_error = DTC_OVERHEAT;

	    /* Luu DTC */
	    if (current_error != 0)
	        dtc = current_error;

	    /* Chi gui khi loi thay doi */
	    if (current_error != last_error)
	    {
	        if (CAN_ReportError( current_error ? ERROR_ACTIVE : ERROR_INACTIVE,
	                current_error ? current_error : last_error))
	        {
	            last_error = current_error;
	        }
	    }
}
void OBD_Process(void)
{
    if (HAL_CAN_GetRxFifoFillLevel(&hcan, CAN_RX_FIFO0) == 0)
        return;

    if (HAL_CAN_GetRxMessage(&hcan, CAN_RX_FIFO0,
                            &rxHeader, rxData) != HAL_OK)
        return;

    rx_count++;

    if (rxHeader.IDE != CAN_ID_STD ||
        rxHeader.RTR != CAN_RTR_DATA ||
        rxHeader.DLC < 2 ||
        rxHeader.DLC > 8)
        return;

    if (rxHeader.StdId != 0x7DF &&
        rxHeader.StdId != 0x7E1)
        return;

    memset(txData, 0, 8);

    switch (rxData[1])
    {
        case 0x01: // Read temperature
        {
            if (rxHeader.DLC < 3 ||
                rxData[0] != 0x02 ||
                rxData[2] != 0x05 ||
                !sensor_ok)
                return;

            float value = temperature + 40.0f;

            if (value < 0) value = 0;
            if (value > 255) value = 255;

            txData[0] = 0x03;
            txData[1] = 0x41;
            txData[2] = 0x05;
            txData[3] = (uint8_t)value;
            break;
        }

        case 0x03: // Read DTC
        {
            if (rxData[0] != 0x01)
                return;

            txData[0] = dtc ? 0x04 : 0x02;
            txData[1] = 0x43;
            txData[2] = dtc ? 1 : 0;
            txData[3] = (uint8_t)(dtc >> 8);
            txData[4] = (uint8_t)dtc;
            break;
        }

        case 0x04: // Clear DTC
        {
            if (rxData[0] != 0x01)
                return;

            dtc = 0;

            txData[0] = 0x01;
            txData[1] = 0x44;
            break;
        }

        default:
            return;
    }

    txHeader.StdId = 0x7E9;
    txHeader.IDE = CAN_ID_STD;
    txHeader.RTR = CAN_RTR_DATA;
    txHeader.DLC = 8;

    if (HAL_CAN_AddTxMessage(&hcan, &txHeader,
                            txData, &txMailbox) == HAL_OK)
    {
        tx_count++;
    }
}


uint8_t CAN_ReportError(uint8_t status, uint16_t code)
{
    CAN_TxHeaderTypeDef header = {0};
    uint8_t data[8] = {0};
    uint32_t mailbox;

    header.StdId = ID_TEMP_ERROR;
    header.IDE = CAN_ID_STD;
    header.RTR = CAN_RTR_DATA;
    header.DLC = 8;

    data[0] = status;
    data[1] = (uint8_t)(code >> 8);
    data[2] = (uint8_t)code;

    if (HAL_CAN_AddTxMessage(&hcan, &header,
                             data, &mailbox) == HAL_OK)
    {
        tx_count++;
        return 1;
    }

    return 0;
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
  MX_CAN_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */
  BME680_Init();
  BME680_Update();
  CAN_Start();
  lastRead = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	   if (HAL_GetTick() - lastRead >= 500)
	    {
	        lastRead = HAL_GetTick();
	        BME680_Update();
	        DTC_Update();   // Phat hien va luu loi

	    }

	    OBD_Process();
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

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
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
  * @brief CAN Initialization Function
  * @param None
  * @retval None
  */
static void MX_CAN_Init(void)
{

  /* USER CODE BEGIN CAN_Init 0 */

  /* USER CODE END CAN_Init 0 */

  /* USER CODE BEGIN CAN_Init 1 */

  /* USER CODE END CAN_Init 1 */
  hcan.Instance = CAN1;
  hcan.Init.Prescaler = 4;
  hcan.Init.Mode = CAN_MODE_NORMAL;
  hcan.Init.SyncJumpWidth = CAN_SJW_1TQ;
  hcan.Init.TimeSeg1 = CAN_BS1_15TQ;
  hcan.Init.TimeSeg2 = CAN_BS2_2TQ;
  hcan.Init.TimeTriggeredMode = DISABLE;
  hcan.Init.AutoBusOff = ENABLE;
  hcan.Init.AutoWakeUp = DISABLE;
  hcan.Init.AutoRetransmission = ENABLE;
  hcan.Init.ReceiveFifoLocked = DISABLE;
  hcan.Init.TransmitFifoPriority = DISABLE;
  if (HAL_CAN_Init(&hcan) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN CAN_Init 2 */

  /* USER CODE END CAN_Init 2 */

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
  hi2c1.Init.ClockSpeed = 100000;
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
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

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
