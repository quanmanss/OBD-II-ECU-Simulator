#include "obd.h"
#include <string.h>

volatile uint16_t engine_rpm      = 0;
volatile uint8_t  engine_throttle = 0;   /* Thêm: PID 0x11 từ biến trở Slave 1 (0..100%) */
volatile int16_t  coolant_temp    = 0;

volatile uint8_t  engine_mil      = 0;   /* Thêm: Trạng thái đèn MIL từ PID 0x01 */
volatile uint8_t  temp_mil        = 0;
volatile uint8_t  tft_mil         = 0;   /* Thêm: Trạng thái đèn MIL của Slave 3 (TFT) */

volatile uint32_t mode01_count    = 0;
volatile uint32_t mode03_count    = 0;
volatile uint32_t mode04_count    = 0;

volatile uint8_t  dtc_count       = 0;
volatile uint16_t dtc_code        = 0;
volatile uint8_t  clear_ok        = 0;
volatile uint8_t  last_nrc        = 0;   /* Thêm: Lưu mã từ chối nếu nhận 0x7F */

volatile uint8_t  engine_dtc_count = 0;
volatile uint16_t engine_dtc_code  = 0;
volatile uint16_t engine_dtc_code2 = 0;  /* Thêm: Mã DTC thứ 2 khi Slave 1 có >= 2 lỗi */

volatile uint8_t  temp_dtc_count   = 0;
volatile uint16_t temp_dtc_code    = 0;
volatile uint16_t temp_dtc_code2   = 0;  /* Thêm: Mã DTC thứ 2 khi Slave 2 có >= 2 lỗi */

volatile uint8_t  tft_dtc_count    = 0;
volatile uint16_t tft_dtc_code     = 0;
volatile uint16_t tft_dtc_code2    = 0;  /* Thêm: Mã DTC của Slave 3 (ECU TFT) */

/* Tạo request OBD-II */
void OBD_CreateRequest(CAN_Message_t *tx,
                       uint32_t id,
                       uint8_t mode,
                       uint8_t pid)
{
    if (tx == 0)
        return;

    memset(tx, 0, sizeof(*tx));

    tx->id  = id;
    tx->dlc = 8u;

    tx->data[0] = (mode == 0x01u) ? 0x02u : 0x01u;
    tx->data[1] = mode;

    if (mode == 0x01u)
        tx->data[2] = pid;
}

