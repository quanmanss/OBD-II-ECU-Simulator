#include "engine_com.h"
#include "can_driver.h"
#include "can_matrix.h"
#include "engine_sim.h"
#include "main.h"
#include <string.h>

/* ---- Biến debug (Live Expressions) ---- */
volatile uint32_t com_rx_count  = 0;
volatile uint32_t com_tx_count  = 0;
volatile uint32_t com_tx_fail   = 0;
volatile uint32_t com_rx_bad    = 0;
volatile uint8_t  com_last_mode = 0;
volatile uint8_t  com_last_pid  = 0;

static uint8_t prev_err_mask = 0u;

static uint8_t SendFrame(uint32_t id, const uint8_t *d)
{
    CAN_Message_t m;
    memset(&m, 0, sizeof(m));
    m.id  = id;
    m.dlc = CANMX_DLC;
    memcpy(m.data, d, 8u);

    if (CAN_Send(&m) == CAN_OK)
    {
        com_tx_count++;
        return 1u;
    }

    com_tx_fail++;
    return 0u;
}

static void Reply(const uint8_t *d)
{
    (void)SendFrame(CANID_OBD_RES_ENGINE, d); /* 0x7E8 */
}

/* Phát bản tin báo lỗi chủ động 0x081 ENGINE_ERROR theo bảng Docs:
 * Byte 0: ErrorCode (0x01..0x04), Byte 1: Status (1=Lỗi, 0=Đã xóa), Byte 2..3: Mã DTC */
static uint8_t SendEngineError(uint8_t err_code, uint8_t status, uint16_t dtc)
{
    uint8_t d[8] = {0};
    d[0] = err_code;
    d[1] = status;
    d[2] = (uint8_t)(dtc >> 8);
    d[3] = (uint8_t)(dtc & 0xFFu);
    return SendFrame(CANID_ENGINE_ERROR, d);   /* 0x081 */
}

static void CheckAndReportErrors(void)
{
    static const uint8_t  err_codes[4] = {
        ENG_ERR_POT_OPEN, ENG_ERR_ENC_LOST, ENG_ERR_MOTOR_STALL, ENG_ERR_OVERSPEED
    };
    static const uint16_t dtc_codes[4] = {
        DTC_POT_OPEN, DTC_ENC_LOST, DTC_MOTOR_STALL, DTC_OVERSPEED
    };

    uint8_t cur_mask = Engine_GetErrorMask();
    uint8_t changed  = (uint8_t)(cur_mask ^ prev_err_mask);

    if (changed == 0u) return;

    for (uint8_t i = 0u; i < 4u; i++)
    {
        uint8_t bit = (uint8_t)(1u << i);
        if (changed & bit)
        {
            uint8_t status = (cur_mask & bit) ? 1u : 0u;
            if (SendEngineError(err_codes[i], status, dtc_codes[i]))
            {
                if (status) prev_err_mask |= bit;
                else        prev_err_mask &= (uint8_t)(~bit);
            }
        }
    }
}

/* Hỏi riêng (0x7E0) -> trả lời từ chối 7F; hỏi chung (0x7DF) -> im lặng */
static void Nrc(uint8_t physical, uint8_t mode, uint8_t nrc)
{
    uint8_t d[8] = {0x03u, 0x7Fu, 0u, 0u, 0u, 0u, 0u, 0u};
    if (physical == 0u) return;
    d[2] = mode;
    d[3] = nrc;
    Reply(d);
}

