
#include "graphics.h"
#include <stdlib.h>
#include <math.h>
#include "fonts.h"


#define GFX_PI 3.14159265358979323846f

/* ==============================
 * Draw Pixel
 * ============================== */
void GFX_DrawPixel(int16_t x, int16_t y,
                   uint16_t color)
{
    if (x < 0 || y < 0 ||
        x >= ILI9341_WIDTH ||
        y >= ILI9341_HEIGHT)
    {
        return;
    }

    ILI9341_DrawPixel(x, y, color);
}

/* ==============================
 * Fill Rectangle
 * ============================== */
void GFX_FillRect(int16_t x, int16_t y,
                  int16_t w, int16_t h,
                  uint16_t color)
{
    if (w <= 0 || h <= 0)
        return;

    if (x < 0)
    {
        w += x;
        x = 0;
    }

    if (y < 0)
    {
        h += y;
        y = 0;
    }

    if (w <= 0 || h <= 0)
        return;

    if (x >= ILI9341_WIDTH ||
        y >= ILI9341_HEIGHT)
        return;

    ILI9341_FillRect(x, y, w, h, color);
}

/* ==============================
 * Draw Line - Bresenham Algorithm
 * ============================== */
void GFX_DrawLine(int16_t x0, int16_t y0,
                  int16_t x1, int16_t y1,
                  uint16_t color)
{
    /* Optimize horizontal line */
    if (y0 == y1)
    {
        int16_t x = (x0 < x1) ? x0 : x1;

        GFX_FillRect(x, y0,
                     abs(x1 - x0) + 1,
                     1, color);
        return;
    }

    /* Optimize vertical line */
    if (x0 == x1)
    {
        int16_t y = (y0 < y1) ? y0 : y1;

        GFX_FillRect(x0, y,
                     1,
                     abs(y1 - y0) + 1,
                     color);
        return;
    }

    int32_t dx = abs(x1 - x0);
    int32_t dy = -abs(y1 - y0);

    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;

    int32_t err = dx + dy;

    while (1)
    {
        GFX_DrawPixel(x0, y0, color);

        if (x0 == x1 && y0 == y1)
            break;

        int32_t e2 = 2 * err;

        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }

        if (e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

/* ==============================
 * Draw Rectangle
 * ============================== */
void GFX_DrawRect(int16_t x, int16_t y,
                  int16_t w, int16_t h,
                  uint16_t color)
{
    if (w <= 0 || h <= 0)
        return;

    GFX_DrawLine(x, y, x + w - 1, y, color);

    GFX_DrawLine(x, y,
                 x, y + h - 1, color);

    GFX_DrawLine(x + w - 1, y,
                 x + w - 1, y + h - 1, color);

    GFX_DrawLine(x, y + h - 1,
                 x + w - 1, y + h - 1, color);
}

/* ==============================
 * Draw Circle
 * ============================== */
void GFX_DrawCircle(int16_t x0, int16_t y0,
                    int16_t radius,
                    uint16_t color)
{
    if (radius < 0)
        return;

    int16_t x = radius;
    int16_t y = 0;
    int32_t err = 1 - radius;

    while (x >= y)
    {
        GFX_DrawPixel(x0 + x, y0 + y, color);
        GFX_DrawPixel(x0 + y, y0 + x, color);
        GFX_DrawPixel(x0 - y, y0 + x, color);
        GFX_DrawPixel(x0 - x, y0 + y, color);
        GFX_DrawPixel(x0 - x, y0 - y, color);
        GFX_DrawPixel(x0 - y, y0 - x, color);
        GFX_DrawPixel(x0 + y, y0 - x, color);
        GFX_DrawPixel(x0 + x, y0 - y, color);

        y++;

        if (err < 0)
        {
            err += 2 * y + 1;
        }
        else
        {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
}

/* ==============================
 * Fill Circle
 * ============================== */
void GFX_FillCircle(int16_t x0, int16_t y0,
                    int16_t radius,
                    uint16_t color)
{
    if (radius < 0)
        return;

    for (int16_t y = -radius;
         y <= radius; y++)
    {
        int16_t x = (int16_t)sqrtf(
            (float)radius * radius -
            (float)y * y
        );

        GFX_FillRect(
            x0 - x,
            y0 + y,
            2 * x + 1,
            1,
            color
        );
    }
}

/* ==============================
 * Draw Arc
 * ============================== */
void GFX_DrawArc(int16_t x0, int16_t y0,
                 int16_t radius,
                 int16_t startAngle,
                 int16_t endAngle,
                 uint8_t thickness,
                 uint16_t color)
{
    if (radius <= 0 || thickness == 0)
        return;

    if (endAngle < startAngle)
        return;

    for (uint16_t t = 0;
         t < thickness && t <= radius; t++)
    {
        int16_t r = radius - t;

        float rad = startAngle * GFX_PI / 180.0f;

        int16_t px = x0 + (int16_t)(r * cosf(rad));
        int16_t py = y0 + (int16_t)(r * sinf(rad));

        GFX_DrawPixel(px, py, color);

        for (int32_t angle = startAngle + 1;
             angle <= endAngle; angle++)
        {
            rad = angle * GFX_PI / 180.0f;

            int16_t x =
                x0 + (int16_t)(r * cosf(rad));

            int16_t y =
                y0 + (int16_t)(r * sinf(rad));

            GFX_DrawLine(px, py, x, y, color);

            px = x;
            py = y;
        }
    }
}

/* ==============================
 * Progress Bar
 * ============================== */
void GFX_ProgressBar(int16_t x, int16_t y,
                     int16_t w, int16_t h,
                     uint8_t percent,
                     uint16_t color,
                     uint16_t background)
{
    if (w <= 0 || h <= 0)
        return;

    if (percent > 100)
        percent = 100;

    GFX_FillRect(x, y, w, h, background);

    int16_t fillWidth =
        ((int32_t)w * percent) / 100;

    if (fillWidth > 0)
    {
        GFX_FillRect(
            x, y,
            fillWidth, h,
            color
        );
    }
}


/* ==============================
 * Draw Character
 * ============================== */
void GFX_DrawChar(
    int16_t x,
    int16_t y,
    char character,
    uint16_t color,
    uint16_t background,
    uint8_t scale)
{
    if (scale == 0)
        return;

    const uint8_t *bitmap =
        FONT_GetChar(character);

    /* Clear character background */
    GFX_FillRect(
        x,
        y,
        (FONT_WIDTH + FONT_SPACING) * scale,
        FONT_HEIGHT * scale,
        background
    );

    /* Draw foreground pixels */
    for (uint8_t col = 0;
         col < FONT_WIDTH; col++)
    {
        uint8_t bits = bitmap[col];

        for (uint8_t row = 0;
             row < FONT_HEIGHT; row++)
        {
            if (bits & (1U << row))
            {
                GFX_FillRect(
                    x + col * scale,
                    y + row * scale,
                    scale,
                    scale,
                    color
                );
            }
        }
    }
}

/* ==============================
 * Draw String
 * ============================== */
void GFX_DrawString(
    int16_t x,
    int16_t y,
    const char *str,
    uint16_t color,
    uint16_t background,
    uint8_t scale)
{
    if (str == NULL || scale == 0)
        return;

    int16_t startX = x;

    while (*str)
    {
        if (*str == '\n')
        {
            x = startX;
            y += (FONT_HEIGHT + 1) * scale;
        }
        else
        {
            GFX_DrawChar(
                x, y,
                *str,
                color,
                background,
                scale
            );

            x += (FONT_WIDTH +
                  FONT_SPACING) * scale;
        }

        str++;
    }
}
