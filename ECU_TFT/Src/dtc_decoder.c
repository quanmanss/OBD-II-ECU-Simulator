
#include "dtc_decoder.h"

/* ==============================
 * Decode 16-bit OBD-II DTC
 * ============================== */
void DTC_Decode(uint16_t raw_code, char *output)
{
    const char type[] = {'P', 'C', 'B', 'U'};
    const char hex[] = "0123456789ABCDEF";

    output[0] = type[(raw_code >> 14) & 0x03];
    output[1] = '0' + ((raw_code >> 12) & 0x03);
    output[2] = hex[(raw_code >> 8) & 0x0F];
    output[3] = hex[(raw_code >> 4) & 0x0F];
    output[4] = hex[raw_code & 0x0F];
    output[5] = '\0';
}

/* ==============================
 * Human-readable descriptions
 * ============================== */
const char *DTC_GetDescription(uint16_t raw_code)
{
    switch (raw_code)
    {
        case 0x9000:
            return "Loi man hinh TFT ILI9341";

        case 0x9001:
            return "Loi cam ung TFT XPT2046";

        case 0xC100:
            return "Mat ket noi ECU dong co";

        case 0xC101:
            return "Mat ket noi ECU nhiet do";

        case 0xC001:
            return "Loi mang CAN";

        case 0xC073:
            return "CAN Bus Off";

        case 0x0115:
            return "Loi cam bien nhiet do BME680";

        case 0x0122:
            return "Loi bien tro ga dien ap thap";

        case 0x0300:
            return "Ket truc dong co / mat xung";

        case 0x0217:
            return "Dong co qua nhiet";

        case 0x0117:
            return "Tin hieu cam bien nhiet thap";

        case 0x0118:
            return "Tin hieu cam bien nhiet cao";

        case 0x0335:
            return "Loi encoder dong co";

        case 0x0219:
            return "Dong co qua toc do";

        default:
            return "Ma loi chua xac dinh";
    }
}

/* ==============================
 * Get complete DTC information
 * ============================== */
DTC_Info_t DTC_GetInfo(uint16_t raw_code)
{
    DTC_Info_t info;

    info.raw_code = raw_code;

    DTC_Decode(raw_code, info.code);

    info.description =
        DTC_GetDescription(raw_code);

    return info;
}
