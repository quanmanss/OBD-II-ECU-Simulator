
#include "ili9341.h"

/* GPIO control macros */
#define CS_LOW()  HAL_GPIO_WritePin(TFT_CS_GPIO_Port, TFT_CS_Pin, GPIO_PIN_RESET)
#define CS_HIGH() HAL_GPIO_WritePin(TFT_CS_GPIO_Port, TFT_CS_Pin, GPIO_PIN_SET)

#define DC_LOW()  HAL_GPIO_WritePin(TFT_DC_GPIO_Port, TFT_DC_Pin, GPIO_PIN_RESET)
#define DC_HIGH() HAL_GPIO_WritePin(TFT_DC_GPIO_Port, TFT_DC_Pin, GPIO_PIN_SET)

#define RST_LOW()  HAL_GPIO_WritePin(TFT_RST_GPIO_Port, TFT_RST_Pin, GPIO_PIN_RESET)
#define RST_HIGH() HAL_GPIO_WritePin(TFT_RST_GPIO_Port, TFT_RST_Pin, GPIO_PIN_SET)

/* Pixel transmission buffer: 512 bytes */
static uint8_t pixel_buffer[512];

/* Send command */
void ILI9341_WriteCommand(uint8_t cmd)
{
    DC_LOW();
    CS_LOW();

    HAL_SPI_Transmit(&hspi1, &cmd, 1, 100);

    CS_HIGH();
}

/* Send one byte of data */
void ILI9341_WriteData(uint8_t data)
{
    DC_HIGH();
    CS_LOW();

    HAL_SPI_Transmit(&hspi1, &data, 1, 100);

    CS_HIGH();
}

/* Send multiple bytes */
static void ILI9341_WriteDataBuffer(
    uint8_t *data,
    uint16_t size)
{
    DC_HIGH();
    CS_LOW();

    HAL_SPI_Transmit(&hspi1, data, size, 1000);

    CS_HIGH();
}

/* Hardware reset */
void ILI9341_Reset(void)
{
    CS_HIGH();
    RST_HIGH();
    HAL_Delay(10);

    RST_LOW();
    HAL_Delay(20);

    RST_HIGH();
    HAL_Delay(150);
}

/* Initialize display */
void ILI9341_Init(void)
{
    ILI9341_Reset();

    /* Software reset */
    ILI9341_WriteCommand(0x01);
    HAL_Delay(150);

    /* Display OFF */
    ILI9341_WriteCommand(0x28);

    /* Power control A */
    ILI9341_WriteCommand(0xCB);
    ILI9341_WriteData(0x39);
    ILI9341_WriteData(0x2C);
    ILI9341_WriteData(0x00);
    ILI9341_WriteData(0x34);
    ILI9341_WriteData(0x02);

    /* Power control B */
    ILI9341_WriteCommand(0xCF);
    ILI9341_WriteData(0x00);
    ILI9341_WriteData(0xC1);
    ILI9341_WriteData(0x30);

    /* Driver timing control A */
    ILI9341_WriteCommand(0xE8);
    ILI9341_WriteData(0x85);
    ILI9341_WriteData(0x00);
    ILI9341_WriteData(0x78);

    /* Driver timing control B */
    ILI9341_WriteCommand(0xEA);
    ILI9341_WriteData(0x00);
    ILI9341_WriteData(0x00);

    /* Power on sequence */
    ILI9341_WriteCommand(0xED);
    ILI9341_WriteData(0x64);
    ILI9341_WriteData(0x03);
    ILI9341_WriteData(0x12);
    ILI9341_WriteData(0x81);

    /* Pump ratio control */
    ILI9341_WriteCommand(0xF7);
    ILI9341_WriteData(0x20);

    /* Power control 1 */
    ILI9341_WriteCommand(0xC0);
    ILI9341_WriteData(0x23);

    /* Power control 2 */
    ILI9341_WriteCommand(0xC1);
    ILI9341_WriteData(0x10);

    /* VCOM control 1 */
    ILI9341_WriteCommand(0xC5);
    ILI9341_WriteData(0x3E);
    ILI9341_WriteData(0x28);

    /* VCOM control 2 */
    ILI9341_WriteCommand(0xC7);
    ILI9341_WriteData(0x86);

    /* Portrait 240x320 orientation + RGB color order */
    ILI9341_WriteCommand(0x36);
    ILI9341_WriteData(ILI9341_MADCTL);

    /* RGB565 - 16 bits per pixel */
    ILI9341_WriteCommand(0x3A);
    ILI9341_WriteData(0x55);

    /* Frame rate control */
    ILI9341_WriteCommand(0xB1);
    ILI9341_WriteData(0x00);
    ILI9341_WriteData(0x18);

    /* Display function control */
    ILI9341_WriteCommand(0xB6);
    ILI9341_WriteData(0x08);
    ILI9341_WriteData(0x82);
    ILI9341_WriteData(0x27);

    /* Disable 3-gamma */
    ILI9341_WriteCommand(0xF2);
    ILI9341_WriteData(0x00);

    /* Gamma curve */
    ILI9341_WriteCommand(0x26);
    ILI9341_WriteData(0x01);

    /* Sleep OUT */
    ILI9341_WriteCommand(0x11);
    HAL_Delay(150);

    /* Normal Display Mode ON */
    ILI9341_WriteCommand(0x13);

    /* Vertical scrolling definition */
    ILI9341_WriteCommand(0x33);
    ILI9341_WriteData(0x00);
    ILI9341_WriteData(0x00);
    ILI9341_WriteData(0x01);
    ILI9341_WriteData(0x40);
    ILI9341_WriteData(0x00);
    ILI9341_WriteData(0x00);

    /* Reset scrolling position */
    ILI9341_WriteCommand(0x37);
    ILI9341_WriteData(0x00);
    ILI9341_WriteData(0x00);

    /* Display ON */
    ILI9341_WriteCommand(0x29);
    HAL_Delay(20);

    ILI9341_FillScreen(ILI9341_BLACK);
}

