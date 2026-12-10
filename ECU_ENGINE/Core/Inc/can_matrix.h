#ifndef INC_CAN_MATRIX_H_
#define INC_CAN_MATRIX_H_

#define CANMX_DLC               8u

/* CAN IDs bản tin báo lỗi */
#define CANID_TESTER_ERROR      0x080u
#define CANID_ENGINE_ERROR      0x081u
#define CANID_TEMP_ERROR        0x082u
#define CANID_TFT_ERROR         0x083u

/* CAN IDs bản tin OBD-II (ISO 15765-4) */
#define CANID_OBD_FUNC_REQ      0x7DFu
#define CANID_OBD_REQ_ENGINE    0x7E0u
#define CANID_OBD_REQ_TEMP      0x7E1u
#define CANID_OBD_REQ_TFT       0x7E2u
#define CANID_OBD_RES_ENGINE    0x7E8u
#define CANID_OBD_RES_TEMP      0x7E9u
#define CANID_OBD_RES_TFT       0x7EAu

/* Mã ErrorCode cho bản tin 0x081 ENGINE_ERROR (khớp bảng Docs) */
#define ENG_ERR_POT_OPEN        0x01u   /* DTC P0122 (0x0122) */
#define ENG_ERR_ENC_LOST        0x02u   /* DTC P0335 (0x0335) */
#define ENG_ERR_MOTOR_STALL     0x03u   /* DTC P0300 (0x0300) */
#define ENG_ERR_OVERSPEED       0x04u   /* DTC P0219 (0x0219) */

/* Mã DTC tương ứng */
#define DTC_POT_OPEN            0x0122u /* P0122: Throttle sensor low */
#define DTC_ENC_LOST            0x0335u /* P0335: Speed sensor lost */
#define DTC_MOTOR_STALL         0x0300u /* P0300: Motor stall / misfire */
#define DTC_OVERSPEED           0x0219u /* P0219: Overspeed */

#endif /* INC_CAN_MATRIX_H_ */
