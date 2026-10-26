# Lộ Trình Nâng Cấp Thuật Toán & Trạm Giám Sát HC-05 (Khi Nhận Phần Cứng)

> **Dự án**: Micromouse Tốc Độ Cao – Điều Khiển Tự Hành & Giám Sát Telemetry  
> **Tài liệu**: Kế hoạch kiểm thử & Nâng cấp thuật toán chuyên sâu  
> **Phiên bản Firmware**: `v2.4-wasd-gamepad`  
> **Cập nhật ngày**: 19/10/2026  

---

## 1. Bối Cảnh Thực Tế & Bản Chất Sân Thi Đấu

Khác với cuộc thi Micromouse cổ điển (mê cung tường gỗ khép kín), bài toán thực tế của bạn có các đặc thù:
1. **Mặt sàn thi đấu**: Ván ép sơn trắng/xám, ranh giới và làn đường được kẻ bằng **băng dính đen $19\text{ mm}$**.
2. **Chướng ngại vật**: Các khối hộp lập phương màu đen ($10 \times 10 \times 10\text{ cm}$) bố trí trên sa bàn.
3. **Thực tế vs Mô phỏng (Sim)**:
   - Trong mô phỏng, độ bám bánh xe là lý tưởng, không có trượt dọc (slip) hay trượt ngang (drift).
   - Trên sàn thực tế 1:1, độ nhám sàn, bụi bẩn, độ mòn lốp cao su, sự thay đổi ánh sáng đèn hội trường và sai số lắp ráp cơ khí sẽ tạo ra sai lệch tích lũy.
   - **Vật cản ngẫu nhiên**: Có những khối hộp được biết trước theo sơ đồ, nhưng trong lượt thi đấu thực tế sẽ có những vật cản ngẫu nhiên xuất hiện trên đường chạy.
   - **Chiến lược Hybrid**: Kết hợp giữa **Golden Path (đường cơ sở tối ưu toàn cục)** và **Cảm biến thời gian thực (Local Reactive Obstacle Avoidance)**.

---

## 2. Tổng Hợp Các Quyết Định Thuật Toán Chuyên Sâu

### 2.1. Cảm biến dò Line Everlight ITR1502SR40A/TR8 (Khoảng cách sàn $2.4\text{ mm}$)
- **Vị trí quang học**: Khoảng cách $2.4\text{ mm}$ từ mặt thấu kính tới sàn nằm ở điểm cực nhạy của cảm biến (vùng làm việc khuyến nghị $1.0 \dots 6.0\text{ mm}$, độ nhạy đạt $\approx 80\%$ giá trị đỉnh $I_C$).
- **Hiện trạng Firmware**: Đang sử dụng đọc ADC 2 kênh (`LINE_LEFT`, `LINE_RIGHT`) qua thuật toán ngưỡng trễ động (dynamic hysteresis thresholding).
- **Thuật toán nâng cấp khi có phần cứng**:
  1. **Ước lượng vị trí trung tâm bằng trọng số (Weighted Average / Center of Mass)**:
     $$e_{\text{line}} = \frac{\sum_{i=1}^{N} (w_i \cdot ADC_i)}{\sum_{i=1}^{N} ADC_i}$$
     Giúp biến đổi giá trị quang phản xạ thô thành sai số khoảng cách liên tục ($\text{mm}$) thay vì chỉ nhận diện 0/1.
  2. **Tự động cân bằng nền động (Dynamic Ground Baseline Auto-Calibration)**:
     - Khi bật nguồn ở chế độ `ST_ARMED`, xe đứng yên hoặc rê nhẹ qua vạch đen: tự động ghi nhận $ADC_{\text{white}}$ (sàn trắng) và $ADC_{\text{black}}$ (băng dính đen).
     - Loại bỏ hoàn toàn ảnh hưởng của độ sáng đèn hội trường hoặc thay đổi pin.
  3. **Bộ lọc thông thấp số EMA (Exponential Moving Average)**:
     - Triệt tiêu tần số nhiễu $100\text{ Hz} / 120\text{ Hz}$ từ ánh sáng đèn huỳnh quang/LED trần.

---

