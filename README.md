# OBD-II ECU Simulator over CAN Bus

## 1. Tổng quan dự án

Xây dựng hệ thống giả lập ECU ô tô hỗ trợ giao thức chẩn đoán OBD-II trên mạng CAN, sử dụng S32K144 và STM32.

Dự án tập trung vào phát triển CAN Driver mức thanh ghi (Register-level), giao tiếp giữa các ECU, quản lý mã lỗi chẩn đoán DTC và đánh giá độ tin cậy của hệ thống.

## 2. Kiến trúc hệ thống

| Thiết bị | Vai trò | Chức năng |
| S32K144 | OBD Tester | Gửi truy vấn, giải mã phản hồi, giám sát lỗi CAN và ECU |
| STM32 #1 | ECU Engine | Đọc RPM từ encoder, điều khiển servo, phát hiện lỗi động cơ |
| STM32 #2 | ECU Temp | Đọc nhiệt độ từ BME680, phát hiện lỗi cảm biến và quá nhiệt |

Hệ thống sử dụng hai cơ chế giao tiếp:

- **Request/Response:** Tester gửi truy vấn OBD-II và ECU trả về dữ liệu.
- **Event-driven:** ECU chủ động gửi bản tin khi phát sinh hoặc thay đổi trạng thái lỗi.

## 3. CAN Matrix

### Bản tin báo lỗi

| CAN ID | Message | TX | RX |
|---|---|---|---|
| 0x080 | TESTER_ERROR | S32 | All |
| 0x081 | ENGINE_ERROR | ECU Engine | All |
| 0x082 | TEMP_ERROR | ECU Temp | All |

### Bản tin OBD-II

| CAN ID | Message | TX | RX |
|---|---|---|---|
| 0x7DF | OBD_FUNCTIONAL_REQ | S32 | All ECU |
| 0x7E0 | OBD_REQ_ENGINE | S32 | ECU Engine |
| 0x7E1 | OBD_REQ_TEMP | S32 | ECU Temp |
| 0x7E8 | OBD_RES_ENGINE | ECU Engine | S32 |
| 0x7E9 | OBD_RES_TEMP | ECU Temp | S32 |

### Cấu trúc bản tin báo lỗi

| Byte | Nội dung |
|---|---|
| Byte 0 | Trạng thái lỗi: 0 – Inactive, 1 – Active |
| Byte 1 | DTC High Byte |
| Byte 2 | DTC Low Byte |
| Byte 3–7 | Reserved |

Đây là định dạng bản tin nội bộ do nhóm quy định, độc lập với bản tin OBD-II.

## 4. Các chức năng đã triển khai

### S32K144 – OBD Tester

- [x] Phát triển CAN Driver sử dụng thanh ghi FlexCAN.
- [x] Khởi tạo CAN, cấu hình bit timing.
- [x] Truyền nhận CAN ở Loopback Mode và Normal Mode.
- [x] Quản lý TX/RX Message Buffer.
- [x] Acceptance ID Filtering.
- [x] Giám sát TEC, REC và trạng thái lỗi CAN.
- [x] Tạo request OBD-II Mode 01, 03, 04.
- [x] Giải mã response từ từng ECU.
- [x] Phân biệt DTC của ECU Engine và ECU Temp.
- [ ] Hoàn thiện tiếp nhận bản tin báo lỗi chủ động.
- [ ] Tự động gửi request định kỳ.
- [ ] Phát hiện mất kết nối từng ECU bằng response timeout.
- [ ] Xử lý và kiểm thử phục hồi Bus-off.

### STM32 – ECU Temp

- [x] Giao tiếp cảm biến BME680 qua I2C.
- [x] Đọc và cập nhật nhiệt độ.
- [x] Phản hồi Mode 01 – PID 0x05.
- [x] Phát hiện lỗi mất kết nối cảm biến.
- [x] Lưu DTC khi phát hiện lỗi.
- [x] Phản hồi Mode 03 – đọc DTC.
- [x] Phản hồi Mode 04 – xóa DTC.
- [x] Triển khai logic phát hiện quá nhiệt.
- [x] Triển khai bản tin báo lỗi chủ động 0x082.
- [ ] Kiểm thử đầy đủ cơ chế báo lỗi chủ động.
- [ ] Quản lý nhiều DTC đồng thời.
- [ ] Phục hồi khi cảm biến mất kết nối hoặc khởi tạo thất bại.

### STM32 – ECU Engine

- [ ] Hoàn thiện đọc RPM từ encoder.
- [ ] Tích hợp điều khiển servo.
- [ ] Phản hồi Mode 01 – PID 0x0C.
- [ ] Phát hiện lỗi encoder.
- [ ] Phát hiện RPM vượt ngưỡng cho phép.
- [ ] Xây dựng cơ chế lưu và quản lý DTC.
- [ ] Phản hồi Mode 03 và Mode 04.
- [ ] Chủ động gửi bản tin ENGINE_ERROR – 0x081.
- [ ] Kiểm thử tích hợp với S32K144.

## 5. Kịch bản Debug

### 5.1. Truy vấn OBD-II từ S32K144

Thay đổi biến `request` trong cửa sổ Expressions của S32 Design Studio.

| request | Chức năng | Biến quan sát |
|---|---|---|
| 1 | Đọc RPM | engine_rpm |
| 2 | Đọc nhiệt độ | coolant_temp |
| 3 | Đọc DTC Engine | engine_dtc_code |
| 4 | Đọc DTC Temp | temp_dtc_code |
| 5 | Xóa DTC Engine | mode04_count |
| 6 | Xóa DTC Temp | mode04_count |

### 5.2. Kiểm thử lỗi ECU Temp

