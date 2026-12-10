#include "can_obd.h"
#include "can.h"
#include "main.h"
#include <string.h>

#define CAN_NODE_TIMEOUT_MS     2500U
#define TOUCH_STUCK_TIMEOUT_MS  5000U
#define TOUCH_FAIL_LIMIT        10U

volatile uint32_t can_rx_count = 0U;
volatile uint32_t can_tx_count = 0U;
volatile uint32_t can_tx_fail  = 0U;
volatile uint32_t can_esr      = 0U;
volatile uint8_t  can_tec      = 0U;
volatile uint8_t  can_rec      = 0U;

volatile uint8_t  tft_err_mask           = 0U;
volatile uint8_t  tft_dtc_count          = 0U;
volatile uint16_t tft_dtc_list[TFT_DTC_MAX] = {0};
volatile uint8_t  sim_fault_tft_display  = 0U;
volatile uint8_t  sim_fault_tft_touch    = 0U;

static uint8_t  s_can_ready      = 0U;
static uint8_t  s_seen_any       = 0U;
static uint8_t  s_seen_engine    = 0U;
static uint8_t  s_seen_temp      = 0U;
static uint8_t  s_has_pid_speed  = 0U;

static uint32_t s_last_any_ms    = 0U;
static uint32_t s_last_engine_ms = 0U;
static uint32_t s_last_temp_ms   = 0U;

static uint8_t  s_prev_err_mask  = 0U;
static uint8_t  s_touch_fault    = 0U;
static uint8_t  s_touch_fail_cnt = 0U;
static uint8_t  s_touch_holding  = 0U;
static uint32_t s_touch_hold_ms  = 0U;

static void DtcAppendUnique(uint16_t *list, uint8_t *count, uint8_t max_n, uint16_t code)
{
    if (code == 0U || list == NULL || count == NULL)
        return;

    uint8_t n = *count;
    if (n > max_n)
        n = max_n;

    for (uint8_t i = 0U; i < n; i++)
    {
        if (list[i] == code)
            return;
    }

    if (n < max_n)
    {
        list[n] = code;
        *count = (uint8_t)(n + 1U);
    }
}

static void TftDtcAdd(uint16_t code)
{
    uint8_t n = tft_dtc_count;
    if (code == 0U)
        return;

    for (uint8_t i = 0U; i < n && i < TFT_DTC_MAX; i++)
    {
        if (tft_dtc_list[i] == code)
            return;
    }

    if (n < TFT_DTC_MAX)
    {
        tft_dtc_list[n] = code;
        tft_dtc_count = (uint8_t)(n + 1U);
    }
}

static void TftDtcClear(void)
{
    for (uint8_t i = 0U; i < TFT_DTC_MAX; i++)
        tft_dtc_list[i] = 0U;

    tft_dtc_count         = 0U;
    tft_err_mask          = 0U;
    s_touch_fault         = 0U;
    s_touch_fail_cnt      = 0U;
    sim_fault_tft_display = 0U;
    sim_fault_tft_touch   = 0U;
}

static uint8_t CAN_SendFrame(uint32_t std_id, const uint8_t *data)
{
    CAN_TxHeaderTypeDef txHeader = {0};
    uint32_t txMailbox = 0U;
    uint8_t  buf[8];

    if (!s_can_ready || data == NULL)
        return 0U;

    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0U)
    {
        HAL_CAN_AbortTxRequest(&hcan,
                               CAN_TX_MAILBOX0 | CAN_TX_MAILBOX1 | CAN_TX_MAILBOX2);
    }

    txHeader.StdId              = std_id;
    txHeader.IDE                = CAN_ID_STD;
    txHeader.RTR                = CAN_RTR_DATA;
    txHeader.DLC                = 8U;
    txHeader.TransmitGlobalTime = DISABLE;

    memcpy(buf, data, 8U);

    if (HAL_CAN_AddTxMessage(&hcan, &txHeader, buf, &txMailbox) == HAL_OK)
    {
        can_tx_count++;
        return 1U;
    }

    can_tx_fail++;
    return 0U;
}

static uint8_t SendTftError(uint8_t err_code, uint8_t status, uint16_t dtc)
{
    uint8_t d[8] = {0};
    d[0] = err_code;
    d[1] = status;
    d[2] = (uint8_t)(dtc >> 8);
    d[3] = (uint8_t)(dtc & 0xFFU);
    return CAN_SendFrame(ID_TFT_ERROR, d); /* 0x083 */
}

