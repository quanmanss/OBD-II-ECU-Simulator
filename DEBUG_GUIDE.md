# Hướng dẫn Debug, Cấu hình Expressions và Kiểm thử OBD-II

Tài liệu hướng dẫn chi tiết cách nạp firmware, thiết lập cửa sổ **Expressions** trên **S32 Design Studio** (và **Live Expressions** trên **STM32CubeIDE**), cùng quy trình kiểm thử đầy đủ giao tiếp CAN và phát hiện mã lỗi OBD-II cho hệ thống 3 ECU.

---

## 1. Tổng quan phần cứng & kết nối trước khi Debug

Hệ thống gồm **4 node** nối chung bus **CAN 500 kbps** (CANH–CANH, CANL–CANL, chung GND, có 2 điện trở đầu cuối 120 Ω):

| Node | Vi điều khiển | Project trong Repo | Vai trò & Ngoại vi chính |
|---|---|---|---|
| **Master** | NXP S32K144 | `S32_master` | OBD-II Tester (`PTE4 = CAN_RX`, `PTE5 = CAN_TX`) |
| **Slave 1** | STM32F103C8T6 | `ECU_ENGINE` | Giả lập động cơ: biến trở ga (`PA1`), PWM 1 kHz sang L9110S (`TIM2_CH1`), encoder quang 20 khe (`PB6`) |
| **Slave 2** | STM32F103C8T6 | `ECU_TEMP` | Giả lập cảm biến nhiệt độ: BME680 qua `I2C1` (địa chỉ `0x76`) |
| **Slave 3** | STM32F103C8T6 | `ECU_TFT` | Cụm hiển thị HMI cảm ứng: TFT ILI9341 `240×320` + XPT2046 (`SPI1`), CAN1 (`PA11/PA12`) |

### Nạp firmware mới (khi vừa sửa hoặc cập nhật code)
1. **STM32CubeIDE (`ECU_ENGINE` và `ECU_TEMP`):**
   - Chọn project ở cột trái → nhấn **`F5`** (Refresh) nếu vừa sửa file từ bên ngoài IDE.
   - Bấm **Build** (`Ctrl + B`) → đảm bảo `0 errors`.
   - Cắm ST-Link → bấm **Run** (tam giác xanh lá) để nạp xuống board.
2. **S32 Design Studio (`S32_master`):**
   - Nếu đang mở phiên Debug cũ, bấm **Terminate** (ô vuông đỏ) để đóng trước.
   - Chọn project `S32_master` → nhấn **`F5`** (Refresh) → bấm **Build** (`Ctrl + B`).
   - Bấm **Debug** (biểu tượng con bọ) để nạp xuống S32K144 và mở giao diện Debug.
   - Khi con trỏ dừng ở đầu `main()`, bấm **Resume (`F8`)** (tam giác xanh lá) để bắt đầu chạy.

---

## 2. Cấu hình cửa sổ `Expressions` trên S32 Design Studio

### 2.1. Cách thêm biến vào `Expressions`
1. Mở tab **Expressions** ở khung bên phải *(nếu chưa thấy: vào menu **Window → Show View → Expressions**)*.
2. Bấm vào dòng **`+ Add new expression`** ở cuối bảng, nhập chính xác tên biến rồi nhấn **Enter**.
3. **Cách đổi sang dạng Hex để đọc mã DTC trực quan:**
   - Khi phiên Debug **đang chạy và ở trạng thái Pause (Suspend)** (cột `Value` đã hiện số), chuột phải vào biến cần đổi → chọn **Number Format → Hex**.
   - *(Lưu ý: Nếu phiên Debug đang tắt hoặc cột `Value` đang trống thì menu `Number Format` sẽ không xuất hiện.)*

### 2.2. Danh sách các biến nên thêm trên `S32_master`

#### Nhóm 1: Giám sát truyền nhận & sức khỏe mạng CAN
| Tên biến | Kiểu | Định dạng khuyên dùng | Ý nghĩa |
|---|---|---|---|
| `tx_count` | `uint32_t` | Decimal | Tổng số khung CAN Master đã gửi thành công |
| `rx_count` | `uint32_t` | Decimal | Tổng số khung CAN Master nhận được (gồm cả phản hồi OBD và gói báo lỗi `0x081`/`0x082`) |
| `tx_fail` | `uint32_t` | Decimal | Số lần gửi thất bại (bình thường phải bằng `0`) |
| `obd_invalid` | `uint32_t` | Decimal | Số phản hồi OBD không hợp lệ hoặc NRC `0x7F` (vd cảm biến BME680 lỗi trả NRC `0x22`) |
| `tec` | `uint8_t` | Decimal | Transmit Error Counter của FlexCAN (bình thường `0`) |
| `rec` | `uint8_t` | Decimal | Receive Error Counter của FlexCAN (bình thường `0`) |
| `esr` | `uint32_t` | Hex | Thanh ghi trạng thái lỗi FlexCAN (`CAN0->ESR1`) |

