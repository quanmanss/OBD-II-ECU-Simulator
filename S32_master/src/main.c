#include "S32K144.h"
#include "clock_config.h"
#include "pin_mux.h"
#include "osif.h"
#include "can_driver.h"
#include "can_matrix.h"
#include "obd.h"
#include "dtc.h"

CAN_Message_t tx = {0};
CAN_Message_t rx = {0};

volatile CAN_Status_t init_status;
volatile CAN_Status_t tx_status;
volatile CAN_Status_t rx_status;

volatile uint32_t tx_count    = 0;
volatile uint32_t rx_count    = 0;
volatile uint32_t tx_fail     = 0;
volatile uint32_t obd_invalid = 0;

volatile uint32_t esr;
volatile uint8_t  tec;
volatile uint8_t  rec;

/* Điều khiển chế độ hỏi & test tay từ cửa sổ Expressions:
 * auto_poll = 1: Tự hỏi luân phiên 2 Slave (~200 ms / thông số)
 * auto_poll = 0: Chỉ gửi khi nhập tay giá trị 1..7 vào biến request */
volatile uint8_t  auto_poll        = 1;
volatile uint8_t  request          = 0;

/* Dữ liệu bổ sung & mã lỗi chủ động từ 0x081 / 0x082 */
volatile uint8_t  eng_throttle_pct = 0;  /* PID 0x11 từ Slave 1 (0..100%) */
volatile uint8_t  eng_err_code     = 0;  /* Byte 0 của 0x081 */
volatile uint16_t eng_err_dtc      = 0;  /* Byte 2..3 của 0x081 (vd 0x0219 = P0219) */
volatile uint8_t  tmp_err_code     = 0;  /* Byte 0 của 0x082 */
volatile uint16_t tmp_err_dtc      = 0;  /* Byte 2..3 của 0x082 (vd 0x0217 = P0217) */

/* Kéo sẵn Mode 03 từ cả 2 Slave ngay khi Master khởi động để không sót lỗi có sẵn */
static uint8_t need_dtc_eng = 1;
static uint8_t need_dtc_tmp = 1;

CAN_ErrorInfo_t can_error;

