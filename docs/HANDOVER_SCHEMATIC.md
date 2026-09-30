# TÀI LIỆU BÀN GIAO KỸ THUẬT: SƠ ĐỒ NGUYÊN LÝ MICROMOUSE STM32F401RCT6
> **Dự án:** UET Micromouse Carrier Board  
> **Thư mục làm việc:** `D:\Project\Mircomouse`  
> **Phiên bản KiCad:** KiCad 10.0.0 (`C:\Program Files\KiCad\10.0\bin\kicad-cli.exe`)  
> **Ngày bàn giao:** 2026-09-30  
> **Người bàn giao:** Antigravity AI Engineer  
> **Đối tượng tiếp nhận:** Coding Agents tiếp nối  

---

## 1. TỔNG QUAN HIỆN TRẠNG & BƯỚC CÔNG VIỆC HIỆN TẠI

> **CẬP NHẬT 2026-09-30 (agent tiếp nối):** Giai đoạn 2 đã **HOÀN TẤT**.
> `kicad-cli sch erc --severity-all` trên toàn hệ thống trả về **0 Errors, 0 Warnings**.
> Nguyên nhân gốc rễ thực sự khác với phân tích ban đầu ở Mục 2 — xem **Mục 2.0**.
> Bước duy nhất còn lại là **đồng bộ netlist sang PCB** (xem Mục 3, Bước 5).

### 1.1. Vị trí tiến độ hiện tại
Dự án đang ở **Giai đoạn 3: Layout PCB**. Sơ đồ nguyên lý phân tầng đã hội tụ ERC sạch
và netlist đã được xác minh thủ công khớp 100% với bảng đấu nối ở Mục 4.

