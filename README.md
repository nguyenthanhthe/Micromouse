# 🐭 Autonomous Micromouse Carrier Board & Embedded System (STM32F411CEU6)

[![Achievement](https://img.shields.io/badge/Result-Top%202%20(4.28s%20vs%20Top%201%203.88s)-gold?style=flat-square&logo=trophy)]()
[![Status](https://img.shields.io/badge/Course%20Status-Completed%20%26%20Frozen%20(v1.0)-16a34a?style=flat-square)]()
[![Platform](https://img.shields.io/badge/Platform-STM32F411CEU6%20(Arm%20Cortex--M4%20%40%20100MHz)-002855?style=flat-square&logo=stmicroelectronics)](https://www.st.com/en/microcontrollers-microprocessors/stm32f411ce.html)
[![EDA](https://img.shields.io/badge/EDA-KiCad%2010.0-blue?style=flat-square&logo=kicad)](https://www.kicad.org/)
[![DRC](https://img.shields.io/badge/KiCad%20DRC-0%20Unconnected%20%7C%200%20Clearance%20Errors-brightgreen?style=flat-square)]()
[![Firmware](https://img.shields.io/badge/Firmware-Bare--Metal%20C%2FC%2B%2B17%20%7C%2075.9KB%20Flash%20%7C%2059.1KB%20RAM-orange?style=flat-square)]()
[![Simulation](https://img.shields.io/badge/Verification-109%20Hub%20Tests%20%26%2012%2F12%20Matrix%20Pass-success?style=flat-square)]()
[![Academic Report](https://img.shields.io/badge/Report-41%20Pages%20PDF%20%7C%20Typst%20(UET%20Standard)-red?style=flat-square)](report/Bao_Cao_Nhung_Micromouse.pdf)

> **Dự án Bài tập lớn Môn học: Nhập môn Hệ thống nhúng (Lớp học phần: `2627I_ELT3240_1`)**  
> **Trường Đại học Công nghệ — Đại học Quốc gia Hà Nội (VNU-UET)**  
> **Giảng viên hướng dẫn:** TS. Phạm Đức Quang  
> **Sinh viên thực hiện (Nhóm 16):**
> - **Nguyễn Thanh Thế** — MSSV: `24022911`
> - **Phạm Quốc Hưng** — MSSV: `24022877`
> - **Nguyễn Tài Đức** — MSSV: `24021737`

---

## 🏆 THÀNH TÍCH TỔNG KẾT MÔN HỌC — TOP 2 CHUNG CUỘC (`4,28s`)

Môn học **Nhập môn Hệ thống nhúng** đã khép lại với thành tích **Top 2 toàn khóa — `4,28 giây`** hoàn thành toàn bộ sa bàn chữ U $180 \times 120\text{ cm}$ (chỉ đứng sau **Top 1: `3,88s`**) trong điều kiện thi đấu chính thức có **17 vật cản tĩnh + 2 vật cản ngẫu nhiên** và vượt dải phân cách về đích sạch sẽ.

### Video lượt chạy chính thức (`4,28s` — Top 2)

https://github.com/user-attachments/assets/875e7b94-a98c-488c-8770-20a738d51d21

### Ảnh thực tế robot & Xem nhanh trên mọi thiết bị

| Robot Micromouse thành phẩm thực tế | Lượt chạy `4,28s` trên sa bàn thi đấu |
|:---:|:---:|
| ![Robot Micromouse thực tế](docs/img_robot_real.jpg) | ![Lượt chạy 4.28s trên sa bàn](docs/run_4_28s.gif) |
| *Bo mạch carrier 2 lớp, Black Pill STM32F411CEU6, 4× VL53L0X gắn ngang `0°`/`±45°`, MPU-6050, DRV8833, 2× N20 + encoder, pin Li-Po 2S.* | *Bản xem nhanh lặp tự động trên cả Desktop, Mobile Web và GitHub Mobile App.* |

---

## 🔒 CHỐT FIRMWARE & LỘ TRÌNH PHÁT TRIỂN SAU MÔN HỌC

* **Chốt trạng thái hiện tại (Frozen — Kết thúc môn học):** Toàn bộ thiết kế phần cứng PCB V3 (`hardware/`), thuật toán điều khiển & firmware tự hành được **chốt đóng băng thuật toán** tại mốc hoàn thành môn học (`v1.0-final`):
  * **Nhánh [`main`](https://github.com/nguyenthanhthe/Micromouse/tree/main):** Kiến trúc C99/C++17 (`firmware/`) với tự khởi động `PWR+NRST`, định vị nón 9 tia VL53L0X, bộ bám đường Pure Pursuit + lập lịch lại A\* 2D đa mục tiêu, trình mô phỏng [`sim/`](sim/) và trạm điều khiển [`desktop_hub/`](desktop_hub/) (hỗ trợ cả tay cầm Xbox và bàn phím `W/A/S/D` qua Bluetooth BLE).
  * **Nhánh [`firmware-xe`](https://github.com/nguyenthanhthe/Micromouse/tree/firmware-xe):** Firmware thi đấu gọn nhẹ (`firmware/xe/`) đã nạp trực tiếp lên xe đạt thành tích **`4,28s` (Top 2)** trên sân thi thực tế (xem thêm bản cập nhật map tại nhánh [`update_map_obstacles`](https://github.com/nguyenthanhthe/Micromouse/tree/update_map_obstacles)).
* **Tính năng phát triển tiếp ở giai đoạn sau (Future Work):**
  * **📷 Tích hợp Camera & Thị giác máy tính:** Bổ sung camera xử lý ảnh nhận diện sa bàn / vật cản tầm xa, mở rộng khả năng quan sát ngoài mảng ToF đơn điểm.
  * **📱 Android Bluetooth App:** Phát triển ứng dụng di động Android kết nối trực tiếp BLE `HM-10` (`0xFFE1`) để điều khiển từ xa, giám sát telemetry trực tiếp và nạp tham số/quỹ đạo không cần laptop.

---

## 1. HÌNH ẢNH 3D BO MẠCH THỰC TẾ (KICAD 10 RENDER)

Bo mạch carrier 2 lớp kích thước $90.0 \times 81.5\text{ mm}$ được thiết kế module hóa hoàn toàn qua socket/header $2.54\text{ mm}$. Mọi linh kiện công suất, vi xử lý, cảm biến đều có thể tháo lắp dễ dàng mà không cần thao tác hàn chân QFP tinh xảo.

### Mặt trên bo mạch (Top Side - F.Cu)
![Mặt trên bo mạch Mircomouse](docs/img_pcb_top.png)
*Hình 1.1: Bo mạch mặt trên tích hợp Kit STM32F411 Black Pill, Driver DRV8833, 2 động cơ N20 kèm encoder, mảng 4 cảm biến ToF, IMU MPU-6050, Bluetooth HM-10, công tắc trượt nguồn THT và 2 nút bấm cấu hình.*

### Mặt dưới bo mạch (Bottom Side - B.Cu)
![Mặt dưới bo mạch Mircomouse](docs/img_pcb_bottom.png)
*Hình 1.2: Mặt phẳng tiếp địa GND Pour liền khối ($>5100\text{ mm}^2$) giảm thiểu vòng lặp dòng điện động cơ, logo UET in lụa, và 2 mắt quang ITR1502SR40A hướng thẳng xuống mặt sàn tại 2 góc mép mũi xe.*

---

## 2. BÀI TOÁN THI ĐẤU & CHIẾN LƯỢC ĐIỀU KHIỂN

### 2.1. Sa bàn thi đấu và Vật cản
Robot hoạt động trong sa bàn chữ U kích thước $180 \times 120\text{ cm}$ với đường biên và dải phân cách giữa sân bằng băng dính đen. Vùng khe giữa là khu vực **CẤM ĐI TẮT**.

![Sơ đồ sa bàn thi đấu](report/images/01_so_do_san_dau.png)
*Hình 2.1: Sơ đồ sa bàn thi đấu chữ U và các vùng vật cản theo quy định chính thức.*

*   **17 vật cản tĩnh:** Các khối xốp $10 \times 10 \times 10\text{ cm}$ cố định theo sơ đồ chính thức; tọa độ được nạp sẵn vào bộ theo dõi đường chạy.
*   **1 vật cản ngẫu nhiên (Lượt 2):** Bốc thăm 1 trong 4 vị trí đánh dấu sẵn trên nhánh phải (ô góc phải và ô đích) — robot phải tự phát hiện bằng mảng ToF và phản ứng tại chỗ.

### 2.2. Chiến lược đường chạy vàng và Tối ưu hóa điểm số
Công thức tính điểm Lượt 2 phạt cực nặng lỗi đè vạch ($-5$ điểm phạt + mất trắng $10$ điểm thưởng chạy sạch $= -15$ điểm) và lỗi xô vật cản ngẫu nhiên ($-5$ điểm phạt + mất $10$ điểm chạy sạch + mất $15$ điểm của hộp $= -30$ điểm). Do đó, chiến lược tối thượng là: **"Chạy sạch & Né vật cản" $\gg$ "Tốc độ"**.

*   Robot chạy theo **đường chạy vàng (golden path)** duy nhất dài $270\text{ cm}$ (~$10\text{ s}$), tính toán offline trên simulator để né trọn 17 vật tĩnh, với tốc độ hành trình $28\text{ cm/s}$.
*   Bộ theo dõi **Pure Pursuit thích ứng**: lookahead co giãn theo tốc độ (gọn ở khúc cua, dài ở đường thẳng), curvature bị chặn bởi giới hạn gia tốc ngang $3.5\text{ m/s}^2$ nên các vòng cung luôn trơn tru, không cut-corner.
*   Khi chạy thẳng, cặp ToF chéo $\pm 45^\circ$ **re-localize odometry** về tâm hành lang theo thời gian thực, triệt tiêu trượt encoder tích lũy; sai số chéo làn (XTE) được bù liên tục.
*   Khi gặp vật ngẫu nhiên không có trong bản đồ, mảng ToF phát hiện return "lạ" và **guard dừng an toàn trước vật**: khoảng cách mũi xe thực đo $8.6\text{ cm}$ — không xô khối, giữ trọn điểm chạy sạch.

---

## 3. THÔNG SỐ KỸ THUẬT PHẦN CỨNG (BẢN V3 TỐI ƯU)

| Hạng mục | Thông số kỹ thuật | Ghi chú thiết kế |
|---|---|---|
| **Kích thước bo mạch** | $90.0 \times 81.5\text{ mm}$ (dày $1.6\text{ mm}$) | Bo mạch 2 lớp (FR4, $1\text{ oz}$ đồng) |
| **Vi điều khiển chính** | **STM32F411CEU6** (WeAct Black Pill V3.1) | Lõi ARM Cortex-M4, $100\text{ MHz}$, 512KB Flash, 128KB SRAM |
| **Mạch công suất động cơ** | TI **DRV8833** Dual H-Bridge Module | Dòng định mức 1.5A/kênh, điều khiển qua 4 kênh PWM đồng bộ pha |
| **Động cơ & Encoder** | 2× Động cơ **N20** (tỉ số truyền 1:50) kèm Encoder từ | $1400\text{ xung/vòng}$ bánh xe; đường kính bánh $32\text{ mm}$, khoảng cách trục $72\text{ mm}$ |
| **Cảm biến khoảng cách** | 4× **VL53L0X** Laser Time-of-Flight (ToF) | Mảng gắn ngang $0^\circ$ đối xứng ($+45^\circ, +10^\circ, -10^\circ, -45^\circ$), đổi địa chỉ động `0x30..0x33` |
| **Cảm biến dò vạch biên** | 2× **ITR1502SR40A** SMD quang phản xạ tại mũi xe | Đọc trực tiếp ADC1 12-bit, bản thực tế dùng đơn cảm biến trái `SENS1 (PB0)` (`SENS2` ngắt phần cứng), ngắt AWD $\approx 33\ \mu\text{s}$ |
| **Cảm biến quán tính** | **MPU-6050** 6-DoF IMU Module | Giao tiếp bus I2C1 chung, ngắt Data Ready qua `PC13` (EXTI13) |
| **Truyền thông không dây** | Module Bluetooth **HM-10** | UART1 ($115200\text{ bps}$), nhận lệnh điều khiển thủ công ở Lượt 1 |
| **Khối nguồn** | Pin **Li-Po 2S** ($7.4\text{V} - 8.4\text{V}$) + Buck **MP1584EN** ($5\text{V}/3\text{A}$) | P-MOSFET AO3401A (Q1) chống cắm ngược; cầu phân áp đo pin $R_1=100\text{k}, R_2=33\text{k}$ |
| **Quy tắc an toàn cơ khí** | 4 lỗ ốc gá động cơ $H_1 - H_4$ | Bán kính cách ly đồng $2.6\text{ mm}$, khoảng hở an toàn thực tế $> 1.45\text{ mm}$ |
| **Kiểm tra quy tắc thiết kế** | **KiCad 10 DRC: 100% Pass** | **0 unconnected items** · **0 copper clearance violations** |

---

## 4. BẢNG PHÂN BỔ NGOẠI VI & CHÂN GPIO THÀNH PHẨM

Danh sách các chân ngoại vi vi điều khiển STM32F411CEU6 thực sự kết nối và sử dụng trên bo mạch:

| Chân MCU | Tên Net | Chức năng ngoại vi | Cấu hình & Vai trò kỹ thuật |
|:---:|---|---|---|
| **PA0** | `MOT_IN1` | **TIM2_CH1** (AF1) | PWM Động cơ Trái (chiều 1) - Tần số băm xung $20\text{ kHz}$ đồng bộ |
| **PA1** | `MOT_IN2` | **TIM2_CH2** (AF1) | PWM Động cơ Trái (chiều 2) |
| **PA2** | `MOT_IN3` | **TIM2_CH3** (AF1) | PWM Động cơ Phải (chiều 1) |
| **PA3** | `MOT_IN4` | **TIM2_CH4** (AF1) | PWM Động cơ Phải (chiều 2) |
| **PA4** | `VBAT_SENSE` | **ADC1_IN4** | Đo điện áp pin Li-Po qua cầu phân áp tỉ lệ $4.03$ |
| **PA5** | `MOT_EEP` | GPIO Output | Kích hoạt chân nSLEEP của DRV8833 (qua trở $2.2\text{ k}\Omega$) |
| **PA6** | `ENC_L_A` | **TIM3_CH1** (AF2) | Encoder Trái pha A (Giải mã phần cứng $\times 4$) |
| **PA7** | `ENC_L_B` | **TIM3_CH2** (AF2) | Encoder Trái pha B |
| **PA8** | `LINE_LED_EN` | GPIO Output | Kích hoạt N-MOSFET Q2 cấp nguồn LED phát hồng ngoại ITR1502 |
| **PA9** | `UART1_TX` | **USART1_TX** (AF7) | Truyền dữ liệu telemetry Bluetooth ($115200\text{ baud}$) |
| **PA10** | `UART1_RX` | **USART1_RX** (AF7) | Nhận lệnh điều khiển thủ công Lượt 1 từ máy tính |
| **PA15** | `BTN_START` | GPIO Input (Pull-up) | Nút nhấn xuất phát Lượt 2 (tích hợp chống dội $20\text{ ms}$) |
| **PB0** | `LINE_SENS_L` | **ADC1_IN8** | Tín hiệu tương tự cảm biến dò vạch mép mũi trái |
| **PB1** | `LINE_SENS_R` | **ADC1_IN9** | Tín hiệu tương tự cảm biến dò vạch mép mũi phải |
| **PB5** | `BTN_MODE` | GPIO Input (Pull-up) | Nút chọn chế độ hoạt động (Quét map / Đặt lại vị trí) |
| **PB6** | `ENC_R_A` | **TIM4_CH1** (AF2) | Encoder Phải pha A (Giải mã phần cứng $\times 4$) |
| **PB7** | `ENC_R_B` | **TIM4_CH2** (AF2) | Encoder Phải pha B |
| **PB8** | `I2C1_SCL` | **I2C1_SCL** (AF4) | Xung nhịp I2C chung ($400\text{ kHz}$) cho 4 ToF & IMU |
| **PB9** | `I2C1_SDA` | **I2C1_SDA** (AF4) | Đường truyền dữ liệu I2C chung |
| **PB10** | `LED_STATUS` | GPIO Output | Đèn LED báo trạng thái robot |
| **PB12** | `XSHUT_1` | GPIO Output (OD) | Chân điều khiển đổi địa chỉ ToF Chéo-Trái (+45°) thành `0x30` |
| **PB13** | `XSHUT_2` | GPIO Output (OD) | Chân điều khiển đổi địa chỉ ToF Trước-Trái (+10°) thành `0x31` |
| **PB14** | `XSHUT_3` | GPIO Output (OD) | Chân điều khiển đổi địa chỉ ToF Trước-Phải (−10°) thành `0x32` |
| **PB15** | `XSHUT_4` | GPIO Output (OD) | Chân điều khiển đổi địa chỉ ToF Chéo-Phải (−45°) thành `0x33` |
| **PC13** | `MPU_INT` | EXTI13 Input | Nhận tín hiệu ngắt Data Ready từ IMU MPU-6050 |
| **PC14, PC15** | `J9_PC14/15` | Header J9 | Đưa ra header cắm dự phòng (tắt LSE) |

---

## 5. KIẾN TRÚC PHẦN MỀM NHÚNG (BARE-METAL C / C++17)

Toàn bộ mã nguồn firmware chính nằm tại thư mục [`firmware/`](firmware/) được thiết kế phân tầng rõ ràng, biên dịch không dùng RTOS và **không cấp phát động (0 heap)**:

```
firmware/
├── app/               ← Vòng lặp chính, máy trạng thái FSM, PWR+NRST auto-start (app_fsm.c, robot_config.h)
├── bsp/               ← Tầng trừu tượng phần cứng (PWM, ADC, Encoder, I2C, UART, IWDG, RTC Backup)
├── control/           ← PI vận tốc 200Hz, Pure Pursuit, profile tốc độ, guard an toàn, odometry
├── drivers/           ← Trình điều khiển linh kiện (DRV8833, VL53L0X, ITR1502, MPU6050, HM-10)
├── navigation/        ← Đường chạy vàng, A* 2D đa mục tiêu (C++17), suy rộng ToF nón 9 tia, ghi đường mẫu
└── tools/             ← Bộ kiểm thử trên máy tính (host_sim.c, test_matrix.c, test_a_star.cpp...)
```

### Các tính năng nhúng nổi bật:
1. **Máy trạng thái 7 pha:** `ARMED` $\rightarrow$ `START_DELAY` $\rightarrow$ `RUN` $\rightarrow$ `RECOVERY` $\rightarrow$ `FINISHED`, kèm `MANUAL` (điều khiển Lượt 1 qua Bluetooth) và `CALIBRATE` (hiệu chuẩn ngưỡng sàn ngay trên bo); nút bấm chống dội hai cạnh hỗ trợ đa cử chỉ (nhấn đơn / đếm số lần / giữ).
2. **Bộ điều khiển vòng kín:** Vòng lặp PI vận tốc $200\text{ Hz}$ bù điện áp phi tuyến và ma sát tĩnh của động cơ N20.
3. **Re-localization thời gian thực:** cặp ToF chéo $\pm45^\circ$ đo khoảng lệch tới 2 tường hành lang, nudge odometry về tâm làn với hằng số thời gian $\approx 0.7\text{ s}$ — XTE về đích chỉ còn $\approx 1.4\text{ cm}$.
4. **Ngưỡng halt hình học cho mảng ToF:** cảm biến chéo sườn chỉ phanh khi vật cạn $< 28\text{ mm}$ (tránh halt nhầm ở đặt lệch/trôi gyro), cảm biến nhìn thẳng giữ $40\text{ mm}$ chống đâm đầu; return "lạ" không có trong bản đồ dừng sớm từ $110\text{ mm}$.
5. **Phản xạ phanh Analog Watchdog:** Ngắt phần cứng ADC ngắt cầu H trong $\approx 33\ \mu\text{s}$ khi chớm chạm vạch băng dính đen, sau đó kích hoạt chuỗi hành vi lùi xe và quay vào lòng đường chạy.
6. **IWDG watchdog độc lập ($\approx 200\text{ ms}$):** khởi động sau khi toàn bộ cảm biến boot thành công, auto-reset nếu vòng lặp chính treo — xe không bao giờ chạy mù.
7. **Kiểm chứng mô phỏng tự động (`test_matrix.c`):** ma trận 12 kịch bản 3 chiều — 4 lỗi phần cứng (trượt bánh, lệch motor, trôi gyro, rớt ToF), 5 lỗi bản đồ (4 toạ độ bốc thăm + sân dán lệch $\pm 2\text{ cm}$), 3 điều kiện ban đầu (đặt lệch, failover encoder) — **12/12 PASSED**, chạy bằng `build/host_sim matrix`.

---

## 6. BÁO CÁO HỌC THUẬT UET (TYPST)

Báo cáo chính thức của đề tài gồm **41 trang** được soạn thảo bằng **Typst** theo quy chuẩn nghiêm ngặt của Trường ĐH Công nghệ – ĐHQGHN:
*   File báo cáo PDF hoàn chỉnh: [**`report/Bao_Cao_Nhung_Micromouse.pdf`**](report/Bao_Cao_Nhung_Micromouse.pdf)
*   Mã nguồn báo cáo: [`report/main.typ`](report/main.typ) và template [`report/uet_template.typ`](report/uet_template.typ)

### Lệnh biên dịch báo cáo ra PDF:
```powershell
# Biên dịch một lần ra file PDF hoàn thiện:
typst compile report/main.typ report/Bao_Cao_Nhung_Micromouse.pdf

# Chế độ theo dõi tự động cập nhật khi chỉnh sửa:
typst watch report/main.typ report/Bao_Cao_Nhung_Micromouse.pdf
```

---

## 7. XUẤT FILE GIA CÔNG PCB (GERBER & DRILL)

Nếu cần xuất lại bộ tệp Gerber và file khoan từ file thiết kế KiCad 10:
```powershell
$KICAD = "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"

# 1. Xuất 9 lớp Gerber RS-274X
& $KICAD pcb export gerbers --layers F.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts --subtract-soldermask --output gerber/ hardware/Mircomouse.kicad_pcb

# 2. Xuất file khoan Excellon (tách riêng PTH và NPTH)
& $KICAD pcb export drill --format excellon --drill-origin absolute --excellon-separate-th --output gerber/ hardware/Mircomouse.kicad_pcb
```

---

## 8. CẤU TRÚC THƯ MỤC TOÀN BỘ DỰ ÁN

```
Mircomouse/
├── README.md                           ← Tài liệu tổng quan & thành tích dự án (file này)
├── CHANGELOG.md                        ← Nhật ký thay đổi và kết quả kiểm thử chi tiết
├── desktop_hub/                        ← Trạm điều khiển & Telemetry BLE (FastAPI Web + PyQt6 + WASD/Xbox)
├── sim/                                ← Bộ mô phỏng sa bàn động học (Python) & layout chính thức
├── scripts/                            ← Công cụ số hóa ảnh sân ngày thi & pipeline nạp nhanh
├── report/                             ← Thư mục báo cáo học thuật Typst (PDF 41 trang)
│   ├── Bao_Cao_Nhung_Micromouse.pdf    ← File PDF báo cáo hoàn chỉnh
│   ├── main.typ                        ← Mã nguồn văn bản báo cáo
│   ├── uet_template.typ                ← Template phom dáng chuẩn UET
│   └── images/                         ← Hình ảnh phục vụ in ấn báo cáo
├── firmware/                           ← Mã nguồn C/C++ nhúng chính (bare-metal, 0 heap)
│   ├── app/                            ← Logic ứng dụng, FSM và cấu hình hệ thống
│   ├── bsp/                            ← Trình khởi tạo ngoại vi STM32F4 (kèm IWDG)
│   ├── control/                        ← Thuật toán điều khiển PI, Pure Pursuit & safety guard
│   ├── drivers/                        ← Driver linh kiện (VL53L0X, DRV8833, MPU6050...)
│   ├── navigation/                     ← Đường chạy vàng, A* 2D, suy rộng ToF, re-localization tường
│   └── tools/                          ← Kiểm thử máy tính: host_sim.c, test_matrix.c, test_a_star.cpp
├── hardware/                           ← Thiết kế phần cứng trên KiCad 10
│   ├── Mircomouse.kicad_pcb            ← Bản vẽ mạch in PCB 2 lớp
│   ├── Mircomouse.kicad_pro            ← File dự án KiCad
│   ├── 01_Power.kicad_sch              ← Nguyên lý: Khối nguồn & Pin
│   ├── 02_MCU_Socket.kicad_sch         ← Nguyên lý: Socket STM32F411
│   ├── 03_Motor_Drive.kicad_sch        ← Nguyên lý: Cầu H & Động cơ
│   ├── 04_Sensors_ToF.kicad_sch        ← Nguyên lý: Mảng ToF & Mắt Line
│   ├── 05_User_Interface.kicad_sch     ← Nguyên lý: Nút bấm & Đèn LED
│   └── Mircomouse.pretty/              ← Thư viện footprint linh kiện
└── docs/                               ← Tài liệu kỹ thuật, ảnh thực tế & media dự án
    ├── img_robot_real.jpg              ← Ảnh robot Micromouse thành phẩm thực tế
    ├── run_4_28s.gif                   ← Bản xem nhanh lượt chạy 4,28s (Top 2)
    ├── FIELD_BRINGUP_AND_TUNING_GUIDE.md ← Hướng dẫn bring-up phần cứng & tuning PID tại sân
    ├── TELEMETRY_PROTOCOL.md           ← Giao thức lệnh $-command qua Bluetooth (ground station)
    ├── GPIO_MAP.md                     ← Sơ đồ chân chi tiết V3.0
    ├── LUAT_THI_NHUNG_CHINH_THUC.md    ← Thể thức luật thi đấu chính thức
    ├── Mircomouse_Schematic.pdf        ← Sơ đồ nguyên lý xuất từ KiCad 10
    ├── img_pcb_top.png                 ← Ảnh render 3D mặt trước (1920x1080)
    └── img_pcb_bottom.png              ← Ảnh render 3D mặt sau (1920x1080)
```
