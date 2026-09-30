# KẾ HOẠCH TỔNG THỂ DỰ ÁN MICROMOUSE UET (PHIÊN BẢN 2.1)
## Thiết kế Hoàn Thiện PCB Carrier KiCad 10: STM32F401 + ToF + IMU Quỹ Đạo Ảo

> **Dự án:** UET Micromouse Carrier Board  
> **Thư mục làm việc:** `D:\Project\Mircomouse`  
> **Phiên bản tài liệu:** 2.1 — 2026-09-30  
> **Trạng thái:** **TIẾP TỤC HOÀN THIỆN PCB TOF + IMU QUỸ ĐẠO ẢO & MAP SIMULATOR**  
> **Hạn chốt giải đáp đề thi với Thầy Quang:** 23h00 Thứ 6 (02/10/2026)  

---

## 0. ĐỊNH HƯỚNG THIẾT KẾ PCB MỚI: TÍCH HỢP TOF + IMU QUỸ ĐẠO ẢO

Người dùng quyết định **tiếp tục hoàn thiện bản thiết kế mạch in PCB (KiCad 10)** với kiến trúc phần cứng tối ưu cho đề thi sa bàn mới:
1. **Xử lý trung tâm:** Socket chuẩn cho **STM32F401RCT6 Black Pill** (đã đảo lại đúng pinout thực tế, bảo vệ chống cháy chip).
2. **Cảm biến né xốp 3D:** 4 Header cảm biến laser **ToF VL53L0X** (Front-Left, Front-Center-L, Front-Center-R, Front-Right) đo khoảng cách chuẩn xác từng milimét.
3. **Cảm biến định hướng & quỹ đạo ảo (MỚI BỔ SUNG):** Tích hợp Header socket cho module **IMU 6-DOF MPU6050** (giao tiếp chung bus I2C1 `PB8/PB9` với ToF, địa chỉ `0x68`, không xung đột địa chỉ với ToF `0x29`).
4. **Bảo vệ nguồn pin LiPo:** Bổ sung **Diode Schottky SS34 (3A / 40V / SMA)** nối tiếp sau công tắc nguồn SW1 chống cháy nổ khi cắm ngược pin.
5. **An toàn điện LED & Đèn pha:** Chuyển Anode LED sang rail `+3V3` an toàn cho chân ADC; bổ sung 2 LED chiếu góc vát $45^\circ$.
6. **Bố trí cơ khí chuẩn:** Đưa Module Buck 5V 3A về đúng vị trí bên cạnh cổng USB của STM32; xoay 2 ToF trung tâm xiên góc chữ V ($15^\circ - 20^\circ$).
7. **Định tuyến hoàn chỉnh 100%:** Thực hiện routing toàn bộ các đường mạch (đạt `Unconnected = 0`) và đổ đồng tiếp địa GND 2 lớp.

---

## 1. PHÂN TÍCH KỸ THUẬT: PHƯƠNG PHÁP NÀY CÓ LUÔN HOẠT ĐỘNG KHI VẬT CẢN RANDOM KHÔNG?

👉 **CÂU TRẢ LỜI: HOÀN TOÀN CÓ THỂ HOẠT ĐỘNG 100% ỔN ĐỊNH VÀ AN TOÀN, VỚI CÁC ĐIỀU KIỆN VÀ CHỨNG MINH HÌNH HỌC DƯỚI ĐÂY:**

```
               [MẶT CẮT HÀNH LANG RỘNG 60 CM]
|<-------------------------- W = 60 cm -------------------------->|
|  [Vạch Trái]                                      [Vạch Phải]   |
|      |                                                |         |
|      |<--- d_an_toàn --->|     Xe     |<--- d_an_toàn --->|         |
|      |     (15 - 20 cm)  | (W = 9 cm) |   (15 - 20 cm)    |         |
|                          |   [ROBOT]  |                         |
|                                                                 |
|  [Khối xốp 1]                                   [Khối xốp 2]   |
|   (10x10 cm)                                     (10x10 cm)    |
```