static void SendTftNrc(uint8_t physical, uint8_t mode, uint8_t nrc)
{
    if (!physical)
        return;

    uint8_t d[8] = {0x03U, 0x7FU, mode, nrc, 0U, 0U, 0U, 0U};
    (void)CAN_SendFrame(ID_OBD_RES_TFT, d);
}

static void HandleTftObdRequest(uint32_t id, uint8_t dlc, const uint8_t *rx)
{
    uint8_t tx[8] = {0};
    uint8_t physical = (id == ID_OBD_REQ_TFT) ? 1U : 0U;

    if (dlc < 2U || dlc > 8U)
        return;

    uint8_t len  = rx[0];
    uint8_t mode = rx[1];

    if (len < 1U || len > 7U)
        return;

    switch (mode)
    {
        case 0x01U: /* Mode 01: Live Data / Status */
            if (dlc < 3U || len != 2U)
            {
                SendTftNrc(physical, mode, 0x13U);
                return;
            }

            tx[1] = 0x41U;
            tx[2] = rx[2];

            switch (rx[2])
            {
                case 0x00U: /* Supported PIDs: 0x01 */
                    tx[0] = 0x06U;
                    tx[3] = 0x80U;
                    break;

                case 0x01U: /* MIL + so luong DTC cua Slave 3 */
                    tx[0] = 0x06U;
                    tx[3] = (tft_dtc_count > 0U)
                            ? (uint8_t)(0x80U | (tft_dtc_count & 0x7FU))
                            : 0x00U;
                    break;

                default:
                    SendTftNrc(physical, mode, 0x31U);
                    return;
            }
            (void)CAN_SendFrame(ID_OBD_RES_TFT, tx);
            break;

        case 0x03U: /* Mode 03: Read Stored DTCs cua Slave 3 */
        {
            if (len != 1U)
            {
                SendTftNrc(physical, mode, 0x13U);
                return;
            }

            uint8_t n = tft_dtc_count;
            if (n > 2U)
                n = 2U; /* Single Frame chua toi da 2 DTC */

            tx[0] = (uint8_t)(2U + n * 2U);
            tx[1] = 0x43U;
            tx[2] = n;
            for (uint8_t i = 0U; i < n; i++)
            {
                uint16_t c = tft_dtc_list[i];
                tx[3U + i * 2U] = (uint8_t)(c >> 8);
                tx[4U + i * 2U] = (uint8_t)(c & 0xFFU);
            }
            (void)CAN_SendFrame(ID_OBD_RES_TFT, tx);
            break;
        }

        case 0x04U: /* Mode 04: Clear DTCs cua Slave 3 */
            if (len != 1U)
            {
                SendTftNrc(physical, mode, 0x13U);
                return;
            }

            TftDtcClear();
            tx[0] = 0x01U;
            tx[1] = 0x44U;
            (void)CAN_SendFrame(ID_OBD_RES_TFT, tx);
            break;

        default:
            SendTftNrc(physical, mode, 0x11U);
            break;
    }
}

