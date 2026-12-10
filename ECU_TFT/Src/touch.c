
#include "touch.h"
#include "main.h"
#include "spi.h"

/* Debug variables */
volatile uint8_t touch_rx0 = 0;
volatile uint8_t touch_rx1 = 0;
volatile uint8_t touch_rx2 = 0;
volatile uint8_t touch_spi_status = 0;

/* XPT2046 commands */
#define TOUCH_READ_X    0xD0
#define TOUCH_READ_Y    0x90

/* Check PENIRQ pin */
uint8_t TOUCH_IsPressed(void)
{
    return HAL_GPIO_ReadPin(
        TOUCH_IRQ_GPIO_Port,
        TOUCH_IRQ_Pin
    ) == GPIO_PIN_RESET;
}

/* Change SPI prescaler */
static void TOUCH_SetPrescaler(uint32_t prescaler)
{
    while (__HAL_SPI_GET_FLAG(
        &hspi1, SPI_FLAG_BSY))
    {
    }

    __HAL_SPI_DISABLE(&hspi1);

    MODIFY_REG(
        hspi1.Instance->CR1,
        SPI_CR1_BR,
        prescaler
    );

    __HAL_SPI_ENABLE(&hspi1);
}

/* Read 12-bit ADC value */

static uint8_t TOUCH_ReadADC(
    uint8_t command,
    uint16_t *value)
{
    uint8_t tx[3] = {
        command, 0x00, 0x00
    };

    uint8_t rx[3] = {0};

    touch_spi_status = HAL_SPI_TransmitReceive(
        &hspi1,
        tx,
        rx,
        3,
        20
    );

    touch_rx0 = rx[0];
    touch_rx1 = rx[1];
    touch_rx2 = rx[2];

    if (touch_spi_status != HAL_OK)
        return 0;

    *value = ((uint16_t)rx[1] << 8 | rx[2]) >> 3;

    *value &= 0x0FFF;

    return 1;
}

/* Read raw touchscreen coordinates */
uint8_t TOUCH_ReadRaw(
    uint16_t *x,
    uint16_t *y)
{
    if (x == NULL || y == NULL)
        return 0;

    if (!TOUCH_IsPressed())
        return 0;

    uint32_t sum_x = 0;
    uint32_t sum_y = 0;

    uint16_t raw_x;
    uint16_t raw_y;

    uint8_t success = 1;

    /* Save current SPI prescaler */
    uint32_t old_prescaler =
        READ_BIT(
            hspi1.Instance->CR1,
            SPI_CR1_BR
        );

    /* Disable TFT communication */
    HAL_GPIO_WritePin(
        TFT_CS_GPIO_Port,
        TFT_CS_Pin,
        GPIO_PIN_SET
    );

    /* Reduce SPI speed */
    TOUCH_SetPrescaler(
        SPI_BAUDRATEPRESCALER_128
    );

    /* Select touchscreen */
    HAL_GPIO_WritePin(
        TOUCH_CS_GPIO_Port,
        TOUCH_CS_Pin,
        GPIO_PIN_RESET
    );

    /* Average 5 samples */
    for (uint8_t i = 0; i < 5; i++)
    {
        if (!TOUCH_ReadADC(
                TOUCH_READ_X, &raw_x) ||
            !TOUCH_ReadADC(
                TOUCH_READ_Y, &raw_y))
        {
            success = 0;
            break;
        }

        sum_x += raw_x;
        sum_y += raw_y;
    }

    /* Deselect touchscreen */
    HAL_GPIO_WritePin(
        TOUCH_CS_GPIO_Port,
        TOUCH_CS_Pin,
        GPIO_PIN_SET
    );

    /* Restore TFT SPI speed */
    TOUCH_SetPrescaler(old_prescaler);

    if (!success || !TOUCH_IsPressed())
        return 0;

    *x = sum_x / 5;
    *y = sum_y / 5;

    return 1;
}

/* Touch calibration parameters */
#define RAW_X_TOP       3605
#define RAW_X_BOTTOM    1403

#define RAW_Y_LEFT      3444
#define RAW_Y_RIGHT     689

#define TOUCH_WIDTH     240
#define TOUCH_HEIGHT    320

uint8_t TOUCH_RawToPixel(
    uint16_t raw_x,
    uint16_t raw_y,
    uint16_t *pixel_x,
    uint16_t *pixel_y)
{
    if (pixel_x == 0 || pixel_y == 0)
        return 0;

    if (raw_x == 0 || raw_x >= 4095 ||
        raw_y == 0 || raw_y >= 4095)
        return 0;

    int32_t x;
    int32_t y;

    /* Swap and invert axes */
    x = 20 +
        ((RAW_Y_LEFT - (int32_t)raw_y) * 190)
        / (RAW_Y_LEFT - RAW_Y_RIGHT);

    y = 20 +
        ((RAW_X_TOP - (int32_t)raw_x) * 190)
        / (RAW_X_TOP - RAW_X_BOTTOM);

    /* Reject touches outside usable area */
    if (x < 0 || x >= TOUCH_WIDTH ||
        y < 0 || y >= TOUCH_HEIGHT)
    {
        return 0;
    }

    *pixel_x = (uint16_t)x;
    *pixel_y = (uint16_t)y;

    return 1;
}
