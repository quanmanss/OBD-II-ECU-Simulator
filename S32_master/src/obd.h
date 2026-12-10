#ifndef OBD_H_
#define OBD_H_

#include <stdint.h>
#include "can_driver.h"
#include "can_matrix.h"

/* Dữ liệu Live Data (Mode 01) */
extern volatile uint16_t engine_rpm;
extern volatile uint8_t  engine_throttle;
extern volatile int16_t  coolant_temp;

extern volatile uint8_t  engine_mil;
extern volatile uint8_t  temp_mil;
extern volatile uint8_t  tft_mil;

/* Bộ đếm & trạng thái phản hồi */
extern volatile uint32_t mode01_count;
extern volatile uint32_t mode03_count;
extern volatile uint32_t mode04_count;

extern volatile uint8_t  dtc_count;
extern volatile uint16_t dtc_code;
extern volatile uint8_t  clear_ok;
extern volatile uint8_t  last_nrc;

/* Mã lỗi DTC tách riêng cho 2 Slave (Mode 03) */
extern volatile uint8_t  engine_dtc_count;
extern volatile uint16_t engine_dtc_code;
extern volatile uint16_t engine_dtc_code2;

extern volatile uint8_t  temp_dtc_count;
extern volatile uint16_t temp_dtc_code;
extern volatile uint16_t temp_dtc_code2;

extern volatile uint8_t  tft_dtc_count;
extern volatile uint16_t tft_dtc_code;
extern volatile uint16_t tft_dtc_code2;

void    OBD_CreateRequest(CAN_Message_t *tx,
                          uint32_t id,
                          uint8_t mode,
                          uint8_t pid);

uint8_t OBD_ProcessResponse(const CAN_Message_t *rx);

uint8_t OBD_CheckResponse(const CAN_Message_t *rx,
                          uint32_t id,
                          uint8_t mode,
                          uint8_t pid);

#endif /* OBD_H_ */
