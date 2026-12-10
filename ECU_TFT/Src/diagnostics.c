
#include "diagnostics.h"
#include "dtc_decoder.h"
#include "ili9341.h"

#include <stdio.h>
#include <string.h>

/* Page management */
static uint8_t current_page = 0;
static uint8_t total_faults = 0;
static uint8_t redraw_required = 1;
static uint8_t first_update = 1;

static Diagnostics_Data_t last_data;

/* Limit number of stored DTCs */
static uint8_t DIAG_LimitCount(uint8_t count)
{
    if (count > DIAG_MAX_DTC)
        return DIAG_MAX_DTC;

    return count;
}

/* Count available faults */
static uint8_t DIAG_CountFaults(
    const Diagnostics_Data_t *data)
{
    uint8_t total = 0;

    if (data->engine_valid)
        total += DIAG_LimitCount(
            data->engine_dtc_count);

    if (data->temp_valid)
        total += DIAG_LimitCount(
            data->temp_dtc_count);

    if (data->tft_valid)
        total += DIAG_LimitCount(
            data->tft_dtc_count);

    return total;
}

/* Draw centered text */
static void DIAG_CenterText(
    int16_t y,
    const char *text,
    uint16_t color,
    uint16_t background,
    uint8_t scale)
{
    int16_t width =
        strlen(text) * 6 * scale;

    GFX_DrawString(
        120 - width / 2,
        y,
        text,
        color,
        background,
        scale
    );
}

/* Draw summary panel */
static void DIAG_DrawSummary(
    const Diagnostics_Data_t *data)
{
    char buffer[12];
    uint16_t color;
    const char *status;

    if (total_faults > 0)
    {
        color = DIAG_ERROR;
        status = "PHAT HIEN LOI";
    }
    else if (!data->engine_valid ||
             !data->temp_valid)
    {
        color = DIAG_WARNING;
        status = "CHO DU LIEU";
    }
    else
    {
        color = DIAG_NORMAL;
        status = "KHONG CO LOI";
    }

    GFX_FillRect(
        10, 64, 220, 38, DIAG_PANEL
    );

    GFX_DrawRect(
        10, 64, 220, 38, color
    );

    GFX_DrawString(
        20, 79,
        status,
        color, DIAG_PANEL, 1
    );

    snprintf(
        buffer,
        sizeof(buffer),
        "%02u",
        (unsigned int)total_faults
    );

    GFX_DrawString(
        184, 75,
        buffer,
        color, DIAG_PANEL, 2
    );
}

/* Draw fault description */
static void DIAG_DrawDescription(
    const char *description)
{
    char line[33];
    uint16_t offset = 0;
    uint16_t length = strlen(description);
    uint8_t row = 0;

    while (offset < length && row < 3)
    {
        uint8_t count = 0;

        while (offset < length && count < 32)
        {
            line[count++] = description[offset++];
        }

        line[count] = '\0';

        DIAG_CenterText(
            178 + row * 11,
            line,
            DIAG_TEXT,
            DIAG_PANEL,
            1
        );

        row++;
    }
}

/* Draw current DTC page */
static void DIAG_DrawFault(
    const Diagnostics_Data_t *data)
{
    uint16_t raw_code;
    const char *ecu_name;

    GFX_FillRect(
        10, 110, 220, 104, DIAG_PANEL
    );

    GFX_DrawRect(
        10, 110, 220, 104, DIAG_MUTED
    );

    /* No available faults */
    if (total_faults == 0)
    {
        if (data->engine_valid &&
            data->temp_valid)
        {
            DIAG_CenterText(
                142,
                "NORMAL",
                DIAG_NORMAL,
                DIAG_PANEL,
                3
            );

            DIAG_CenterText(
                180,
                "Khong phat hien loi",
                DIAG_TEXT,
                DIAG_PANEL,
                1
            );
        }
        else
        {
            DIAG_CenterText(
                145,
                "WAITING",
                DIAG_WARNING,
                DIAG_PANEL,
                2
            );

            DIAG_CenterText(
                180,
                "Chua nhan du lieu",
                DIAG_TEXT,
                DIAG_PANEL,
                1
            );
        }

        return;
    }

    uint8_t engine_count = 0;
    uint8_t temp_count = 0;

    if (data->engine_valid)
    {
        engine_count = DIAG_LimitCount(
            data->engine_dtc_count
        );
    }

    if (data->temp_valid)
    {
        temp_count = DIAG_LimitCount(
            data->temp_dtc_count
        );
    }

    /* Engine ECU pages (Slave 1) */
    if (current_page < engine_count)
    {
        raw_code =
            data->engine_dtc_codes[current_page];

        ecu_name = "ECU 1 - DONG CO";
    }

    /* Sensor ECU pages (Slave 2) */
    else if (current_page < (uint8_t)(engine_count + temp_count))
    {
        uint8_t index =
            current_page - engine_count;

        raw_code =
            data->temp_dtc_codes[index];

        ecu_name = "ECU 2 - CAM BIEN";
    }

    /* TFT / HMI ECU pages (Slave 3) */
    else
    {
        uint8_t index =
            current_page - engine_count - temp_count;

        raw_code =
            data->tft_dtc_codes[index];

        ecu_name = "ECU 3 - HMI TFT";
    }

    DTC_Info_t info = DTC_GetInfo(raw_code);

    /* ECU name */
    GFX_DrawString(
        20, 120,
        ecu_name,
        DIAG_MUTED, DIAG_PANEL, 1
    );

    /* DTC code */
    DIAG_CenterText(
        140,
        info.code,
        DIAG_WARNING,
        DIAG_PANEL,
        4
    );

    /* Fault description */
    DIAG_DrawDescription(info.description);


}