### 1.1. Chứng minh Không Gian Lọt Xe (Geometric Clearance)
* Chiều rộng hành lang: $W_{corridor} = 60\text{ cm}$.
* Bề rộng thân xe (kể cả bánh): $W_{robot} \approx 8.5\text{--}9.0\text{ cm}$.
* Kích thước mỗi khối xốp: $W_{obs} = 10.0\text{ cm}$.
* **Trường hợp 1 (Xốp nằm sát mép vạch):**
  Nếu 1 khối xốp nằm sát mép vạch trái ($X \in [0, 10]$): Khoảng trống còn lại bên phải là $60 - 10 = \mathbf{50\text{ cm}}$. Xe rộng $9\text{ cm}$ có tới $50\text{ cm}$ để lách qua.
* **Trường hợp 2 (Xốp nằm chính giữa tim đường):**
  Nếu 1 khối xốp nằm đúng tâm ($X \in [25, 35]$): Khe hở bên trái là $25\text{ cm}$, khe hở bên phải là $25\text{ cm}$. Xe rộng $9\text{ cm}$ dễ dàng lọt qua 1 trong 2 bên với khoảng đệm dư tới **$16\text{ cm}$**!
* **Trường hợp 3 (Nhiều khối xốp nằm so le):**
  Vì ToF có tầm quét xa tới $1.2\text{--}2.0\text{ m}$, xe phát hiện khối xốp từ khoảng cách $40\text{--}60\text{ cm}$ phía trước. Thuật toán sẽ chủ động tạo đường cua mềm hình chữ S (Slalom) lách từ từ, không bao giờ bị giật mình bẻ lái gấp ra sát vạch.

### 1.2. Kiểm Soát Sai Số Tích Lũy (Drift Error) Của IMU + Encoder
* Tổng chiều dài hành lang chữ U chỉ là: $1.2\text{ m} (\text{lên}) + 1.2\text{ m} (\text{ngang}) + 1.2\text{ m} (\text{xuống}) = \mathbf{3.6\text{ m}}$.
* Thời gian xe hoàn thành quãng đường $3.6\text{ m}$ ở tốc độ trung bình $30\text{ cm/s}$ chỉ mất khoảng **12 giây**.
* **Độ trôi của Gyroscope MPU6050:** Tốc độ trôi góc (Drift rate) sau khi được hiệu chuẩn tĩnh (Bias calibration) chỉ khoảng $\approx 0.05^\circ\text{/s} - 0.1^\circ\text{/s}$. Sau 12 giây, góc trôi tối đa chỉ $\approx 0.6^\circ - 1.2^\circ$.
* Sai số vị trí tích lũy sau 12 giây chỉ khoảng **$\Delta X \le 1.5\text{--}2.0\text{ cm}$**.
* So với hành lang rộng $60\text{ cm}$ và vùng đệm an toàn cách vạch $15\text{ cm}$, sai số $2\text{ cm}$ là **hoàn toàn nằm trong tầm kiểm soát**, xe **không thể chạm hay đè vạch băng dính**!

### 1.3. Lợi Thế Quyết Định Từ Thể Thức 2 Lượt Chạy (Run 1 & Run 2)
1. **Lượt 1 (Run 1 - Quét bản đồ):** Xe chạy chậm ($15\text{ cm/s}$), 4 mắt ToF đo cự ly xốp và truyền toạ độ qua Bluetooth về máy tính. Toạ độ các khối xốp được chốt cố định 100%.
2. **Lượt 2 (Run 2 - Chạy đua):** Thuật toán A* và B-Spline đã tính toán sẵn đường đi cách xa tất cả các khối xốp và cách xa vạch băng dính $\ge 15\text{ cm}$. Xe chạy theo quỹ đạo tối ưu tuyệt đối, không có bất kỳ yếu tố bất ngờ nào!

