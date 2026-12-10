# OBD-II ECU Simulator over CAN Bus

## 1. Tổng quan

Xây dựng hệ thống giả lập mạng ECU ô tô hỗ trợ giao thức chẩn đoán **OBD-II (ISO 15765-4)** trên mạng **CAN 500 kbps**, sử dụng **1 Master (NXP S32K144)** và **3 Slave (STM32F103C8T6)**.

Dự án tập trung vào:
- Phát triển CAN Driver mức thanh ghi (Register-level FlexCAN0 trên S32K144).
- Giao tiếp đa ECU qua chuẩn OBD-II (Mode 01, 03, 04, NRC 0x7F) kết hợp báo lỗi chủ động (Event-driven).
- Quản lý mã lỗi chẩn đoán chuẩn SAE J2012 (`P`, `B`, `U` codes).
- Hiển thị Live Data và chẩn đoán cảm ứng thời gian thực trên màn hình **TFT ILI9341 240×320 + XPT2046**.

> Xem hướng dẫn cấu hình Debug, thêm biến vào cửa sổ `Expressions` và kịch bản kiểm thử chi tiết tại [DEBUG_GUIDE.md](DEBUG_GUIDE.md).

---

## 2. Kiến trúc hệ thống (4 Node – CAN 500 kbps)

| Node | Thiết bị | Thư mục | Chức năng & Ngoại vi chính |
|---|---|---|---|
| **Master** | NXP S32K144EVB | `S32_master` | OBD-II Tester: FlexCAN0 mức thanh ghi (`PTE4/PTE5`), Auto-poll định kỳ (~210 ms), tự đồng bộ Mode 03, nhận báo lỗi chủ động từ 3 Slave và giám sát lỗi CAN (`TEC/REC/ESR`) |
| **Slave 1** | STM32F103C8T6 | `ECU_ENGINE` | ECU Động cơ: biến trở ga (`PA1` ADC1) → PWM 1 kHz sang cầu H L9110S (`TIM2_CH1`) → đọc RPM từ encoder quang 20 khe (`PB6` EXTI), chẩn đoán 4 lỗi động cơ |
| **Slave 2** | STM32F103C8T6 | `ECU_TEMP` | ECU Nhiệt độ: đọc BME680 qua `I2C1` (`0x76`), tự phục hồi khi cắm lại cảm biến, phát hiện mất cảm biến & quá nhiệt |
| **Slave 3** | STM32F103C8T6 | `ECU_TFT` | ECU HMI / Cluster Display: TFT `ILI9341` `240×320` + cảm ứng `XPT2046` (`SPI1`), CAN1 (`PA11/PA12`); lắng nghe bus hiển thị Live Data & Diagnostics, bấm `CLEAR DTC` gửi Mode 04 thật, đồng thời là ECU chuẩn OBD-II (`0x7E2`/`0x7EA`, `0x083`) |

Hệ thống sử dụng hai cơ chế giao tiếp song song:
- **Request/Response (OBD-II):** Master gửi truy vấn Mode 01/03/04 và các Slave trả về dữ liệu tương ứng.
- **Event-driven:** Các Slave chủ động phát bản tin lỗi ưu tiên cao (`0x081`, `0x082`, `0x083`) ngay khi trạng thái lỗi thay đổi (`Active`/`Inactive`).

### Thông số Bit Timing CAN (500 kbps)
- **S32K144 (FlexCAN0):** `SOSCDIV2 = 8 MHz`, `PRESDIV = 0`, `PROPSEG = 6`, `PSEG1 = 3`, `PSEG2 = 3`, `RJW = 3` → 16 TQ, Sample Point 75%.
- **STM32F103 (bxCAN1 – Slave 1, 2, 3):** `PCLK1 = 36 MHz`, `Prescaler = 4`, `BS1 = 13 TQ`, `BS2 = 4 TQ`, `SJW = 1 TQ` → 18 TQ, Sample Point 77.8%, `AutoBusOff = ENABLE`.
- **Phân bổ Message Buffer trên S32K144 (Individual Mask `0x7FF`):** `MB0 = TX`, `MB1 = 0x7E8`, `MB2 = 0x7E9`, `MB3 = 0x081`, `MB4 = 0x082`, `MB5 = 0x7EA`, `MB6 = 0x083`.

