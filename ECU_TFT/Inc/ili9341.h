
#ifndef ILI9341_H
#define ILI9341_H

#include "main.h"
#include "spi.h"

#define ILI9341_WIDTH    240
#define ILI9341_HEIGHT   320

/* MADCTL (0x36):
 * 0x20 = Portrait 240x320 dung chieu, kenh mau RGB (bo bit BGR 0x08 gay dao Do<->Xanh duong)
 * Doi lai 0x28 neu dung tam nen BGR */
#define ILI9341_MADCTL   0x20

/* RGB565 Colors */
#define ILI9341_BLACK    0x0000
#define ILI9341_WHITE    0xFFFF
#define ILI9341_RED      0xF800
#define ILI9341_GREEN    0x07E0
#define ILI9341_BLUE     0x001F
#define ILI9341_CYAN     0x07FF
#define ILI9341_YELLOW   0xFFE0
#define ILI9341_MAGENTA  0xF81F

/* Basic driver functions */
void ILI9341_Init(void);
void ILI9341_Reset(void);

void ILI9341_WriteCommand(uint8_t cmd);
void ILI9341_WriteData(uint8_t data);

/* Display functions */
void ILI9341_SetAddressWindow(
    uint16_t x0,
    uint16_t y0,
    uint16_t x1,
    uint16_t y1
);

void ILI9341_FillScreen(uint16_t color);

void ILI9341_DrawPixel(
    uint16_t x,
    uint16_t y,
    uint16_t color
);

void ILI9341_FillRect(
    uint16_t x,
    uint16_t y,
    uint16_t w,
    uint16_t h,
    uint16_t color
);
void ILI9341_DrawBitmap(
    uint16_t x,
    uint16_t y,
    uint16_t w,
    uint16_t h,
    const uint8_t *bitmap
);
#endif /* ILI9341_H */