### 2.2. Tránh Vật Cản Ngẫu Nhiên bằng Cụm 4 ToF (VL53L0X)
- **Cấu hình phần cứng**:
  - 4 cảm biến: Diag-L ($+45^\circ$), Front-L ($+10^\circ$), Front-R ($-10^\circ$), Diag-R ($-45^\circ$).
  - Đọc burst 13 byte trực tiếp qua $I^2C$ ở tần số $50\text{ Hz}$ ($20\text{ ms}$ budget).
  - Lọc nhiễu chất lượng tia: `STATUS_GOOD == 11` và `Signal Rate >= 13 MCPS`.
- **Phân loại vật cản thông minh (Known vs Unknown Obstacle)**:
  - *Vật cản tĩnh (Static Map)*: Khi xe chạy sát vật cản đã biết theo Golden Path (khoảng cách có thể tới $50\text{ mm}$), hệ thống so khớp tia ToF với bản đồ tĩnh `tof_ray_hits_static()` $\to$ **Không phanh nhầm**.
  - *Vật cản ngẫu nhiên (Unknown Obstacle)*: Bất kỳ vật cản nào xuất hiện bất ngờ mà bản đồ tĩnh không có, khi ToF đo được dưới $110\text{ mm}$ (`TOF_UNKNOWN_HALT_MM`), hệ thống sẽ lập tức kích hoạt `safety_guard_tof_unknown()` để phanh dừng cách vật cản $30\text{ mm}$.
- **Thuật toán nâng cấp sắp tới**:
  - Tích hợp **Dynamic Local Replanner**: Khi gặp vật cản ngẫu nhiên chặn vạch, xe dừng lại, quét góc ToF để tìm khoảng trống bên trái/phải, tính đường lách vòng cung qua vật cản rồi nhập lại vạch an toàn.

---

### 2.3. So Sánh: Golden Path (Pure Pursuit) vs A* Grid Planner

| Tiêu chí | Golden Path + Pure Pursuit | A* Grid Planner |
| :--- | :--- | :--- |
| **Bản chất** | Đường cong tối ưu hóa trước dạng mượt (G2 continuous) | Tìm đường theo lưới ô vuông rời rạc (Grid cells) |
| **Tài nguyên STM32** | Cực nhẹ (bảng lookup tọa độ $s, x, y, \theta$), không tốn RAM | Tốn nhiều RAM ma trận ô ($16\times 16$ hoặc $30\times 30$), chiếm thời gian CPU tìm kiếm Node |
| **Tốc độ di chuyển** | Rất cao, ôm cua mượt, không giật góc | Xe phải bẻ góc giật nếu không có thêm bộ làm mịn Bézier/Dubins |
| **Độ thích ứng** | Tối ưu khi bản đồ tĩnh và đã biết trước | Cực mạnh khi môi trường thay đổi liên tục |
| **Chiến lược tối ưu** | **Sử dụng làm quỹ đạo chuẩn chính (Primary Path)** cho Run 2 | **Sử dụng làm bộ lập kế hoạch cục bộ (Local Replanner)** khi ToF phát hiện vật cản ngẫu nhiên |

---

### 2.4. Đánh Giá Chip: STM32F411CEU6 vs STM32F411CE

| Thông số | STM32F411CEU6 (Hiện tại trên PCB Carrier V3) | STM32F411CE (Phương án nâng cấp tương lai) |
| :--- | :--- | :--- |
| **Lõi CPU** | Arm Cortex-M4 @ 100 MHz | Arm Cortex-M4 @ 100 MHz |
| **FPU (Phần cứng tính số thực)** | Có (Single-precision Hardware FPU) | Có (Single-precision Hardware FPU) |
| **Flash / RAM** | 256 KB Flash / 64 KB RAM | 512 KB Flash / 128 KB RAM |
| **Mức độ chiếm dụng hiện tại** | **15.5% Flash (40.6 KB), 5.5% RAM (3.6 KB)**, CPU rảnh $> 75\%$ | Dư thừa tài nguyên cho robot vi sai |
| **Khuyến nghị** | **Giữ nguyên 100% cho bo mạch Carrier V3**. Hoàn toàn dư sức chạy PID 200Hz, Odometry, Pure Pursuit, ToF voting và Telemetry. | Chỉ nâng cấp lên F411CE nếu trong tương lai muốn tích hợp SLAM 2D lidar hoặc camera xử lý ảnh. |

---

## 3. Kiến Trúc Trạm Đo & Giám Sát Telemetry Qua Bluetooth HC-05

