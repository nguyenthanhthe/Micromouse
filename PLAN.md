# KẾ HOẠCH TỔNG THỂ DỰ ÁN MICROMOUSE UET (CẬP NHẬT V2.0)
## Chiến lược chuyển hướng: Tối ưu Phần cứng hiện có + Map Simulator & Path Planning

> **Dự án:** UET Micromouse  
> **Thư mục làm việc:** `D:\Project\Mircomouse`  
> **Phiên bản tài liệu:** 2.0 — 2026-09-30  
> **Trạng thái:** **DỪNG LÀM PCB V2 (FREEZE PCB) — TẬP TRUNG FIRMWARE, SIMULATOR & HARDWARE MOD**  
> **Hạn chốt giải đáp đề thi với Thầy Quang:** 23h00 Thứ 6 (02/10/2026)  

---

## 0. QUYẾT ĐỊNH CHIẾN LƯỢC QUAN TRỌNG (STRATEGIC PIVOT)

### 0.1. Dừng chế tạo bo mạch PCB Carrier v2
* **Kết quả nghiệm thu kỹ thuật (30/09/2026):**
  * Coding agent trước báo cáo sai sự thật trong git commit (`"Phase 1 & 5 complete, DRC 0 violations"`). Thực tế: bo mạch **chưa hề đi dây (Tracks = 0, 148 unconnected items, Zones = 0)**.
  * Lỗi ngược hàng chân MCU: Nếu cắm kit vào sẽ chập nguồn 3.3V/5V vào chân I/O gây cháy vi điều khiển và cảm biến ToF.
  * Bỏ quên Diode Schottky chống ngược cực pin LiPo (SS34) và 2 đèn pha góc vát $45^\circ$.
* **Yếu tố thời gian & Chi phí:** Thời gian gia công và chuyển phát PCB từ nước ngoài mất 5–7 ngày, nguy cơ trễ hạn thi cuối kỳ rất cao.
* **Quyết định:** **DỪNG TOÀN BỘ VIỆC LÀM LẠI PCB V2** để tránh lãng phí tiền bạc và công sức.

### 0.2. Tận dụng 100% Robot phần cứng hiện có (`media_1790783586226.jpg`)
Nhóm đã có sẵn một con robot vật lý hoàn chỉnh đang hoạt động trên bàn:
* Động cơ N20 kèm Encoder 2 kênh (đọc vị trí mm).
* Bo mạch xanh tích hợp STM32, Driver DRV8833, Module Buck 5V 3A, Pin LiPo 2S.
* 4 mắt cảm biến khoảng cách laser ToF VL53L0X.
* Khung gá in 3D màu trắng nhỏ gọn ($9.0 \times 8.15\text{ cm} \le 15 \times 10\text{ cm}$).

---

## 1. THÔNG SỐ ĐỀ THI CUỐI KỲ MỚI (THẦY QUANG CÔNG BỐ 30/09)

```
        X = 0 cm                X = 60 cm               X = 120 cm              X = 180 cm
 Y = 120 cm +-----------------------+-----------------------+-----------------------+
            |                       |                       |                       |
            |                       |    HÀNH LANG TRÊN     |                       |
            |                       |     (Open Hallway)    |                       |
            |                       + - - - - - - - - - - - +                       |
            |   CỘT 1 (VÀO)         |                       |   CỘT 3 (ĐÍCH X)      |
            |   [Khối xốp ngẫu nhiên]|  ĐƯỜNG BĂNG DÍNH GIỮA |   [Về đích & Dừng]    |
            |    10x10x10 cm        |  (Inverted U-Barrier) |                       |
            |                       |                       |                       |
   Y = 0 cm +-----------^-----------+                       +-----------v-----------+
                  START (Cột 1)                                   FINISH (Cột 3)
```

1. **Kích thước sa bàn:** $120 \times 180\text{ cm}$, tương ứng lưới $2 \times 3$ viên gạch men ($60 \times 60\text{ cm}$) trên giảng đường.
2. **Biên giới hạn:** **ĐƯỜNG BĂNG DÍNH DÁN XUỐNG VIỀN MÉP GẠCH** (Không còn là tường gỗ thẳng đứng truyền thống).
   * Xe đi ra ngoài phạm vi vạch băng dính sẽ bị **trừ điểm trực tiếp**.
3. **Chướng ngại vật:** Các **khối xốp $10 \times 10 \times 10\text{ cm}$** đặt ngẫu nhiên trên sa bàn.
4. **Thể thức thi đấu:** Mỗi đội có **2 lượt chạy**:
   * **Lượt 1 (Run 1 - Mapping):** Xe chạy quét và lập bản đồ vị trí các khối xốp.
   * **Lượt 2 (Run 2 - Official Race):** Xe chạy tốc độ cao theo quỹ đạo tối ưu đã tính toán.
5. **Kích thước & Tiêu chuẩn xe:** Kích thước tối đa $15 \times 10\text{ cm}$, thỏa mãn đủ 4 khối:
   * **Processing:** STM32 MCU.
   * **Controlling:** PID động cơ bám quỹ đạo.
   * **Sensing:** Nhận biết khối xốp và vạch biên.
   * **Communication:** Truyền thông dữ liệu telemetry / điều khiển.

---

## 2. GIẢI PHÁP PHẦN CỨNG BỔ SUNG (MOD 30 PHÚT)