> [!IMPORTANT]
> **ĐIỀU KIỆN TIÊN QUYẾT ĐỂ LUÔN HOẠT ĐỘNG:**  
> Đề thi của Thầy Quang phải đảm bảo tính khả thi vật lý: Các khối xốp đặt ngẫu nhiên **không được xếp thành hàng ngang bịt kín 100% bề rộng $60\text{ cm}$** của hành lang (phải luôn tồn tại ít nhất một khe hở $\ge 15\text{ cm}$ để xe lọt qua). Nhóm cần xác nhận điểm này trong link docs với Thầy Quang trước 23h thứ 6 (02/10).

---

## 2. PHÂN BỔ CHÂN NGOẠI VI STM32F401 VỚI IMU MPU6050

Bus I2C1 (`PB8/PB9`) được dùng chung cho cả 4 cảm biến laser ToF VL53L0X và Module IMU MPU6050:
* **ToF VL53L0X:** Địa chỉ mặc định $0x29$ (mỗi cảm biến bật tuần tự qua chân `XSHUT_1..4` trên `PB12..PB15` để đổi sang địa chỉ mới $0x30, 0x31, 0x32, 0x33$).
* **IMU MPU6050:** Chân `AD0` nối GND $\to$ Địa chỉ cố định **$0x68$** (Hoàn toàn độc lập, không bao giờ xung đột địa chỉ với ToF!).
* **Chân ngắt IMU (`MPU_INT`):** Nối vào chân `PC13` hoặc `PB2` để đọc dữ liệu góc ngắt tần số cao ($100\text{--}200\text{ Hz}$).

---

## 3. DANH MỤC CÔNG VIỆC THIẾT KẾ PCB (ACTION PLAN)

```mermaid
flowchart TD
    A["1. Thêm Diode SS34 & Header MPU6050 vào Schematic"] --> B["2. Chuyển nguồn LED sang +3V3 & Thêm 2 LED Góc"]
    B --> C["3. Chuẩn hóa Pinout STM32F401 Black Pill & Chạy ERC Konnect MCP"]
    C --> D["4. Cập nhật PCB Footprint: Đặt lại Buck Module & Xoay ToF chữ V"]
    D --> E["5. Định tuyến (Routing 100%) toàn bộ 148 nets & Đổ đồng GND 2 lớp"]
    E --> F["6. Kiểm tra DRC JLCPCB: 0 Violations, 0 Unconnected Nets"]
```

### Chi tiết các bước thực hiện trên KiCad 10 (qua Konnect MCP):
1. **Schematic Sheet 01 (Power):** Thêm Diode SS34 (SMA) vào sau công tắc nguồn SW1 trước khi vào rail `+BATT`.
2. **Schematic Sheet 04 (Sensors):** Bổ sung Header 1x6/1x8 cho module MPU6050 trên bus I2C1 (`PB8/PB9`).
3. **Schematic Sheet 05 (UI):** Chuyển Anode LED2, LED3, LED4 sang `+3V3`, đổi trở hạn dòng về 220R; thêm 2 LED pha góc vát $45^\circ$.
4. **Kiểm tra ERC:** Chạy `run_erc` của Konnect MCP đạt 0 Errors, 0 Warnings.
5. **PCB Layout & Routing:**
   * Di dời Module Buck 5V về cạnh chân USB STM32.
   * Xoay 2 ToF trung tâm tạo góc chữ V ($15^\circ - 20^\circ$).
   * Định tuyến toàn bộ đường mạch bằng Netclasses chuẩn: Dây nguồn & Motor $1.2\text{--}1.5\text{ mm}$, Dây tín hiệu $0.25\text{--}0.3\text{ mm}$.
   * Đổ đồng GND Zone cả 2 lớp F.Cu và B.Cu, tạo thermal relief 4 chấu và via stitching.
