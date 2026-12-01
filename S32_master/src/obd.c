#include "obd.h"
#include "dtc.h"
#include <string.h>

volatile uint16_t engine_rpm = 3000u;
volatile int16_t coolant_temp = 90;

volatile uint32_t mode01_count = 0;
volatile uint32_t mode03_count = 0;
volatile uint32_t mode04_count = 0;

uint8_t OBD_ProcessRequest(const CAN_Message_t *rx,
                           CAN_Message_t *tx)
{
    if (rx == 0 || tx == 0)
        return 0;

    if (rx->id != OBD_REQUEST_ID || rx->dlc < 2u)
        return 0;

    uint8_t length = rx->data[0];
    uint8_t mode = rx->data[1];

    if (length == 0u || length > 7u ||
        length >= rx->dlc)
        return 0;

    memset(tx, 0, sizeof(*tx));

    tx->id = OBD_RESPONSE_ID;
    tx->dlc = 8u;

    switch (mode)
    {
        /* MODE 01 */
        case 0x01:
        {
            if (length != 2u)
                return 0;

            uint8_t pid = rx->data[2];

            tx->data[1] = 0x41;
            tx->data[2] = pid;

            switch (pid)
            {
                /* Supported PIDs */
                case 0x00:
                    tx->data[0] = 0x06;
                    tx->data[3] = 0x08;
                    tx->data[4] = 0x10;
                    tx->data[5] = 0x00;
                    tx->data[6] = 0x00;
                    break;

                /* Coolant Temperature */
                case 0x05:
                {
                    int16_t temp = coolant_temp;

                    if (temp < -40 || temp > 215)
                        return 0;

                    tx->data[0] = 0x03;
                    tx->data[3] = (uint8_t)(temp + 40);
                    break;
                }

                /* Engine RPM */
                case 0x0C:
                {
                    uint16_t rpm = engine_rpm;

                    if (rpm > 16383u)
                        return 0;

                    uint16_t raw = rpm * 4u;

                    tx->data[0] = 0x04;
                    tx->data[3] = (uint8_t)(raw >> 8);
                    tx->data[4] = (uint8_t)raw;
                    break;
                }

                default:
                    return 0;
            }

            mode01_count++;
            return 1;
        }

        /* MODE 03: Read DTC */
        case 0x03:
        {
            if (length != 1u)
                return 0;

            uint8_t count = DTC_GetCount();

            tx->data[0] = 2u + count * 2u;
            tx->data[1] = 0x43;
            tx->data[2] = count;

            for (uint8_t i = 0; i < count; i++)
            {
                uint16_t code = DTC_GetCode(i);

                tx->data[3 + i * 2] =
                    (uint8_t)(code >> 8);

                tx->data[4 + i * 2] =
                    (uint8_t)code;
            }

            mode03_count++;
            return 1;
        }

        /* MODE 04: Clear DTC */
        case 0x04:
        {
            if (length != 1u)
                return 0;

            DTC_ClearAll();

            tx->data[0] = 0x01;
            tx->data[1] = 0x44;

            mode04_count++;
            return 1;
        }

        default:
            return 0;
    }
}
