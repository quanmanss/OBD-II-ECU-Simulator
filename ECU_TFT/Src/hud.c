
#include "hud.h"
#include "ili9341.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

/* RPM gauge configuration */
#define HUD_PI          3.14159265358979323846f

#define RPM_CENTER_X    120
#define RPM_CENTER_Y    136
#define RPM_RADIUS      64
#define RPM_START       140
#define RPM_END         400
#define RPM_THICKNESS   6

static HUD_Data_t last_data;
static uint8_t first_update = 1;

static int16_t last_rpm_angle = RPM_START;
static uint16_t last_rpm_color = HUD_ACCENT;
static uint8_t rpm_arc_initialized = 0;

/* Centered text */
static void HUD_CenterText(
    int16_t centerX,
    int16_t y,
    const char *text,
    uint16_t color,
    uint16_t background,
    uint8_t scale)
{
    int16_t width = strlen(text) * 6 * scale;

    GFX_DrawString(
        centerX - width / 2,
        y,
        text,
        color,
        background,
        scale
    );
}

/* RPM gauge ticks */
static void HUD_DrawTicks(void)
{
    for (uint8_t i = 0; i <= 8; i++)
    {
        float angle = RPM_START +
            i * (RPM_END - RPM_START) / 8.0f;

        float rad = angle * HUD_PI / 180.0f;

        int16_t x0 = RPM_CENTER_X +
            (int16_t)(50 * cosf(rad));

        int16_t y0 = RPM_CENTER_Y +
            (int16_t)(50 * sinf(rad));

        int16_t x1 = RPM_CENTER_X +
            (int16_t)(56 * cosf(rad));

        int16_t y1 = RPM_CENTER_Y +
            (int16_t)(56 * sinf(rad));

        GFX_DrawLine(
            x0, y0, x1, y1, HUD_MUTED
        );
    }
}

/* Static screen layout */
void HUD_DrawStatic(void)
{
    ILI9341_FillScreen(HUD_BG);

    /* Y = 0 to 57 reserved for navigation */

    GFX_DrawArc(
        RPM_CENTER_X,
        RPM_CENTER_Y,
        RPM_RADIUS,
        RPM_START,
        RPM_END,
        RPM_THICKNESS,
        HUD_PANEL
    );

    HUD_DrawTicks();

    HUD_CenterText(
        120, 102,
        "ENGINE SPEED",
        HUD_MUTED, HUD_BG, 1
    );

    HUD_CenterText(
        120, 152,
        "RPM",
        HUD_ACCENT, HUD_BG, 1
    );

    /* Speed panel */
    GFX_FillRect(
        10, 196, 106, 68, HUD_PANEL
    );

    GFX_DrawRect(
        10, 196, 106, 68, HUD_MUTED
    );

    GFX_DrawString(
        18, 204,
        "SPEED",
        HUD_MUTED, HUD_PANEL, 1
    );

    GFX_DrawString(
        80, 238,
        "km/h",
        HUD_ACCENT, HUD_PANEL, 1
    );

    /* Temperature panel */
    GFX_FillRect(
        124, 196, 106, 68, HUD_PANEL
    );

    GFX_DrawRect(
        124, 196, 106, 68, HUD_MUTED
    );

    GFX_DrawString(
        132, 204,
        "SENSOR TEMP",
        HUD_MUTED, HUD_PANEL, 1
    );

    GFX_DrawString(
        216, 236,
        "C",
        HUD_ACCENT, HUD_PANEL, 1
    );

    first_update = 1;

    rpm_arc_initialized = 0;
    last_rpm_angle = RPM_START;
    last_rpm_color = HUD_ACCENT;
}

