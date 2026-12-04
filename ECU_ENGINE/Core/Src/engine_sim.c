#include "engine_sim.h"
#include "can_matrix.h"
#include "main.h"

extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim2;

/* ---- Thông số biến trở & PWM 1 kHz cho L9110S (ARR = 999) ---- */
#define ADC_SAMPLES         8U
#define ADC_MAX             4095U
#define DEADBAND_PCT        3U      /* Dưới 3% dừng hẳn động cơ */
#define PWM_MIN_DUTY        200U    /* 20% duty tối thiểu để thắng ma sát tĩnh motor DC */
#define PWM_MAX_DUTY        1000U   /* ARR + 1 -> xuất mức HIGH 100% liên tục */

/* ---- Thông số cảm biến Encoder quang đĩa 20 xung ---- */
#define ENC_SLOTS_PER_REV   20.0f   /* Đĩa encoder 20 khe / vòng */
#define MOTOR_PERIOD_MS     20U     /* Cập nhật ADC -> PWM mỗi 20 ms */
#define SPEED_PERIOD_MS     200U    /* Lấy mẫu tốc độ mỗi 200 ms (khớp chu kỳ OBD) */

/* ---- Ngưỡng chẩn đoán & quy đổi OBD-II ----
 * RPM_OBD_SCALE:
 *  - Để 1.0f : trả đúng RPM thật của trục motor DC
 *  - Tăng lên (vd 10.0f) nếu dùng motor giảm tốc quay chậm và muốn hiển thị dải 0..3000 RPM */
#define RPM_OBD_SCALE       1.0f
#define RPM_OVER_LIMIT      1350.0f
#define RPM_OVER_HYST       50.0f   /* Hạ dưới 1300 RPM thì tắt trạng thái quá tốc độ hiện tại */
#define STALL_GA_THRESHOLD  30U     /* Ga >= 30% mà trục không có xung -> kẹt / mất cảm biến */
#define STALL_TIMEOUT_TICKS 8U      /* 8 x 200 ms = 1.6 giây không có xung -> báo lỗi */

/* ---- Biến debug (Live Expressions) ---- */
volatile uint16_t adc_raw_avg       = 0U;
volatile uint8_t  motor_speed       = 0U;
volatile uint16_t pwm_ccr_val       = 0U;
volatile uint32_t enc_pulses_window = 0U;
volatile uint32_t enc_total_pulses  = 0U;
volatile float    rpm_measured      = 0.0f;
volatile float    rpm_filtered      = 0.0f;

volatile uint8_t  sim_fault_pot_open = 0U;
volatile uint8_t  sim_fault_enc_lost = 0U;
volatile uint8_t  sim_fault_misfire  = 0U;

/* Biến nội bộ */
static volatile uint32_t s_enc_pulses = 0U;
static uint32_t s_last_motor_ms = 0U;
static uint32_t s_last_speed_ms = 0U;
static uint8_t  s_stall_cnt     = 0U;

static uint16_t s_rpm_out  = 0U;
static uint8_t  s_speed    = 0U;
static uint8_t  s_err_mask = 0U;
static uint16_t s_dtc[ENGINE_DTC_MAX];
static uint8_t  s_dtc_n    = 0U;

/* Ngắt ngoài PB6 (GPIO_EXTI6): tăng bộ đếm mỗi khi khe đĩa 20 xung đi qua */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == GPIO_PIN_6)
    {
        s_enc_pulses++;
        enc_total_pulses++;
    }
}

static void DtcAdd(uint16_t code)
{
    for (uint8_t i = 0U; i < s_dtc_n; i++)
    {
        if (s_dtc[i] == code) return;
    }
    if (s_dtc_n < ENGINE_DTC_MAX)
    {
        s_dtc[s_dtc_n++] = code;
    }
}

void Engine_Init(void)
{
    HAL_ADCEx_Calibration_Start(&hadc1);
    HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 0U);

    __disable_irq();
    s_enc_pulses = 0U;
    __enable_irq();

    enc_pulses_window = 0U;
    enc_total_pulses  = 0U;
    rpm_measured      = 0.0f;
    rpm_filtered      = 0.0f;

    s_last_motor_ms = HAL_GetTick();
    s_last_speed_ms = s_last_motor_ms;
    s_stall_cnt     = 0U;
    s_rpm_out       = 0U;
    s_speed         = 0U;
    s_err_mask      = 0U;
    s_dtc_n         = 0U;
}

