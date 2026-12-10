
#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <stdint.h>
#include "graphics.h"

/* Maximum stored faults per ECU */
#define DIAG_MAX_DTC 8

#define DIAG_BG      GFX_BG
#define DIAG_PANEL   GFX_PANEL
#define DIAG_TEXT    GFX_WHITE
#define DIAG_MUTED   GFX_GRAY
#define DIAG_NORMAL  GFX_GREEN
#define DIAG_WARNING GFX_YELLOW
#define DIAG_ERROR   GFX_RED
#define DIAG_ACCENT  GFX_CYAN

typedef struct
{
    /* Engine ECU */
    uint8_t engine_valid;
    uint8_t engine_dtc_count;
    uint16_t engine_dtc_codes[DIAG_MAX_DTC];

    /* Sensor ECU (Slave 2) */
    uint8_t temp_valid;
    uint8_t temp_dtc_count;
    uint16_t temp_dtc_codes[DIAG_MAX_DTC];

    /* TFT / HMI ECU (Slave 3) */
    uint8_t tft_valid;
    uint8_t tft_dtc_count;
    uint16_t tft_dtc_codes[DIAG_MAX_DTC];

} Diagnostics_Data_t;

/* Main functions */
void Diagnostics_Init(void);

void Diagnostics_Update(
    const Diagnostics_Data_t *data
);

/* Page navigation */
void Diagnostics_NextPage(void);

void Diagnostics_PrevPage(void);

/* ECU identifiers */
#define DIAG_ECU_ENGINE  1
#define DIAG_ECU_SENSOR  2
#define DIAG_ECU_TFT     3

/* Get currently selected DTC */
uint8_t Diagnostics_GetSelectedDTC(
    uint8_t *ecu_id,
    uint16_t *dtc_code
);

#endif