/* Draw RPM */
void HUD_DrawRPM(uint16_t rpm)
{
    char buffer[12];

    if (rpm > HUD_MAX_RPM)
        rpm = HUD_MAX_RPM;

    uint16_t color = HUD_ACCENT;

    if (rpm > 1350)
        color = HUD_ERROR;
    else if (rpm >= 1100)
        color = HUD_WARNING;

    int16_t angle = RPM_START +
        ((uint32_t)rpm *
        (RPM_END - RPM_START)) / HUD_MAX_RPM;

    if (!rpm_arc_initialized ||
        color != last_rpm_color)
    {
        GFX_DrawArc(
            RPM_CENTER_X,
            RPM_CENTER_Y,
            RPM_RADIUS,
            RPM_START,
            RPM_END,
            RPM_THICKNESS,
            HUD_PANEL
        );

        if (rpm > 0)
        {
            GFX_DrawArc(
                RPM_CENTER_X,
                RPM_CENTER_Y,
                RPM_RADIUS,
                RPM_START,
                angle,
                RPM_THICKNESS,
                color
            );
        }

        rpm_arc_initialized = 1;
    }
    else if (angle > last_rpm_angle)
    {
        GFX_DrawArc(
            RPM_CENTER_X,
            RPM_CENTER_Y,
            RPM_RADIUS,
            last_rpm_angle,
            angle,
            RPM_THICKNESS,
            color
        );
    }
    else if (angle < last_rpm_angle)
    {
        GFX_DrawArc(
            RPM_CENTER_X,
            RPM_CENTER_Y,
            RPM_RADIUS,
            angle,
            last_rpm_angle,
            RPM_THICKNESS,
            HUD_PANEL
        );
    }

    last_rpm_angle = angle;
    last_rpm_color = color;

    snprintf(
        buffer,
        sizeof(buffer),
        "%04u",
        (unsigned int)rpm
    );

    HUD_CenterText(
        120, 122,
        buffer,
        HUD_TEXT,
        HUD_BG,
        3
    );
}

/* Draw speed */
void HUD_DrawSpeed(uint16_t speed)
{
    char buffer[12];

    if (speed > 999)
        speed = 999;

    snprintf(
        buffer,
        sizeof(buffer),
        "%03u",
        (unsigned int)speed
    );

    GFX_FillRect(
        16, 222, 60, 28, HUD_PANEL
    );

    GFX_DrawString(
        18, 226,
        buffer,
        HUD_TEXT, HUD_PANEL, 3
    );
}

/* Draw temperature */
void HUD_DrawTemperature(int16_t temperature_x10)
{
    char buffer[16];

    int32_t temp = temperature_x10;

    if (temp > 999)
        temp = 999;

    if (temp < -999)
        temp = -999;

    int32_t magnitude =
        (temp < 0) ? -temp : temp;

    uint16_t color = HUD_TEXT;

    if (temp >= 350)
        color = HUD_ERROR;
    else if (temp >= 320)
        color = HUD_WARNING;

    snprintf(
        buffer,
        sizeof(buffer),
        "%s%ld.%ld",
        (temp < 0) ? "-" : "",
        (long)(magnitude / 10),
        (long)(magnitude % 10)
    );

    GFX_FillRect(
        130, 222, 80, 28, HUD_PANEL
    );

    GFX_DrawString(
        132, 228,
        buffer,
        color, HUD_PANEL, 2
    );
}

/* Compact status indicator (4 boxes across 240 px: 6 + 4*54 + 3*4 + 6 = 240) */
static void HUD_StatusBox(
    int16_t x,
    const char *name,
    uint8_t online)
{
    uint16_t color =
        online ? HUD_NORMAL : HUD_ERROR;

    GFX_FillRect(
        x, 276, 54, 32, HUD_PANEL
    );

    GFX_DrawRect(
        x, 276, 54, 32, HUD_MUTED
    );

    GFX_FillCircle(
        x + 10, 292, 3, color
    );

    GFX_DrawString(
        x + 17, 288,
        name,
        color, HUD_PANEL, 1
    );
}

void HUD_DrawStatus(
    uint8_t can_online,
    uint8_t engine_online,
    uint8_t sensor_online,
    uint8_t tft_online)
{
    HUD_StatusBox(6,   "CAN",  can_online);
    HUD_StatusBox(64,  "ECU1", engine_online);
    HUD_StatusBox(122, "ECU2", sensor_online);
    HUD_StatusBox(180, "ECU3", tft_online);
}

/* Initialize screen */
void HUD_Init(void)
{
    HUD_DrawStatic();
}

/* Update screen data */
void HUD_Update(const HUD_Data_t *data)
{
    if (data == NULL)
        return;

    if (first_update ||
        data->rpm != last_data.rpm)
    {
        HUD_DrawRPM(data->rpm);
    }

    if (first_update ||
        data->speed != last_data.speed)
    {
        HUD_DrawSpeed(data->speed);
    }

    if (first_update ||
        data->temperature_x10 !=
        last_data.temperature_x10)
    {
        HUD_DrawTemperature(
            data->temperature_x10
        );
    }

    if (first_update ||
        data->can_online != last_data.can_online ||
        data->engine_online != last_data.engine_online ||
        data->sensor_online != last_data.sensor_online ||
        data->tft_online != last_data.tft_online)
    {
        HUD_DrawStatus(
            data->can_online,
            data->engine_online,
            data->sensor_online,
            data->tft_online
        );
    }

    last_data = *data;
    first_update = 0;
}