---

## 3. CAN Matrix

### Bản tin báo lỗi chủ động (Event-driven)

| CAN ID | Message | TX | RX | DLC |
|---|---|---|---|---|
| `0x080` | `ID_TESTER_ERROR` | S32K144 Master | All | 8 |
| `0x081` | `ID_ENGINE_ERROR` | Slave 1 (`ECU_ENGINE`) | Master, Slave 3 | 8 |
| `0x082` | `ID_TEMP_ERROR` | Slave 2 (`ECU_TEMP`) | Master, Slave 3 | 8 |
| `0x083` | `ID_TFT_ERROR` | Slave 3 (`ECU_TFT`) | Master | 8 |

### Bản tin OBD-II (ISO 15765-4)

| CAN ID | Message | TX | RX | DLC |
|---|---|---|---|---|
| `0x7DF` | `ID_OBD_FUNC_REQ` | S32K144 Master | All Slaves | 8 |
| `0x7E0` | `ID_OBD_REQ_ENGINE` | Master / Slave 3 (Mode 04) | Slave 1 (`ECU_ENGINE`) | 8 |
| `0x7E1` | `ID_OBD_REQ_TEMP` | Master / Slave 3 (Mode 04) | Slave 2 (`ECU_TEMP`) | 8 |
| `0x7E2` | `ID_OBD_REQ_TFT` | S32K144 Master | Slave 3 (`ECU_TFT`) | 8 |
| `0x7E8` | `ID_OBD_RES_ENGINE` | Slave 1 (`ECU_ENGINE`) | Master, Slave 3 | 8 |
| `0x7E9` | `ID_OBD_RES_TEMP` | Slave 2 (`ECU_TEMP`) | Master, Slave 3 | 8 |
| `0x7EA` | `ID_OBD_RES_TFT` | Slave 3 (`ECU_TFT`) | Master | 8 |

### Cấu trúc Payload bản tin báo lỗi chủ động (`0x081` / `0x082` / `0x083`)

| Byte | Nội dung | Giá trị |
|---|---|---|
| Byte 0 | `ErrorCode` | Mã lỗi cục bộ của ECU (`0x01..0x05`) |
| Byte 1 | `Status` | `0` – `ERROR_INACTIVE` (hết lỗi), `1` – `ERROR_ACTIVE` (đang lỗi) |
| Byte 2 | `DTC High Byte` | Byte cao (MSB) của mã DTC 16-bit |
| Byte 3 | `DTC Low Byte` | Byte thấp (LSB) của mã DTC 16-bit |
| Byte 4–7 | `Reserved` | `0x00` |

---

## 4. Các chức năng đã triển khai

### Master – S32K144 (`S32_master`)
- [x] Driver FlexCAN0 mức thanh ghi (500 kbps, Loopback & Normal Mode).
- [x] Quản lý TX MB0 và 6 RX MB (`MB1..MB6`) với Individual Acceptance Mask (`0x7FF`).
- [x] Giám sát `TEC`, `REC`, `ESR1` và trạng thái lỗi CAN.
- [x] Tự động lập lịch `auto_poll` (~210 ms/chu kỳ) + tự đồng bộ Mode 03 từ cả 3 Slave.
- [x] Tạo & giải mã OBD-II Mode `0x01` (PID `0x00`, `0x01`, `0x05`, `0x0C`, `0x11`), Mode `0x03` (tối đa 2 DTC/ECU), Mode `0x04`, và NRC `0x7F`.
- [x] Tiếp nhận bản tin báo lỗi chủ động `0x081`, `0x082`, `0x083` và tự kéo Mode 03 ngay lập tức.