#### Nhóm 2: Dữ liệu thời gian thực (OBD-II Mode 01)
| Tên biến | Kiểu | Định dạng khuyên dùng | Ý nghĩa |
|---|---|---|---|
| `engine_rpm` | `uint16_t` | Decimal | Tốc độ quay động cơ từ Slave 1 (PID `0x0C`, đơn vị RPM) |
| `engine_throttle` | `uint8_t` | Decimal | Độ mở bướm ga từ biến trở Slave 1 (PID `0x11`, `0..100%`) |
| `coolant_temp` | `int16_t` | Decimal | Nhiệt độ từ BME680 của Slave 2 (PID `0x05`, đơn vị °C) |
| `engine_mil` | `uint8_t` | Decimal | Trạng thái đèn báo lỗi động cơ (`1` = có DTC, `0` = bình thường) |
| `temp_mil` | `uint8_t` | Decimal | Trạng thái đèn báo lỗi cảm biến nhiệt độ (`1` = có DTC, `0` = bình thường) |

#### Nhóm 3: Điều khiển gửi lệnh OBD
| Tên biến | Kiểu | Định dạng khuyên dùng | Ý nghĩa |
|---|---|---|---|
| `auto_poll` | `uint8_t` | Decimal | `1`: Tự hỏi luân phiên 2 Slave (~210 ms/chu kỳ) + tự đồng bộ Mode 03; `0`: Chỉ gửi tay qua `request` |
| `request` | `uint8_t` | Decimal | Nhập số `1..7` để gửi lệnh OBD thủ công (gửi xong tự về `0`) |
| `clear_ok` | `uint8_t` | Decimal | Đổi thành `1` khi nhận được phản hồi xóa DTC thành công (`0x44`) |
| `last_nrc` | `uint8_t` | **Hex** | Mã lỗi từ chối gần nhất khi nhận khung `0x7F` (vd `0x22` = điều kiện cảm biến chưa sẵn sàng) |

#### Nhóm 4: Báo lỗi chủ động (Event-driven `0x081` / `0x082`) và DTC đã lưu (Mode 03)
| Tên biến | Kiểu | Định dạng khuyên dùng | Ý nghĩa |
|---|---|---|---|
| `eng_err_code` | `uint8_t` | **Hex** | Mã lỗi **đang xảy ra** của ECU Engine (`0x01..0x04`; `0x0` = hết lỗi hiện tại) |
| `eng_err_dtc` | `uint16_t` | **Hex** | Mã DTC 16-bit **đang xảy ra** nhận từ gói `0x081` |
| `engine_dtc_count` | `uint8_t` | Decimal | Tổng số mã DTC đang được lưu trong bộ nhớ ECU Engine |
| `engine_dtc_code` | `uint16_t` | **Hex** | Mã DTC thứ 1 đọc từ ECU Engine (Mode 03) |
| `engine_dtc_code2` | `uint16_t` | **Hex** | Mã DTC thứ 2 đọc từ ECU Engine (khi có ≥ 2 lỗi cùng lúc) |
| `tmp_err_code` | `uint8_t` | **Hex** | Mã lỗi **đang xảy ra** của ECU Temp (`0x01` mất cảm biến, `0x02` quá nhiệt; `0x0` = bình thường) |
| `tmp_err_dtc` | `uint16_t` | **Hex** | Mã DTC 16-bit **đang xảy ra** nhận từ gói `0x082` |
| `temp_dtc_count` | `uint8_t` | Decimal | Tổng số mã DTC đang được lưu trong bộ nhớ ECU Temp |
| `temp_dtc_code` | `uint16_t` | **Hex** | Mã DTC đọc từ ECU Temp (Mode 03) |
| `tft_err_code` | `uint8_t` | **Hex** | Mã lỗi **đang xảy ra** của Slave 3 ECU TFT (`0x01..0x05`; `0x0` = bình thường) |
| `tft_err_dtc` | `uint16_t` | **Hex** | Mã DTC 16-bit **đang xảy ra** nhận từ gói `0x083` |
| `tft_mil` | `uint8_t` | Decimal | Trạng thái MIL của Slave 3 ECU TFT |
| `tft_dtc_count` | `uint8_t` | Decimal | Tổng số mã DTC đang lưu trong Slave 3 ECU TFT |
| `tft_dtc_code` | `uint16_t` | **Hex** | Mã DTC thứ 1 đọc từ Slave 3 (`0x7EA` Mode 03) |
| `tft_dtc_code2` | `uint16_t` | **Hex** | Mã DTC thứ 2 đọc từ Slave 3 (`0x7EA` Mode 03) |