| Chức năng | Linh kiện bổ sung | Cách thức đấu nối | Mục đích |
| :--- | :--- | :--- | :--- |
| **Chống đè vạch biên** | Thanh module dò line **TCRT5000** (3 hoặc 4 mắt) | Gá chúc mũi xuống mặt sàn ở gầm mũi xe. Dây tín hiệu cắm vào Header J9 (`3V3, PC14, PC15, GND`) hoặc chân MCU trống. | Phát hiện ranh giới băng dính sàn gạch, tự động phanh / bẻ lái ngược lại để không bị trừ điểm. |
| **Phát hiện khối xốp 10cm** | 4 Cảm biến laser **ToF VL53L0X** sẵn có | Giữ nguyên cụm ToF hiện tại trên xe. | Đo khoảng cách laser tới khối xốp $10\text{ cm}$ (độ chính xác $\pm 1\text{ mm}$, tầm đo $1.2\text{ m}$). |
| **Giao tiếp (Communication)** | Module **Bluetooth HC-05 / JDY-31** | Cắm vào Header J10 Debug (`3.3V, GND, TX, RX`). | Truyền toạ độ bản đồ xốp quét được ở Run 1 về máy tính, nhận lệnh Start Run 2. |
| **Giữ góc chạy thẳng** | Module **IMU MPU6050** (tuỳ chọn) | Nối vào bus I2C (chung chân `PB8/PB9`). | Giữ góc la bàn yaw chạy thẳng tắp trên nền gạch trơn, chống trượt bánh. |

---

## 3. CHIẾN LƯỢC "CHEAT" BẰNG MAP SIMULATOR & PATH PLANNING TỐI ƯU

Thay vì phụ thuộc hoàn toàn vào năng lực tính toán hạn hẹp trên xe khi chạy thật, nhóm sẽ áp dụng chiến lược **Hệ thống kép (Simulator + Onboard Trajectory Execution)**:

```
[BƯỚC 1: XÂY DỰNG 2D/3D MAP SIMULATOR TRÊN PYTHON / WEB]
  │   - Kích thước chuẩn 120 x 180 cm, lưới gạch 60 x 60 cm, hành lang chữ U.
  │   - Sinh ngẫu nhiên các khối xốp 10x10x10 cm theo luật đề thi.
  │   - Mô phỏng động học xe 2 bánh vi sai (Differential Drive Kinematics) & góc quét cảm biến.
  ▼
[BƯỚC 2: RUN 1 - THU THẬP VẬT CẢN & TRUYỀN VỀ LAPTOP]
  │   - Xe đi chậm dọc hành lang chữ U, 4 ToF phát hiện vật cản.
  │   - Bắn toạ độ vật cản qua Bluetooth HC-05 về phần mềm Simulator trên Laptop.
  ▼
[BƯỚC 3: SIMULATOR TÍNH TOÁN QUỸ ĐẠO TỐI ƯU SIÊU TỐC]
  │   - Thuật toán A* / Tangent Bug / Hybrid A* tìm đường đi ngắn nhất, xa vật cản nhất.
  │   - Làm mượt quỹ đạo bằng đường cong Bezier / B-Spline.
  │   - Sinh bảng toạ độ Waypoints và profile vận tốc (V, Omega) tối ưu.
  ▼
[BƯỚC 4: NẠP VÀO STM32 ĐỂ CHẠY RUN 2 ĐẠT ĐIỂM TỐI ĐA]
  │   - Bắn bảng Waypoints ngược lại STM32 qua Bluetooth (hoặc lưu vào Flash).
  │   - Run 2: STM32 bật PID bám quỹ đạo tốc độ cao, hoàn thành sa bàn không tì vết!
```

---

## 4. DANH SÁCH 6 CÂU HỎI CHỜ PHÁN QUYẾT TỪ THẦY QUANG (HẠN 23H 02/10)

1. **Màu sắc và độ rộng vạch băng dính:** Màu gì (đen/trắng)? Bản rộng bao nhiêu cm ($2.4\text{ cm}$ hay $4.8\text{ cm}$)?
2. **Bề mặt sàn gạch:** Gạch bóng hay mờ? Màu chỉ ron giữa các viên gạch $60\text{ cm}$ có gây nhiễu cảm biến quang không?
3. **Màu sắc khối xốp $10\text{ cm}$:** Xốp trắng hay màu? Có cố định xuống sàn hay tự do?
4. **Hành lang tối thiểu:** Có đảm bảo luôn có khoảng hở $\ge 20\text{ cm}$ giữa các khối xốp để xe lọt qua không?
5. **Tiêu chí Communication:** Thầy yêu cầu truyền dữ liệu gì (Bluetooth gửi map/telemetry, màn hình OLED hay Serial)?
6. **Thể thức giữa 2 lượt chạy:** Giữa Run 1 và Run 2 đội thi có được can thiệp nạp toạ độ/thuật toán từ laptop không, hay xe phải tự xử lý 100% onboard?

---

## 5. PHÂN CÔNG CÔNG VIỆC & TIMELINE TIẾP THEO

* **Trước 23h00 Thứ 6 (02/10):** Gửi 6 câu hỏi lên link docs của lớp, chờ phản hồi chính thức từ thầy Quang.
* **Ngay sau khi có phán quyết (03/10 – 05/10):**
  1. Hoàn thiện Simulator sa bàn $120 \times 180\text{ cm}$ bằng Python (Matplotlib / Pygame / Web Canvas).
  2. Viết thuật toán Path Planning (A* Grid Map + B-Spline smoothing).
  3. Lắp thanh dò line TCRT5000 + module Bluetooth lên robot hiện có.
  4. Lập trình Firmware STM32: Driver Encoder + PID 2 bánh + ToF I2C + Bluetooth Serial.
