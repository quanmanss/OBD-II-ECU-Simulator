#ifndef CAN_MATRIX_H_
#define CAN_MATRIX_H_

/* CAN IDs ban tin bao loi chu dong (Event-driven) */
#define ID_TESTER_ERROR         0x080u  /* Master (S32K144) */
#define ID_ENGINE_ERROR         0x081u  /* Slave 1 (ECU Engine) */
#define ID_TEMP_ERROR           0x082u  /* Slave 2 (ECU Temp) */
#define ID_TFT_ERROR            0x083u  /* Slave 3 (ECU TFT / HMI) */

/* CAN IDs ban tin OBD-II chuan ISO 15765-4 */
#define ID_OBD_FUNC_REQ         0x7DFu
#define ID_OBD_REQ_ENGINE       0x7E0u
#define ID_OBD_REQ_TEMP         0x7E1u
#define ID_OBD_REQ_TFT          0x7E2u
#define ID_OBD_RES_ENGINE       0x7E8u
#define ID_OBD_RES_TEMP         0x7E9u
#define ID_OBD_RES_TFT          0x7EAu

/* Trang thai loi (Byte 1 cua 0x081 / 0x082 / 0x083) */
#define ERROR_INACTIVE          0u
#define ERROR_ACTIVE            1u

/* Ma ErrorCode (Byte 0) cua Slave 3 (0x083) */
#define TFT_ERR_DISPLAY_FAULT   0x01u   /* B1000 (0x9000) */
#define TFT_ERR_TOUCH_FAULT     0x02u   /* B1001 (0x9001) */
#define TFT_ERR_ENG_TIMEOUT     0x03u   /* U0100 (0xC100) */
#define TFT_ERR_TMP_TIMEOUT     0x04u   /* U0101 (0xC101) */
#define TFT_ERR_CAN_BUS_OFF     0x05u   /* U0073 (0xC073) */

/* Ma DTC chuan */
#define DTC_SENSOR_FAULT        0x0115u
#define DTC_OVERHEAT            0x0217u
#define DTC_TFT_DISPLAY_FAULT   0x9000u
#define DTC_TFT_TOUCH_FAULT     0x9001u

#endif /* CAN_MATRIX_H_ */