/* Giải mã response OBD-II */
uint8_t OBD_ProcessResponse(const CAN_Message_t *rx)
{
    if (rx == 0 || rx->dlc < 2u || rx->dlc > 8u)
        return 0;

    if (rx->id != ID_OBD_RES_ENGINE &&
        rx->id != ID_OBD_RES_TEMP &&
        rx->id != ID_OBD_RES_TFT)
        return 0;

    uint8_t length = rx->data[0];
    uint8_t mode   = rx->data[1];

    if (length == 0u || length > 7u ||
        length >= rx->dlc)
        return 0;

    switch (mode)
    {
        case 0x41u: /* Mode 01 Response */
            if (length < 2u)
                return 0;

            switch (rx->data[2])
            {
                case 0x00u: /* Supported PIDs */
                    if (length != 6u)
                        return 0;
                    break;

                case 0x01u: /* Trạng thái MIL + số lượng DTC */
                    if (length != 6u)
                        return 0;

                    if (rx->id == ID_OBD_RES_ENGINE)
                    {
                        engine_mil       = (rx->data[3] & 0x80u) ? 1u : 0u;
                        engine_dtc_count = (uint8_t)(rx->data[3] & 0x7Fu);
                    }
                    else if (rx->id == ID_OBD_RES_TEMP)
                    {
                        temp_mil       = (rx->data[3] & 0x80u) ? 1u : 0u;
                        temp_dtc_count = (uint8_t)(rx->data[3] & 0x7Fu);
                    }
                    else
                    {
                        tft_mil       = (rx->data[3] & 0x80u) ? 1u : 0u;
                        tft_dtc_count = (uint8_t)(rx->data[3] & 0x7Fu);
                    }
                    break;

                case 0x0Cu: /* Engine RPM */
                    if (length != 4u || rx->id != ID_OBD_RES_ENGINE)
                        return 0;

                    engine_rpm = (uint16_t)((((uint16_t)rx->data[3] << 8)
                                            | rx->data[4]) / 4u);
                    break;

                case 0x11u: /* Throttle Position % (biến trở Slave 1) */
                    if (length != 3u || rx->id != ID_OBD_RES_ENGINE)
                        return 0;

                    engine_throttle = (uint8_t)(((uint16_t)rx->data[3] * 100u) / 255u);
                    break;

                case 0x05u: /* Coolant Temperature (BME680 Slave 2) */
                    if (length != 3u || rx->id != ID_OBD_RES_TEMP)
                        return 0;

                    coolant_temp = (int16_t)rx->data[3] - 40;
                    break;

                default:
                    return 0;
            }

            mode01_count++;
            break;

        case 0x43u: /* Mode 03 Response: Đọc tối đa 2 DTC trong Single Frame */
        {
            if (length < 2u)
                return 0;

            uint8_t  count = rx->data[2];
            uint16_t code1 = 0u;
            uint16_t code2 = 0u;

            if (count >= 1u)
            {
                if (length < 4u)
                    return 0;
                code1 = (uint16_t)(((uint16_t)rx->data[3] << 8) | rx->data[4]);
            }

            if (count >= 2u && length >= 6u)
            {
                code2 = (uint16_t)(((uint16_t)rx->data[5] << 8) | rx->data[6]);
            }

            if (rx->id == ID_OBD_RES_ENGINE)
            {
                engine_dtc_count = count;
                engine_dtc_code  = code1;
                engine_dtc_code2 = code2;
                engine_mil       = (count > 0u) ? 1u : 0u;
            }
            else if (rx->id == ID_OBD_RES_TEMP)
            {
                temp_dtc_count = count;
                temp_dtc_code  = code1;
                temp_dtc_code2 = code2;
                temp_mil       = (count > 0u) ? 1u : 0u;
            }
            else
            {
                tft_dtc_count = count;
                tft_dtc_code  = code1;
                tft_dtc_code2 = code2;
                tft_mil       = (count > 0u) ? 1u : 0u;
            }

            mode03_count++;
            break;
        }

        case 0x44u: /* Mode 04 Response: Xóa DTC */
            if (length != 1u)
                return 0;

            clear_ok = 1u;
            if (rx->id == ID_OBD_RES_ENGINE)
            {
                engine_dtc_count = 0u;
                engine_dtc_code  = 0u;
                engine_dtc_code2 = 0u;
                engine_mil       = 0u;
            }
            else if (rx->id == ID_OBD_RES_TEMP)
            {
                temp_dtc_count = 0u;
                temp_dtc_code  = 0u;
                temp_dtc_code2 = 0u;
                temp_mil       = 0u;
            }
            else
            {
                tft_dtc_count = 0u;
                tft_dtc_code  = 0u;
                tft_dtc_code2 = 0u;
                tft_mil       = 0u;
            }

            mode04_count++;
            break;

        case 0x7Fu: /* Negative Response Code (NRC) */
            if (length >= 3u)
                last_nrc = rx->data[3];
            return 0;

        default:
            return 0;
    }

    return 1;
}

uint8_t OBD_CheckResponse(const CAN_Message_t *rx,
                          uint32_t id,
                          uint8_t mode,
                          uint8_t pid)
{
    if (rx == 0 || rx->id != id)
        return 0;

    if (rx->dlc < 2u || rx->dlc > 8u)
        return 0;

    if (rx->data[0] < 1u || rx->data[0] > (rx->dlc - 1u))
        return 0;

    if (rx->data[1] != (uint8_t)(mode + 0x40u))
        return 0;

    if (mode == 0x01u)
    {
        if (rx->data[0] < 3u)
            return 0;

        if (rx->data[2] != pid)
            return 0;

        if (pid == 0x0Cu && rx->data[0] < 4u)
            return 0;
    }

    return 1;
}
