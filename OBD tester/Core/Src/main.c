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
#include "stdio.h"
#include "string.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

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

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
CAN_RxHeaderTypeDef rxHeader; // chứa thông tin bản tin như ID, DLC, IDE, RTR
CAN_TxHeaderTypeDef txHeader;

uint8_t rxData[8];

uint8_t txData[8] = {
    0x02, 0x01, 0x0C, 0x00,
    0x00, 0x00, 0x00, 0x00
};

uint32_t txMailbox;
uint32_t last_tick = 0; //lưu thời điểm gửi request gần nhất

volatile uint32_t tx_count = 0;
volatile uint32_t rx_count = 0;
volatile uint32_t tx_fail = 0;

volatile float engine_rpm = 0;

volatile uint8_t request_mode = 0x03;

volatile uint8_t dtc_count = 0;
volatile uint16_t dtc1 = 0;
volatile uint16_t dtc2 = 0;

volatile uint32_t clear_count = 0;

volatile uint8_t request_pid = 0x0C;

volatile int16_t coolant_temp = 0;
volatile uint32_t supported_pids = 0;

volatile HAL_StatusTypeDef can_tx_status;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_CAN_Init(void);
static void MX_USART1_UART_Init(void);
void UART_To_CAN(char *cmd);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
//void UART_To_CAN(char *cmd)
//{
//    unsigned int id;
//    unsigned int data[8];
//
//    int n = sscanf(cmd,
//        "%x %x %x %x %x %x %x %x %x",
//        &id, &data[0], &data[1],
//        &data[2], &data[3], &data[4],
//        &data[5], &data[6], &data[7]);
//    parse_result = n;
//    if (n != 9 || id > 0x7FFu)
//        return;
//
//    for (int i = 0; i < 8; i++)
//    {
//        if (data[i] > 0xFFu)
//            return;
//
//        txData[i] = (uint8_t)data[i];
//    }
//
//    txHeader.StdId = 0x7DF;
//    txHeader.IDE = CAN_ID_STD;
//    txHeader.RTR = CAN_RTR_DATA;
//    txHeader.DLC = 8;
//
//    can_tx_status = HAL_CAN_AddTxMessage(&hcan, &txHeader,
//                         txData, &txMailbox);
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
  MX_CAN_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  CAN_FilterTypeDef filter = {0};

  filter.FilterBank = 0;
  filter.FilterMode = CAN_FILTERMODE_IDMASK;
  filter.FilterScale = CAN_FILTERSCALE_32BIT;
  filter.FilterFIFOAssignment = CAN_RX_FIFO0;
  filter.FilterActivation = ENABLE;

  if (HAL_CAN_ConfigFilter(&hcan, &filter) != HAL_OK)
  {
      Error_Handler();
  }

  if (HAL_CAN_Start(&hcan) != HAL_OK)
  {
      Error_Handler();
  }

  txHeader.StdId = 0x7DF;
  txHeader.IDE = CAN_ID_STD;
  txHeader.RTR = CAN_RTR_DATA;
  txHeader.DLC = 8;
  txHeader.TransmitGlobalTime = DISABLE;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
      /* Gui request OBD-II moi 1 giay */
	  if (HAL_GetTick() - last_tick >= 1000u)
	  {
	      last_tick = HAL_GetTick();

	      memset(txData, 0, sizeof(txData));

	      txData[1] = request_mode;

	      if (request_mode == 0x01)
	      {
	          txData[0] = 0x02;
	          txData[2] = request_pid;
	      }
	      else
	      {
	          txData[0] = 0x01;
	      }

	      can_tx_status = HAL_CAN_AddTxMessage(
	          &hcan, &txHeader, txData, &txMailbox);

	      if (can_tx_status == HAL_OK)
	          tx_count++;
	      else
	          tx_fail++;
	  }

      /* Nhan response tu S32K144 */
	  if (HAL_CAN_GetRxFifoFillLevel(
	          &hcan, CAN_RX_FIFO0) > 0)
	  {
	      if (HAL_CAN_GetRxMessage(
	              &hcan, CAN_RX_FIFO0,
	              &rxHeader, rxData) == HAL_OK)
	      {
	          if (rxHeader.StdId == 0x7E8 &&
	              rxHeader.IDE == CAN_ID_STD &&
	              rxHeader.RTR == CAN_RTR_DATA &&
	              rxHeader.DLC >= 2u &&
	              rxData[0] >= 1u &&
	              rxData[0] <= 7u &&
	              rxData[0] < rxHeader.DLC)
	          {
	              rx_count++;

	              switch (rxData[1])
	              {
	              case 0x41:
	              {
	                  switch (rxData[2])
	                  {
	                      case 0x00:
	                          if (rxData[0] == 6u)
	                          {
	                              supported_pids =
	                                  ((uint32_t)rxData[3] << 24) |
	                                  ((uint32_t)rxData[4] << 16) |
	                                  ((uint32_t)rxData[5] << 8)  |
	                                  (uint32_t)rxData[6];
	                          }
	                          break;

	                      case 0x05:
	                          if (rxData[0] == 3u)
	                          {
	                              coolant_temp =
	                                  (int16_t)rxData[3] - 40;
	                          }
	                          break;

	                      case 0x0C:
	                          if (rxData[0] == 4u)
	                          {
	                              engine_rpm =
	                                  (rxData[3] * 256u +
	                                   rxData[4]) / 4.0f;
	                          }
	                          break;
	                  }

	                  break;
	              }
	                  case 0x43:
	                      if (rxData[0] < 2u ||
	                          rxData[2] > 2u ||
	                          rxData[0] != 2u + rxData[2] * 2u)
	                          break;

	                      dtc_count = rxData[2];
	                      dtc1 = 0;
	                      dtc2 = 0;

	                      if (dtc_count >= 1)
	                      {
	                          dtc1 = (rxData[3] << 8)
	                                 | rxData[4];
	                      }

	                      if (dtc_count >= 2)
	                      {
	                          dtc2 = (rxData[5] << 8)
	                                 | rxData[6];
	                      }
	                      break;

	                  case 0x44:
	                      if (rxData[0] == 1u)
	                          clear_count++;
	                      break;

	                  default:
	                      break;
	              }
	          }
	      }
	  }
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
  hcan.Init.AutoBusOff = DISABLE;
  hcan.Init.AutoWakeUp = DISABLE;
  hcan.Init.AutoRetransmission = DISABLE;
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
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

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
