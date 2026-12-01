#include "dtc.h"

static uint16_t dtc_list[DTC_MAX] = {0};
static uint8_t dtc_count = 0;

void DTC_Add(uint16_t code)
{
    if (code == 0u)
        return;

    /* Khong luu trung ma loi */
    for (uint8_t i = 0; i < dtc_count; i++)
    {
        if (dtc_list[i] == code)
            return;
    }

    if (dtc_count < DTC_MAX)
    {
        dtc_list[dtc_count] = code;
        dtc_count++;
    }
}

void DTC_ClearAll(void)
{
    for (uint8_t i = 0; i < DTC_MAX; i++)
        dtc_list[i] = 0;

    dtc_count = 0;
}

uint8_t DTC_GetCount(void)
{
    return dtc_count;
}

uint16_t DTC_GetCode(uint8_t index)
{
    if (index >= dtc_count)
        return 0;

    return dtc_list[index];
}