### Slave 1 – STM32F103 (`ECU_ENGINE`)
- [x] Đọc biến trở ga (`PA1` ADC1) → xuất PWM 1 kHz (`TIM2_CH1`) điều khiển motor DC qua L9110S.
- [x] Đếm xung encoder quang 20 khe (`PB6` EXTI), tính và lọc mượt RPM + tốc độ xe.
- [x] Phản hồi OBD-II `0x7E8`: Mode 01 (PID `0x00`, `0x01`, `0x0C`, `0x0D`, `0x11`), Mode 03 (đa DTC), Mode 04, NRC `0x7F`.
- [x] Phát hiện & lưu 4 lỗi (`P0122`, `P0335`, `P0300`, `P0219` với ngưỡng > 1350 RPM, vùng trễ < 1300 RPM).
- [x] Chủ động phát bản tin `0x081` (`Active` / `Inactive`) khi trạng thái lỗi thay đổi.

### Slave 2 – STM32F103 (`ECU_TEMP`)
- [x] Giao tiếp cảm biến BME680 qua `I2C1` (100 kHz), tự khởi tạo lại khi cắm lại dây cảm biến.
- [x] Phản hồi OBD-II `0x7E9`: Mode 01 (PID `0x00`, `0x01`, `0x05`), Mode 03, Mode 04, NRC `0x22` khi cảm biến lỗi.
- [x] Phát hiện mất cảm biến (`P0115`) và quá nhiệt > 35°C (`P0217`).
- [x] Chủ động phát bản tin `0x082` (`Active` / `Inactive`).

### Slave 3 – STM32F103 (`ECU_TFT`)
- [x] Driver TFT `ILI9341` `240×320` (RGB `MADCTL = 0x20`) và cảm ứng `XPT2046` dùng chung `SPI1`.
- [x] Màn hình **LIVE DATA**: đồng hồ vòng tua RPM, tốc độ, nhiệt độ cảm biến, và 4 ô trạng thái **`CAN | ECU1 | ECU2 | ECU3`**.
- [x] Màn hình **DIAGNOSTICS**: giải mã tiếng Việt toàn bộ mã `P/B/U`, duyệt đa lỗi `< PREV` / `NEXT >` qua đủ 3 ECU, nút cảm ứng **`CLEAR DTC`** gửi lệnh Mode 04 thật qua CAN.
- [x] Phản hồi OBD-II `0x7EA` (Mode 01/03/04, NRC `0x7F`) và chủ động phát `0x083` cho 5 lỗi của Slave 3 (`B1000`, `B1001`, `U0100`, `U0101`, `U0073`).

---

## 5. Quản lý mã lỗi DTC (Chuẩn SAE J2012)

| ECU | CAN ID | `Byte 0` | Mã OBD-II | Hex 16-bit | Mô tả & Điều kiện kích hoạt |
|---|---|---|---|---|---|
| **Slave 1 (Engine)** | `0x081` | `0x01` | **P0122** | `0x0122` | Lỗi biến trở ga (`sim_fault_pot_open = 1`, tự ngắt PWM) |
| **Slave 1 (Engine)** | `0x081` | `0x02` | **P0335** | `0x0335` | Mất tín hiệu encoder (`sim_fault_enc_lost = 1`) |
| **Slave 1 (Engine)** | `0x081` | `0x03` | **P0300** | `0x0300` | Kẹt trục / mất xung (ga ≥ 30% & 0 xung trong 1.6s, hoặc `sim_fault_misfire = 1`) |
| **Slave 1 (Engine)** | `0x081` | `0x04` | **P0219** | `0x0219` | Quá tốc độ (`RPM > 1350`, tắt cảnh báo khi `< 1300`) |
| **Slave 2 (Temp)** | `0x082` | `0x01` | **P0115** | `0x0115` | Mất kết nối / lỗi cảm biến BME680 (`!sensor_ok`) |
| **Slave 2 (Temp)** | `0x082` | `0x02` | **P0217** | `0x0217` | Quá nhiệt (`Temp > 35.0°C` – ngưỡng test an toàn) |
| **Slave 3 (TFT)** | `0x083` | `0x01` | **B1000** | `0x9000` | Lỗi hiển thị màn hình TFT ILI9341 (`sim_fault_tft_display = 1`) |
| **Slave 3 (TFT)** | `0x083` | `0x02` | **B1001** | `0x9001` | Lỗi / kẹt cảm ứng XPT2046 (giữ `TOUCH_IRQ` LOW > 5s, lỗi SPI 10 lần liên tiếp, hoặc `sim_fault_tft_touch = 1`) |
| **Slave 3 (TFT)** | `0x083` | `0x03` | **U0100** | `0xC100` | Mất kết nối CAN với ECU 1 Engine (timeout ≥ 2.5s) |
| **Slave 3 (TFT)** | `0x083` | `0x04` | **U0101** | `0xC101` | Mất kết nối CAN với ECU 2 Temp (timeout ≥ 2.5s) |
| **Slave 3 (TFT)** | `0x083` | `0x05` | **U0073** | `0xC073` | Lỗi CAN Bus-Off (`CAN1->ESR & CAN_ESR_BOFF`) |

