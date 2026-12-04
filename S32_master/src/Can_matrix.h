#ifndef CAN_MATRIX_H_
#define CAN_MATRIX_H_

#define ID_TESTER_ERROR         0x080u
#define ID_ENGINE_ERROR         0x081u
#define ID_TEMP_ERROR           0x082u

#define ID_OBD_FUNC_REQ         0x7DFu
#define ID_OBD_REQ_ENGINE       0x7E0u
#define ID_OBD_REQ_TEMP         0x7E1u
#define ID_OBD_RES_ENGINE       0x7E8u
#define ID_OBD_RES_TEMP         0x7E9u

#define ERROR_INACTIVE          0u
#define ERROR_ACTIVE            1u


#define DTC_SENSOR_FAULT        0x0115u
#define DTC_OVERHEAT            0x0217u

#endif /* CAN_MATRIX_H_ */
