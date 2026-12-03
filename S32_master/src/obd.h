#ifndef OBD_H_
#define OBD_H_

#include "can_driver.h"
#include "can_matrix.h"

/* Mode 01 */
extern volatile uint16_t engine_rpm;
extern volatile int16_t coolant_temp;
extern volatile uint32_t mode01_count;

/* Mode 03 */
extern volatile uint8_t engine_dtc_count;
extern volatile uint16_t engine_dtc_code;

extern volatile uint8_t temp_dtc_count;
extern volatile uint16_t temp_dtc_code;

extern volatile uint32_t mode03_count;

/* Mode 04 */
extern volatile uint8_t clear_ok;
extern volatile uint32_t mode04_count;

/* OBD API */
void OBD_CreateRequest(CAN_Message_t *tx,
                       uint32_t id,
                       uint8_t mode,
                       uint8_t pid);

uint8_t OBD_ProcessResponse(const CAN_Message_t *rx);

uint8_t OBD_CheckResponse(const CAN_Message_t *rx,
                          uint32_t id,
                          uint8_t mode,
                          uint8_t pid);

#endif