Phân biệt hai lớp trạng thái chuẩn OBD-II:
- **Active Error (`0x081`/`0x082`/`0x083`):** Lỗi đang diễn ra thực tế; tự phát `ERROR_INACTIVE` khi hết lỗi vật lý.
- **Stored DTC (Mode `0x03`):** Lịch sử mã lỗi lưu trong ECU; chỉ xóa khi Master hoặc nút `CLEAR DTC` trên TFT gửi Mode `0x04`.

---

## 6. Điều khiển Debug nhanh trên S32K144

Thay đổi biến `request` trong cửa sổ **Expressions** của S32 Design Studio (mặc định `auto_poll = 1`, lệnh nhập tay `request != 0` luôn được ưu tiên):

| `request` | Chức năng | CAN ID | Biến quan sát chính |
|---|---|---|---|
| `1` | Đọc Engine RPM (Mode 01, PID `0x0C`) | `0x7E0` | `engine_rpm` |
| `2` | Đọc nhiệt độ BME680 (Mode 01, PID `0x05`) | `0x7E1` | `coolant_temp` |
| `3` | Đọc DTC Engine (Mode 03) | `0x7E0` | `engine_dtc_count`, `engine_dtc_code`, `engine_dtc_code2` |
| `4` | Đọc DTC Temp (Mode 03) | `0x7E1` | `temp_dtc_count`, `temp_dtc_code` |
| `5` | Xóa DTC Engine (Mode 04) | `0x7E0` | `clear_ok`, `mode04_count` |
| `6` | Xóa DTC Temp (Mode 04) | `0x7E1` | `clear_ok`, `mode04_count` |
| `7` | Đọc Throttle % (Mode 01, PID `0x11`) | `0x7E0` | `engine_throttle` |
| `8` | Đọc DTC TFT – Slave 3 (Mode 03) | `0x7E2` | `tft_dtc_count`, `tft_dtc_code`, `tft_dtc_code2` |
| `9` | Xóa DTC TFT – Slave 3 (Mode 04) | `0x7E2` | `clear_ok`, `mode04_count` |

Chi tiết từng bước cấu hình `Expressions` và đầy đủ kịch bản test xem tại **[DEBUG_GUIDE.md](DEBUG_GUIDE.md)**.

---

## 7. Công nghệ sử dụng

- Embedded C (Bare-metal Register-level & STM32 HAL).
- NXP S32K144 (ARM Cortex-M4) – S32 Design Studio.
- STM32F103C8T6 (ARM Cortex-M3) – STM32CubeIDE.
- CAN Bus 500 kbps (FlexCAN0, bxCAN1), OBD-II (ISO 15765-4, SAE J2012).
- I2C (BME680), SPI (TFT ILI9341 240×320, Touch XPT2046), ADC, PWM 1 kHz (L9110S), EXTI (Encoder 20 khe).

---

## 8. Trạng thái dự án

**Completed Core 4-Node System (Under Final Testing & Documentation)**

Đã hoàn thành đầy đủ 4 ECU trên mạng CAN 500 kbps (Master S32K144, Slave 1 Engine, Slave 2 Temp, Slave 3 HMI TFT cảm ứng) cùng chuẩn hóa CAN Matrix, báo lỗi chủ động và chẩn đoán OBD-II đa mã lỗi.