> **Lưu ý:** Không thêm biến `dtc_list` vào `Expressions` vì đây là biến `static` nội bộ chưa gọi ở `main.c`, bản `Release_FLASH` tối ưu hóa bỏ đi nên sẽ hiện `Error`.

### 2.3. Bảng quy đổi nhanh mã lỗi OBD-II (Hex ↔ Decimal)

| Mã OBD-II | Giá trị Hex | Giá trị Decimal | Byte 0 (`*_err_code`) | ECU nguồn | Mô tả lỗi |
|---|---|---|---|---|---|
| **P0122** | `0x0122` | `290` | `0x01` | ECU Engine | Lỗi hở / điện áp thấp biến trở ga |
| **P0335** | `0x0335` | `821` | `0x02` | ECU Engine | Mất tín hiệu cảm biến tốc độ (Encoder) |
| **P0300** | `0x0300` | `768` | `0x03` | ECU Engine | Kẹt trục động cơ / mất xung / misfire |
| **P0219** | `0x0219` | `537` | `0x04` | ECU Engine | Động cơ quá tốc độ (> 1350 RPM) |
| **P0115** | `0x0115` | `277` | `0x01` | ECU Temp | Mất kết nối / lỗi cảm biến BME680 |
| **P0217** | `0x0217` | `535` | `0x02` | ECU Temp | Quá nhiệt độ (> 35°C – ngưỡng test an toàn) |
| **B1000** | `0x9000` | `36864` | `0x01` | ECU TFT | Lỗi màn hình TFT ILI9341 (`sim_fault_tft_display`) |
| **B1001** | `0x9001` | `36865` | `0x02` | ECU TFT | Lỗi / kẹt cảm ứng XPT2046 (> 5s hoặc `sim_fault_tft_touch`) |
| **U0100** | `0xC100` | `49408` | `0x03` | ECU TFT | Mất kết nối CAN với ECU 1 Engine (≥ 2.5s) |
| **U0101** | `0xC101` | `49409` | `0x04` | ECU TFT | Mất kết nối CAN với ECU 2 Temp (≥ 2.5s) |
| **U0073** | `0xC073` | `49267` | `0x05` | ECU TFT | Lỗi CAN Bus-Off (`CAN_ESR_BOFF`) |

---

## 3. Cách gửi lệnh OBD thủ công bằng biến `request`

Hệ thống mặc định chạy với `auto_poll = 1` (tự động hỏi RPM, Throttle, Temp mỗi 70 ms và tự đồng bộ Mode 03 khi khởi động + mỗi ~1.5 giây). Bạn **không cần tắt `auto_poll`** khi muốn gửi lệnh tay, vì `main.c` luôn ưu tiên xử lý `request != 0`.

### Bảng giá trị `request`
| `request` | Chức năng | CAN ID gửi | OBD Mode / PID | Biến quan sát kết quả |
|---|---|---|---|---|
| `1` | Đọc tốc độ động cơ (RPM) | `0x7E0` | Mode `0x01`, PID `0x0C` | `engine_rpm` |
| `2` | Đọc nhiệt độ BME680 | `0x7E1` | Mode `0x01`, PID `0x05` | `coolant_temp` |
| `3` | Đọc danh sách DTC Engine | `0x7E0` | Mode `0x03` | `engine_dtc_count`, `engine_dtc_code`, `engine_dtc_code2` |
| `4` | Đọc danh sách DTC Temp | `0x7E1` | Mode `0x03` | `temp_dtc_count`, `temp_dtc_code` |
| `5` | Xóa toàn bộ DTC Engine | `0x7E0` | Mode `0x04` | `clear_ok = 1`, `engine_dtc_count = 0`, `engine_dtc_code = 0` |
| `6` | Xóa toàn bộ DTC Temp | `0x7E1` | Mode `0x04` | `clear_ok = 1`, `temp_dtc_count = 0`, `temp_dtc_code = 0` |
| `7` | Đọc độ mở bướm ga (%) | `0x7E0` | Mode `0x01`, PID `0x11` | `engine_throttle` |
| `8` | Đọc danh sách DTC TFT (Slave 3) | `0x7E2` | Mode `0x03` | `tft_dtc_count`, `tft_dtc_code`, `tft_dtc_code2` |
| `9` | Xóa toàn bộ DTC TFT (Slave 3) | `0x7E2` | Mode `0x04` | `clear_ok = 1`, `tft_dtc_count = 0`, `tft_dtc_code = 0` |