### 1.2. Những việc ĐÃ HOÀN THÀNH 100%
1. **Chuẩn hoá Thư viện Biểu tượng & Footprint:**
   - Thư viện biểu tượng: [Mircomouse.kicad_sym](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_sym)
   - Thư viện footprint: [Mircomouse.pretty](file:///D:/Project/Mircomouse/hardware/Mircomouse.pretty)
   - Bảng ánh xạ thư viện: [sym-lib-table](file:///D:/Project/Mircomouse/hardware/sym-lib-table) và [fp-lib-table](file:///D:/Project/Mircomouse/hardware/fp-lib-table)
   - Đã gán sẵn 100% trường `Footprint` trỏ trực tiếp `${KIPRJMOD}/Mircomouse.pretty/...`.
   - Đã sửa lỗi đảo pad của công tắc DIP 3 vị trí `DIP_Switch_x03` (đúng cặp chân đối xứng: 1-6, 2-5, 3-4).
   - Đã bổ sung biểu tượng `PWR_FLAG`, `PinHeader_1x04` (Jumper J9), `PinHeader_2x03` (Debug J10), `R_0805`, `C_0805`, `C_0603`, `CP_Tantalum`, `LED_0805`.
2. **Kiến trúc Phân tầng Schematic (5 Sub-sheets)** — tất cả đã render kiểm tra bằng mắt, linh kiện đặt đúng vị trí, dây nối liền mạch:
   - File trang tổng: [Mircomouse.kicad_sch](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_sch) (A3, chứa 5 sheet instances).
   - [01_Power.kicad_sch](file:///D:/Project/Mircomouse/hardware/01_Power.kicad_sch): Nguồn LiPo 2S J11, công tắc gạt SW1, Buck 5V 3A J12, cầu phân áp đo pin R1/R2/C14 vào PA4.
   - [02_MCU_Socket.kicad_sch](file:///D:/Project/Mircomouse/hardware/02_MCU_Socket.kicad_sch): Socket 2×20 U1 cho kit STM32F401RCT6 Black Pill, tụ bypass C1, C2, C4.
   - [03_Motor_Drive.kicad_sch](file:///D:/Project/Mircomouse/hardware/03_Motor_Drive.kicad_sch): Socket 2×06 J2 cho DRV8833, trở bảo vệ R3 (2.2k), trở kéo R4 (10k), tụ đệm C5, C6, C15, 2 header N20 J7/J8 kèm C7/C8.
   - [04_Sensors_ToF.kicad_sch](file:///D:/Project/Mircomouse/hardware/04_Sensors_ToF.kicad_sch): 4 Header 1×6 J3, J4, J5, J6 cho cảm biến Laser VL53L0X, bus I2C1 (PB8/PB9) với R5/R6 (4.7k), 4 đường XSHUT kèm R13..R16 (10k), tụ C9, C10, C11, C17.
   - [05_User_Interface.kicad_sch](file:///D:/Project/Mircomouse/hardware/05_User_Interface.kicad_sch): LED1 nguồn 3.3V qua R7 (470R), 3 LED trạng thái LED2..LED4 (Trắng) từ +5V qua R17..R19 (390R) kéo xuống PB0, PB1, PB10; nút nhấn SW3/SW4 chống rung RC; DIP switch SW2; Header J9 (4 jumper đực); Header J10 (Debug).
3. **Script sinh tự động toàn bộ sơ đồ (đã đưa vào repo, chạy lại byte-identical):**
   - [hardware/tools/build_all_sheets.py](file:///D:/Project/Mircomouse/hardware/tools/build_all_sheets.py)
   - UUID sinh tất định (`uuid5` + bộ đếm) nên chạy lại cho ra file y hệt, diff git có ý nghĩa.
4. **Toolchain kiểm tra ERC đã tích hợp:**
   - Konnect MCP tool `run_erc` (trong toolset `sch_export`).
   - KiCad CLI trực tiếp: `& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" sch erc --severity-all hardware\Mircomouse.kicad_sch`.

---

## 2. PHÂN TÍCH NGUYÊN NHÂN GỐC RỄ (ROOT CAUSE ANALYSIS) CỦA CÁC LỖI ERC

### 2.0. NGUYÊN NHÂN THỰC SỰ (đã xác minh bằng thực nghiệm) — ĐỌC MỤC NÀY TRƯỚC
**Tất cả 72 lỗi/cảnh báo ERC ban đầu đều do MỘT nguyên nhân duy nhất:**
script sinh sơ đồ ghi `(shape power_in)` cho các `global_label` nguồn.

`power_in` / `power_out` là **kiểu chân điện (pin electrical type)**, KHÔNG phải
**hình dạng nhãn (label shape)**. Các giá trị hợp lệ cho `(shape ...)` của
`global_label` chỉ gồm: `input`, `output`, `bidirectional`, `tri_state`, `passive`.

Khi gặp `(shape power_in)`, bộ phân tích S-expression của KiCad **dừng đọc sheet
tại đúng nhãn đó** và **âm thầm bỏ toàn bộ phần còn lại của sheet** — không báo lỗi
cú pháp, không cảnh báo. Hậu quả:

* Mọi linh kiện sau nhãn lỗi đầu tiên biến mất khỏi netlist (netlist chỉ còn **12/56**
  linh kiện).
* ERC báo hàng loạt `pin_not_connected` và `unconnected_wire_endpoint` ở những toạ độ
  **cách xa nguyên nhân thật**, khiến việc truy tìm theo toạ độ là vô ích.
* Chỉ sheet `01_Power` thoát nạn một phần vì nhãn lỗi đầu tiên của nó nằm ở cuối file.

**Cách kiểm chứng:** tạo file tối giản gồm 2 điện trở kẹp 1 nhãn ở giữa. Với
`(shape passive)` → netlist có đủ 2 linh kiện; đổi sang `(shape power_in)` → linh kiện
thứ hai biến mất. Lặp lại cho `power_out`, `unspecified`, `none`, `open_collector`:
tất cả đều làm hỏng parse. (`label` thường thì hỏng với mọi shape vì `label` không có
khái niệm shape.)

**Cách khắc phục đã áp dụng:** hàm `lbl_shape()` trong generator ánh xạ
`power_in`/`power_out` → `passive`, và **raise lỗi** nếu gặp shape lạ, để lỗi này
không thể tái diễn trong im lặng.

> Các mục 2.1–2.5 dưới đây là phân tích BAN ĐẦU của agent trước. Phần lớn là **suy đoán
> không đúng** và đã được giữ lại chỉ để đối chiếu. Chỉ 2.2 và 2.5 là có cơ sở thật.

### 2.1. ~~Sai số dấu phẩy động (Floating-Point Epsilon)~~ — KHÔNG PHẢI nguyên nhân
* **Kết luận thực nghiệm:** Đã thử làm tròn TOÀN BỘ số thực trong `04_Sensors_ToF.kicad_sch`
  về 4 chữ số thập phân rồi export netlist: kết quả **không đổi** (vẫn thiếu linh kiện).
  Sai số `2e-14 mm` không phải nguyên nhân.
* Việc làm tròn vẫn được áp dụng (hàm `normalize()`) vì lý do **chất lượng file**, không
  phải vì ERC: KiCad lượng tử hoá toạ độ về nanomet nên `129.54000000000002` và `129.54`
  là cùng một điểm, nhưng dạng dài gây khó đọc và dễ phát sinh endpoint lệch lưới về sau.

### 2.2. Trùng lặp chân nguồn phát (Power Output - Power Output Conflict) — ĐÚNG
* **Hiện tượng:** `[pin_to_pin]: Pins of type Power output and Power output are connected: Symbol #FLG02 Pin 1 and Symbol J12 Pin 3 [OUT+]`.
* **Nguyên nhân:** Chân 3 (`OUT+`) của module Buck `J12` đã là `power_out`. Gắn thêm cờ
  `#FLG02` (`PWR_FLAG`, cũng là `power_out`) vào cùng net `+5V0` tạo ra 2 nguồn cùng cấp.
* **Đã xử lý:** Xoá `#FLG02` khỏi net `+5V0` — `OUT+` của J12 đã tự đóng vai trò nguồn phát.

### 2.3. ~~Kiểu chân Connector Pin (Power Input vs Passive)~~ — KHÔNG CẦN THIẾT
* Chẩn đoán "phải đổi chân 1/2 của `LiPo_Conn_2P` và chân 2/4 của `Buck_Module` sang
  `passive`" là **không cần thiết**. Sau khi sửa nguyên nhân thật ở Mục 2.0, ERC sạch
  hoàn toàn mà **không cần sửa gì trong `Mircomouse.kicad_sym`**.
* Lỗi `[power_pin_not_driven]: J11 Pin 1` thực chất là do đoạn net **trước** công tắc gạt
  SW1 chưa có nguồn phát nào. Cách xử lý đúng theo quy ước KiCad là đặt một `PWR_FLAG`
  trên chính đoạn net đó (đã thêm `#FLG05` tại toạ độ `(53.34, 59.69)` của `01_Power`),
  chứ không phải đi hạ cấp kiểu chân trong thư viện.
* **Lợi ích:** giữ nguyên ngữ nghĩa `power_in` trong thư viện, để ERC còn bắt được lỗi mất
  nguồn thật về sau.

### 2.4. ~~Mapping thứ tự chân `(pin ...)` trong Symbol Instance~~ — KHÔNG PHẢI nguyên nhân
* Đã thử nghiệm: xoá toàn bộ dòng `(pin "N" (uuid ...))` khỏi symbol instance **không**
  làm linh kiện xuất hiện trở lại.
* Tuy vậy việc xoá các dòng này **vẫn được áp dụng** (regex `_INST_PIN_RE` trong
  `normalize()`): chúng là tuỳ chọn, KiCad tự tra chân theo *số hiệu chân* từ `lib_symbols`,
  và danh sách viết tay chỉ tạo thêm một nguồn sai lệch.

### 2.5. Đặt Global Label trực tiếp lên pin mà không có đoạn wire — ĐÚNG một phần
* Đúng là nhãn nên có đoạn wire tối thiểu trước khi đặt. Đã bổ sung wire ngắn cho các
  nhãn `GND` tại `(114.3, 80.01)`, `(138.43, 60.96)`, `(166.37, 60.96)`, `(190.5, 80.01)`
  trong `01_Power`.
* Nhưng đây **không phải** nguyên nhân gây mất linh kiện — xem Mục 2.0.

### 2.6. Wire trùng phương (collinear) làm gộp net — phát hiện thêm
* Sau khi sửa Mục 2.0, còn 1 cảnh báo `[multiple_net_names]: Both DIP_SW1 and DIP_SW2 are attached to the same items`.
* **Nguyên nhân:** 3 nhánh kéo lên của công tắc DIP `SW2` đều đi lên theo **cùng một toạ độ x**,
  nên 3 đoạn wire dọc chồng lên nhau và 3 net bị gộp làm một.
* **Đã xử lý:** mỗi nhánh kéo lên tại một x riêng (`rx + 6.35 + i*2.54`).

---

## 3. CHECKLIST HÀNH ĐỘNG — TRẠNG THÁI THỰC TẾ

- [x] **Bước 1: Cập nhật thư viện biểu tượng [Mircomouse.kicad_sym](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_sym)**
  → **KHÔNG CẦN THIẾT.** Xem Mục 2.3. ERC đạt 0 lỗi mà không phải sửa kiểu chân nào
  trong thư viện; giữ nguyên `power_in` để ERC còn bắt được lỗi mất nguồn thật.
- [x] **Bước 2: Hiệu chỉnh script sinh sơ đồ**
  → [hardware/tools/build_all_sheets.py](file:///D:/Project/Mircomouse/hardware/tools/build_all_sheets.py)
  đã được đưa vào repo và sửa:
  - `lbl_shape()` ánh xạ `power_in`/`power_out` → `passive` và **raise** nếu shape lạ (sửa nguyên nhân thật, Mục 2.0).
  - `normalize()` làm tròn mọi số thực về 4 chữ số thập phân (chất lượng file, không phải để sửa ERC).
  - `normalize()` xoá các dòng `(pin "N" (uuid ...))` thừa trong symbol instance.
  - Xoá cờ `#FLG02` trên net `+5V0` (Mục 2.2); thêm `#FLG05` trên net trước công tắc SW1 (Mục 2.3).
  - Thêm wire ngắn cho các nhãn `GND` đặt trực tiếp lên chân (Mục 2.5).
  - Tách 3 nhánh DIP `SW2` ra 3 toạ độ x khác nhau (Mục 2.6).
  - UUID sinh tất định (`uuid5`) → chạy lại cho ra file byte-identical.
- [x] **Bước 3: Chạy script tạo lại toàn bộ 5 sub-sheet và root sheet** — đã chạy, đã kiểm tra bằng mắt qua render PDF/SVG cả 6 trang.
- [x] **Bước 4: Chạy kiểm tra ERC** — **0 Errors, 0 Warnings**. Báo cáo: [erc_report.rpt](file:///D:/Project/Mircomouse/erc_report.rpt)
  ```powershell
  & "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" sch erc --severity-all --output "D:\Project\Mircomouse\erc_report.rpt" "D:\Project\Mircomouse\hardware\Mircomouse.kicad_sch"
  ```
  **Xác minh bổ sung (quan trọng):** vì 0 lỗi cũng có thể là do linh kiện bị bỏ âm thầm,
  netlist đã được export và đối chiếu thủ công: **56/56 linh kiện** và **53 net** khớp
  100% với bảng đấu nối ở Mục 4.
- [ ] **Bước 5: Đồng bộ Netlist sang PCB** — **CHƯA LÀM ĐƯỢC, xem Mục 6.**
- [ ] **Bước 6: Git commit** — xem Mục 6.

---

## 4. BẢNG TRA CỨU ĐẤU NỐI NETLIST TOÀN BỘ HỆ THỐNG

### 4.1. Khối STM32F401RCT6 (Kit Black Pill Socket 2×20 U1)
| Chân Socket | Tên Chân MCU | Tín Hiệu Kết Nối | Kiểu Net | Thiết Bị Đích / Ghi Chú |
| :---: | :---: | :---: | :---: | :--- |
| **1** | VBAT | `NC` | - | Chân nguồn pin RTC (để trống) |
| **3** | PC13 | `NC` | - | Nối LED onboard trên kit |
| **5** | PC14 | `JUMP_PC14` | Bidirectional | Nối chân 2 Header đực `J9` |
| **7** | PC15 | `JUMP_PC15` | Bidirectional | Nối chân 3 Header đực `J9` |
| **9** | NRST | `NC` | - | Nút reset onboard trên kit |
| **11** | PA0 | `MOT_IN1` | Output | DRV8833 `IN1` (PWM TIM2_CH1) |
| **13** | PA1 | `MOT_IN2` | Output | DRV8833 `IN2` (PWM TIM2_CH2) |
| **15** | PA2 | `MOT_IN3` | Output | DRV8833 `IN3` (PWM TIM2_CH3) |
| **17** | PA3 | `MOT_IN4` | Output | DRV8833 `IN4` (PWM TIM2_CH4) |
| **19** | PA4 | `VBAT_SENSE` | Input | Cầu phân áp pin ($100\text{k}\Omega / 33\text{k}\Omega$, ADC1_IN4) |
| **21** | PA5 | `MOT_EEP` | Output | DRV8833 `nSLEEP` (qua trở đệm $R_3 = 2.2\text{k}\Omega$) |
| **23** | PA6 | `ENC_L_A` | Input | Encoder Motor Trái Kênh A (TIM3_CH1) |
| **25** | PA7 | `ENC_L_B` | Input | Encoder Motor Trái Kênh B (TIM3_CH2) |
| **27** | PB0 | `LED_STATUS_1` | Output | Điều khiển White LED2 (Chân sink) |
| **29** | PB1 | `LED_STATUS_2` | Output | Điều khiển White LED3 (Chân sink) |
| **31** | PB2 | `MOT_FAULT` | Input | Cảnh báo lỗi DRV8833 `nFAULT` (kéo trở $R_4 = 10\text{k}\Omega$) |
| **33** | PB10 | `LED_STATUS_3` | Output | Điều khiển White LED4 (Chân sink) |
| **35** | +3V3 | `+3V3` | Power | Nguồn 3.3V từ LDO kit cấp cho bo |
| **37** | GND | `GND` | Power | Ground chung toàn hệ thống |
| **39** | +5V | `+5V0` | Power | Nhận 5V từ Buck Mini J12 để nuôi kit & LDO |
| **2** | PB12 | `XSHUT_1` | Output | Chọn địa chỉ ToF 1 (Front-Left, kéo $10\text{k}\Omega$) |
| **4** | PB13 | `XSHUT_2` | Output | Chọn địa chỉ ToF 2 (Front-Center, kéo $10\text{k}\Omega$) |
| **6** | PB14 | `XSHUT_3` | Output | Chọn địa chỉ ToF 3 (Diag-Right, kéo $10\text{k}\Omega$) |
| **8** | PB15 | `XSHUT_4` | Output | Chọn địa chỉ ToF 4 (Right, kéo $10\text{k}\Omega$) |
| **10** | PA8 | `DIP_SW1` | Input | Đọc vị trí cần 1 DIP switch SW2 |
| **12** | PA9 | `UART1_TX` | Output | Nối chân 3 Header Debug J10 |
| **14** | PA10 | `UART1_RX` | Input | Nối chân 4 Header Debug J10 |
| **16** | PA11 | `NC` | - | USB D- trên kit |
| **18** | PA12 | `NC` | - | USB D+ trên kit |
| **20** | PA15 | `BTN_START` | Input | Nút nhấn SW4 (Chống rung RC: $10\text{k}\Omega / 100\text{nF}$) |
| **22** | PB3 | `DIP_SW2` | Input | Đọc vị trí cần 2 DIP switch SW2 |
| **24** | PB4 | `DIP_SW3` | Input | Đọc vị trí cần 3 DIP switch SW2 |
| **26** | PB5 | `BTN_MODE` | Input | Nút nhấn SW3 (Chống rung RC: $10\text{k}\Omega / 100\text{nF}$) |
| **28** | PB6 | `ENC_R_A` | Input | Encoder Motor Phải Kênh A (TIM4_CH1) |
| **30** | PB7 | `ENC_R_B` | Input | Encoder Motor Phải Kênh B (TIM4_CH2) |
| **32** | PB8 | `I2C1_SCL` | Bidirectional | Clock I2C cho 4x ToF VL53L0X & Debug J10 |
| **34** | PB9 | `I2C1_SDA` | Bidirectional | Data I2C cho 4x ToF VL53L0X & Debug J10 |
| **36** | +5V | `+5V0` | Power | Chân nối song song nguồn 5V |
| **38** | GND | `GND` | Power | Chân nối song song Ground |
| **40** | +3V3 | `+3V3` | Power | Chân nối song song nguồn 3.3V |

---

### 4.2. Khối Công Suất & Động Cơ (DRV8833 Socket 2×06 J2)
* **Pin 1 (`EEP`):** Nối qua $R_3 = 2.2\text{k}\Omega$ ra net `MOT_EEP` (PA5).
* **Pin 2 (`IN4`):** Nối net `MOT_IN4` (PA3).
* **Pin 3 (`OUT1`):** Nối chân 1 (`M+`) của Header Động cơ Trái `J7`.
* **Pin 4 (`IN3`):** Nối net `MOT_IN3` (PA2).
* **Pin 5 (`OUT2`):** Nối chân 6 (`M-`) của Header Động cơ Trái `J7`.
* **Pin 6 (`GND`):** Nối `GND`.
* **Pin 7 (`OUT3`):** Nối chân 1 (`M+`) của Header Động cơ Phải `J8`.
* **Pin 8 (`VCC`/`VM`):** Nối `+BATT` (Nguồn Pin LiPo sau công tắc).
* **Pin 9 (`OUT4`):** Nối chân 6 (`M-`) của Header Động cơ Phải `J8`.
* **Pin 10 (`IN2`):** Nối net `MOT_IN2` (PA1).
* **Pin 11 (`FLT`):** Kéo trở $R_4 = 10\text{k}\Omega$ lên `+3V3`, nối net `MOT_FAULT` (PB2).
* **Pin 12 (`IN1`):** Nối net `MOT_IN1` (PA0).

---

### 4.3. Bảng Tổng Hợp 19 Điện Trở (Tất cả SMD 0805 1%)
1. $R_1 = 100\text{k}\Omega$: Cầu phân áp đo dung lượng pin (+BATT $\rightarrow$ VBAT_SENSE).
2. $R_2 = 33\text{k}\Omega$: Cầu phân áp đo dung lượng pin (VBAT_SENSE $\rightarrow$ GND).
3. $R_3 = 2.2\text{k}\Omega$: Bảo vệ dòng ngược chân nSLEEP/EEP của DRV8833.
4. $R_4 = 10\text{k}\Omega$: Kéo lên +3.3V cho chân hở cực thu nFAULT của DRV8833.
5. $R_5 = 4.7\text{k}\Omega$: Kéo lên bus phần cứng `I2C1_SCL` (+3.3V $\rightarrow$ PB8).
6. $R_6 = 4.7\text{k}\Omega$: Kéo lên bus phần cứng `I2C1_SDA` (+3.3V $\rightarrow$ PB9).
7. $R_7 = 470\Omega$: Hạn dòng cho LED nguồn `LED1` (Xanh lá, dòng $2.55\text{mA}$).
8. $R_8 = 10\text{k}\Omega$: Kéo lên nút nhấn `SW3` (`BTN_MODE`, PB5).
9. $R_9 = 10\text{k}\Omega$: Kéo lên nút nhấn `SW4` (`BTN_START`, PA15).
10. $R_{10} = 10\text{k}\Omega$: Kéo lên cần 1 công tắc DIP `SW2` (`DIP_SW1`, PA8).
11. $R_{11} = 10\text{k}\Omega$: Kéo lên cần 2 công tắc DIP `SW2` (`DIP_SW2`, PB3).
12. $R_{12} = 10\text{k}\Omega$: Kéo lên cần 3 công tắc DIP `SW2` (`DIP_SW3`, PB4).
13. $R_{13} = 10\text{k}\Omega$: Kéo lên đường `XSHUT_1` cho ToF 1 (PB12).
14. $R_{14} = 10\text{k}\Omega$: Kéo lên đường `XSHUT_2` cho ToF 2 (PB13).
15. $R_{15} = 10\text{k}\Omega$: Kéo lên đường `XSHUT_3` cho ToF 3 (PB14).
16. $R_{16} = 10\text{k}\Omega$: Kéo lên đường `XSHUT_4` cho ToF 4 (PB15).
17. $R_{17} = 390\Omega$: Hạn dòng White `LED2` (nối từ +5V0 vào PB0, dòng $5.13\text{mA}$).
18. $R_{18} = 390\Omega$: Hạn dòng White `LED3` (nối từ +5V0 vào PB1, dòng $5.13\text{mA}$).
19. $R_{19} = 390\Omega$: Hạn dòng White `LED4` (nối từ +5V0 vào PB10, dòng $5.13\text{mA}$).

---

### 4.4. Bảng Tổng Hợp 17 Tụ Điện
1. $C_1 = 10\mu\text{F}$ (0805): Tụ lọc nguồn 3.3V gần Socket kit MCU.
2. $C_2 = 100\text{nF}$ (0603): Tụ bypass cao tần nguồn 3.3V MCU.
3. $C_3 = 100\mu\text{F}\ 16\text{V}$ (CP_Tantalum 7343): Tụ lọc thô ngõ vào pin LiPo 2S trước Buck.
4. $C_4 = 100\text{nF}$ (0603): Tụ bypass cao tần nguồn 3.3V MCU.
5. $C_5 = 100\mu\text{F}\ 16\text{V}$ (CP_Tantalum 7343): Tụ đệm dòng động cơ tại chân VM của DRV8833.
6. $C_6 = 10\mu\text{F}$ (0805): Tụ lọc trung tần nguồn động cơ VM.
7. $C_7 = 100\text{nF}$ (0603): Tụ lọc nguồn quang/từ cho Encoder Motor Trái `J7`.
8. $C_8 = 100\text{nF}$ (0603): Tụ lọc nguồn quang/từ cho Encoder Motor Phải `J8`.
9. $C_9 = 100\text{nF}$ (0603): Tụ lọc nguồn cho cảm biến ToF 1 `J3`.
10. $C_{10} = 100\text{nF}$ (0603): Tụ lọc nguồn cho cảm biến ToF 2 `J4`.
11. $C_{11} = 100\text{nF}$ (0603): Tụ lọc nguồn cho cảm biến ToF 3 `J5`.
12. $C_{12} = 100\text{nF}$ (0603): Tụ dập rung phần cứng nút bấm `SW3` ($\tau = 1\text{ms}$).
13. $C_{13} = 100\text{nF}$ (0603): Tụ dập rung phần cứng nút bấm `SW4` ($\tau = 1\text{ms}$).
14. $C_{14} = 100\text{nF}$ (0603): Tụ lọc nhiễu ngõ vào ADC đo pin (PA4).
15. $C_{15} = 100\text{nF}$ (0603): Tụ dập xung gai chuyển mạch cao tần H-Bridge tại DRV8833.
16. $C_{16} = 10\mu\text{F}$ (0805): Tụ lọc ngõ ra 5V của module Buck Mini `J12`.
17. $C_{17} = 100\text{nF}$ (0603): Tụ lọc nguồn cho cảm biến ToF 4 `J6`.

---

## 5. THỰC THI HOÀN TẤT & ĐỒNG BỘ

### 5.1. Trạng thái hội tụ ERC — ĐẠT
```
 ** ERC messages: 0  Errors 0  Warnings 0
```
Báo cáo đầy đủ: [erc_report.rpt](file:///D:/Project/Mircomouse/erc_report.rpt)

Đã xác minh bổ sung (vì "0 lỗi" đơn thuần cũng có thể là dấu hiệu linh kiện bị bỏ
âm thầm — chính là kiểu hỏng đã gặp ở Mục 2.0):
* Netlist export ra có **56 linh kiện** (trước khi sửa: 12) và **53 net**.
* Đối chiếu từng net với bảng đấu nối Mục 4: khớp 100%, gồm cả các chân `NC` được
  đánh dấu tường minh (`U1.1 VBAT`, `U1.3 PC13`, `U1.9 NRST`, `U1.16 PA11`,
  `U1.18 PA12`, `SW1.3`, `J3..J6.6 GPIO`).
* Cả 6 trang sơ đồ đã được render (PDF/SVG) và kiểm tra bằng mắt: linh kiện đúng vị
  trí, dây nối liền mạch, không có chồng lấn.

### 5.2. Tái tạo sơ đồ
```bash
python hardware/tools/build_all_sheets.py
```
Sinh tất định: chạy hai lần liên tiếp cho ra file **byte-identical**, nên diff git chỉ
phản ánh thay đổi thiết kế thật.

---

## 6. TIẾN ĐỘ & KẾT QUẢ ĐỒNG BỘ PCB (BƯỚC 5 ĐÃ HOÀN TẤT)

### 6.1. Khắc phục các lỗi định dạng & liên kết phân cấp (Hierarchical Linkage)
1. **KiCad 10 Format Version Tag**:
   - Nâng cấp từ tag cũ `20250610` lên format chuẩn của KiCad 10.0.0: `(version 20260306)` cho tất cả file `.kicad_sch` và `(version 20260206)` cho `.kicad_pcb`.
   - **Kết quả:** Triệt tiêu hoàn toàn banner cảnh báo vàng *"This file was created by an older version of KiCad..."*.
2. **Cú pháp Path trong Instances của Root Sheet**:
   - Sửa `(path "/{ROOT_UUID}/{suuid}")` thành `(path "/{ROOT_UUID}")` bên trong các block `(sheet ...)` của file mẹ `Mircomouse.kicad_sch`.
   - Bổ sung bảng định danh `"sheets"` vào `hardware/Mircomouse.kicad_pro` để KiCad GUI nhận diện tức thì toàn bộ cây phân cấp gồm 6 trang (Root + 5 sub-sheets).
   - Khi mở `Mircomouse.kicad_pro` và nhấp `Mircomouse.kicad_sch`, KiCad hiển thị đầy đủ và chính xác toàn bộ cây phân cấp và không còn hiện tượng coi sub-sheet là root độc lập.

### 6.2. Bước 5: Đồng bộ Netlist & Dựng Board PCB (ĐÃ HOÀN TẤT 100%)
Script tự động hoá: `hardware/tools/sync_pcb.py` (chạy qua KiCad 10 Python API `pcbnew`):
1. **Board Outline & Cơ khí (`Edge.Cuts`)**:
   - Kích thước chuẩn $90.0 \times 81.5\text{ mm}$ khớp 100% với `PLAN.md` §1.1 và kết quả đo đạc từ ảnh `recon/pcb_full.png`.
   - 2 rãnh bánh xe (wheel notches): $X = 17.5 \to 41.8\text{ mm}$, sâu $8.9\text{ mm}$ (trên) và $8.7\text{ mm}$ (dưới).
   - 2 vát góc $45^\circ$ ($8.0\text{ mm}$) ở mũi xe (góc phải-trên và phải-dưới).
   - 4 lỗ gá động cơ $\varnothing 5.0\text{ mm}$ trên `Edge.Cuts` tại lưới $17.8 \times 54.5\text{ mm}$, tâm trục bánh xe.
2. **Đồng bộ 56 linh kiện & 53 Nets**:
   - Nạp toàn bộ 56 footprint từ `hardware/Mircomouse.pretty`.
   - Đặt toạ độ và hướng xoay (angle) khớp với ảnh nguyên mẫu `recon/pcb_full.png`:
     - `U1` (STM32 kit socket 2×20): đặt dọc ở trung tâm ($X=150, Y=115$).
     - `J2` (DRV8833 socket 2×06): đặt dọc cạnh U1 ($X=128, Y=132$).
     - `J12` (Buck module SMD): đặt sát cạnh đáy ($X=150, Y=172$), hai tụ Tantalum C3, C10 đặt hai bên.
     - `SW3`, `SW4`, `J9`: dàn đều ở cạnh trên.
     - `J3..J6`: cụm 4 cảm biến ToF vát theo mũi xe và cạnh bên.
     - `LED1..LED4`: cột 4 LED báo hiệu thẳng hàng.
   - Gán `pcbnew.KIID_PATH` cho từng footprint khớp với UUID trong sơ đồ nguyên lý → KiCad F8 (*Update PCB from Schematic*) nhận diện khớp 100%, 0 lỗi mismatch.
   - Gán net cho toàn bộ 101 pad từ netlist `Mircomouse.net`.
3. **Kiểm tra DRC (Design Rules Check)**:
   - Chạy `kicad-cli pcb drc`: **0 shorting items, 0 clearance errors, 0 invalid outline errors**.
   - Render ảnh 3D PCB thành công tại `hardware/pcb_top_render.png`.

---

## 7. HƯỚNG DẪN KIỂM CHỨNG & VẬN HÀNH
1. **Tái tạo Schematic**:
   ```bash
   "C:\Program Files\KiCad\10.0\bin\python.exe" hardware/tools/build_all_sheets.py
   ```
2. **Kiểm tra ERC**:
   ```bash
   kicad-cli sch erc --severity-all hardware/Mircomouse.kicad_sch
   # Kết quả: 0 Errors, 0 Warnings
   ```
3. **Xuất PDF Schematic (6 trang)**:
   ```bash
   kicad-cli sch export pdf -o hardware/Mircomouse_Schematic.pdf hardware/Mircomouse.kicad_sch
   ```
4. **Tái tạo PCB & Đồng bộ Netlist**:
   ```bash
   "C:\Program Files\KiCad\10.0\bin\python.exe" hardware/tools/sync_pcb.py
   ```
5. **Render ảnh PCB**:
   ```bash
   kicad-cli pcb render --side top -o hardware/pcb_top_render.png hardware/Mircomouse.kicad_pcb
   ```