| Test case | Thao tác | Kết quả mong đợi |
|---|---|---|
| TC01 | Gửi request = 2 | Đọc đúng nhiệt độ |
| TC02 | Rút cảm biến BME680 | sensor_ok = 0, DTC = 0x0115 |
| TC03 | Gửi request = 4 | temp_dtc_count = 1 |
| TC04 | Cắm lại cảm biến | sensor_ok = 1, DTC vẫn được lưu |
| TC05 | Gửi request = 6 | Xóa DTC |
| TC06 | Gửi request = 4 | temp_dtc_count = 0 nếu lỗi đã hết |
| TC07 | Giả lập nhiệt độ trên 100°C | DTC = 0x0217 |
| TC08 | Rút cảm biến | Tự động gửi bản tin 0x082 báo lỗi |
| TC09 | Cắm lại cảm biến | Tự động gửi bản tin 0x082 báo hết lỗi |
| TC10 | Xóa DTC khi lỗi vẫn tồn tại | DTC được ghi nhận lại |

### 5.3. Kiểm thử lỗi ECU Engine

| Test case | Thao tác | Kết quả mong đợi |
|---|---|---|
| TC11 | Gửi request = 1 | Đọc đúng RPM |
| TC12 | Thay đổi tốc độ quay | RPM cập nhật tương ứng |
| TC13 | Giả lập lỗi encoder | ECU phát hiện và lưu DTC |
| TC14 | Giả lập RPM vượt ngưỡng | ECU ghi nhận lỗi |
| TC15 | Gửi request = 3 | Đọc DTC Engine |
| TC16 | Gửi request = 5 | Xóa DTC Engine |
| TC17 | Phát sinh lỗi Engine | Tự động gửi bản tin 0x081 |
| TC18 | Khắc phục lỗi Engine | Tự động gửi bản tin báo hết lỗi |

### 5.4. Kiểm thử CAN Driver và hệ thống

| Test case | Thao tác | Kết quả mong đợi |
|---|---|---|
| TC19 | Truyền nhận liên tục | Không sai lệch dữ liệu |
| TC20 | Gửi CAN ID ngoài filter | Không tiếp nhận bản tin |
| TC21 | Rút ECU Temp | Phát hiện response timeout |
| TC22 | Rút ECU Engine | Phát hiện response timeout |
| TC23 | Ngắt toàn bộ node nhận CAN | Giám sát TEC và trạng thái lỗi |
| TC24 | Kết nối lại ECU | Khôi phục giao tiếp |
| TC25 | Hai ECU cùng phát sinh lỗi | Tester nhận và phân biệt được lỗi |

Các biến Debug chính:

- tx_count: Số lần gửi thành công theo API.
- rx_count: Số bản tin nhận được.
- tx_fail: Số lần gửi thất bại.
- obd_invalid: Số response OBD không hợp lệ.
- TEC: Transmit Error Counter.
- REC: Receive Error Counter.
- ESR: Error Status Register.
- sensor_ok: Trạng thái cảm biến nhiệt độ.
- dtc: Mã lỗi đã lưu tại ECU.

## 6. Quản lý mã lỗi DTC

| DTC | Mô tả | ECU |
|---|---|---|
| P0115 – 0x0115 | Lỗi cảm biến nhiệt độ | ECU Temp |
| P0217 – 0x0217 | Quá nhiệt | ECU Temp |
| TBD | Lỗi encoder | ECU Engine |
| TBD | RPM vượt ngưỡng | ECU Engine |
| TBD | Mất kết nối ECU | Tester |

Phân biệt ba trạng thái:

- `current_error`: Lỗi đang tồn tại.
- `last_error`: Lỗi đã báo gần nhất, dùng để tránh gửi bản tin lặp.
- `dtc`: Lỗi đã lưu, phục vụ truy vấn Mode 03/04.

## 7. Công việc tiếp theo

### Giai đoạn 1 – Hoàn thiện ECU

- Hoàn thiện ECU Engine tương tự ECU Temp.
- Thống nhất danh sách mã lỗi DTC.
- Quản lý nhiều DTC trên mỗi ECU.
- Đồng bộ CAN Matrix giữa ba board.

### Giai đoạn 2 – Hoàn thiện Tester

- Tự động truy vấn RPM và nhiệt độ.
- Quản lý response timeout của từng ECU.
- Tiếp nhận bản tin ENGINE_ERROR và TEMP_ERROR.
- Phát bản tin TESTER_ERROR khi phát hiện lỗi hệ thống.
- Hoàn thiện cơ chế giám sát và phục hồi lỗi CAN.

### Giai đoạn 3 – Đánh giá hệ thống

- Đo thời gian đáp ứng request/response.
- Đo thời gian phát hiện và báo lỗi.
- Đánh giá tỷ lệ truyền nhận thành công.
- Kiểm thử hoạt động liên tục.
- Kiểm thử khả năng phục hồi sau sự cố.
- Xây dựng giao diện hiển thị thông tin chẩn đoán.

## 8. Công nghệ sử dụng

- Embedded C.
- S32K144 – ARM Cortex-M4.
- STM32F103 – ARM Cortex-M3.
- FlexCAN Register-level Driver.
- STM32 bxCAN và HAL.
- CAN Bus, OBD-II.
- I2C, BME680, Encoder, PWM.
- S32 Design Studio, STM32CubeIDE.

## 9. Trạng thái dự án

**Under Development**

Đã hoàn thành CAN Driver cơ bản, giao tiếp OBD-II và triển khai chức năng chẩn đoán trên ECU Temp. Đang tiếp tục hoàn thiện ECU Engine, cơ chế báo lỗi chủ động, giám sát hệ thống và kiểm thử độ tin cậy.

Dự án phục vụ mục đích nghiên cứu và học tập, chưa phải hệ thống ECU đạt chứng nhận tiêu chuẩn Automotive.