static void HandleObd(const CAN_Message_t *rx)
{
    uint8_t d[8] = {0};
    uint8_t physical = (uint8_t)(rx->id == CANID_OBD_REQ_ENGINE ? 1u : 0u);
    uint8_t len  = rx->data[0];
    uint8_t mode = rx->data[1];
    uint8_t pid  = rx->data[2];
    uint8_t i, n;

    if (rx->dlc < 2u || len < 1u || len > 7u) { com_rx_bad++; return; }

    com_rx_count++;
    com_last_mode = mode;
    com_last_pid  = (len >= 2u) ? pid : 0u;

    switch (mode)
    {
        case 0x01u:                                  /* Mode 01: Live Data */
        {
            uint16_t raw;
            if (rx->dlc < 3u || len != 2u) { Nrc(physical, mode, 0x13u); return; }

            d[1] = 0x41u;
            d[2] = pid;

            switch (pid)
            {
                case 0x00u:                          /* PID hỗ trợ: 01, 0C, 0D, 11 */
                    d[0] = 0x06u;
                    d[3] = 0x80u;                    /* 0x01 */
                    d[4] = 0x18u;                    /* 0x0C, 0x0D */
                    d[5] = 0x80u;                    /* 0x11 */
                    d[6] = 0x00u;
                    break;

                case 0x01u:                          /* MIL + số lượng DTC */
                    n = Engine_DtcCount();
                    d[0] = 0x06u;
                    d[3] = (n > 0u) ? (uint8_t)(0x80u | (n & 0x7Fu)) : 0x00u;
                    break;

                case 0x0Cu:                          /* Engine RPM: (256*A + B) / 4 */
                    raw  = (uint16_t)(Engine_GetRpm() * 4u);
                    d[0] = 0x04u;
                    d[3] = (uint8_t)(raw >> 8);
                    d[4] = (uint8_t)(raw & 0xFFu);
                    break;

                case 0x0Du:                          /* Vehicle Speed (km/h) */
                    d[0] = 0x03u;
                    d[3] = Engine_GetSpeed();
                    break;

                case 0x11u:                          /* Throttle Position (% biến trở) */
                    d[0] = 0x03u;
                    d[3] = (uint8_t)(((uint16_t)Engine_GetThrottle() * 255u) / 100u);
                    break;

                default:
                    Nrc(physical, mode, 0x31u);      /* Request out of range */
                    return;
            }
            Reply(d);
            break;
        }

        case 0x03u:                                  /* Mode 03: Show Stored DTCs */
            if (len != 1u) { Nrc(physical, mode, 0x13u); return; }
            n = Engine_DtcCount();
            if (n > 2u) n = 2u;                      /* Single Frame chứa tối đa 2 DTC */
            d[0] = (uint8_t)(2u + n * 2u);
            d[1] = 0x43u;
            d[2] = n;
            for (i = 0u; i < n; i++)
            {
                uint16_t c = Engine_DtcGet(i);
                d[3u + i * 2u] = (uint8_t)(c >> 8);
                d[4u + i * 2u] = (uint8_t)(c & 0xFFu);
            }
            Reply(d);
            break;

        case 0x04u:                                  /* Mode 04: Clear DTCs */
            if (len != 1u) { Nrc(physical, mode, 0x13u); return; }
            Engine_DtcClear();
            d[0] = 0x01u;
            d[1] = 0x44u;
            Reply(d);
            break;

        default:
            Nrc(physical, mode, 0x11u);              /* Service not supported */
            break;
    }
}

#if ENGINE_SELFTEST
static uint32_t t_next_fake;
static uint8_t  fake_idx;

static void FakeTester(uint32_t now)
{
    static const uint8_t pids[4] = {0x00u, 0x01u, 0x0Cu, 0x11u};
    CAN_Message_t m;

    if ((now - t_next_fake) < 1000u) return;
    t_next_fake = now;

    memset(&m, 0, sizeof(m));
    m.id      = CANID_OBD_FUNC_REQ;
    m.dlc     = 8u;
    m.data[0] = 0x02u;
    m.data[1] = 0x01u;
    m.data[2] = pids[fake_idx];

    fake_idx = (uint8_t)((fake_idx + 1u) % 4u);
    (void)CAN_Send(&m);
}
#endif

void EngineCom_Init(void)
{
    Engine_Init();
    prev_err_mask = 0u;

    /* Bộ lọc phần cứng chỉ nhận 2 ID request OBD */
    CAN_ConfigRxFilter(0u, CANID_OBD_FUNC_REQ,   0x7FFu);   /* 0x7DF */
    CAN_ConfigRxFilter(1u, CANID_OBD_REQ_ENGINE, 0x7FFu);   /* 0x7E0 */

#if ENGINE_SELFTEST
    t_next_fake = HAL_GetTick();
#endif
}

void EngineCom_MainFunction(void)
{
    CAN_Message_t rx;
    uint8_t n;

#if ENGINE_SELFTEST
    FakeTester(HAL_GetTick());
#endif

    /* Nhận gói OBD từ FIFO0 (tối đa 8 frame / vòng) */
    for (n = 0u; n < 8u; n++)
    {
        if (CAN_Receive(&rx) != CAN_OK) break;
        if (rx.id == CANID_OBD_FUNC_REQ || rx.id == CANID_OBD_REQ_ENGINE)
            HandleObd(&rx);
        else
            com_rx_bad++;
    }

    /* Chạy tác vụ ADC -> PWM L9110S -> Encoder 20 xung */
    Engine_Step();

    /* Tự phát bản tin 0x081 nếu trạng thái lỗi vừa thay đổi */
    CheckAndReportErrors();
}
