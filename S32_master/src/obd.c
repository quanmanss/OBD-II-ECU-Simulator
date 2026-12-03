#include "obd.h"
#include <string.h>

volatile uint16_t engine_rpm = 0;
volatile int16_t coolant_temp = 0;

volatile uint32_t mode01_count = 0;

volatile uint8_t dtc_count = 0;
volatile uint16_t dtc_code = 0;
volatile uint8_t clear_ok = 0;

volatile uint32_t mode03_count = 0;
volatile uint32_t mode04_count = 0;

volatile uint8_t engine_dtc_count = 0;
volatile uint16_t engine_dtc_code = 0;

volatile uint8_t temp_dtc_count = 0;
volatile uint16_t temp_dtc_code = 0;

/* Tao request OBD-II */
void OBD_CreateRequest(CAN_Message_t *tx,
                       uint32_t id,
                       uint8_t mode,
                       uint8_t pid)
{
    memset(tx, 0, sizeof(*tx));

    tx->id = id;
    tx->dlc = 8u;

    tx->data[0] = (mode == 0x01u) ? 0x02u : 0x01u; // Mode 01
    tx->data[1] = mode; // Mode 03 hoac 04

    if (mode == 0x01u)
        tx->data[2] = pid;
}

/* Giai ma response OBD-II */
uint8_t OBD_ProcessResponse(const CAN_Message_t *rx)
{
    if (rx == 0 || rx->dlc < 2u || rx->dlc > 8u)
        return 0;

    if (rx->id != ID_OBD_RES_ENGINE &&
        rx->id != ID_OBD_RES_TEMP)
        return 0;

    uint8_t length = rx->data[0];
    uint8_t mode = rx->data[1];

    if (length == 0u || length > 7u ||
        length >= rx->dlc)
        return 0;

    switch (mode)
    {
        case 0x41: /* Mode 01 */
            if (length < 2u)
                return 0;

            switch (rx->data[2])
            {
                case 0x0C: /* RPM */
                    if (length != 4u ||
                        rx->id != ID_OBD_RES_ENGINE)
                        return 0;

                    engine_rpm =
                        ((uint16_t)rx->data[3] * 256u
                        + rx->data[4]) / 4u;
                    break;

                case 0x05: /* Temperature */
                    if (length != 3u ||
                        rx->id != ID_OBD_RES_TEMP)
                        return 0;

                    coolant_temp =
                        (int16_t)rx->data[3] - 40;
                    break;

                default:
                    return 0;
            }

            mode01_count++;
            break;

            case 0x43: //mode 03
            {
                if (length < 2u)
                    return 0;

                uint8_t count = rx->data[2];
                uint16_t code = 0;

                if (count > 0u)
                {
                    if (length < 4u)
                        return 0;

                    code = ((uint16_t)rx->data[3] << 8)
                            | rx->data[4];
                }

                if (rx->id == ID_OBD_RES_ENGINE)
                {
                    engine_dtc_count = count;
                    engine_dtc_code = code;
                }
                else
                {
                    temp_dtc_count = count;
                    temp_dtc_code = code;
                }

                mode03_count++;
                break;
            }

        case 0x44: /* Mode 04 */
            if (length != 1u)
                return 0;

            clear_ok = 1;
            mode04_count++;
            break;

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

    if (rx->dlc < 2 || rx->dlc > 8)
        return 0;

    if (rx->data[0] < 1 ||
        rx->data[0] > rx->dlc - 1)
        return 0;

    if (rx->data[1] != (mode + 0x40))
        return 0;

    if (mode == 0x01)
    {
        if (rx->data[0] < 3)
            return 0;

        if (rx->data[2] != pid)
            return 0;

        if (pid == 0x0C && rx->data[0] < 4)
            return 0;
    }

    return 1;
}
