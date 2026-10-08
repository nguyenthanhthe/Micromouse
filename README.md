# 🐭 Autonomous Micromouse Carrier Board & Embedded System (STM32F401RCT6)

[![Platform](https://img.shields.io/badge/Platform-STM32F401RCT6%20(Arm%20Cortex--M4%20%40%2084MHz)-002855?style=flat-square&logo=stmicroelectronics)](https://www.st.com/en/microcontrollers-microprocessors/stm32f401rc.html)
[![EDA](https://img.shields.io/badge/EDA-KiCad%2010.0-blue?style=flat-square&logo=kicad)](https://www.kicad.org/)
[![DRC](https://img.shields.io/badge/KiCad%20DRC-0%20Unconnected%20%7C%200%20Clearance%20Errors-brightgreen?style=flat-square)]()
[![DFM](https://img.shields.io/badge/DFM-JLCPCB%202--Layer%20Pass-green?style=flat-square)]()
[![Firmware](https://img.shields.io/badge/Firmware-Bare--Metal%20C%20%7C%2040.6KB%20Flash%20%7C%203.6KB%20RAM-orange?style=flat-square)]()
[![Simulation](https://img.shields.io/badge/Simulation-9%2F9%20Scenarios%20Passed%20(100%25)-success?style=flat-square)]()
[![Academic Report](https://img.shields.io/badge/Report-43%20Pages%20PDF%20%7C%20Typst%20(UET%20Standard)-red?style=flat-square)](report/Bao_Cao_Nhung_Micromouse.pdf)

> **Dự án Bài tập lớn Môn học: Nhập môn Hệ thống nhúng (Lớp học phần: `2627I_ELT3240_1`)**  
> **Trường Đại học Công nghệ — Đại học Quốc gia Hà Nội (VNU-UET)**  
> **Giảng viên hướng dẫn:** TS. Phạm Đức Quang  
> **Sinh viên thực hiện (Nhóm đề tài):**
> - **Nguyễn Thanh Thế** — MSSV: `24022911`
> - **Phạm Quốc Hưng** — MSSV: `24022877`
> - **Nguyễn Tài Đức** — MSSV: `24021737`

---

## 1. HÌNH ẢNH 3D BO MẠCH THỰC TẾ (KICAD 10 RENDER)

Bo mạch carrier 2 lớp kích thước $90.0 \times 81.5\text{ mm}$ được thiết kế module hóa hoàn toàn qua socket/header $2.54\text{ mm}$. Mọi linh kiện công suất, vi xử lý, cảm biến đều có thể tháo lắp dễ dàng mà không cần thao tác hàn chân QFP tinh xảo.

### Mặt trên bo mạch (Top Side - F.Cu)
![Mặt trên bo mạch Mircomouse](docs/img_pcb_top.png)
*Hình 1.1: Bo mạch mặt trên tích hợp Kit STM32F401 Black Pill, Driver DRV8833, 2 động cơ N20 kèm encoder, mảng 4 cảm biến ToF, IMU MPU-6050, Bluetooth HC-05, công tắc trượt nguồn THT và 2 nút bấm cấu hình.*

### Mặt dưới bo mạch (Bottom Side - B.Cu)
![Mặt dưới bo mạch Mircomouse](docs/img_pcb_bottom.png)
*Hình 1.2: Mặt phẳng tiếp địa GND Pour liền khối ($>5100\text{ mm}^2$) giảm thiểu vòng lặp dòng điện động cơ, logo UET in lụa, và 2 mắt quang TCRT5000 hướng thẳng xuống mặt sàn tại 2 góc mép mũi xe.*

---

## 2. BÀI TOÁN THI ĐẤU & CHIẾN LƯỢC ĐIỀU KHIỂN

### 2.1. Sa bàn thi đấu và Vật cản
Robot hoạt động trong sa bàn chữ U kích thước $180 \times 120\text{ cm}$ với đường biên và dải phân cách giữa sân bằng băng dính đen. Vùng khe giữa là khu vực **CẤM ĐI TẮT**.

![Sơ đồ sa bàn thi đấu](report/images/01_so_do_san_dau.png)
*Hình 2.1: Sơ đồ sa bàn thi đấu chữ U và các vùng vật cản theo quy định chính thức.*

*   **8 vật cản tĩnh:** Các khối xốp $10 \times 10 \times 10\text{ cm}$ cố định vị trí suốt buổi thi.
*   **2 vật cản ngẫu nhiên (Lượt 2):** Bốc thăm ngẫu nhiên 1 khối tại khu vực A (ô 1, 2, 3) và 1 khối tại khu vực B (ô 4, 5, 6), tạo thành đúng $3 \times 3 = 9$ kịch bản tổ hợp.

### 2.2. Chiến lược 9 Quỹ đạo và Tối ưu hóa điểm số
Công thức tính điểm Lượt 2 phạt cực nặng lỗi đè vạch ($-5$ điểm phạt + mất trắng $10$ điểm thưởng chạy sạch $= -15$ điểm) và lỗi xô vật cản ngẫu nhiên ($-5$ điểm phạt + mất $10$ điểm chạy sạch + mất $15$ điểm của hộp $= -30$ điểm). Do đó, chiến lược tối thượng là: **"Chạy sạch & Né vật cản" $\gg$ "Tốc độ"**.

![9 Quỹ đạo né vật cản](report/images/quy_dao_9_kich_ban.png)
*Hình 2.2: Bản đồ 9 quỹ đạo trơn tru được tính toán sẵn từ thuật toán Dijkstra và trung bình trượt trên lưới chiếm chỗ.*

- Robot di chuyển theo đường cơ sở an toàn với tốc độ hành trình $28\text{ cm/s}$.
- Khi tiếp cận các giao lộ quyết định, mảng 4 cảm biến laser ToF quét liên tục và biểu quyết đa số (Voting Matrix) để xác định chính xác ô có vật cản.
- Robot chuyển mượt mà sang 1 trong 9 quỹ đạo tính sẵn, đảm bảo khoảng cách an toàn từ tâm robot đến mép hộp luôn đạt $\ge 9.4\text{ cm}$.

---

## 3. THÔNG SỐ KỸ THUẬT PHẦN CỨNG (BẢN V3 TỐI ƯU)

| Hạng mục | Thông số kỹ thuật | Ghi chú thiết kế |
|---|---|---|
| **Kích thước bo mạch** | $90.0 \times 81.5\text{ mm}$ (dày $1.6\text{ mm}$) | Bo mạch 2 lớp (FR4, $1\text{ oz}$ đồng) |
| **Vi điều khiển chính** | **STM32F401RCT6** (WeAct Black Pill V3.1) | Lõi ARM Cortex-M4, $84\text{ MHz}$, 256KB Flash, 64KB SRAM |
| **Mạch công suất động cơ** | TI **DRV8833** Dual H-Bridge Module | Dòng định mức 1.5A/kênh, điều khiển qua 4 kênh PWM đồng bộ pha |
| **Động cơ & Encoder** | 2× Động cơ **N20** (tỉ số truyền 1:50) kèm Encoder từ | $1400\text{ xung/vòng}$ bánh xe; đường kính bánh $32\text{ mm}$, khoảng cách trục $72\text{ mm}$ |
| **Cảm biến khoảng cách** | 4× **VL53L0X** Laser Time-of-Flight (ToF) | Mảng cánh cung ($+30^\circ, 0^\circ, -30^\circ, -90^\circ$), đổi địa chỉ động `0x30..0x33` |
| **Cảm biến dò vạch biên** | 2× **TCRT5000** Quang phản xạ tại mũi xe | Đọc trực tiếp ADC1 12-bit, mạch cực phát chung (Emitter-Follower), ngắt AWD $\approx 33\ \mu\text{s}$ |
| **Cảm biến quán tính** | **MPU-6050** 6-DoF IMU Module | Giao tiếp bus I2C1 chung, ngắt Data Ready qua `PC13` (EXTI13) |
| **Truyền thông không dây** | Module Bluetooth **HC-05** | UART1 ($115200\text{ bps}$), nhận lệnh điều khiển thủ công ở Lượt 1 |
| **Khối nguồn** | Pin **Li-Po 2S** ($7.4\text{V} - 8.4\text{V}$) + Buck **MP1584EN** ($5\text{V}/3\text{A}$) | Diode Schottky SS34 chống cắm ngược; cầu phân áp đo pin $R_1=100\text{k}, R_2=33\text{k}$ |
| **Quy tắc an toàn cơ khí** | 4 lỗ ốc gá động cơ $H_1 - H_4$ | Bán kính cách ly đồng $2.6\text{ mm}$, khoảng hở an toàn thực tế $> 1.45\text{ mm}$ |
| **Kiểm tra quy tắc thiết kế** | **KiCad 10 DRC: 100% Pass** | **0 unconnected items** · **0 copper clearance violations** |

---

## 4. BẢNG PHÂN BỔ NGOẠI VI & CHÂN GPIO (24 CHÂN TÍN HIỆU)

Chi tiết bảng phân bổ chân trên vi điều khiển STM32F401RCT6 (tham khảo đầy đủ tại [`docs/GPIO_MAP.md`](docs/GPIO_MAP.md)):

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
| **PA8** | `NC / TP` | Testpoint tự do | Đã thu hồi an toàn sau khi bỏ DIP switch |
| **PA9** | `UART1_TX` | **USART1_TX** (AF7) | Truyền dữ liệu telemetry Bluetooth ($115200\text{ baud}$) |
| **PA10** | `UART1_RX` | **USART1_RX** (AF7) | Nhận lệnh điều khiển thủ công Lượt 1 từ máy tính |
| **PA11, PA12** | `USB_DM, DP` | USB OTG FS | Cổng Type-C cắm nạp mã qua chế độ System Bootloader (DFU) |
| **PA15** | `BTN_START` | GPIO Input (Pull-up) | Nút nhấn xuất phát Lượt 2 (tích hợp chống dội $20\text{ ms}$) |
| **PB0** | `LINE_SENS_L` | **ADC1_IN8** | Tín hiệu tương tự cảm biến dò vạch mép mũi trái |
| **PB1** | `LINE_SENS_R` | **ADC1_IN9** | Tín hiệu tương tự cảm biến dò vạch mép mũi phải |
| **PB2** | `NC (BOOT1)` | BOOT1 phần cứng | ⚠️ **Bỏ trở R4 (DNP)**, để hở để vào DFU an toàn |
| **PB3, PB4** | `NC / TP` | Testpoint tự do | Thu hồi sau khi bỏ DIP switch, để hở an toàn |
| **PB5** | `BTN_MODE` | GPIO Input (Pull-up) | Nút chọn chế độ hoạt động (Quét map / Đặt lại vị trí) |
| **PB6** | `ENC_R_A` | **TIM4_CH1** (AF2) | Encoder Phải pha A (Giải mã phần cứng $\times 4$) |
| **PB7** | `ENC_R_B` | **TIM4_CH2** (AF2) | Encoder Phải pha B |
| **PB8** | `I2C1_SCL` | **I2C1_SCL** (AF4) | Xung nhịp I2C chung ($400\text{ kHz}$) cho 4 ToF & IMU |
| **PB9** | `I2C1_SDA` | **I2C1_SDA** (AF4) | Đường truyền dữ liệu I2C chung |
| **PB10** | `LED_STATUS` | GPIO Output | Đèn LED báo trạng thái robot |
| **PB12** | `XSHUT_1` | GPIO Output (OD) | Chân điều khiển đổi địa chỉ ToF Trước-Trái thành `0x30` |
| **PB13** | `XSHUT_2` | GPIO Output (OD) | Chân điều khiển đổi địa chỉ ToF Trước-Giữa thành `0x31` |
| **PB14** | `XSHUT_3` | GPIO Output (OD) | Chân điều khiển đổi địa chỉ ToF Chéo-Phải thành `0x32` |
| **PB15** | `XSHUT_4` | GPIO Output (OD) | Chân điều khiển đổi địa chỉ ToF Phải thành `0x33` |
| **PC13** | `MPU_INT` | EXTI13 Input | Nhận tín hiệu ngắt Data Ready từ IMU MPU-6050 |
| **PC14, PC15** | `J9_PC14/15` | Header J9 | Đưa ra header cắm dự phòng (tắt LSE) |

---

## 5. KIẾN TRÚC PHẦN MỀM NHÚNG (BARE-METAL C)

Toàn bộ mã nguồn firmware nằm tại thư mục [`firmware/`](firmware/) được thiết kế phân tầng rõ ràng, biên dịch không dùng RTOS để tối ưu tài nguyên ($40.6\text{ KB}$ Flash, $3.6\text{ KB}$ RAM):

```
firmware/
├── app/               ← Vòng lặp chính, máy trạng thái FSM (main.c, robot_config.h)
├── bsp/               ← Tầng trừu tượng phần cứng (PWM, ADC, Encoder, I2C, UART)
├── control/           ← Điều khiển vận tốc PI 200Hz, Pure Pursuit, lưới an toàn
├── drivers/           ← Trình điều khiển linh kiện (DRV8833, VL53L0X, TCRT5000, MPU6050, HC-05)
├── navigation/        ← Bộ thư viện 9 quỹ đạo, thuật toán biểu quyết ToF
└── tools/             ← Bộ mô phỏng trên máy tính (host_sim.c)
```

### Các tính năng nhúng nổi bật:
1. **Máy trạng thái 6 pha:** `ARMED` (tự cân chỉnh cảm biến trong 30s) $\rightarrow$ `START_DELAY` $\rightarrow$ `RUN` $\rightarrow$ `RECOVERY` $\rightarrow$ `FINISHED` / `MANUAL`.
2. **Bộ điều khiển vòng kín:** Vòng lặp PI vận tốc $200\text{ Hz}$ bù điện áp phi tuyến và ma sát tĩnh của động cơ N20.
3. **Phản xạ phanh Analog Watchdog:** Ngắt phần cứng ADC ngắt cầu H trong $\approx 33\ \mu\text{s}$ khi chớm chạm vạch băng dính đen, sau đó kích hoạt chuỗi hành vi lùi xe và quay vào lòng đường chạy.
4. **Kiểm chứng mô phỏng độc lập (`host_sim.c`):** Chạy thử trực tiếp thuật toán trên máy tính với 9/9 kịch bản bố trí vật cản ngẫu nhiên; $100\%$ cán đích thành công trong thời gian $11 - 12\text{ giây}$.

---

## 6. BÁO CÁO HỌC THUẬT UET (TYPST)

Báo cáo chính thức của đề tài gồm **43 trang** được soạn thảo bằng **Typst** theo quy chuẩn nghiêm ngặt của Trường ĐH Công nghệ – ĐHQGHN:
*   File báo cáo PDF hoàn chỉnh: [**`report/Bao_Cao_Nhung_Micromouse.pdf`**](report/Bao_Cao_Nhung_Micromouse.pdf)
*   Mã nguồn báo cáo: [`report/main.typ`](report/main.typ) và template [`report/uet_template.typ`](report/uet_template.typ)
*   Quy trình biên soạn: [`docs/QUY_TRINH_BAO_CAO_TYPST.md`](docs/QUY_TRINH_BAO_CAO_TYPST.md)

### Lệnh biên dịch báo cáo ra PDF:
```powershell
# Biên dịch một lần ra file PDF hoàn thiện:
typst compile report/main.typ report/Bao_Cao_Nhung_Micromouse.pdf

# Chế độ theo dõi tự động cập nhật khi chỉnh sửa:
typst watch report/main.typ report/Bao_Cao_Nhung_Micromouse.pdf
```

---

## 7. XUẤT FILE GIA CÔNG PCB (GERBER & DRILL)

Trọn bộ file Gerber sẵn sàng gửi thẳng cho nhà máy JLCPCB đã được đóng gói tại [`gerber/Mircomouse_JLCPCB_gerber.zip`](gerber/Mircomouse_JLCPCB_gerber.zip).

Nếu cần xuất lại từ file thiết kế KiCad 10:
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
├── README.md                           ← Tài liệu tổng quan dự án (file này)
├── report/                             ← Thư mục báo cáo học thuật Typst
│   ├── Bao_Cao_Nhung_Micromouse.pdf    ← File PDF báo cáo 43 trang hoàn chỉnh
│   ├── main.typ                        ← Mã nguồn văn bản báo cáo
│   ├── uet_template.typ                ← Template phom dáng chuẩn UET
│   └── images/                         ← Hình ảnh phục vụ in ấn báo cáo
├── firmware/                           ← Mã nguồn C nhúng (bare-metal)
│   ├── app/                            ← Logic ứng dụng và cấu hình hệ thống
│   ├── bsp/                            ← Trình khởi tạo ngoại vi STM32F4
│   ├── control/                        ← Thuật toán điều khiển PID & Pure Pursuit
│   ├── drivers/                        ← Driver linh kiện (VL53L0X, DRV8833, MPU6050...)
│   ├── navigation/                     ← 9 quỹ đạo và bộ biểu quyết ToF
│   └── tools/host_sim.c                ← Bộ kiểm thử mô phỏng máy tính
├── hardware/                           ← Thiết kế phần cứng trên KiCad 10
│   ├── Mircomouse.kicad_pcb            ← Bản vẽ mạch in PCB 2 lớp
│   ├── Mircomouse.kicad_pro            ← File dự án KiCad
│   ├── 01_Power.kicad_sch              ← Nguyên lý: Khối nguồn & Pin
│   ├── 02_MCU_Socket.kicad_sch         ← Nguyên lý: Socket STM32F401
│   ├── 03_Motor_Drive.kicad_sch        ← Nguyên lý: Cầu H & Động cơ
│   ├── 04_Sensors_ToF.kicad_sch        ← Nguyên lý: Mảng ToF & Mắt Line
│   ├── 05_User_Interface.kicad_sch     ← Nguyên lý: Nút bấm & Đèn LED
│   └── Mircomouse.pretty/              ← Thư viện footprint linh kiện
├── gerber/                             ← Bộ tệp gia công chuẩn RS-274X
│   ├── Mircomouse_JLCPCB_gerber.zip    ← File nén nộp thẳng cho JLCPCB
│   └── drc_final.rpt                   ← Báo cáo kiểm định DRC mạch in
└── docs/                               ← Tài liệu kỹ thuật dự án
    ├── QUY_TRINH_BAO_CAO_TYPST.md      ← Hướng dẫn biên soạn báo cáo bằng Typst
    ├── GPIO_MAP.md                     ← Sơ đồ chân chi tiết V3.0
    ├── LUAT_THI_NHUNG_CHINH_THUC.md    ← Thể thức luật thi đấu chính thức
    ├── PCB_ROUTING_PLAN_V3.md          ← Kế hoạch định tuyến bo mạch
    ├── POWER.md                        ← Tính toán thiết kế khối nguồn
    ├── BOM.md                          ← Bảng bóc tách linh kiện thực tế
    ├── img_pcb_top.png                 ← Ảnh render 3D mặt trước (1920x1080)
    └── img_pcb_bottom.png              ← Ảnh render 3D mặt sau (1920x1080)
```