```mermaid
flowchart LR
    subgraph Micromouse ["Micromouse STM32F411"]
        Sensors["4x ToF + 2x ITR1502 + MPU6050"] --> Hub["Sensor Hub"]
        Hub --> FSM["App FSM (100Hz)"]
        FSM --> HC05_TX["HC-05 TX (115200 bps)"]
        HC05_RX["HC-05 RX"] --> FSM
    end

    subgraph WirelessLink ["Bluetooth SPP Link"]
        HC05_TX -. "P, R, O packets (20-50Hz)" .-> PC_RX
        PC_TX -. "W/A/S/D, 1-9, M, X" .-> HC05_RX
    end

    subgraph GroundStation ["Ground Station (PC / Laptop)"]
        PC_RX["Virtual COM Port"] --> TelemetryEngine["Live Telemetry Engine"]
        TelemetryEngine --> CSVLog["telemetry_YYYYMMDD.csv"]
        TelemetryEngine --> HUD["Arcade HUD Dashboard"]
        Gamepad["Xbox 360 USB Gamepad"] --> GamepadTool["gamepad_controller.py"]
        GamepadTool --> PC_TX["Serial Stream (50ms)"]
    end
```

### 3.1. Đánh giá độ ổn định của HC-05
- **Băng thông**: Baudrate $115200\text{ bps} \approx 11.5\text{ KB/s}$. 
- **Lưu lượng thực tế**: Gói tin Telemetry ($40\text{ bytes}$) gửi ở $20\text{ Hz}$ chỉ tiêu tốn $\approx 800\text{ bytes/s}$ ($< 8\%$ công suất kênh).
- **Độ trễ truyền nhận**: Dưới $5\text{ ms}$, đáp ứng tức thời cho tay cầm điều khiển và an toàn phanh khẩn cấp.

### 3.2. Phương thức phối hợp chẩn đoán giữa Người dùng & AI (Antigravity)
Khi bạn chạy xe thực tế trên sàn 1:1, **bạn không cần phải đoán hay miêu tả xe đang lắc thế nào**:
1. **Bạn cung cấp**:
   - Chụp 1 bức ảnh tổng thể map 1:1 đã dán băng dính và đặt vật cản.
   - Chạy xe và gửi file log CSV sinh ra từ `firmware/tools/live_telemetry.py` hoặc `firmware/tools/gamepad_controller.py`.
2. **AI phân tích**:
   - AI đọc trực tiếp file CSV log, phân tích từng mili-giây: sai số bám vạch, độ trôi góc con quay hồi chuyển Gyro, khoảng cách 4 ToF khi đi qua từng khúc cua.
   - Tự động phát hiện bánh nào bị trượt, góc nào cảm biến bị điểm mù, và đề xuất điều chỉnh $K_p, K_d$ hoặc bán kính cua chính xác từng con số.

---

## 4. Danh Mục Công Việc Cần Thực Hiện Khi Nhận Phần Cứng (Hardware Checklist)

```mermaid
flowchart TD
    Step1["Bước 1: Smoke Test & Kiểm Tra Nguồn (Power-on Safety)"] --> Step2["Bước 2: Hiệu Chuẩn Cảm Biến Quang ITR1502 (2.4mm)"]
    Step2 --> Step3["Bước 3: Lái Thử Bằng Gamepad & Kiểm Tra HC-05 (Run 1 Mapping)"]
    Step3 --> Step4["Bước 4: Hiệu Chuẩn Odometry Bánh Xe & Gyro MPU-6050"]
    Step4 --> Step5["Bước 5: Tinh Chỉnh Vòng Điều Khiển PID & Pure Pursuit (Run 2)"]
    Step5 --> Step6["Bước 6: Thử Nghiệm Vật Cản Ngẫu Nhiên & Ngắt An Toàn ToF"]
```

### Giai đoạn 1: Đo kiểm tĩnh & Nạp Firmware (Smoke Test)
- [ ] Dùng đồng hồ VOM kiểm tra ngắn mạch giữa đường $V_{\text{BAT}}$, $5\text{V}$, $3.3\text{V}$ và `GND` trước khi cấp pin 2S.
- [ ] Đo điện áp đầu ra mạch nguồn buck/LDO đảm bảo ổn định $3.3\text{V} \pm 0.05\text{V}$.
- [ ] Kết nối ST-Link nạp file `mircomouse.elf`, kiểm tra LED báo hiệu nhấp nháy đúng chu kỳ.