/* Draw CLEAR DTC button */
static void DIAG_DrawClearButton(void)
{
    uint16_t color;

    if (total_faults > 0)
        color = DIAG_ERROR;
    else
        color = DIAG_MUTED;

    /* Clear button area */
    GFX_FillRect(
        0, 220, 240, 42, DIAG_BG
    );

    /* Button background */
    GFX_FillRect(
        50, 224, 140, 34, DIAG_PANEL
    );

    /* Button border */
    GFX_DrawRect(
        50, 224, 140, 34, color
    );

    /* Button label */
    DIAG_CenterText(
        237,
        "CLEAR DTC",
        color,
        DIAG_PANEL,
        1
    );
}

/* Draw navigation buttons */
static void DIAG_DrawPageButtons(void)
{
    char buffer[12];

    uint16_t prev_color =
        (current_page > 0) ?
        DIAG_ACCENT : DIAG_MUTED;

    uint16_t next_color =
        (current_page + 1 < total_faults) ?
        DIAG_ACCENT : DIAG_MUTED;

    /* Clear bottom area */
    GFX_FillRect(
        0, 264, 240, 56, DIAG_BG
    );

    /* PREV button */
    GFX_FillRect(
        10, 268, 80, 40, DIAG_PANEL
    );

    GFX_DrawRect(
        10, 268, 80, 40, prev_color
    );

    GFX_DrawString(
        30, 284,
        "< PREV",
        prev_color,
        DIAG_PANEL,
        1
    );

    /* NEXT button */
    GFX_FillRect(
        150, 268, 80, 40, DIAG_PANEL
    );

    GFX_DrawRect(
        150, 268, 80, 40, next_color
    );

    GFX_DrawString(
        170, 284,
        "NEXT >",
        next_color,
        DIAG_PANEL,
        1
    );

    /* Page counter */
    if (total_faults == 0)
    {
        snprintf(buffer, sizeof(buffer), "0/0");
    }
    else
    {
        snprintf(
            buffer,
            sizeof(buffer),
            "%u/%u",
            (unsigned int)(current_page + 1),
            (unsigned int)total_faults
        );
    }

    DIAG_CenterText(
        284,
        buffer,
        DIAG_TEXT,
        DIAG_BG,
        1
    );
}

/* Initialize Diagnostics */
void Diagnostics_Init(void)
{
    ILI9341_FillScreen(DIAG_BG);

    current_page = 0;
    total_faults = 0;

    redraw_required = 1;
    first_update = 1;
}

/* Next DTC page */
void Diagnostics_NextPage(void)
{
    if (current_page + 1 < total_faults)
    {
        current_page++;
        redraw_required = 1;
    }
}

/* Previous DTC page */
void Diagnostics_PrevPage(void)
{
    if (current_page > 0)
    {
        current_page--;
        redraw_required = 1;
    }
}

/* Update Diagnostics */
void Diagnostics_Update(
    const Diagnostics_Data_t *data)
{
    if (data == NULL)
        return;

    /* Check for new diagnostic data */
    if (first_update ||
        memcmp(
            &last_data,
            data,
            sizeof(Diagnostics_Data_t)
        ) != 0)
    {
        last_data = *data;

        total_faults = DIAG_CountFaults(data);

        redraw_required = 1;
        first_update = 0;
    }

    /* Protect page index */
    if (total_faults == 0)
    {
        current_page = 0;
    }
    else if (current_page >= total_faults)
    {
        current_page = total_faults - 1;
    }

    /* Only redraw when necessary */
    if (redraw_required)
    {
        DIAG_DrawSummary(data);
        DIAG_DrawFault(data);

        DIAG_DrawClearButton();

        DIAG_DrawPageButtons();

        redraw_required = 0;
    }
}

/* Get currently selected DTC */
uint8_t Diagnostics_GetSelectedDTC(
    uint8_t *ecu_id,
    uint16_t *dtc_code)
{
    if (ecu_id == NULL || dtc_code == NULL)
        return 0;

    if (total_faults == 0 ||
        current_page >= total_faults)
        return 0;

    uint8_t engine_count = 0;
    uint8_t temp_count = 0;
    uint8_t tft_count = 0;

    if (last_data.engine_valid)
    {
        engine_count = DIAG_LimitCount(
            last_data.engine_dtc_count
        );
    }

    if (last_data.temp_valid)
    {
        temp_count = DIAG_LimitCount(
            last_data.temp_dtc_count
        );
    }

    if (last_data.tft_valid)
    {
        tft_count = DIAG_LimitCount(
            last_data.tft_dtc_count
        );
    }

    /* Engine ECU (Slave 1) */
    if (current_page < engine_count)
    {
        *ecu_id = DIAG_ECU_ENGINE;

        *dtc_code =
            last_data.engine_dtc_codes[current_page];

        return 1;
    }

    /* Sensor ECU (Slave 2) */
    uint8_t index = current_page - engine_count;

    if (index < temp_count)
    {
        *ecu_id = DIAG_ECU_SENSOR;

        *dtc_code =
            last_data.temp_dtc_codes[index];

        return 1;
    }

    /* TFT / HMI ECU (Slave 3) */
    index = (uint8_t)(current_page - engine_count - temp_count);

    if (index < tft_count)
    {
        *ecu_id = DIAG_ECU_TFT;

        *dtc_code =
            last_data.tft_dtc_codes[index];

        return 1;
    }

    return 0;
}
