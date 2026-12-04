#include "can_driver.h"
#include "main.h"
#include <string.h>

extern CAN_HandleTypeDef hcan;

CAN_Status_t CAN_Init(CAN_Mode_t mode)
{
    if (mode == CAN_DRV_MODE_LOOPBACK)
    {
        hcan.Init.Mode = CAN_MODE_LOOPBACK;
        if (HAL_CAN_Init(&hcan) != HAL_OK)
            return CAN_ERROR;
    }

    if (HAL_CAN_Start(&hcan) != HAL_OK)
        return CAN_ERROR;

    return CAN_OK;
}

CAN_Status_t CAN_Send(const CAN_Message_t *msg)
{
    CAN_TxHeaderTypeDef hdr;
    uint8_t  buf[8];
    uint32_t mailbox;

    if (msg == 0 || msg->dlc > 8u || msg->id > 0x7FFu)
        return CAN_ERROR;

    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0u)
    {
        /* Hủy gói kẹt nếu bus chưa có ACK để không treo vĩnh viễn */
        HAL_CAN_AbortTxRequest(&hcan, CAN_TX_MAILBOX0 | CAN_TX_MAILBOX1 | CAN_TX_MAILBOX2);
        return CAN_TIMEOUT;
    }

    hdr.StdId              = msg->id;
    hdr.ExtId              = 0u;
    hdr.IDE                = CAN_ID_STD;
    hdr.RTR                = CAN_RTR_DATA;
    hdr.DLC                = msg->dlc;
    hdr.TransmitGlobalTime = DISABLE;

    memcpy(buf, msg->data, 8u);

    if (HAL_CAN_AddTxMessage(&hcan, &hdr, buf, &mailbox) != HAL_OK)
        return CAN_ERROR;

    return CAN_OK;
}

CAN_Status_t CAN_Receive(CAN_Message_t *msg)
{
    CAN_RxHeaderTypeDef hdr;
    uint8_t buf[8];

    if (msg == 0)
        return CAN_ERROR;

    if (HAL_CAN_GetRxFifoFillLevel(&hcan, CAN_RX_FIFO0) == 0u)
        return CAN_NO_MESSAGE;

    if (HAL_CAN_GetRxMessage(&hcan, CAN_RX_FIFO0, &hdr, buf) != HAL_OK)
        return CAN_ERROR;

    if (hdr.IDE != CAN_ID_STD || hdr.RTR != CAN_RTR_DATA)
        return CAN_ERROR;

    msg->id  = hdr.StdId;
    msg->dlc = (uint8_t)((hdr.DLC > 8u) ? 8u : hdr.DLC);

    memset(msg->data, 0, 8u);
    memcpy(msg->data, buf, msg->dlc);

    return CAN_OK;
}

void CAN_ConfigRxFilter(uint8_t mb, uint32_t id, uint32_t mask)
{
    CAN_FilterTypeDef f = {0};

    f.FilterBank           = mb;
    f.FilterMode           = CAN_FILTERMODE_IDMASK;
    f.FilterScale          = CAN_FILTERSCALE_32BIT;
    f.FilterIdHigh         = (uint32_t)((id   << 5) & 0xFFFFu);
    f.FilterIdLow          = 0x0000u;
    f.FilterMaskIdHigh     = (uint32_t)((mask << 5) & 0xFFFFu);
    f.FilterMaskIdLow      = 0x0006u;
    f.FilterFIFOAssignment = CAN_RX_FIFO0;
    f.FilterActivation     = ENABLE;
    f.SlaveStartFilterBank = 14;

    if (HAL_CAN_ConfigFilter(&hcan, &f) != HAL_OK)
    {
        Error_Handler();
    }
}

uint32_t CAN_GetErrorStatus(void)
{
    return hcan.Instance->ESR;
}

uint8_t CAN_GetTxErrorCount(void)
{
    return (uint8_t)((hcan.Instance->ESR >> 16) & 0xFFu);
}

uint8_t CAN_GetRxErrorCount(void)
{
    return (uint8_t)((hcan.Instance->ESR >> 24) & 0xFFu);
}
