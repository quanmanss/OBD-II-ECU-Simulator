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

typedef struct
{
    uint8_t tec;
    uint8_t rec;
    uint8_t bus_state;
    uint8_t ack_error;
    uint8_t bit_error;
    uint8_t crc_error;
    uint8_t form_error;
    uint8_t stuff_error;
} CAN_ErrorInfo_t;

void CAN_GetErrorInfo(CAN_ErrorInfo_t *error);

CAN_Status_t CAN_Init(CAN_Mode_t mode);
CAN_Status_t CAN_Send(const CAN_Message_t *msg);
CAN_Status_t CAN_Receive(CAN_Message_t *msg);
void CAN_ConfigRxFilter(uint8_t mb,uint32_t id, uint32_t mask);
uint32_t CAN_GetErrorStatus(void);
uint8_t CAN_GetTxErrorCount(void);
uint8_t CAN_GetRxErrorCount(void);
#endif
