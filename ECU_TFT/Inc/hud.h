#ifndef HUD_H
#define HUD_H

#include "graphics.h"
#include <stdint.h>

/* HUD display dimensions */
#define HUD_WIDTH       ILI9341_WIDTH
#define HUD_HEIGHT      ILI9341_HEIGHT

/* Maximum values for gauges */
#define HUD_MAX_RPM     2000
#define HUD_MAX_SPEED   255
#define HUD_MAX_TEMP    100

/* HUD color palette */
#define HUD_BG          GFX_BG
#define HUD_PANEL       GFX_PANEL
#define HUD_ACCENT      GFX_CYAN
#define HUD_TEXT        GFX_WHITE
#define HUD_MUTED       GFX_GRAY
#define HUD_NORMAL      GFX_GREEN
#define HUD_WARNING     GFX_YELLOW
#define HUD_ERROR       GFX_RED

/* Vehicle data structure */
typedef struct
{
    uint16_t rpm;
    uint16_t speed;
    int16_t  temperature_x10;

    uint8_t can_online;
    uint8_t engine_online;
    uint8_t sensor_online;
    uint8_t tft_online;

} HUD_Data_t;

/* Main HUD functions */
void HUD_Init(void);
void HUD_DrawStatic(void);
void HUD_Update(const HUD_Data_t *data);

/* Individual HUD components */
void HUD_DrawRPM(uint16_t rpm);
void HUD_DrawSpeed(uint16_t speed);
void HUD_DrawTemperature(int16_t temperature_x10);

void HUD_DrawStatus(
    uint8_t can_online,
    uint8_t engine_online,
    uint8_t sensor_online,
    uint8_t tft_online
);

#endif /* HUD_H */
