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
#define BME_ADDR                (0x76U << 1) /* Đổi thành (0x77U << 1) nếu SDO nối 3.3V */
#define TEMP_OVERHEAT_LIMIT     35.0f        /* Ngưỡng test quá nhiệt an toàn cho BME680 */
#define TEMP_ERR_SENSOR_FAULT   0x01U        /* Byte 0 bản tin 0x082: lỗi cảm biến */
#define TEMP_ERR_OVERTEMP       0x02U        /* Byte 0 bản tin 0x082: quá nhiệt */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
CAN_HandleTypeDef hcan;

I2C_HandleTypeDef hi2c1;

/* USER CODE BEGIN PV */
static volatile uint16_t dtc = 0;
struct bme68x_dev  bme;
struct bme68x_conf conf;

CAN_TxHeaderTypeDef txHeader;
CAN_RxHeaderTypeDef rxHeader;

uint8_t  rxData[8];
uint8_t  txData[8];

uint32_t txMailbox;
uint32_t lastRead = 0;

volatile float    temperature = 0.0f;
volatile uint8_t  sensor_ok   = 0;
volatile uint8_t  bme_ready   = 0;
volatile uint32_t rx_count    = 0;
volatile uint32_t tx_count    = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_CAN_Init(void);
static void MX_I2C1_Init(void);
/* USER CODE BEGIN PFP */
uint8_t CAN_SendSafe(uint32_t std_id, const uint8_t *data);
uint8_t CAN_ReportError(uint8_t err_code, uint8_t status, uint16_t code);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static int8_t BME_Read(uint8_t reg, uint8_t *data,
                       uint32_t len, void *ptr)
{
    (void)ptr;
    return HAL_I2C_Mem_Read(&hi2c1, BME_ADDR,
                            reg, I2C_MEMADD_SIZE_8BIT,
                            data, len, 100) == HAL_OK ? 0 : -1;
}

static int8_t BME_Write(uint8_t reg, const uint8_t *data,
                        uint32_t len, void *ptr)
{
    (void)ptr;
    return HAL_I2C_Mem_Write(&hi2c1, BME_ADDR,
                             reg, I2C_MEMADD_SIZE_8BIT,
                             (uint8_t *)data, len, 100) == HAL_OK ? 0 : -1;
}

static void BME_Delay(uint32_t us, void *ptr)
{
    (void)ptr;
    HAL_Delay((us + 999U) / 1000U);
}

/* Trả về 1 nếu khởi tạo thành công, 0 nếu lỗi (không treo ở Error_Handler) */
uint8_t BME680_Init(void)
{
    bme.intf     = BME68X_I2C_INTF;
    bme.read     = BME_Read;
    bme.write    = BME_Write;
    bme.delay_us = BME_Delay;
    bme.amb_temp = 25;

    if (bme68x_init(&bme) != BME68X_OK)
        return 0U;

    conf.os_temp = BME68X_OS_2X;
    conf.os_pres = BME68X_OS_NONE;
    conf.os_hum  = BME68X_OS_NONE;
    conf.filter  = BME68X_FILTER_OFF;
    conf.odr     = BME68X_ODR_NONE;

    if (bme68x_set_conf(&conf, &bme) != BME68X_OK)
        return 0U;

    return 1U;
}

void BME680_Update(void)
{
    struct bme68x_data data;
    uint8_t n = 0;

    sensor_ok = 0;

    /* Tự khởi tạo lại nếu trước đó bị rút dây cảm biến */
    if (!bme_ready)
    {
        bme_ready = BME680_Init();
        if (!bme_ready)
            return;
    }

    if (bme68x_set_op_mode(BME68X_FORCED_MODE, &bme) != BME68X_OK)
    {
        bme_ready = 0;
        return;
    }

    BME_Delay(bme68x_get_meas_dur(BME68X_FORCED_MODE, &conf, &bme), NULL);

    if (bme68x_get_data(BME68X_FORCED_MODE, &data, &n, &bme) == BME68X_OK
        && n > 0 && (data.status & BME68X_NEW_DATA_MSK))
    {
#ifdef BME68X_USE_FPU
        temperature = data.temperature;
#else
        temperature = data.temperature / 100.0f;
#endif
        sensor_ok = 1;
    }
    else
    {
        bme_ready = 0;
    }
}

void CAN_Start(void)
{
    CAN_FilterTypeDef filter = {0};

    filter.FilterBank           = 0;
    filter.FilterMode           = CAN_FILTERMODE_IDMASK;
    filter.FilterScale          = CAN_FILTERSCALE_32BIT;
    filter.FilterFIFOAssignment = CAN_RX_FIFO0;
    filter.FilterActivation     = ENABLE;
    filter.SlaveStartFilterBank = 14;

    if (HAL_CAN_ConfigFilter(&hcan, &filter) != HAL_OK)
        Error_Handler();

    if (HAL_CAN_Start(&hcan) != HAL_OK)
        Error_Handler();
}

/* Gửi khung CAN kèm chống kẹt 3 TX Mailbox */
uint8_t CAN_SendSafe(uint32_t std_id, const uint8_t *data)
{
    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0U)
    {
        HAL_CAN_AbortTxRequest(&hcan,
                               CAN_TX_MAILBOX0 | CAN_TX_MAILBOX1 | CAN_TX_MAILBOX2);
    }

    txHeader.StdId              = std_id;
    txHeader.IDE                = CAN_ID_STD;
    txHeader.RTR                = CAN_RTR_DATA;
    txHeader.DLC                = 8;
    txHeader.TransmitGlobalTime = DISABLE;

    if (HAL_CAN_AddTxMessage(&hcan, &txHeader, (uint8_t *)data, &txMailbox) == HAL_OK)
    {
        tx_count++;
        return 1U;
    }

    return 0U;
}