int main(void)
{
    uint32_t last_poll_ms  = 0u;
    uint8_t  poll_slot     = 0u;
    uint8_t  dtc_sync_cnt  = 0u;

    CLOCK_DRV_Init(&clockMan1_InitConfig0);
    PINS_DRV_Init(NUM_OF_CONFIGURED_PINS0, g_pin_mux_InitConfigArr0);

    init_status = CAN_Init(CAN_MODE_NORMAL);
    if (init_status != CAN_OK)
    {
        while (1) {}
    }

    /* Chờ 100 ms để 2 Slave khởi động xong & kích hoạt SysTick cho OSIF */
    OSIF_TimeDelay(100u);
    last_poll_ms = OSIF_GetMilliseconds();

    while (1)
    {
        /* 1. Tự động lập lịch hỏi luân phiên (ưu tiên lệnh nhập tay nếu request != 0) */
        if (auto_poll != 0u && request == 0u)
        {
            uint32_t now = OSIF_GetMilliseconds();
            if ((now - last_poll_ms) >= 70u)
            {
                last_poll_ms = now;

                if (need_dtc_eng != 0u)
                {
                    need_dtc_eng = 0u;
                    request      = 3u;   /* Tự kéo DTC từ Engine khi vừa nhận 0x081 */
                }
                else if (need_dtc_tmp != 0u)
                {
                    need_dtc_tmp = 0u;
                    request      = 4u;   /* Tự kéo DTC từ Temp khi vừa nhận 0x082 */
                }
                else
                {
                    /* Xoay vòng 3 gói x 70 ms = ~210 ms/chu kỳ khớp tài liệu */
                    static const uint8_t seq[3] = {1u, 7u, 2u};
                    request   = seq[poll_slot];
                    poll_slot = (uint8_t)((poll_slot + 1u) % 3u);

                    /* Mỗi ~1.5 giây tự đồng bộ Mode 03 từ 2 Slave (phòng lỡ gói 0x081/0x082) */
                    if (poll_slot == 0u)
                    {
                        if (++dtc_sync_cnt >= 7u)
                        {
                            dtc_sync_cnt = 0u;
                            need_dtc_eng = 1u;
                            need_dtc_tmp = 1u;
                        }
                    }
                }
            }
        }

        /* 2. Đóng gói và gửi bản tin OBD Request */
        if (request != 0u)
        {
            uint8_t valid = 1u;

            switch (request)
            {
                case 1u: /* Engine RPM (Mode 01, PID 0x0C) */
                    OBD_CreateRequest(&tx, ID_OBD_REQ_ENGINE, 0x01u, 0x0Cu);
                    break;

                case 2u: /* Temp BME680 (Mode 01, PID 0x05) */
                    OBD_CreateRequest(&tx, ID_OBD_REQ_TEMP, 0x01u, 0x05u);
                    break;

                case 3u: /* Đọc DTC Engine (Mode 03) */
                    OBD_CreateRequest(&tx, ID_OBD_REQ_ENGINE, 0x03u, 0x00u);
                    break;

                case 4u: /* Đọc DTC Temp (Mode 03) */
                    OBD_CreateRequest(&tx, ID_OBD_REQ_TEMP, 0x03u, 0x00u);
                    break;

                case 5u: /* Xóa DTC Engine (Mode 04) */
                    OBD_CreateRequest(&tx, ID_OBD_REQ_ENGINE, 0x04u, 0x00u);
                    break;

                case 6u: /* Xóa DTC Temp (Mode 04) */
                    OBD_CreateRequest(&tx, ID_OBD_REQ_TEMP, 0x04u, 0x00u);
                    break;

                case 7u: /* Engine Throttle % từ biến trở (Mode 01, PID 0x11) */
                    OBD_CreateRequest(&tx, ID_OBD_REQ_ENGINE, 0x01u, 0x11u);
                    break;

                default:
                    valid = 0u;
                    break;
            }

            if (valid != 0u)
            {
                tx_status = CAN_Send(&tx);
                if (tx_status == CAN_OK)
                    tx_count++;
                else
                    tx_fail++;
            }

            request = 0u;
        }

        /* 3. Đọc hết các Mailbox đang có tin (tối đa 4 frame / vòng lặp) */
        for (uint8_t i = 0u; i < 4u; i++)
        {
            rx_status = CAN_Receive(&rx);
            if (rx_status != CAN_OK)
                break;

            rx_count++;

            if (rx.id == ID_OBD_RES_ENGINE || rx.id == ID_OBD_RES_TEMP)
            {
                if (OBD_ProcessResponse(&rx))
                    PTD->PTOR = (1u << 15);
                else
                    obd_invalid++;
            }
            else if (rx.id == ID_ENGINE_ERROR)
            {
                /* Bản tin lỗi chủ động 0x081: data[0]=ErrCode, data[1]=Status, data[2..3]=DTC */
                if (rx.data[1] != 0u)
                {
                    eng_err_code = rx.data[0];
                    eng_err_dtc  = (uint16_t)(((uint16_t)rx.data[2] << 8) | rx.data[3]);
                    need_dtc_eng = 1u;
                }
                else
                {
                    eng_err_code = 0u;
                    eng_err_dtc  = 0u;
                }
            }
            else if (rx.id == ID_TEMP_ERROR)
            {
                /* Bản tin lỗi chủ động 0x082: data[0]=ErrCode, data[1]=Status, data[2..3]=DTC */
                if (rx.data[1] != 0u)
                {
                    tmp_err_code = rx.data[0];
                    tmp_err_dtc  = (uint16_t)(((uint16_t)rx.data[2] << 8) | rx.data[3]);
                    need_dtc_tmp = 1u;
                }
                else
                {
                    tmp_err_code = 0u;
                    tmp_err_dtc  = 0u;
                }
            }
        }

        /* 4. Giám sát lỗi CAN */
        CAN_GetErrorInfo(&can_error);
        esr = CAN_GetErrorStatus();
        tec = CAN_GetTxErrorCount();
        rec = CAN_GetRxErrorCount();
    }
}