static void CheckAndReportTftErrors(uint32_t now)
{
    static const uint8_t err_codes[TFT_DTC_MAX] = {
        TFT_ERR_DISPLAY_FAULT,
        TFT_ERR_TOUCH_FAULT,
        TFT_ERR_ENG_TIMEOUT,
        TFT_ERR_TMP_TIMEOUT,
        TFT_ERR_CAN_BUS_OFF
    };
    static const uint16_t dtc_codes[TFT_DTC_MAX] = {
        DTC_TFT_DISPLAY_FAULT,
        DTC_TFT_TOUCH_FAULT,
        DTC_ENGINE_TIMEOUT,
        DTC_TEMP_TIMEOUT,
        DTC_CAN_BUS_OFF
    };

    uint8_t next_mask = 0U;

    if (sim_fault_tft_display != 0U)
    {
        next_mask |= TFT_ERR_MASK_DISPLAY;
        TftDtcAdd(DTC_TFT_DISPLAY_FAULT);
    }

    if (sim_fault_tft_touch != 0U || s_touch_fault != 0U)
    {
        next_mask |= TFT_ERR_MASK_TOUCH;
        TftDtcAdd(DTC_TFT_TOUCH_FAULT);
    }

    if (s_seen_any && ((now - s_last_engine_ms) >= CAN_NODE_TIMEOUT_MS))
    {
        next_mask |= TFT_ERR_MASK_ENG_TO;
        TftDtcAdd(DTC_ENGINE_TIMEOUT);
    }

    if (s_seen_any && ((now - s_last_temp_ms) >= CAN_NODE_TIMEOUT_MS))
    {
        next_mask |= TFT_ERR_MASK_TMP_TO;
        TftDtcAdd(DTC_TEMP_TIMEOUT);
    }

    if ((can_esr & CAN_ESR_BOFF) != 0U)
    {
        next_mask |= TFT_ERR_MASK_BUS_OFF;
        TftDtcAdd(DTC_CAN_BUS_OFF);
    }

    tft_err_mask = next_mask;

    uint8_t changed = (uint8_t)(next_mask ^ s_prev_err_mask);
    if (changed == 0U)
        return;

    for (uint8_t i = 0U; i < TFT_DTC_MAX; i++)
    {
        uint8_t bit = (uint8_t)(1U << i);
        if (changed & bit)
        {
            uint8_t status = (next_mask & bit) ? ERROR_ACTIVE : ERROR_INACTIVE;
            if (SendTftError(err_codes[i], status, dtc_codes[i]))
            {
                if (status) s_prev_err_mask |= bit;
                else        s_prev_err_mask &= (uint8_t)(~bit);
            }
        }
    }
}

uint8_t CAN_OBD_Init(void)
{
    CAN_FilterTypeDef filter = {0};
    uint32_t now = HAL_GetTick();

    s_last_any_ms    = now;
    s_last_engine_ms = now;
    s_last_temp_ms   = now;
    s_prev_err_mask  = 0U;

    /* MX_CAN_Init() trong can.c da khoi tao CAN1 500 kbps.
     * O day chi cau hinh filter FIFO0 va bat CAN1. */
    filter.FilterBank           = 0U;
    filter.FilterMode           = CAN_FILTERMODE_IDMASK;
    filter.FilterScale          = CAN_FILTERSCALE_32BIT;
    filter.FilterIdHigh         = 0x0000U;
    filter.FilterIdLow          = 0x0000U;
    filter.FilterMaskIdHigh     = 0x0000U;
    filter.FilterMaskIdLow      = 0x0000U;
    filter.FilterFIFOAssignment = CAN_RX_FIFO0;
    filter.FilterActivation     = ENABLE;
    filter.SlaveStartFilterBank = 14U;

    if (HAL_CAN_ConfigFilter(&hcan, &filter) != HAL_OK)
        return 0U;

    if (HAL_CAN_Start(&hcan) != HAL_OK)
        return 0U;

    s_can_ready = 1U;
    return 1U;
}

void CAN_OBD_ReportTouchStatus(uint8_t pressed, uint8_t read_ok)
{
    uint32_t now = HAL_GetTick();

    if (pressed)
    {
        if (!s_touch_holding)
        {
            s_touch_holding = 1U;
            s_touch_hold_ms = now;
        }
        else if ((now - s_touch_hold_ms) >= TOUCH_STUCK_TIMEOUT_MS)
        {
            s_touch_fault = 1U; /* Ket chan cam ung TOUCH_IRQ qua 5 giay */
        }

        if (!read_ok)
        {
            if (++s_touch_fail_cnt >= TOUCH_FAIL_LIMIT)
            {
                s_touch_fault    = 1U;
                s_touch_fail_cnt = TOUCH_FAIL_LIMIT;
            }
        }
        else
        {
            s_touch_fail_cnt = 0U;
        }
    }
    else
    {
        s_touch_holding  = 0U;
        s_touch_fail_cnt = 0U;
        s_touch_fault    = 0U;
    }
}