void Engine_Step(void)
{
    uint32_t now = HAL_GetTick();

    /* ---- Tác vụ 1: Đọc biến trở PA1 & xuất PWM 1 kHz sang L9110S mỗi 20 ms ---- */
    if ((now - s_last_motor_ms) >= MOTOR_PERIOD_MS)
    {
        s_last_motor_ms = now;

        uint32_t sum = 0U;
        uint8_t  valid_cnt = 0U;
        for (uint8_t i = 0U; i < ADC_SAMPLES; i++)
        {
            HAL_ADC_Start(&hadc1);
            if (HAL_ADC_PollForConversion(&hadc1, 10U) == HAL_OK)
            {
                sum += HAL_ADC_GetValue(&hadc1);
                valid_cnt++;
            }
            HAL_ADC_Stop(&hadc1);
        }

        if (valid_cnt > 0U)
        {
            adc_raw_avg = (uint16_t)(sum / valid_cnt);
            motor_speed = (uint8_t)(((uint32_t)adc_raw_avg * 100UL) / ADC_MAX);
        }

        if (motor_speed < DEADBAND_PCT || sim_fault_pot_open != 0U)
        {
            pwm_ccr_val = 0U;
        }
        else
        {
            pwm_ccr_val = (uint16_t)(PWM_MIN_DUTY +
                ((uint32_t)(motor_speed - DEADBAND_PCT) * (PWM_MAX_DUTY - PWM_MIN_DUTY))
                / (100U - DEADBAND_PCT));
        }

        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, pwm_ccr_val);
    }

    /* ---- Tác vụ 2: Tính RPM từ xung encoder PB6 mỗi 200 ms ---- */
    uint32_t dt_ms = now - s_last_speed_ms;
    if (dt_ms >= SPEED_PERIOD_MS)
    {
        s_last_speed_ms = now;

        /* Đọc và reset bộ đếm xung an toàn không bị mất xung khi ngắt xảy ra */
        __disable_irq();
        uint32_t pulses = s_enc_pulses;
        s_enc_pulses = 0U;
        __enable_irq();

        enc_pulses_window = pulses;

        /* RPM = (số xung * 60000 ms/phút) / (20 khe * dt_ms) */
        rpm_measured = ((float)pulses * 60000.0f) / (ENC_SLOTS_PER_REV * (float)dt_ms);

        /* Làm mượt số RPM; cắt nhanh về 0 nếu không có xung */
        if (pulses == 0U && rpm_filtered < 5.0f)
        {
            rpm_filtered = 0.0f;
        }
        else
        {
            rpm_filtered += 0.35f * (rpm_measured - rpm_filtered);
        }

        /* Đóng gói giá trị trả ra OBD-II */
        uint32_t rpm_scaled = (uint32_t)(rpm_filtered * RPM_OBD_SCALE + 0.5f);
        s_rpm_out = (rpm_scaled > 16383UL) ? 16383U : (uint16_t)rpm_scaled;

        uint32_t spd = (uint32_t)(rpm_filtered * 0.5f);
        s_speed = (spd > 255UL) ? 255U : (uint8_t)spd;

        /* ---- Chẩn đoán lỗi khớp Bảng ErrorCode (0x081) & Test Cases F5..F8 ----
         * Tách trạng thái lỗi đang xảy ra (s_err_mask -> tự tắt khi hết lỗi để 0x081 báo lại)
         * khỏi bộ nhớ DTC đã lưu (s_dtc -> chỉ xóa khi Master gửi Mode 04) */
        uint8_t next_err_mask = 0U;

        if (sim_fault_pot_open != 0U)
        {
            next_err_mask |= ENG_ERR_MASK_POT_OPEN;
            DtcAdd(DTC_POT_OPEN);                                /* F5: P0122 */
        }

        if (sim_fault_enc_lost != 0U)
        {
            next_err_mask |= ENG_ERR_MASK_ENC_LOST;
            DtcAdd(DTC_ENC_LOST);                                /* F6: P0335 */
        }

        /* F7: Cấp ga >= 30% nhưng đĩa không ra xung quá 1.6 giây -> Kẹt trục (P0300) */
        if (motor_speed >= STALL_GA_THRESHOLD && pulses == 0U)
        {
            if (++s_stall_cnt >= STALL_TIMEOUT_TICKS)
            {
                next_err_mask |= ENG_ERR_MASK_MOTOR_STALL;
                DtcAdd(DTC_MOTOR_STALL);
                s_stall_cnt = STALL_TIMEOUT_TICKS;
            }
        }
        else
        {
            s_stall_cnt = 0U;
        }

        if (sim_fault_misfire != 0U)
        {
            next_err_mask |= ENG_ERR_MASK_MOTOR_STALL;
            DtcAdd(DTC_MOTOR_STALL);                             /* F7 thủ công: P0300 */
        }

        /* F8: Quá tốc độ vượt ngưỡng RPM_OVER_LIMIT -> P0219 (có trễ 50 RPM chống nhảy liên tục) */
        if (rpm_filtered > RPM_OVER_LIMIT)
        {
            next_err_mask |= ENG_ERR_MASK_OVERSPEED;
            DtcAdd(DTC_OVERSPEED);
        }
        else if ((s_err_mask & ENG_ERR_MASK_OVERSPEED) != 0U &&
                 rpm_filtered >= (RPM_OVER_LIMIT - RPM_OVER_HYST))
        {
            next_err_mask |= ENG_ERR_MASK_OVERSPEED;
        }

        s_err_mask = next_err_mask;
    }
}

uint16_t Engine_GetRpm(void)       { return s_rpm_out; }
uint8_t  Engine_GetSpeed(void)     { return s_speed; }
uint8_t  Engine_GetThrottle(void)  { return motor_speed; }
uint8_t  Engine_GetErrorMask(void) { return s_err_mask; }
uint8_t  Engine_DtcCount(void)     { return s_dtc_n; }
uint16_t Engine_DtcGet(uint8_t i)  { return (i < s_dtc_n) ? s_dtc[i] : 0U; }

void Engine_DtcClear(void)
{
    s_dtc_n            = 0U;
    s_err_mask         = 0U;
    s_stall_cnt        = 0U;
    sim_fault_pot_open = 0U;
    sim_fault_enc_lost = 0U;
    sim_fault_misfire  = 0U;
}