Các kết quả dưới đây là kỳ vọng theo thiết kế, chưa phải biên bản kiểm thử thực tế.

| ID | Thao tác | Kết quả mong đợi |
|---|---|---|
| TC01 | Bật auto_poll | RPM, throttle, nhiệt độ cập nhật |
| TC02 | Thay đổi biến trở | PWM và throttle thay đổi, RPM phản ánh encoder |
| TC03 | Bật sim_fault_pot_open | 0x081 Active, DTC P0122 |
| TC04 | Bật sim_fault_enc_lost | 0x081 Active, DTC P0335 |
| TC05 | Bật sim_fault_misfire | 0x081 Active, DTC P0300 |
| TC06 | Giả lập RPM vượt ngưỡng | DTC P0219 |
| TC07 | Rút cảm biến BME680 | sensor_ok=0, DTC P0115, 0x082 Active |
| TC08 | Truy vấn nhiệt độ khi lỗi | NRC 0x22 |
| TC09 | Cắm lại cảm biến | Thử khởi tạo lại, hết lỗi nếu đọc thành công |
| TC10 | Giả lập nhiệt độ >35°C | DTC P0217 |
| TC11 | Đọc Mode 03 | Nhận DTC đã lưu |
| TC12 | Xóa Mode 04 | Nhận 0x44; kiểm tra DTC sau khi lỗi hết |
| TC13 | Hai ECU cùng báo lỗi | Tester phân biệt ID và DTC |
| TC14 | Gửi ID ngoài filter S32 | Không nhận vào mailbox đã cấu hình |
| TC15 | Rút một ECU | Kiểm tra mất response; timeout riêng ECU chưa triển khai |
| TC16 | Ngắt toàn bộ node nhận | Theo dõi TEC/ESR, tx_fail |
| TC17 | Kết nối lại bus | Đánh giá khả năng phục hồi |
| TC18 | Chạy liên tục | Đo tỷ lệ truyền nhận và thời gian đáp ứng |

Ưu tiên giả lập lỗi qua debug thay vì cố tình gây hư hại phần cứng.

## 9. Cấu trúc mã nguồn

| Đường dẫn | Vai trò |
|---|---|
| S32_master/src/can_driver.c | Driver FlexCAN mức thanh ghi |
| S32_master/src/obd.c | Tạo request, giải mã response |
| S32_master/src/main.c | Polling, xử lý CAN và giám sát lỗi |
| ECU_ENGINE/Core/Src/can_driver.c | CAN Driver Engine |
| ECU_ENGINE/Core/Src/engine_com.c | OBD-II và báo lỗi Engine |
| ECU_ENGINE/Core/Src/engine_sim.c | ADC, PWM, encoder và DTC |
| ECU_TEMP/Core/Src/main.c | BME680, CAN, OBD-II và DTC Temp |

## 10. Hạn chế và hướng phát triển

- Chỉ hỗ trợ OBD-II Single Frame, chưa có ISO-TP Multi Frame đầy đủ.
- Engine có thể lưu nhiều DTC hơn số lượng trả về trong một response; Temp chỉ lưu một DTC.
- Chưa có xác thực nguồn gửi, mã hóa, khóa bí mật hoặc chống replay. CAN ID filtering không phải authentication.
- Chưa có timeout response riêng từng ECU; cần tránh hiển thị dữ liệu cũ như dữ liệu mới.
- Cần đồng bộ tên header `Can_matrix.h` và include `can_matrix.h` để tránh lỗi trên hệ thống phân biệt hoa thường.
- Tiếp theo: kiểm thử tích hợp, đo latency và tỷ lệ truyền nhận, hoàn thiện giám sát lỗi/phục hồi CAN, sau đó xây dựng giao diện hiển thị.

**Trạng thái:** Under Development — các mục đã đánh dấu phản ánh chức năng có trong mã nguồn, không đồng nghĩa đã được xác nhận bằng kiểm thử phần cứng. Dự án phục vụ học tập, chưa đạt chứng nhận Automotive.
