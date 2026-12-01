#ifndef CAN_DRIVER_H_
#define CAN_DRIVER_H_

#include <stdint.h>

typedef struct
{
    uint32_t id;       /* 11-bit standard ID */
    uint8_t  dlc;      /* 0..8 */
    uint8_t  data[8];
} CAN_Message_t;

typedef enum
{
    CAN_OK,
    CAN_ERROR,
    CAN_TIMEOUT,
    CAN_NO_MESSAGE
} CAN_Status_t;

typedef enum
{
    CAN_MODE_NORMAL,
    CAN_MODE_LOOPBACK
} CAN_Mode_t;

CAN_Status_t CAN_Init(CAN_Mode_t mode);
CAN_Status_t CAN_Send(const CAN_Message_t *msg);
CAN_Status_t CAN_Receive(CAN_Message_t *msg);
void CAN_ConfigRxFilter(uint8_t mb,uint32_t id, uint32_t mask);
uint32_t CAN_GetErrorStatus(void);
uint8_t CAN_GetTxErrorCount(void);
uint8_t CAN_GetRxErrorCount(void);
#endif