### Giai đoạn 2: Đo kiểm & Hiệu chuẩn cảm biến ITR1502 ở độ cao $2.4\text{ mm}$
- [ ] Đặt xe lên bề mặt sàn trắng, mở serial terminal (hoặc `live_telemetry.py`), ghi nhận $ADC_{\text{white}}$.
- [ ] Rê cảm biến đè lên vạch băng dính đen $19\text{ mm}$, ghi nhận $ADC_{\text{black}}$.
- [ ] Tính toán tỷ số tương phản:
  $$\text{Contrast Ratio} = \frac{ADC_{\text{white}} - ADC_{\text{black}}}{ADC_{\text{white}}}$$
  (Yêu cầu đạt $> 65\%$ để đảm bảo phát hiện vạch tin cậy).
- [ ] Kích hoạt thuật toán trọng số Center-of-Mass và xác nhận giá trị trả về tăng/giảm tuyến tính khi rê ngang qua vạch.

### Giai đoạn 3: Ghép đôi Bluetooth & Lái thử bằng Gamepad USB
- [ ] Cắm HC-05, ghép đôi Bluetooth với máy tính (thường nhận diện cổng `COM4` hoặc `COM5`).
- [ ] Cắm tay cầm Xbox 360 vào laptop, chạy lệnh:
  ```powershell
  python firmware/tools/gamepad_controller.py
  ```
- [ ] Dùng cần Analog gạt tiến/lùi/rẽ, kiểm tra động cơ quay đúng chiều bánh trái/phải.
- [ ] Thử nghiệm phím Handbrake (nút B) và đổi cấp số tốc độ từ số 1 ($4\text{ cm/s}$) đến số 9 ($36\text{ cm/s}$).
- [ ] Kiểm tra phản hồi phanh tự động khi ngắt kết nối (Dead-man switch 1000ms).

### Giai đoạn 4: Hiệu chuẩn Odometry & IMU MPU-6050
- [ ] **Hiệu chuẩn khoảng cách di chuyển thẳng**:
  - Đặt xe chạy thẳng đúng $1.0\text{ m}$ (100 cm).
  - So sánh giá trị Odometry hiển thị trên HUD (`Pose X`) với thước dây thực tế.
  - Tinh chỉnh hằng số `WHEEL_RADIUS_CM` nếu có sai lệch đường kính lốp lún.
- [ ] **Hiệu chuẩn góc quay (Track Gauge)**:
  - Cho xe quay tại chỗ đúng 10 vòng ($3600^\circ$).
  - Đối chiếu số xung encoder và góc Gyro tích lũy để tinh chỉnh `WHEEL_TRACK_CM`.
- [ ] **Hiệu chuẩn Bias Gyro**:
  - Đặt xe đứng yên 3 giây khi khởi động để MPU-6050 tự bù zero-drift.

### Giai đoạn 5: Tinh chỉnh bộ điều khiển bám đường (Run 2)
- [ ] Cho xe chạy tự hành với tốc độ thấp ($15\text{ cm/s}$) theo Golden Path.
- [ ] Bật `live_telemetry.py` để ghi log sai số lệch làn `cross_track` (mm).
- [ ] Điều chỉnh thông số khoảng cách nhìn trước Pure Pursuit (`LOOKAHEAD_MIN_CM`, `LOOKAHEAD_MAX_CM`) để triệt tiêu hiện tượng đảo đuôi xe (hunting/oscillation).
- [ ] Tăng dần vận tốc cruise lên $28\text{ cm/s}$ và kiểm tra độ bám vạch ở các góc cua $90^\circ$ và $180^\circ$.

### Giai đoạn 6: Kiểm thử tránh vật cản ToF
- [ ] Đặt 1 khối hộp màu đen cố định đúng vị trí trên sa bàn $\to$ Xe phải chạy lướt qua mà không phanh nhầm.
- [ ] Đặt 1 khối hộp màu đen bất ngờ trên đường chạy $\to$ Cụm ToF phải phát hiện trước $110\text{ mm}$ và phanh dừng khẩn cấp cách vật cản $30\dots 40\text{ mm}$, đồng thời phát còi/LED báo hiệu.
