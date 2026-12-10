#ifndef DTC_H_
#define DTC_H_

#include <stdint.h>


#define DTC_MAX                 10u

#define DTC_ENGINE_TIMEOUT      0xC100u
#define DTC_TEMP_TIMEOUT        0xC101u
#define DTC_CAN_BUS_ERROR       0xC001u
#define DTC_CAN_BUS_OFF         0xC073u

/* Bổ sung vào dtc.h */
#define DTC_TEMP_SENSOR_FAULT   0x0115u   /* P0115: Lỗi cảm biến nhiệt độ (Slave 2) */
#define DTC_POT_OPEN            0x0122u   /* P0122: Lỗi biến trở ga thấp/hở (Slave 1) */
#define DTC_MOTOR_STALL         0x0300u   /* P0300: Kẹt trục động cơ / mất xung (Slave 1) */

#define DTC_OVERTEMP            0x0217u
#define DTC_TEMP_LOW_INPUT      0x0117u
#define DTC_TEMP_HIGH_INPUT     0x0118u

#define DTC_ENCODER_FAULT       0x0335u
#define DTC_OVERSPEED           0x0219u

/* Ma DTC cho Slave 3 (ECU TFT / HMI) */
#define DTC_TFT_DISPLAY_FAULT   0x9000u   /* B1000: Loi man hinh TFT ILI9341 */
#define DTC_TFT_TOUCH_FAULT     0x9001u   /* B1001: Loi cam ung TFT XPT2046 */

void DTC_Add(uint16_t code);
void DTC_ClearAll(void);
uint8_t DTC_GetCount(void);
uint16_t DTC_GetCode(uint8_t index);

#endif