### Thao tác sửa `request` trên S32DS
1. Bấm nút **Suspend / Pause** (2 gạch dọc màu vàng trên thanh công cụ).
2. Bấm đúp vào ô **Value** của dòng `request`, nhập số mong muốn (vd `5`) rồi nhấn **Enter**.
3. Bấm **Resume (`F8`)** (tam giác xanh lá) cho chạy khoảng **1 giây**.
4. Bấm **Pause** lại để đọc giá trị mới (`request` sẽ tự quay về `0`).

---

## 4. Kịch bản kiểm thử (Test Cases) chi tiết

> **Nguyên tắc quan trọng khi test:** Luôn giữ S32K144 ở trạng thái **Resume (`F8` – đang chạy)** trong lúc bạn tạo lỗi trên phần cứng (vặn biến trở, giữ motor, rút cảm biến...), sau đó mới bấm **Pause** để quan sát giá trị cập nhật trong `Expressions`.

### Test 1: Kiểm tra kết nối CAN và Live Data (Mode 01)
1. Bấm **Resume (`F8`)** trên S32DS.
2. Vặn biến trở ga trên Slave 1 từ thấp lên mức trung bình (khoảng 30–50%).
3. Bấm **Pause** kiểm tra:
   - `tx_count` và `rx_count` tăng đều, `tx_fail = 0`, `tec = 0`, `rec = 0`.
   - `engine_throttle` khớp vị trí biến trở (`0..100`), `engine_rpm` hiển thị tốc độ quay thực tế.
   - `coolant_temp` hiển thị nhiệt độ phòng (~25–32°C).

---

### Test 2: Lỗi quá tốc độ `P0219` (ECU Engine – phần cứng)
1. Bấm **Resume (`F8`)**, vặn biến trở tăng ga sao cho **`engine_rpm > 1350`**.
2. Giữ nguyên mức ga > 1350 RPM trong 1–2 giây rồi bấm **Pause**:
   - **Lỗi hiện tại (`0x081`):** `eng_err_code = 0x4`, `eng_err_dtc = 0x219` (`537`).
   - **DTC đã lưu (Mode 03):** `engine_dtc_count = 1`, `engine_dtc_code = 0x219`, `engine_mil = 1`.
3. **Kiểm tra trạng thái khi hạ ga (phân biệt Active Error và Stored DTC):**
   - Bấm **Resume (`F8`)**, vặn giảm ga xuống **`engine_rpm < 1300`**, chờ 1 giây rồi bấm **Pause**:
   - `eng_err_code = 0x0`, `eng_err_dtc = 0x0` *(lỗi hiện tại đã tự tắt)*.
   - `engine_dtc_count = 1`, `engine_dtc_code = 0x219` *(lịch sử DTC vẫn được lưu theo chuẩn OBD-II)*.

---

### Test 3: Lỗi kẹt trục / mất xung `P0300` & đa mã lỗi (ECU Engine – phần cứng)
1. *(Nếu muốn test 2 lỗi cùng lúc, không cần xóa `P0219` trước; nếu muốn test riêng `P0300`, gửi `request = 5` trước).*
2. Bấm **Resume (`F8`)**, vặn ga **`engine_throttle >= 30%`** đồng thời **giữ đứng đĩa/trục motor** (hoặc che/rút dây tín hiệu `PB6`) trong ít nhất **1.6 giây** *(không giữ lâu ở ga cao để tránh nóng motor/L9110S)*.
3. Bấm **Pause** ngay lúc đang giữ:
   - `engine_rpm = 0`, `engine_throttle >= 30`.
   - `eng_err_code = 0x3`, `eng_err_dtc = 0x300` (`768`).
   - Nếu trước đó chưa xóa `P0219`: `engine_dtc_count = 2`, `engine_dtc_code = 0x219`, `engine_dtc_code2 = 0x300`.
   - Nếu trước đó đã xóa: `engine_dtc_count = 1`, `engine_dtc_code = 0x300`.
