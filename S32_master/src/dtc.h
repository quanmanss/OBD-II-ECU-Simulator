#ifndef DTC_H_
#define DTC_H_

#include <stdint.h>


#define DTC_MAX                 10u

#define DTC_ENGINE_TIMEOUT      0xC100u
#define DTC_TEMP_TIMEOUT        0xC101u
#define DTC_CAN_BUS_ERROR       0xC001u
#define DTC_CAN_BUS_OFF         0xC073u

#define DTC_OVERTEMP            0x0217u
#define DTC_TEMP_LOW_INPUT      0x0117u
#define DTC_TEMP_HIGH_INPUT     0x0118u

#define DTC_ENCODER_FAULT       0x0335u
#define DTC_OVERSPEED           0x0219u

void DTC_Add(uint16_t code);
void DTC_ClearAll(void);
uint8_t DTC_GetCount(void);
uint16_t DTC_GetCode(uint8_t index);

#endif
