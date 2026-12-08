# OBD-II ECU Simulator over CAN Bus

## 1. Tổng quan

Hệ thống giả lập chẩn đoán ECU ô tô sử dụng S32K144 và hai STM32F103, giao tiếp CAN 2.0A (11-bit ID, 500 kbps). Mục tiêu là phát triển CAN Driver mức thanh ghi, mô phỏng dữ liệu động cơ, quản lý DTC và đánh giá độ tin cậy truyền thông.

## 2. Kiến trúc

```mermaid
flowchart TD
    T[S32K144 - OBD Tester] <--> C[CAN Bus 500 kbps]
    C <--> E[STM32 - ECU Engine]
    C <--> H[STM32 - ECU Temp]
    P[Biến trở ADC] --> E
    E --> M[PWM - L9110S - Motor DC]
    M --> N[Encoder 20 xung/vòng]
    N --> E
    B[BME680 - I2C] --> H
```

- Request/Response: Tester truy vấn dữ liệu và DTC theo OBD-II.
- Event-driven: ECU chủ động báo thay đổi trạng thái lỗi.
- Periodic polling: Tester tự động cập nhật dữ liệu và đồng bộ DTC.

## 3. CAN Matrix

| CAN ID | Message | TX | RX |
|---|---|---|---|
| 0x080 | TESTER_ERROR (dự kiến) | Tester | All |
| 0x081 | ENGINE_ERROR | Engine | Tester |
| 0x082 | TEMP_ERROR | Temp | Tester |
| 0x7DF | OBD_FUNCTIONAL_REQ | Tester | All ECU |
| 0x7E0 | OBD_REQ_ENGINE | Tester | Engine |
| 0x7E1 | OBD_REQ_TEMP | Tester | Temp |
| 0x7E8 | OBD_RES_ENGINE | Engine | Tester |
| 0x7E9 | OBD_RES_TEMP | Temp | Tester |

### Bản tin báo lỗi nội bộ 0x081 / 0x082

| Byte | Nội dung |
|---|---|
| 0 | ErrorCode |
| 1 | Status: 1 = Active, 0 = Inactive |
| 2 | DTC High Byte |
| 3 | DTC Low Byte |
| 4–7 | Reserved |

Đây là định dạng riêng của nhóm, không phải bản tin OBD-II chuẩn.

### Mailbox S32K144

| MB | Vai trò | ID |
|---|---|---|
| 0 | TX | Theo request |
| 1 | RX | 0x7E8 |
| 2 | RX | 0x7E9 |
| 3 | RX | 0x081 |
| 4 | RX | 0x082 |

S32 sử dụng Individual Acceptance Mask 0x7FF cho ID chuẩn. Engine lọc 0x7DF/0x7E0 bằng phần cứng; Temp dùng filter accept-all và kiểm tra ID bằng phần mềm.

## 4. Chức năng OBD-II

| Mode | PID | Chức năng | ECU | Tester |
|---|---|---|---|---|
| 01 | 00 | Supported PIDs | Cả hai | Kiểm tra response |
| 01 | 01 | MIL và số DTC | Cả hai | Giải mã |
| 01 | 05 | Nhiệt độ | Temp | Giải mã, polling |
| 01 | 0C | RPM | Engine | Giải mã, polling |
| 01 | 0D | Tốc độ xe giả lập | Engine | Chưa giải mã |
| 01 | 11 | Vị trí bướm ga giả lập | Engine | Giải mã, polling |
| 03 | — | Đọc DTC đã lưu | Cả hai | Giải mã |
| 04 | — | Xóa DTC | Cả hai | Giải mã |

Ví dụ khung CAN (hex, DLC = 8):

| Chức năng | ID | Data |
|---|---|---|
| Đọc nhiệt độ | 7E1 | 02 01 05 00 00 00 00 00 |
| Phản hồi 25°C | 7E9 | 03 41 05 41 00 00 00 00 |
| Đọc RPM | 7E0 | 02 01 0C 00 00 00 00 00 |
| Phản hồi 1000 RPM | 7E8 | 04 41 0C 0F A0 00 00 00 |
| Đọc DTC Temp | 7E1 | 01 03 00 00 00 00 00 00 |
| Một DTC P0115 | 7E9 | 04 43 01 01 15 00 00 00 |
| Xóa DTC Temp | 7E1 | 01 04 00 00 00 00 00 00 |
| Xác nhận xóa | 7E9 | 01 44 00 00 00 00 00 00 |

Công thức giải mã: RPM = (256A+B)/4; nhiệt độ = A−40; throttle = 100A/255.

Negative Response: `03 7F Mode NRC`, với NRC 0x11 (service không hỗ trợ), 0x13 (sai độ dài), 0x22 (điều kiện không phù hợp, ví dụ cảm biến Temp lỗi), 0x31 (PID không hỗ trợ). ECU trả NRC cho truy vấn physical, im lặng với truy vấn functional không hợp lệ.

## 5. Tiến độ triển khai theo mã nguồn

### S32K144 – OBD Tester