/* Set drawing area */
void ILI9341_SetAddressWindow(
    uint16_t x0,
    uint16_t y0,
    uint16_t x1,
    uint16_t y1)
{
    /* Column address */
    ILI9341_WriteCommand(0x2A);
    ILI9341_WriteData(x0 >> 8);
    ILI9341_WriteData(x0 & 0xFF);
    ILI9341_WriteData(x1 >> 8);
    ILI9341_WriteData(x1 & 0xFF);

    /* Page address */
    ILI9341_WriteCommand(0x2B);
    ILI9341_WriteData(y0 >> 8);
    ILI9341_WriteData(y0 & 0xFF);
    ILI9341_WriteData(y1 >> 8);
    ILI9341_WriteData(y1 & 0xFF);

    /* Memory write */
    ILI9341_WriteCommand(0x2C);
}

/* Draw one pixel */
void ILI9341_DrawPixel(
    uint16_t x,
    uint16_t y,
    uint16_t color)
{
    if (x >= ILI9341_WIDTH ||
        y >= ILI9341_HEIGHT)
    {
        return;
    }

    ILI9341_SetAddressWindow(x, y, x, y);

    uint8_t data[2];

    data[0] = color >> 8;
    data[1] = color & 0xFF;

    ILI9341_WriteDataBuffer(data, 2);
}

/* Fill rectangle */
void ILI9341_FillRect(
    uint16_t x,
    uint16_t y,
    uint16_t w,
    uint16_t h,
    uint16_t color)
{
    if (x >= ILI9341_WIDTH ||
        y >= ILI9341_HEIGHT ||
        w == 0 || h == 0)
    {
        return;
    }

    /* Clip drawing area */
    if ((uint32_t)x + w > ILI9341_WIDTH)
        w = ILI9341_WIDTH - x;

    if ((uint32_t)y + h > ILI9341_HEIGHT)
        h = ILI9341_HEIGHT - y;

    ILI9341_SetAddressWindow(
        x,
        y,
        x + w - 1,
        y + h - 1
    );

    uint32_t pixels = (uint32_t)w * h;

    uint8_t high = color >> 8;
    uint8_t low  = color & 0xFF;

    /* Prepare 256 pixels */
    for (uint16_t i = 0; i < 512; i += 2)
    {
        pixel_buffer[i]     = high;
        pixel_buffer[i + 1] = low;
    }

    DC_HIGH();
    CS_LOW();

    while (pixels > 0)
    {
        uint16_t chunk;

        if (pixels > 256)
            chunk = 256;
        else
            chunk = (uint16_t)pixels;

        HAL_SPI_Transmit(
            &hspi1,
            pixel_buffer,
            chunk * 2,
            1000
        );

        pixels -= chunk;
    }

    CS_HIGH();
}

/* Fill entire screen */
void ILI9341_FillScreen(uint16_t color)
{
    ILI9341_FillRect(
        0,
        0,
        ILI9341_WIDTH,
        ILI9341_HEIGHT,
        color
    );
}


/* ==============================
 * Draw RGB565 Bitmap
 * ============================== */
void ILI9341_DrawBitmap(
    uint16_t x,
    uint16_t y,
    uint16_t w,
    uint16_t h,
    const uint8_t *bitmap)
{
    if (bitmap == NULL || w == 0 || h == 0)
        return;

    if (x >= ILI9341_WIDTH ||
        y >= ILI9341_HEIGHT)
        return;

    if ((uint32_t)x + w > ILI9341_WIDTH ||
        (uint32_t)y + h > ILI9341_HEIGHT)
        return;

    /* Set drawing area */
    ILI9341_SetAddressWindow(
        x,
        y,
        x + w - 1,
        y + h - 1
    );

    uint32_t totalBytes =
        (uint32_t)w * h * 2;

    DC_HIGH();
    CS_LOW();

    /* Send bitmap in chunks */
    while (totalBytes > 0)
    {
        uint16_t chunk =
            (totalBytes > 4096) ?
            4096 : (uint16_t)totalBytes;

        if (HAL_SPI_Transmit(
                &hspi1,
                (uint8_t *)bitmap,
                chunk,
                1000) != HAL_OK)
        {
            break;
        }

        bitmap += chunk;
        totalBytes -= chunk;
    }

    CS_HIGH();
}
