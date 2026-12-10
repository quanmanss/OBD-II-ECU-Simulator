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
#include "can.h"
#include "spi.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ili9341.h"
#include "graphics.h"
#include "hud.h"
#include "diagnostics.h"
#include "touch.h"
#include "can_obd.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* 0U: Nhan du lieu that qua mang CAN 500 kbps (PA11/PA12)
 * 1U: Che do demo giao dien ngoai tuyen (khong can noi CAN) */
#define TFT_DEMO_MODE           0U
#define UI_REFRESH_PERIOD_MS    50U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

volatile uint16_t touch_pixel_x = 0;
volatile uint16_t touch_pixel_y = 0;
volatile uint8_t touch_pixel_valid = 0;

volatile uint8_t display_mode = 0;
static uint8_t last_mode = 255;

static uint8_t touch_latched = 0;
volatile uint8_t can_init_ok = 0;

#if TFT_DEMO_MODE
/* Live Data demo */
HUD_Data_t vehicle_data = {
    .rpm = 1200,
    .speed = 64,
    .temperature_x10 = 325,
    .can_online = 1,
    .engine_online = 1,
    .sensor_online = 1,
    .tft_online = 1
};

/* Diagnostics demo */
Diagnostics_Data_t diag_data =
{
    .engine_valid = 1,
    .engine_dtc_count = 2,
    .engine_dtc_codes = {
        0x0219,
        0x0300
    },
    .temp_valid = 1,
    .temp_dtc_count = 1,
    .temp_dtc_codes = {
        0x0115
    },
    .tft_valid = 1,
    .tft_dtc_count = 1,
    .tft_dtc_codes = {
        0x9001
    }
};
#else
/* Du lieu that cap nhat truc tiep tu mang CAN */
HUD_Data_t vehicle_data = {0};
Diagnostics_Data_t diag_data = {0};
#endif

volatile uint8_t touch_pressed = 0;
volatile uint8_t touch_valid = 0;

volatile uint16_t touch_raw_x = 0;
volatile uint16_t touch_raw_y = 0;

volatile uint32_t touch_count = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* USER CODE BEGIN 0 */

static void DrawCalibrationPoint(
    uint16_t x,
    uint16_t y,
    char number)
{
    GFX_DrawCircle(x, y, 10, GFX_YELLOW);

    GFX_DrawLine(
        x - 15, y,
        x + 15, y,
        GFX_CYAN
    );

    GFX_DrawLine(
        x, y - 15,
        x, y + 15,
        GFX_CYAN
    );

    GFX_DrawChar(
        x + 12, y + 12,
        number,
        GFX_WHITE,
        GFX_BLACK,
        1
    );
}

static void DrawTouchCalibration(void)
{
    ILI9341_FillScreen(GFX_BLACK);

    DrawCalibrationPoint(20, 20, '1');
    DrawCalibrationPoint(220, 20, '2');
    DrawCalibrationPoint(120, 160, '3');
    DrawCalibrationPoint(20, 290, '4');
    DrawCalibrationPoint(220, 290, '5');
}

static void DrawModeTabs(uint8_t mode)
{
    uint16_t live_color;
    uint16_t diag_color;

    live_color = (mode == 0) ?
                 GFX_CYAN : GFX_GRAY;

    diag_color = (mode == 1) ?
                 GFX_CYAN : GFX_GRAY;

    /* Navigation background */
    GFX_FillRect(0, 0, 240, 58, GFX_BG);

    /* Header centered on 240 px width */
    GFX_DrawString(
        42, 6,
        "OBD-II SYSTEM",
        GFX_CYAN, GFX_BG, 2
    );

    /* Live Data button */
    GFX_FillRect(
        6, 26, 111, 28,
        GFX_PANEL
    );

    GFX_DrawRect(
        6, 26, 111, 28,
        live_color
    );

    GFX_DrawString(
        34, 36,
        "LIVE DATA",
        live_color,
        GFX_PANEL, 1
    );

    /* Diagnostics button */
    GFX_FillRect(
        123, 26, 111, 28,
        GFX_PANEL
    );

    GFX_DrawRect(
        123, 26, 111, 28,
        diag_color
    );

    GFX_DrawString(
        145, 36,
        "DIAGNOSTICS",
        diag_color,
        GFX_PANEL, 1
    );
}

