#ifndef DTC_H_
#define DTC_H_

#include <stdint.h>

#define DTC_MAX 2u

void DTC_Add(uint16_t code);
void DTC_ClearAll(void);
uint8_t DTC_GetCount(void);
uint16_t DTC_GetCode(uint8_t index);

#endif
