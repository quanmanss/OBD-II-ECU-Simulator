
#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "ili9341.h"
#include <stdint.h>

/* Convert RGB888 to RGB565 */
#define GFX_RGB(r, g, b) \
    ((uint16_t)((((r) & 0xF8) << 8) | \
                (((g) & 0xFC) << 3) | \
                ((b) >> 3)))

/* HUD color palette */
#define GFX_BG        0x0842
#define GFX_PANEL     0x10A3
#define GFX_CYAN      0x07FF
#define GFX_WHITE     0xFFFF
#define GFX_GRAY      0x8410
#define GFX_GREEN     0x07E0
#define GFX_YELLOW    0xFFE0
#define GFX_RED       0xF800
#define GFX_BLACK     0x0000

/* Basic graphics */
void GFX_DrawPixel(
    int16_t x, int16_t y,
    uint16_t color
);

void GFX_DrawLine(
    int16_t x0, int16_t y0,
    int16_t x1, int16_t y1,
    uint16_t color
);

void GFX_DrawRect(
    int16_t x, int16_t y,
    int16_t w, int16_t h,
    uint16_t color
);

void GFX_FillRect(
    int16_t x, int16_t y,
    int16_t w, int16_t h,
    uint16_t color
);

void GFX_DrawCircle(
    int16_t x, int16_t y,
    int16_t radius,
    uint16_t color
);

void GFX_FillCircle(
    int16_t x, int16_t y,
    int16_t radius,
    uint16_t color
);

/* HUD graphics */
void GFX_DrawArc(
    int16_t x, int16_t y,
    int16_t radius,
    int16_t startAngle,
    int16_t endAngle,
    uint8_t thickness,
    uint16_t color
);

void GFX_ProgressBar(
    int16_t x, int16_t y,
    int16_t w, int16_t h,
    uint8_t percent,
    uint16_t color,
    uint16_t background
);

/* Text rendering */
void GFX_DrawChar(
    int16_t x, int16_t y,
    char character,
    uint16_t color,
    uint16_t background,
    uint8_t scale
);

void GFX_DrawString(
    int16_t x, int16_t y,
    const char *str,
    uint16_t color,
    uint16_t background,
    uint8_t scale
);

#endif /* GRAPHICS_H */