static void HandleObdResponse(uint32_t id,
                              uint8_t dlc,
                              const uint8_t *d,
                              HUD_Data_t *hud,
                              Diagnostics_Data_t *diag)
{
    if (dlc < 2U || dlc > 8U)
        return;

    uint8_t len  = d[0];
    uint8_t mode = d[1];

    if (len == 0U || len > 7U || len >= dlc)
        return;

    switch (mode)
    {
        case 0x41U: /* Mode 01 Live Data Response */
            if (len < 3U)
                return;

            if (id == ID_OBD_RES_ENGINE)
            {
                if (d[2] == 0x0CU && len == 4U)
                {
                    uint16_t rpm = (uint16_t)((((uint16_t)d[3] << 8) | d[4]) / 4U);
                    hud->rpm = rpm;

                    /* Neu Master chua hoi PID 0x0D thi quy doi giong ECU_ENGINE */
                    if (!s_has_pid_speed)
                    {
                        uint32_t spd = (uint32_t)rpm / 2U;
                        hud->speed = (spd > 255UL) ? 255U : (uint16_t)spd;
                    }
                }
                else if (d[2] == 0x0DU && len == 3U)
                {
                    s_has_pid_speed = 1U;
                    hud->speed = d[3];
                }
            }
            else if (id == ID_OBD_RES_TEMP)
            {
                if (d[2] == 0x05U && len == 3U)
                {
                    int16_t temp_c = (int16_t)d[3] - 40;
                    hud->temperature_x10 = (int16_t)(temp_c * 10);
                }
            }
            break;

        case 0x43U: /* Mode 03 Read DTC Response (toi da 2 DTC trong Single Frame) */
        {
            if (len < 2U)
                return;

            uint8_t count = d[2];
            if (count > 2U)
                count = 2U;

            uint16_t c1 = 0U;
            uint16_t c2 = 0U;

            if (count >= 1U)
            {
                if (len < 4U)
                    return;
                c1 = (uint16_t)(((uint16_t)d[3] << 8) | d[4]);
            }

            if (count >= 2U)
            {
                if (len < 6U)
                    count = 1U;
                else
                    c2 = (uint16_t)(((uint16_t)d[5] << 8) | d[6]);
            }

            if (id == ID_OBD_RES_ENGINE)
            {
                memset(diag->engine_dtc_codes, 0, sizeof(diag->engine_dtc_codes));
                diag->engine_valid     = 1U;
                diag->engine_dtc_count = count;
                if (count >= 1U) diag->engine_dtc_codes[0] = c1;
                if (count >= 2U) diag->engine_dtc_codes[1] = c2;
            }
            else if (id == ID_OBD_RES_TEMP)
            {
                memset(diag->temp_dtc_codes, 0, sizeof(diag->temp_dtc_codes));
                diag->temp_valid     = 1U;
                diag->temp_dtc_count = count;
                if (count >= 1U) diag->temp_dtc_codes[0] = c1;
                if (count >= 2U) diag->temp_dtc_codes[1] = c2;
            }
            break;
        }

        case 0x44U: /* Mode 04 Clear DTC Response */
            if (len != 1U)
                return;

            if (id == ID_OBD_RES_ENGINE)
            {
                memset(diag->engine_dtc_codes, 0, sizeof(diag->engine_dtc_codes));
                diag->engine_valid     = 1U;
                diag->engine_dtc_count = 0U;
            }
            else if (id == ID_OBD_RES_TEMP)
            {
                memset(diag->temp_dtc_codes, 0, sizeof(diag->temp_dtc_codes));
                diag->temp_valid     = 1U;
                diag->temp_dtc_count = 0U;
            }
            break;

        default:
            break;
    }
}

