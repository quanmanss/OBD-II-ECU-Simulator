#ifndef DTC_DECODER_H
#define DTC_DECODER_H

#include <stdint.h>

/* DTC information structure */
typedef struct
{
    uint16_t raw_code;
    char code[6];
    const char *description;

} DTC_Info_t;

/* Convert raw HEX to OBD-II code */
void DTC_Decode(
    uint16_t raw_code,
    char *output
);

/* Get human-readable description */
const char *DTC_GetDescription(
    uint16_t raw_code
);

/* Get complete fault information */
DTC_Info_t DTC_GetInfo(
    uint16_t raw_code
);

#endif /* DTC_DECODER_H */