4. Thả trục motor (hoặc hạ ga về 0) → bấm **Resume** 1 giây → **Pause**: `eng_err_code` và `eng_err_dtc` tự về `0`, các mã DTC vẫn lưu chờ Mode 04.

---

### Test 4: Xóa lỗi ECU Engine (Mode 04 – `request = 5`)
1. Đảm bảo động cơ đang ở trạng thái bình thường (`engine_rpm < 1300`, không bị kẹt trục).
2. Nhập **`request = 5`** → **Resume (`F8`)** 1 giây → **Pause**.
3. Kết quả mong đợi:
   - `clear_ok = 1`.
   - `engine_dtc_count = 0`, `engine_dtc_code = 0x0`, `engine_dtc_code2 = 0x0`, `engine_mil = 0`.
4. *(Test nâng cao)* Nếu gửi `request = 5` khi motor **vẫn đang quay > 1350 RPM**, sau 200 ms ECU Engine sẽ tự phát hiện lại và ghi lại `0x219`.

---

### Test 5: Giả lập lỗi cảm biến ECU Engine bằng `Live Expressions` (STM32CubeIDE)
Hai lỗi `P0122` (hở biến trở) và `P0335` (mất encoder) được mô phỏng trực tiếp bằng biến cờ trên STM32 Slave 1:
1. Nối ST-Link vào board STM32 Engine, chạy **Debug** project `OBD_simulation` trên STM32CubeIDE → bấm **Resume**.
2. Mở tab **Live Expressions** và thêm các biến:
   - Quan sát: `adc_raw_avg`, `motor_speed`, `pwm_ccr_val`, `enc_pulses_window`, `rpm_measured`, `rpm_filtered`, `com_rx_count`, `com_tx_count`.
   - Kích lỗi thủ công: `sim_fault_pot_open`, `sim_fault_enc_lost`, `sim_fault_misfire`.
3. Gán lần lượt từng biến bằng `1` (trong khi S32K144 đang chạy `Resume`):
   - `sim_fault_pot_open = 1`: Motor tự dừng (`pwm_ccr_val = 0`) → trên S32DS hiện `eng_err_code = 0x1`, `eng_err_dtc = 0x122`, `engine_dtc_code = 0x122`.
   - `sim_fault_enc_lost = 1`: trên S32DS hiện `eng_err_code = 0x2`, `eng_err_dtc = 0x335`, `engine_dtc_code = 0x335`.
   - `sim_fault_misfire = 1`: trên S32DS hiện `eng_err_code = 0x3`, `eng_err_dtc = 0x300`, `engine_dtc_code = 0x300`.
4. Gửi **`request = 5`** từ S32DS để xóa sạch DTC và tự động reset cả 3 cờ `sim_fault_*` về `0`.

---

### Test 6: Lỗi mất cảm biến `P0115` và quá nhiệt `P0217` (ECU Temp – BME680)
1. **Test mất cảm biến (`P0115`):**
   - Giữ S32 đang **Resume (`F8`)**.
   - **Rút dây I2C (SDA hoặc SCL)** của cảm biến BME680 ra khoảng **1 giây**, sau đó bấm **Pause**:
     - `tmp_err_code = 0x1`, `tmp_err_dtc = 0x115` (`277`).
     - `temp_dtc_count = 1`, `temp_dtc_code = 0x115`, `temp_mil = 1`.
     - `last_nrc = 0x22` và `obd_invalid` tăng (do Slave 2 từ chối trả nhiệt độ khi cảm biến hỏng).
   - Bấm **Resume (`F8`)**, **cắm lại dây BME680**, chờ ~1 giây rồi bấm **Pause**:
     - Slave 2 tự khởi tạo lại cảm biến → `coolant_temp` cập nhật lại bình thường.
     - `tmp_err_code = 0x0`, `tmp_err_dtc = 0x0`, nhưng `temp_dtc_code` vẫn lưu `0x115`.
   - Gửi **`request = 6`** (Mode 04 xóa DTC Temp) → `clear_ok = 1`, `temp_dtc_count = 0`, `temp_dtc_code = 0x0`.
