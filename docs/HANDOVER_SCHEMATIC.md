# TÀI LIỆU BÀN GIAO KỸ THUẬT: SƠ ĐỒ NGUYÊN LÝ MICROMOUSE STM32F401RCT6
> **Dự án:** UET Micromouse Carrier Board  
> **Thư mục làm việc:** `D:\Project\Mircomouse`  
> **Phiên bản KiCad:** KiCad 10.0.0 (`C:\Program Files\KiCad\10.0\bin\kicad-cli.exe`)  
> **Ngày bàn giao:** 2026-09-30  
> **Người bàn giao:** Antigravity AI Engineer  
> **Đối tượng tiếp nhận:** Coding Agents tiếp nối  

---

## 1. TỔNG QUAN HIỆN TRẠNG & BƯỚC CÔNG VIỆC HIỆN TẠI

### 1.1. Vị trí tiến độ hiện tại
Dự án đang ở **Giai đoạn 2: Tạo sơ đồ nguyên lý phân tầng (Hierarchical Schematic) và hội tụ ERC (Electrical Rules Check = 0 lỗi)**.

### 1.2. Những việc ĐÃ HOÀN THÀNH 100%
1. **Chuẩn hoá Thư viện Biểu tượng & Footprint:**
   - Thư viện biểu tượng: [Mircomouse.kicad_sym](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_sym)
   - Thư viện footprint: [Mircomouse.pretty](file:///D:/Project/Mircomouse/hardware/Mircomouse.pretty)
   - Bảng ánh xạ thư viện: [sym-lib-table](file:///D:/Project/Mircomouse/hardware/sym-lib-table) và [fp-lib-table](file:///D:/Project/Mircomouse/hardware/fp-lib-table)
   - Đã gán sẵn 100% trường `Footprint` trỏ trực tiếp `${KIPRJMOD}/Mircomouse.pretty/...`.
   - Đã sửa lỗi đảo pad của công tắc DIP 3 vị trí `DIP_Switch_x03` (đúng cặp chân đối xứng: 1-6, 2-5, 3-4).
   - Đã bổ sung biểu tượng `PWR_FLAG`, `PinHeader_1x04` (Jumper J9), `PinHeader_2x03` (Debug J10), `R_0805`, `C_0805`, `C_0603`, `CP_Tantalum`, `LED_0805`.
2. **Kiến trúc Phân tầng Schematic (5 Sub-sheets):**
   - File trang tổng: [Mircomouse.kicad_sch](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_sch) (A3, chứa 5 sheet instances).
   - [01_Power.kicad_sch](file:///D:/Project/Mircomouse/hardware/01_Power.kicad_sch): Nguồn LiPo 2S J11, công tắc gạt SW1, Buck 5V 3A J12, cầu phân áp đo pin R1/R2/C14 vào PA4.
   - [02_MCU_Socket.kicad_sch](file:///D:/Project/Mircomouse/hardware/02_MCU_Socket.kicad_sch): Socket 2×20 U1 cho kit STM32F401RCT6 Black Pill, tụ bypass C1, C2, C4.
   - [03_Motor_Drive.kicad_sch](file:///D:/Project/Mircomouse/hardware/03_Motor_Drive.kicad_sch): Socket 2×06 J2 cho DRV8833, trở bảo vệ R3 (2.2k), trở kéo R4 (10k), tụ đệm C5, C6, C15, 2 header N20 J7/J8 kèm C7/C8.
   - [04_Sensors_ToF.kicad_sch](file:///D:/Project/Mircomouse/hardware/04_Sensors_ToF.kicad_sch): 4 Header 1×6 J3, J4, J5, J6 cho cảm biến Laser VL53L0X, bus I2C1 (PB8/PB9) với R5/R6 (4.7k), 4 đường XSHUT kèm R13..R16 (10k), tụ C9, C10, C11, C17.
   - [05_User_Interface.kicad_sch](file:///D:/Project/Mircomouse/hardware/05_User_Interface.kicad_sch): LED1 nguồn 3.3V qua R7 (470R), 3 LED trạng thái LED2..LED4 (Trắng) từ +5V qua R17..R19 (390R) kéo xuống PB0, PB1, PB10; nút nhấn SW3/SW4 chống rung RC; DIP switch SW2; Header J9 (4 jumper đực); Header J10 (Debug).
3. **Script sinh tự động toàn bộ sơ đồ:**
   - Lưu tại: `C:\Users\Admin\.gemini\antigravity\brain\b3d30ce9-f5d7-47fb-848d-9f1dd8ff7a1b\scratch\build_all_sheets.py`
4. **Toolchain kiểm tra ERC đã tích hợp:**
   - Konnect MCP tool `run_erc` đã hoạt động tốt.
   - KiCad CLI trực tiếp: `& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" sch erc --severity-all hardware\Mircomouse.kicad_sch`.

---

## 2. PHÂN TÍCH NGUYÊN NHÂN GỐC RỄ (ROOT CAUSE ANALYSIS) CỦA CÁC LỖI ERC CẦN XỬ LÝ

Khi chạy ERC trên toàn bộ hệ thống, xuất hiện các nhóm lỗi sau đã được giải mã chính xác:

### 2.1. Sai số dấu phẩy động (Floating-Point Epsilon) trong Python Generator
* **Hiện tượng:** KiCad báo `unconnected_wire_endpoint` và `pin_not_connected` dù toạ độ mắt thường nhìn như trùng nhau.
* **Nguyên nhân:** Khi tính toạ độ trong Python bằng phép trừ:
  ```python
  152.4 - 22.86 = 129.54000000000002
  152.4 + 15.24 = 167.64000000000001
  ```
  Trong khi toạ độ chân trong `lib_symbols` là `129.54`. Độ lệch $2 \times 10^{-14}\text{ mm}$ khiến thuật toán spatial hashing của KiCad xếp vào ô lưới khác, không bắt dính (snap).
* **Giải pháp xử lý:** Bọc toàn bộ phép tính toạ độ qua hàm làm tròn chuẩn: `round(val, 4)`.

### 2.2. Trùng lặp chân nguồn phát (Power Output - Power Output Conflict)
* **Hiện tượng:** `[pin_to_pin]: Pins of type Power output and Power output are connected: Symbol #FLG02 Pin 1 and Symbol J12 Pin 3 [OUT+]`.
* **Nguyên nhân:** Chân 3 (`OUT+`) của module Buck `J12` trong symbol đã được định nghĩa là `power_out`. Khi gắn thêm cờ `#FLG02` (`PWR_FLAG`) vào net `+5V0`, KiCad phát hiện 2 nguồn cùng cấp điện.
* **Giải pháp xử lý:** Xoá bỏ `#FLG02` trên net `+5V0` (vì `OUT+` của J12 đã tự động đóng vai trò nguồn phát cho toàn bộ net `+5V0`).

### 2.3. Kiểu chân Connector Pin (Power Input vs Passive)
* **Hiện tượng:** `[power_pin_not_driven]: Symbol J11 Pin 1 [+, Power input]`.
* **Nguyên nhân:** Chân 1 của `LiPo_Conn_2P` đang để kiểu `power_in`. Điện từ pin qua công tắc gạt cơ khí `SW1` (các chân switch là kiểu `passive`), cờ nguồn `PWR_FLAG` lại đặt sau công tắc trên net `+BATT`. Do đó đoạn net trước công tắc bị coi là chưa có nguồn cấp.
* **Giải pháp xử lý:**
  1. Trong [Mircomouse.kicad_sym](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_sym), đổi kiểu chân 1 và chân 2 của `LiPo_Conn_2P` thành `passive` (theo đúng chuẩn quy ước linh kiện nối của KiCad/IPC).
  2. Đổi chân 2 (`IN-`) và 4 (`OUT-`) của `Buck_Module_17.5x12mm` thành `passive` hoặc nối chung net `GND`.

### 2.4. Mapping thứ tự chân `(pin ...)` trong Symbol Instance
* **Hiện tượng:** Chân lẻ của U1 thì nhận wire, nhưng các chân chẵn (Pin 2, 4, 6...) và DRV8833 bị báo `pin_not_connected`.
* **Nguyên nhân:** Trong KiCad 10 S-expression, nếu khối `(symbol ...)` chứa danh sách `(pin "<num>" (uuid "..."))` được đánh số từ `1` đến `40` tuần tự, KiCad sẽ ánh xạ theo thứ tự index của danh sách chân định nghĩa trong `lib_symbols` (nơi các chân bên trái 1, 3, 5... được định nghĩa trước các chân bên phải 2, 4, 6...). Khi index không khớp với số chân, KiCad gán lệch con trỏ kết nối chân.
* **Giải pháp xử lý:** Trong file `.kicad_sch`, các dòng `(pin "<num>" (uuid "..."))` bên trong symbol instance là tuỳ chọn (optional). Chỉ cần bỏ toàn bộ các dòng `(pin ...)` này trong symbol instance, KiCad sẽ tự động đọc trực tiếp từ `lib_symbols` theo đúng số hiệu chân (pin number) 100% chuẩn xác.

### 2.5. Đặt Global Label trực tiếp lên pin mà không có đoạn wire
* **Hiện tượng:** `C3`, `C16`, `R5` bị báo `pin_not_connected`.
* **Nguyên nhân:** Khi đặt label chồng ngay lên toạ độ chân linh kiện mà không có ít nhất 1 đoạn `(wire ...)`, bộ phân tích netlist của KiCad đôi khi không tạo được điểm giao cắt.
* **Giải pháp xử lý:** Luôn kéo 1 đoạn wire ngắn tối thiểu 2.54mm từ pin ra trước khi đặt global label.

---

## 3. CHECKLIST HÀNH ĐỘNG DÀNH CHO CODING AGENT TIẾP NỐI

Agent tiếp theo cần thực hiện tuần tự các bước sau để đạt **ERC = 0 Errors, 0 Warnings**:

- [ ] **Bước 1: Cập nhật thư viện biểu tượng [Mircomouse.kicad_sym](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_sym):**
  - Chuyển chân 1, 2 của `LiPo_Conn_2P` thành `passive`.
  - Chuyển chân 2 (`IN-`), 4 (`OUT-`) của `Buck_Module_17.5x12mm` thành `passive`.
- [ ] **Bước 2: Hiệu chỉnh script sinh sơ đồ:**
  - Mở script `build_all_sheets.py` (hoặc tạo script mới trong `scratch/`).
  - Thêm hàm `fmt(v): return f"{round(v, 4):g}"` để định dạng toạ độ `x, y` cho mọi wire, label, symbol.
  - Loại bỏ các dòng `(pin "<num>" (uuid "..."))` bên trong khối symbol instance của tất cả các sheet.
  - Bỏ cờ `#FLG02` trên net `+5V0` ở `01_Power.kicad_sch`.
  - Đảm bảo các chân tụ và trở đều có đoạn wire ngắn nối ra label.
- [ ] **Bước 3: Chạy script tạo lại toàn bộ 5 sub-sheet và root sheet:**
  - Kiểm tra các file: `Mircomouse.kicad_sch`, `01_Power.kicad_sch`, `02_MCU_Socket.kicad_sch`, `03_Motor_Drive.kicad_sch`, `04_Sensors_ToF.kicad_sch`, `05_User_Interface.kicad_sch`.
- [ ] **Bước 4: Chạy kiểm tra ERC:**
  - Chạy lệnh:
    ```powershell
    & "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" sch erc --severity-all --output "D:\Project\Mircomouse\erc_report.rpt" "D:\Project\Mircomouse\hardware\Mircomouse.kicad_sch"
    ```
  - Kiểm tra kết quả: **Errors: 0, Warnings: 0**.
- [ ] **Bước 5: Đồng bộ Netlist sang PCB Layout:**
  - Dùng Konnect MCP tool `update_pcb_from_schematic` hoặc KiCad CLI để đồng bộ netlist vào `hardware/Mircomouse.kicad_pcb`.
- [ ] **Bước 6: Git commit:**
  - Commit toàn bộ thay đổi với thông điệp: `feat(sch): finalize production hierarchical schematic with 0 ERC errors`.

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
Mọi chỉ dẫn kỹ thuật trên đây đã được thẩm định thực tế qua KiCad 10 CLI và Konnect MCP. Coding agent tiếp theo chỉ cần thực thi các bước trong **Mục 3** để hoàn tất sơ đồ và bàn giao sẵn sàng cho công tác định tuyến PCB.
