#ifndef INC_CAN_DRIVER_H_
#define INC_CAN_DRIVER_H_

#include <stdint.h>

typedef enum {
    CAN_OK = 0,
    CAN_ERROR,
    CAN_NO_MESSAGE,
    CAN_TIMEOUT
} CAN_Status_t;

typedef enum {
    CAN_DRV_MODE_NORMAL = 0,
    CAN_DRV_MODE_LOOPBACK
} CAN_Mode_t;

typedef struct {
    uint32_t id;
    uint8_t  dlc;
    uint8_t  data[8];
} CAN_Message_t;

CAN_Status_t CAN_Init(CAN_Mode_t mode);
CAN_Status_t CAN_Send(const CAN_Message_t *msg);
CAN_Status_t CAN_Receive(CAN_Message_t *msg);
void         CAN_ConfigRxFilter(uint8_t mb, uint32_t id, uint32_t mask);

uint32_t CAN_GetErrorStatus(void);
uint8_t  CAN_GetTxErrorCount(void);
uint8_t  CAN_GetRxErrorCount(void);

#endif /* INC_CAN_DRIVER_H_ */
