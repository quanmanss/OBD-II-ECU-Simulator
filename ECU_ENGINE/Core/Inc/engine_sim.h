#ifndef INC_ENGINE_SIM_H_
#define INC_ENGINE_SIM_H_

#include <stdint.h>

#define ENGINE_DTC_MAX          4u

/* Bitmask các lỗi đang kích hoạt (dùng đồng bộ bản tin 0x081) */
#define ENG_ERR_MASK_POT_OPEN    (1u << 0)
#define ENG_ERR_MASK_ENC_LOST    (1u << 1)
#define ENG_ERR_MASK_MOTOR_STALL (1u << 2)
#define ENG_ERR_MASK_OVERSPEED   (1u << 3)

/* Biến debug xem trực tiếp trong Live Expressions */
extern volatile uint16_t adc_raw_avg;
extern volatile uint8_t  motor_speed;       /* Lệnh ga từ biến trở: 0..100 % */
extern volatile uint16_t pwm_ccr_val;       /* Giá trị ghi TIM2->CCR1: 0..1000 */
extern volatile uint32_t enc_pulses_window; /* Số xung đếm được trong 200 ms */
extern volatile uint32_t enc_total_pulses;  /* Tổng số xung tích lũy để test dây PB6 */
extern volatile float    rpm_measured;      /* RPM thô đo từ đĩa 20 khe */
extern volatile float    rpm_filtered;      /* RPM đã làm mượt */

/* Cờ mô phỏng lỗi thủ công từ Live Expressions (test F5, F6, F7, F8) */
extern volatile uint8_t  sim_fault_pot_open;
extern volatile uint8_t  sim_fault_enc_lost;
extern volatile uint8_t  sim_fault_misfire;

void     Engine_Init(void);
void     Engine_Step(void);

uint16_t Engine_GetRpm(void);
uint8_t  Engine_GetSpeed(void);
uint8_t  Engine_GetThrottle(void);
uint8_t  Engine_GetErrorMask(void);

uint8_t  Engine_DtcCount(void);
uint16_t Engine_DtcGet(uint8_t index);
void     Engine_DtcClear(void);

#endif /* INC_ENGINE_SIM_H_ */