- [x] CAN Driver FlexCAN mức thanh ghi, Normal/Loopback, TX/RX mailbox và acceptance filtering.
- [x] Tạo request, giải mã Mode 01/03/04, MIL, NRC.
- [x] Phân biệt DTC của Engine và Temp; giải mã tối đa hai DTC trong Single Frame.
- [x] Auto polling RPM, throttle, nhiệt độ: mỗi slot 70 ms, chu kỳ danh định 210 ms/thông số.
- [x] Nhận báo lỗi 0x081/0x082 và ưu tiên đọc lại DTC khi nhận lỗi Active.
- [x] Đồng bộ DTC lúc khởi động và sau mỗi 7 vòng polling (khoảng 1,5 giây danh định, có thể dài hơn do các slot bổ sung).
- [x] Giám sát ESR, TEC, REC và trạng thái lỗi CAN.
- [ ] Theo dõi timeout response riêng từng ECU và đánh dấu dữ liệu cũ/mất kết nối.
- [ ] Hoàn thiện tương quan request/response, kiểm tra DLC của bản tin báo lỗi và quản lý nhiều lỗi Active đồng thời.
- [ ] Phát TESTER_ERROR, kiểm thử phục hồi bus-off và giao diện hiển thị.

### STM32 – ECU Engine

- [x] ADC đọc biến trở, cập nhật PWM mỗi 20 ms; PWM 1 kHz điều khiển motor DC qua L9110S.
- [x] Đếm xung encoder bằng ngắt ngoài PB6, tính RPM mỗi 200 ms và lọc làm mượt.
- [x] Mode 01: PID 00/01/0C/0D/11; Mode 03/04.
- [x] Lưu nhiều DTC trong RAM, tránh lưu trùng; trả tối đa hai DTC mỗi response.
- [x] Giả lập lỗi biến trở, encoder, misfire; phát hiện motor không có xung khi ga ≥30% khoảng 1,6 giây và quá tốc độ trên 1350 RPM.
- [x] Báo thay đổi trạng thái lỗi qua 0x081.
- [ ] Kiểm thử thực tế toàn bộ kịch bản lỗi và tích hợp.

### STM32 – ECU Temp

- [x] Đọc BME680 qua I2C, tự thử khởi tạo lại khi cảm biến mất kết nối.
- [x] Mode 01: PID 00/01/05; Mode 03/04.
- [x] Phát hiện lỗi cảm biến và quá nhiệt (ngưỡng demo hiện tại >35°C).
- [x] Lưu một DTC trong RAM, báo thay đổi lỗi qua 0x082.
- [x] NRC 0x22 khi truy vấn nhiệt độ mà cảm biến lỗi.
- [ ] Mở rộng lưu nhiều DTC đồng thời và kiểm thử chuyển đổi giữa các lỗi.

## 6. DTC và chẩn đoán

| ECU | ErrorCode | DTC | Ý nghĩa trong mô hình |
|---|---|---|---|
| Engine | 01 | P0122 | Lỗi biến trở giả lập |
| Engine | 02 | P0335 | Lỗi encoder giả lập |
| Engine | 03 | P0300 | Motor stall/misfire giả lập |
| Engine | 04 | P0219 | Quá tốc độ |
| Temp | 01 | P0115 | Lỗi cảm biến |
| Temp | 02 | P0217 | Quá nhiệt |

Các mã được dùng để mô phỏng chẩn đoán, không khẳng định tương đương hoàn toàn điều kiện lỗi trên xe thực.

Phân biệt lỗi đang tồn tại (Active) và DTC đã lưu (Stored). DTC được lưu trong RAM, không bảo toàn qua reset. Mode 04 xóa DTC; trên Engine hiện còn reset các cờ giả lập lỗi. Lỗi vật lý còn tồn tại có thể được ghi nhận lại ở chu kỳ chẩn đoán tiếp theo.

## 7. Hướng dẫn chạy và debug

1. Mở `S32_master` bằng S32 Design Studio và hai project STM32 bằng STM32CubeIDE.
2. Build, nạp firmware; sử dụng Normal Mode khi nối các board thật.
3. Kết nối CAN qua transceiver, chung GND, termination 120 Ω ở hai đầu bus.
4. Khởi động ba board và quan sát Expressions/Live Expressions.

### Tester

Mặc định `auto_poll = 1`. Đặt `auto_poll = 0` để kiểm thử thủ công, sau đó thay đổi `request`:

| request | Chức năng | Biến quan sát |
|---|---|---|
| 1 | Đọc RPM | engine_rpm |
| 2 | Đọc nhiệt độ | coolant_temp |
| 3 | Đọc DTC Engine | engine_dtc_count, engine_dtc_code, engine_dtc_code2 |
| 4 | Đọc DTC Temp | temp_dtc_count, temp_dtc_code |
| 5 | Xóa DTC Engine | clear_ok, mode04_count |
| 6 | Xóa DTC Temp | clear_ok, mode04_count |
| 7 | Đọc throttle | engine_throttle |

Các biến giám sát: `tx_count`, `rx_count`, `tx_fail`, `obd_invalid`, `last_nrc`, `esr`, `tec`, `rec`, `eng_err_code`, `eng_err_dtc`, `tmp_err_code`, `tmp_err_dtc`.

### ECU Engine

Quan sát `adc_raw_avg`, `motor_speed`, `pwm_ccr_val`, `enc_pulses_window`, `rpm_measured`, `rpm_filtered`, `com_rx_count`, `com_tx_count`, `com_tx_fail`.

Các cờ `sim_fault_pot_open`, `sim_fault_enc_lost`, `sim_fault_misfire` dùng để kích hoạt lỗi giả lập.

### ECU Temp

Quan sát `temperature`, `sensor_ok`, `bme_ready`, `dtc`, `rx_count`, `tx_count`.

## 8. Test cases đề xuất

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
