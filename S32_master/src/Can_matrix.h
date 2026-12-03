#ifndef CAN_MATRIX_H
#define CAN_MATRIX_H

/* Error messages */
#define ID_TESTER_ERROR      0x080u
#define ID_ENGINE_ERROR      0x081u
#define ID_TEMP_ERROR        0x082u

/* OBD-II Functional Request */
#define ID_OBD_REQUEST       0x7DFu

/* OBD-II Physical Request */
#define ID_OBD_REQ_ENGINE    0x7E0u
#define ID_OBD_REQ_TEMP      0x7E1u

/* OBD-II Response */
#define ID_OBD_RES_ENGINE    0x7E8u
#define ID_OBD_RES_TEMP      0x7E9u

/* Error status */
#define ERROR_INACTIVE      0x00u
#define ERROR_ACTIVE        0x01u

/* DTC codes */
#define DTC_SENSOR_FAULT    0x0115u
#define DTC_OVERHEAT        0x0217u

#endif
