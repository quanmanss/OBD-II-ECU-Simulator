#ifndef CAN_MATRIX_H_
#define CAN_MATRIX_H_

/* CAN IDs bản tin báo lỗi chủ động */
#define ID_TESTER_ERROR         0x080u
#define ID_ENGINE_ERROR         0x081u
#define ID_TEMP_ERROR           0x082u
#define ID_TFT_ERROR            0x083u

/* CAN IDs bản tin OBD-II (ISO 15765-4) */
#define ID_OBD_FUNC_REQ         0x7DFu
#define ID_OBD_REQ_ENGINE       0x7E0u
#define ID_OBD_REQ_TEMP         0x7E1u
#define ID_OBD_REQ_TFT          0x7E2u
#define ID_OBD_RES_ENGINE       0x7E8u
#define ID_OBD_RES_TEMP         0x7E9u
#define ID_OBD_RES_TFT          0x7EAu

/* Trạng thái lỗi (Byte 1 của 0x081 / 0x082) */
#define ERROR_INACTIVE          0u
#define ERROR_ACTIVE            1u

/* Mã DTC chuẩn cho Slave 2 (ECU_TEMP) khớp với dtc.h của S32_master */
#define DTC_SENSOR_FAULT        0x0115u  /* P0115: Lỗi cảm biến BME680 */
#define DTC_OVERHEAT            0x0217u  /* P0217: Quá nhiệt độ */

#endif /* CAN_MATRIX_H_ */
