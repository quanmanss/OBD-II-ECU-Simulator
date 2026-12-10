#ifndef CAN_OBD_H
#define CAN_OBD_H

#include <stdint.h>
#include "can_matrix.h"
#include "hud.h"
#include "diagnostics.h"

#define TFT_DTC_MAX             5U

/* Bitmask cac loi cua Slave 3 (ECU_TFT) dung dong bo ban tin 0x083 */
#define TFT_ERR_MASK_DISPLAY    (1U << 0)
#define TFT_ERR_MASK_TOUCH      (1U << 1)
#define TFT_ERR_MASK_ENG_TO     (1U << 2)
#define TFT_ERR_MASK_TMP_TO     (1U << 3)
#define TFT_ERR_MASK_BUS_OFF    (1U << 4)

/* Bien debug xem trong Live Expressions cua STM32CubeIDE */
extern volatile uint32_t can_rx_count;
extern volatile uint32_t can_tx_count;
extern volatile uint32_t can_tx_fail;
extern volatile uint32_t can_esr;
extern volatile uint8_t  can_tec;
extern volatile uint8_t  can_rec;

/* Bien giam sat & mo phong loi Slave 3 (ECU_TFT) */
extern volatile uint8_t  tft_err_mask;
extern volatile uint8_t  tft_dtc_count;
extern volatile uint16_t tft_dtc_list[TFT_DTC_MAX];
extern volatile uint8_t  sim_fault_tft_display;
extern volatile uint8_t  sim_fault_tft_touch;

/* Khoi tao filter FIFO0 va bat CAN1 500 kbps (PA11=RX, PA12=TX) */
uint8_t CAN_OBD_Init(void);

/* Cap nhat trang thai cam ung de phat hien ket/loi XPT2046 (B1001) */
void CAN_OBD_ReportTouchStatus(uint8_t pressed, uint8_t read_ok);

/* Doc khung CAN, phan hoi OBD 0x7EA, phat bao loi 0x083 va cap nhat HUD/Diag */
void CAN_OBD_Process(HUD_Data_t *hud, Diagnostics_Data_t *diag);

/* Gui lenh xoa DTC OBD-II Mode 04 (0x7E0 cho ECU 1, 0x7E1 cho ECU 2) */
uint8_t CAN_OBD_SendClearDTC(uint8_t ecu_id);

#endif /* CAN_OBD_H */