/* Định dạng 0x082 khớp 100% với S32_master & Slave 1:
 * data[0] = err_code, data[1] = status (1/0), data[2..3] = mã DTC 16-bit */
uint8_t CAN_ReportError(uint8_t err_code, uint8_t status, uint16_t code)
{
    uint8_t data[8] = {0};

    data[0] = err_code;
    data[1] = status;
    data[2] = (uint8_t)(code >> 8);
    data[3] = (uint8_t)(code & 0xFFU);

    return CAN_SendSafe(ID_TEMP_ERROR, data);
}

void DTC_Update(void)
{
    static uint16_t last_error    = 0;
    static uint8_t  last_err_code = 0;

    uint16_t current_error    = 0;
    uint8_t  current_err_code = 0;

    if (!sensor_ok)
    {
        current_error    = DTC_SENSOR_FAULT;
        current_err_code = TEMP_ERR_SENSOR_FAULT;
    }
    else if (temperature > TEMP_OVERHEAT_LIMIT)
    {
        current_error    = DTC_OVERHEAT;
        current_err_code = TEMP_ERR_OVERTEMP;
    }

    /* Lưu DTC (giữ lại cho tới khi Master gửi Mode 04 xóa) */
    if (current_error != 0U)
        dtc = current_error;

    /* Chỉ phát bản tin 0x082 khi trạng thái lỗi thay đổi */
    if (current_error != last_error)
    {
        uint8_t ok = CAN_ReportError(
            current_error ? current_err_code : last_err_code,
            current_error ? ERROR_ACTIVE : ERROR_INACTIVE,
            current_error ? current_error : last_error
        );

        if (ok)
        {
            last_error    = current_error;
            last_err_code = current_err_code;
        }
    }
}

static void OBD_SendNrc(uint8_t physical, uint8_t mode, uint8_t nrc)
{
    if (!physical)
        return;

    uint8_t d[8] = {0x03U, 0x7FU, mode, nrc, 0, 0, 0, 0};
    CAN_SendSafe(0x7E9U, d);
}

void OBD_Process(void)
{
    /* Đọc tối đa 4 gói mỗi vòng lặp để không sót tin sau khi BME_Delay xong */
    for (uint8_t i = 0; i < 4U; i++)
    {
        if (HAL_CAN_GetRxFifoFillLevel(&hcan, CAN_RX_FIFO0) == 0U)
            break;

        if (HAL_CAN_GetRxMessage(&hcan, CAN_RX_FIFO0, &rxHeader, rxData) != HAL_OK)
            break;

        rx_count++;

        if (rxHeader.IDE != CAN_ID_STD ||
            rxHeader.RTR != CAN_RTR_DATA ||
            rxHeader.DLC < 2U ||
            rxHeader.DLC > 8U)
            continue;

        if (rxHeader.StdId != 0x7DFU && rxHeader.StdId != 0x7E1U)
            continue;

        uint8_t physical = (rxHeader.StdId == 0x7E1U) ? 1U : 0U;
        memset(txData, 0, 8);

        switch (rxData[1])
        {
            case 0x01U: /* Mode 01: Live Data */
            {
                if (rxHeader.DLC < 3U || rxData[0] != 0x02U)
                {
                    OBD_SendNrc(physical, 0x01U, 0x13U);
                    continue;
                }

                txData[1] = 0x41U;
                txData[2] = rxData[2];

                switch (rxData[2])
                {
                    case 0x00U: /* Supported PIDs: 0x01 và 0x05 */
                        txData[0] = 0x06U;
                        txData[3] = 0x88U;
                        break;

                    case 0x01U: /* MIL + số lượng DTC */
                        txData[0] = 0x06U;
                        txData[3] = dtc ? 0x81U : 0x00U;
                        break;

                    case 0x05U: /* Nhiệt độ BME680: A = T + 40 */
                    {
                        if (!sensor_ok)
                        {
                            OBD_SendNrc(physical, 0x01U, 0x22U); /* Điều kiện cảm biến lỗi */
                            continue;
                        }
                        float value = temperature + 40.5f;
                        if (value < 0.0f)   value = 0.0f;
                        if (value > 255.0f) value = 255.0f;

                        txData[0] = 0x03U;
                        txData[3] = (uint8_t)value;
                        break;
                    }

                    default:
                        OBD_SendNrc(physical, 0x01U, 0x31U);
                        continue;
                }
                break;
            }

            case 0x03U: /* Mode 03: Read DTC */
                if (rxData[0] != 0x01U)
                {
                    OBD_SendNrc(physical, 0x03U, 0x13U);
                    continue;
                }
                txData[0] = dtc ? 0x04U : 0x02U;
                txData[1] = 0x43U;
                txData[2] = dtc ? 1U : 0U;
                txData[3] = (uint8_t)(dtc >> 8);
                txData[4] = (uint8_t)(dtc & 0xFFU);
                break;

            case 0x04U: /* Mode 04: Clear DTC */
                if (rxData[0] != 0x01U)
                {
                    OBD_SendNrc(physical, 0x04U, 0x13U);
                    continue;
                }
                dtc       = 0;
                txData[0] = 0x01U;
                txData[1] = 0x44U;
                break;

            default:
                OBD_SendNrc(physical, rxData[1], 0x11U);
                continue;
        }

        CAN_SendSafe(0x7E9U, txData);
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
  MX_CAN_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */
    bme_ready = BME680_Init();
    if (bme_ready)
    {
        BME680_Update();
    }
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
  hcan.Init.TimeSeg1 = CAN_BS1_13TQ;
  hcan.Init.TimeSeg2 = CAN_BS2_4TQ;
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