void CAN_OBD_Process(HUD_Data_t *hud, Diagnostics_Data_t *diag)
{
    CAN_RxHeaderTypeDef rxHeader;
    uint8_t rxData[8];
    uint32_t now = HAL_GetTick();

    if (!s_can_ready || hud == NULL || diag == NULL)
        return;

    /* Doc toi da 8 khung CAN moi vong de khong tran FIFO0 (3 slot) */
    for (uint8_t i = 0U; i < 8U; i++)
    {
        if (HAL_CAN_GetRxFifoFillLevel(&hcan, CAN_RX_FIFO0) == 0U)
            break;

        if (HAL_CAN_GetRxMessage(&hcan, CAN_RX_FIFO0, &rxHeader, rxData) != HAL_OK)
            break;

        if (rxHeader.IDE != CAN_ID_STD || rxHeader.RTR != CAN_RTR_DATA)
            continue;

        can_rx_count++;
        s_seen_any    = 1U;
        s_last_any_ms = now;

        switch (rxHeader.StdId)
        {
            case ID_OBD_FUNC_REQ:
            case ID_OBD_REQ_TFT:
                HandleTftObdRequest(rxHeader.StdId, (uint8_t)rxHeader.DLC, rxData);
                break;

            case ID_OBD_RES_ENGINE:
                s_seen_engine    = 1U;
                s_last_engine_ms = now;
                HandleObdResponse(rxHeader.StdId, (uint8_t)rxHeader.DLC, rxData, hud, diag);
                break;

            case ID_OBD_RES_TEMP:
                s_seen_temp    = 1U;
                s_last_temp_ms = now;
                HandleObdResponse(rxHeader.StdId, (uint8_t)rxHeader.DLC, rxData, hud, diag);
                break;

            case ID_ENGINE_ERROR:
                s_seen_engine    = 1U;
                s_last_engine_ms = now;
                if (rxHeader.DLC >= 4U && rxData[1] != 0U)
                {
                    uint16_t code = (uint16_t)(((uint16_t)rxData[2] << 8) | rxData[3]);
                    diag->engine_valid = 1U;
                    DtcAppendUnique(diag->engine_dtc_codes, &diag->engine_dtc_count, DIAG_MAX_DTC, code);
                }
                break;

            case ID_TEMP_ERROR:
                s_seen_temp    = 1U;
                s_last_temp_ms = now;
                if (rxHeader.DLC >= 4U && rxData[1] != 0U)
                {
                    uint16_t code = (uint16_t)(((uint16_t)rxData[2] << 8) | rxData[3]);
                    diag->temp_valid = 1U;
                    DtcAppendUnique(diag->temp_dtc_codes, &diag->temp_dtc_count, DIAG_MAX_DTC, code);
                }
                break;

            default:
                break;
        }
    }

    /* Cap nhat trang thai online cua CAN / ECU1 / ECU2 / ECU3 */
    hud->can_online    = (s_seen_any    && ((now - s_last_any_ms)    < CAN_NODE_TIMEOUT_MS)) ? 1U : 0U;
    hud->engine_online = (s_seen_engine && ((now - s_last_engine_ms) < CAN_NODE_TIMEOUT_MS)) ? 1U : 0U;
    hud->sensor_online = (s_seen_temp   && ((now - s_last_temp_ms)   < CAN_NODE_TIMEOUT_MS)) ? 1U : 0U;

    /* Giam sat thanh ghi loi bxCAN */
    can_esr = hcan.Instance->ESR;
    can_tec = (uint8_t)((can_esr >> 16) & 0xFFU);
    can_rec = (uint8_t)((can_esr >> 24) & 0xFFU);

    /* Tu phat ban tin bao loi chu dong 0x083 khi loi Slave 3 thay doi */
    CheckAndReportTftErrors(now);

    /* ECU3 (Slave 3 - HMI TFT) sang XANH khi khong bi loi noi bo/Bus-Off */
    hud->tft_online = (s_can_ready &&
                       ((tft_err_mask & (TFT_ERR_MASK_DISPLAY |
                                         TFT_ERR_MASK_TOUCH |
                                         TFT_ERR_MASK_BUS_OFF)) == 0U)) ? 1U : 0U;

    /* Dong bo danh sach DTC cua Slave 3 (ECU 3) len man hinh Diagnostics */
    diag->tft_valid     = 1U;
    diag->tft_dtc_count = (tft_dtc_count > DIAG_MAX_DTC) ? DIAG_MAX_DTC : tft_dtc_count;
    memset(diag->tft_dtc_codes, 0, sizeof(diag->tft_dtc_codes));
    for (uint8_t i = 0U; i < diag->tft_dtc_count; i++)
    {
        diag->tft_dtc_codes[i] = tft_dtc_list[i];
    }
}

uint8_t CAN_OBD_SendClearDTC(uint8_t ecu_id)
{
    uint8_t req[8] = {0x01U, 0x04U, 0U, 0U, 0U, 0U, 0U, 0U};

    if (ecu_id == DIAG_ECU_ENGINE)
        return CAN_SendFrame(ID_OBD_REQ_ENGINE, req);

    if (ecu_id == DIAG_ECU_SENSOR)
        return CAN_SendFrame(ID_OBD_REQ_TEMP, req);

    if (ecu_id == DIAG_ECU_TFT)
    {
        TftDtcClear();
        return 1U;
    }

    return 0U;
}
