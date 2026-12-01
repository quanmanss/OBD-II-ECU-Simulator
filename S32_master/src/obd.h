#ifndef OBD_H_
#define OBD_H_

#include "can_driver.h"

#define OBD_REQUEST_ID   0x7DFu
#define OBD_RESPONSE_ID  0x7E8u

uint8_t OBD_ProcessRequest(const CAN_Message_t *rx,
                           CAN_Message_t *tx);

#endif
