#ifndef CAN_MATRIX_H_
#define CAN_MATRIX_H_

/* CAN IDs ban tin bao loi chu dong (Event-driven, uu tien cao) */
#define ID_TESTER_ERROR         0x080u  /* Master (S32K144) */
#define ID_ENGINE_ERROR         0x081u  /* Slave 1 (ECU Engine) */
#define ID_TEMP_ERROR           0x082u  /* Slave 2 (ECU Temp) */
#define ID_TFT_ERROR            0x083u  /* Slave 3 (ECU TFT / HMI) */

/* CAN IDs ban tin OBD-II chuan ISO 15765-4 */
#define ID_OBD_FUNC_REQ         0x7DFu  /* Functional Request -> All ECU */
#define ID_OBD_REQ_ENGINE       0x7E0u  /* Physical Request -> Slave 1 */
#define ID_OBD_REQ_TEMP         0x7E1u  /* Physical Request -> Slave 2 */
#define ID_OBD_REQ_TFT          0x7E2u  /* Physical Request -> Slave 3 */
#define ID_OBD_RES_ENGINE       0x7E8u  /* Response <- Slave 1 */
#define ID_OBD_RES_TEMP         0x7E9u  /* Response <- Slave 2 */
#define ID_OBD_RES_TFT          0x7EAu  /* Response <- Slave 3 */

/* Trang thai loi (Byte 1 cua 0x081 / 0x082 / 0x083) */
#define ERROR_INACTIVE          0u
#define ERROR_ACTIVE            1u

/* Ma ErrorCode (Byte 0) cho Slave 3 - ECU_TFT (0x083) */
#define TFT_ERR_DISPLAY_FAULT   0x01u   /* DTC B1000 (0x9000): Loi man hinh TFT */
#define TFT_ERR_TOUCH_FAULT     0x02u   /* DTC B1001 (0x9001): Loi / ket cam ung XPT2046 */
#define TFT_ERR_ENG_TIMEOUT     0x03u   /* DTC U0100 (0xC100): Mat ket noi ECU 1 Engine */
#define TFT_ERR_TMP_TIMEOUT     0x04u   /* DTC U0101 (0xC101): Mat ket noi ECU 2 Temp */
#define TFT_ERR_CAN_BUS_OFF     0x05u   /* DTC U0073 (0xC073): Loi CAN Bus-Off */

/* Ma DTC chuan SAE J2012 cho Slave 3 (ECU_TFT) */
#define DTC_TFT_DISPLAY_FAULT   0x9000u /* B1000: Loi man hinh TFT ILI9341 */
#define DTC_TFT_TOUCH_FAULT     0x9001u /* B1001: Loi cam ung TFT XPT2046 */
#define DTC_ENGINE_TIMEOUT      0xC100u /* U0100: Mat ket noi ECU dong co */
#define DTC_TEMP_TIMEOUT        0xC101u /* U0101: Mat ket noi ECU nhiet do */
#define DTC_CAN_BUS_OFF         0xC073u /* U0073: CAN Bus-Off */

#endif /* CAN_MATRIX_H_ */