2. **Test quá nhiệt (`P0217`):**
   - Giữ S32 đang **Resume (`F8`)**.
   - **Làm ấm cảm biến BME680** (áp tay hoặc sấy nhẹ) sao cho **`coolant_temp > 35`**, rồi bấm **Pause**:
     - `tmp_err_code = 0x2`, `tmp_err_dtc = 0x217` (`535`).
     - `temp_dtc_count = 1`, `temp_dtc_code = 0x217`, `temp_mil = 1`.
   - Chờ nhiệt độ hạ về `<= 35°C` → `tmp_err_code` và `tmp_err_dtc` tự về `0`.
   - Gửi **`request = 6`** để xóa lịch sử `0x217`.

---

### Test 7: Kiểm thử Slave 3 (`ECU_TFT` – HMI Cảm ứng & lỗi `0x083`/`0x7EA`)
1. **Hiển thị Live Data & 4 ô trạng thái:**
   - Cấp nguồn cả 4 node (nhớ để `TFT_DEMO_MODE = 0U` trong `ECU_TFT/Src/main.c`).
   - Màn hình **LIVE DATA** (`240×320`) cập nhật `RPM`, `SPEED`, `SENSOR TEMP` theo thời gian thực; 4 ô đáy **`CAN | ECU1 | ECU2 | ECU3`** sáng xanh.
2. **Duyệt & xóa DTC trên màn hình cảm ứng:**
   - Tạo lỗi ở ECU 1 (`P0219`/`P0300`) hoặc ECU 2 (`P0115`/`P0217`) → chạm tab **DIAGNOSTICS** → bấm `< PREV` / `NEXT >` kiểm tra danh sách lỗi.
   - Bấm nút **`CLEAR DTC`** → Slave 3 gửi Mode `0x04` thật lên CAN, DTC biến mất đồng thời trên TFT và S32DS.
3. **Giả lập lỗi của chính Slave 3 (`0x083`):**
   - **Lỗi cảm ứng `B1001` (`0x9001`):** Giữ ngón tay lên màn hình cảm ứng liên tục **> 5 giây** (hoặc đặt `sim_fault_tft_touch = 1` trong Live Expressions của `ECU_TFT`) → ô `ECU3` chuyển đỏ, S32DS nhận `tft_err_code = 0x2`, `tft_err_dtc = 0x9001`, `tft_dtc_code = 0x9001`, tab Diagnostics hiện `ECU 3 - HMI TFT / B1001`.
   - **Lỗi mất kết nối ECU (`U0100` / `U0101`):** Rút dây CAN hoặc nguồn của Slave 1 (hoặc Slave 2) quá **2.5 giây** → ô `ECU1` (hoặc `ECU2`) chuyển đỏ, S32DS nhận `tft_err_dtc = 0xC100` (`U0100`) hoặc `0xC101` (`U0101`).
   - **Xóa DTC Slave 3:** Bấm `CLEAR DTC` trên trang lỗi `ECU 3` của TFT hoặc gửi **`request = 9`** trên S32DS.

---

## 5. Xử lý nhanh các sự cố thường gặp

| Hiện tượng | Nguyên nhân | Cách khắc phục |
|---|---|---|
| Không thấy mục `Number Format` khi chuột phải vào biến | Phiên Debug đang tắt (cột `Value` trống) | Bấm chạy **Debug** trước, khi chương trình đang **Pause** mới chuột phải đổi `Number Format → Hex` |
| Hạ ga dưới 1300 RPM nhưng `engine_dtc_code` vẫn hiện `0x219` | Hành vi chuẩn của OBD-II (lịch sử DTC không tự xóa khi hết lỗi) | Kiểm tra `eng_err_code = 0` (đã hết lỗi hiện tại), sau đó gửi `request = 5` (Mode 04) để xóa lịch sử DTC |
| `dtc_list` báo `Error: Multiple errors reported...` | Biến `static` không dùng bị tối ưu bỏ | Xóa `dtc_list` khỏi `Expressions`, theo dõi `engine_dtc_code`, `engine_dtc_code2`, `temp_dtc_code` |
| `tx_fail` tăng, `tec` tăng, `rx_count = 0` | Lỗi vật lý đường CAN hoặc Slave chưa cấp nguồn | Kiểm tra CANH/CANL (không đảo chéo), 2 điện trở 120 Ω, dây GND chung và nguồn 3 board |
| Đã sửa code nhưng nạp xong hành vi không đổi | IDE chưa cập nhật file sửa từ bên ngoài hoặc chưa dừng phiên Debug cũ | Bấm **Terminate** (ô vuông đỏ) → chọn project → nhấn **`F5`** (Refresh) → **Build** → **Run/Debug** lại |