#if TFT_DEMO_MODE
static uint8_t Mock_ClearDTC(
    uint8_t ecu_id,
    uint16_t dtc_code)
{
    uint16_t *codes;
    uint8_t *count;

    /* Select ECU */
    if (ecu_id == DIAG_ECU_ENGINE)
    {
        if (!diag_data.engine_valid)
            return 0;

        codes = diag_data.engine_dtc_codes;
        count = &diag_data.engine_dtc_count;
    }
    else if (ecu_id == DIAG_ECU_SENSOR)
    {
        if (!diag_data.temp_valid)
            return 0;

        codes = diag_data.temp_dtc_codes;
        count = &diag_data.temp_dtc_count;
    }
    else if (ecu_id == DIAG_ECU_TFT)
    {
        if (!diag_data.tft_valid)
            return 0;

        codes = diag_data.tft_dtc_codes;
        count = &diag_data.tft_dtc_count;
    }
    else
    {
        return 0;
    }

    uint8_t n = *count;

    if (n == 0 || n > DIAG_MAX_DTC)
        return 0;

    /* Find matching DTC */
    for (uint8_t i = 0; i < n; i++)
    {
        if (codes[i] == dtc_code)
        {
            /* Shift remaining DTCs */
            for (uint8_t j = i; j + 1 < n; j++)
            {
                codes[j] = codes[j + 1];
            }

            /* Clear unused array element */
            codes[n - 1] = 0;

            /* Decrease fault count */
            *count = n - 1;

            return 1;
        }
    }

    /* DTC not found */
    return 0;
}
#endif

static void HandleTouch(uint16_t x, uint16_t y)
{
    /* Main navigation */
    if (y >= 24 && y < 56)
    {
        /* LIVE DATA */
        if (x >= 6 && x < 117)
        {
            display_mode = 0;
        }

        /* DIAGNOSTICS */
        else if (x >= 123 && x < 234)
        {
            display_mode = 1;
        }

        return;
    }

    /* Diagnostics mode */
    if (display_mode == 1)
    {
        /* CLEAR DTC button (50, 224, 140, 34) */
        if (x >= 50 && x < 190 &&
            y >= 224 && y < 258)
        {
            uint8_t ecu_id = 0;
            uint16_t dtc_code = 0;

            if (Diagnostics_GetSelectedDTC(
                    &ecu_id,
                    &dtc_code))
            {
#if TFT_DEMO_MODE
                Mock_ClearDTC(ecu_id, dtc_code);
#else
                CAN_OBD_SendClearDTC(ecu_id);
#endif
            }

            return;
        }

        /* Page navigation (y = 268..308) */
        if (y >= 268 && y < 308)
        {
            /* PREV (10, 268, 80, 40) */
            if (x >= 10 && x < 90)
            {
                Diagnostics_PrevPage();
            }

            /* NEXT (150, 268, 80, 40) */
            else if (x >= 150 && x < 230)
            {
                Diagnostics_NextPage();
            }
        }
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
  MX_SPI1_Init();
  MX_CAN_Init();
  /* USER CODE BEGIN 2 */

  ILI9341_Init();
#if !TFT_DEMO_MODE
  can_init_ok = CAN_OBD_Init();
#endif
  uint32_t last_ui_ms = HAL_GetTick();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
#if !TFT_DEMO_MODE
      /* Doc CAN lien tuc khong delay de tranh tran FIFO0 */
      CAN_OBD_Process(&vehicle_data, &diag_data);
#endif

      uint32_t now = HAL_GetTick();
      if ((now - last_ui_ms) >= UI_REFRESH_PERIOD_MS)
      {
          last_ui_ms = now;

          uint8_t mode = display_mode;

          /* Detect screen switching */
          if (mode != last_mode)
          {
              if (mode == 0)
              {
                  HUD_Init();
                  DrawModeTabs(0);
              }
              else if (mode == 1)
              {
                  Diagnostics_Init();
                  DrawModeTabs(1);
              }
              else if (mode == 2)
              {
                  DrawTouchCalibration();
              }

              last_mode = mode;
          }

          /* Update current screen */
          if (mode == 0)
          {
              HUD_Update(&vehicle_data);
          }
          else if (mode == 1)
          {
              Diagnostics_Update(&diag_data);
          }

          /* Touchscreen processing */
          uint16_t raw_x = 0;
          uint16_t raw_y = 0;
          uint16_t pixel_x = 0;
          uint16_t pixel_y = 0;

          touch_pressed = TOUCH_IsPressed();
          touch_valid = 0;
          touch_pixel_valid = 0;

          if (touch_pressed)
          {
              if (TOUCH_ReadRaw(&raw_x, &raw_y))
              {
                  touch_raw_x = raw_x;
                  touch_raw_y = raw_y;

                  touch_valid = 1;
                  touch_count++;
                  CAN_OBD_ReportTouchStatus(1U, 1U);

                  if (TOUCH_RawToPixel(
                          raw_x,
                          raw_y,
                          &pixel_x,
                          &pixel_y))
                  {
                      touch_pixel_x = pixel_x;
                      touch_pixel_y = pixel_y;

                      touch_pixel_valid = 1;

                      if (mode == 2)
                      {
                          GFX_FillCircle(
                              pixel_x,
                              pixel_y,
                              3,
                              GFX_RED
                          );
                      }
                      else if (!touch_latched)
                      {
                          HandleTouch(pixel_x, pixel_y);
                          touch_latched = 1;
                      }
                  }
              }
              else
              {
                  CAN_OBD_ReportTouchStatus(1U, 0U);
              }
          }
          else
          {
              touch_latched = 0;
              CAN_OBD_ReportTouchStatus(0U, 1U);
          }
      }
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
