# 🐭 Autonomous Micromouse Carrier Board & Embedded System (STM32F411CEU6)

[![Achievement](https://img.shields.io/badge/Result-Top%202%20(4.22s%20vs%20Top%201%203.88s)-gold?style=flat-square&logo=trophy)]()
[![Status](https://img.shields.io/badge/Course%20Status-Completed%20%26%20Frozen%20(v1.0)-16a34a?style=flat-square)]()
[![Platform](https://img.shields.io/badge/Platform-STM32F411CEU6%20(Arm%20Cortex--M4%20%40%20100MHz)-002855?style=flat-square&logo=stmicroelectronics)](https://www.st.com/en/microcontrollers-microprocessors/stm32f411ce.html)
[![EDA](https://img.shields.io/badge/EDA-KiCad%2010.0-blue?style=flat-square&logo=kicad)](https://www.kicad.org/)
[![DRC](https://img.shields.io/badge/KiCad%20DRC-0%20Unconnected%20%7C%200%20Clearance%20Errors-brightgreen?style=flat-square)]()
[![Firmware](https://img.shields.io/badge/Firmware-Bare--Metal%20C11%2FC%2B%2B17%20%7C%20116KB%20Flash%20%7C%2096.6KB%20RAM-orange?style=flat-square)](firmware/xe/)
[![Tests](https://img.shields.io/badge/Verification-Host%20Sim%2024%2F24%20%7C%20A*%2020%2F20%20Pass-success?style=flat-square)]()
[![Academic Report](https://img.shields.io/badge/Report-67%20Pages%20PDF%20%7C%20DOCX-red?style=flat-square)](report/Bao_Cao_Nhung_Micromouse.pdf)

> **Dự án Bài tập lớn Môn học: Nhập môn Hệ thống nhúng (Lớp học phần: `2627I_ELT3240_1`)**  
> **Trường Đại học Công nghệ — Đại học Quốc gia Hà Nội (VNU-UET)**  
> **Giảng viên hướng dẫn:** TS. Phạm Đức Quang  
> **Sinh viên thực hiện (Nhóm 16):**
> - **Nguyễn Thanh Thế** — MSSV: `24022911`
> - **Phạm Quốc Hưng** — MSSV: `24022877`
> - **Nguyễn Tài Đức** — MSSV: `24021737`

---

## 🏆 THÀNH TÍCH TỔNG KẾT MÔN HỌC — TOP 2 CHUNG CUỘC (`4,22s`)

Môn học **Nhập môn Hệ thống nhúng** đã khép lại với thành tích **Top 2 toàn khóa — `4,22 giây`** hoàn thành toàn bộ sa bàn chữ U **180 × 120 cm** (chỉ đứng sau **Top 1: `3,88s`**) trong điều kiện thi đấu chính thức có **17 vật cản tĩnh + 2 vật cản ngẫu nhiên** và vượt dải phân cách về đích sạch sẽ.

### Video lượt chạy chính thức (`4,22s` — Top 2)

![Lượt chạy chính thức 4,22s — Top 2](docs/luot_chay_chinh_thuc.gif)

*Video lượt chạy thực tế `4,22 giây` trên sa bàn thi đấu chính thức (tự động phát trực tiếp trên cả Desktop, Mobile Web và GitHub Mobile App).*

### Ảnh thực tế robot Micromouse thành phẩm

<img src="docs/img_robot_real.jpg" alt="Robot Micromouse thành phẩm thực tế" width="520">

*Bo mạch carrier 2 lớp, Black Pill STM32F411CEU6, 4× VL53L0X gắn ngang 0°/±45°, MPU-6050, DRV8833, 2× N20 + encoder, pin Li-Po 2S.*

---

## 🔒 CHỐT FIRMWARE & LỘ TRÌNH PHÁT TRIỂN SAU MÔN HỌC

* **Chốt trạng thái hiện tại (Frozen — Kết thúc môn học):** Thiết kế phần cứng PCB V3 (`hardware/`) và firmware thi đấu được **chốt** tại mốc hoàn thành môn học (`v1.0-final`):
  * **Firmware thi đấu:** [`firmware/xe/`](firmware/xe/) — bản firmware viết lại bằng tiếng Việt (C11/C++17, không cấp phát động) đã nạp lên xe và chạy Lượt 2 **`4,22s` (Top 2)** tại buổi thi chính thức. Đây là firmware duy nhất trên nhánh `main`; các phiên bản firmware cũ đã được dọn khỏi nhánh này (vẫn tra được trong lịch sử git).
  * **Công cụ đi kèm:** trình mô phỏng [`sim/`](sim/), trạm điều khiển [`desktop_hub/`](desktop_hub/) (Web + tay cầm Xbox / bàn phím `W/A/S/D` qua Bluetooth BLE), ứng dụng Android [`android_hub/`](android_hub/) và CLI Rust [`tools/mm_rs/`](tools/mm_rs/).
* **Tính năng phát triển tiếp ở giai đoạn sau (Future Work):**
  * **📷 Tích hợp Camera & Thị giác máy tính:** Bổ sung camera xử lý ảnh nhận diện sa bàn / vật cản tầm xa, mở rộng khả năng quan sát ngoài mảng ToF đơn điểm.
  * **📱 Android Bluetooth App:** Hoàn thiện ứng dụng di động Android (`android_hub/`) kết nối trực tiếp BLE `HM-10` (`0xFFE1`) để điều khiển từ xa, giám sát telemetry và nạp tham số/quỹ đạo không cần laptop.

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
Robot hoạt động trong sa bàn chữ U kích thước $180 \times 120\text{ cm}$ với đường biên và dải phân cách giữa sân bằng băng dính đen. Vùng khe giữa là khu vực **CẤM ĐI TẮT**. Luật thi đầy đủ: [`docs/LUAT_THI_NHUNG_CHINH_THUC.md`](docs/LUAT_THI_NHUNG_CHINH_THUC.md).

*   **17 vật cản tĩnh:** Các khối xốp $10 \times 10 \times 10\text{ cm}$ cố định theo sơ đồ chính thức trong cả hai lượt; tọa độ được nạp sẵn vào firmware.
*   **Lượt 1 (quét bản đồ, không tính điểm):** sân chỉ có 17 vật cản tĩnh.
*   **Lượt 2 (tự hành, tính điểm):** theo luật áp dụng tại buổi thi, có **2 vật cản ngẫu nhiên** đặt ở 2 trong 4 ô đánh dấu sẵn ở cột phải. Tại buổi thi chính thức, hai vật nằm ở **ô 1 và ô 3**.

### 2.2. Chiến lược chạy theo bản đồ và Tối ưu hóa điểm số
Công thức tính điểm Lượt 2 phạt rất nặng lỗi đè vạch ($-5$ điểm phạt + mất $10$ điểm thưởng chạy sạch $= -15$ điểm) và lỗi xô vật cản ngẫu nhiên ($-5$ điểm phạt + mất $10$ điểm chạy sạch + mất $15$ điểm của hộp $= -30$ điểm), trong khi chạy nhanh hơn chỉ được thêm vài điểm. Vì vậy nhóm ưu tiên **chạy sạch trước, tăng tốc dần** qua từng phiên bản firmware, mỗi lần dựa trên nhật ký các lượt chạy thử. Bộ dẫn đường của `firmware/xe` gồm 4 lớp:

1.  **Đường chính tính sẵn:** 138 điểm cách đều $20\text{ mm}$ (dài $272,9\text{ cm}$) đi qua 17 khối, kèm bảng tốc độ tối đa theo độ cong và 24 mốc vạch chia phần. Xe bám đường bằng **Pure Pursuit**, tốc độ trần $80\text{ cm/s}$; ở Lượt 2, đoạn cột phải chạy chậm hơn ($45\text{ cm/s}$) cho tới khi xe biết ô 4 có khối hay không.
2.  **Tự sửa vị trí liên tục:** mỗi số đo ToF chạm vào một khối cố định được so với mô hình nón tia để sửa vị trí và góc của xe ngay khi đang chạy.
3.  **Nhận ra vật cản ngẫu nhiên:** số đo của 4 ToF ở Lượt 1 (sân chưa có vật ngẫu nhiên) được lưu làm **mẫu Lượt 1** trong Flash; ở Lượt 2, số đo ngắn hơn hẳn mẫu là dấu hiệu có vật mới. Ô 4 — ô duy nhất chắn đường chính — được dò riêng.
4.  **Tìm đường vòng A\* ngay trên chip:** khi vật chắn đường chính, vi điều khiển tự tìm đường vòng tới vạch đích và chuyển sang đường đó **mà không dừng bánh** (A\* chạy xong trong $29$–$36\text{ ms}$).

Kết quả: ở phiên bản cuối, Lượt 1 khi chạy thử về đích trong $3,8$–$4,2\text{ s}$ với sai lệch ngang tối đa $11\text{ mm}$ (theo nhật ký trên xe); tại buổi thi chính thức, hai vật ngẫu nhiên ở ô 1 và ô 3 không chắn đường chính nên xe đi đúng đường chính và về đích Lượt 2 sau **$4,22\text{ s}$**. Chi tiết và số liệu: Chương 4–5 của [báo cáo](report/Bao_Cao_Nhung_Micromouse.pdf).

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
| **Truyền thông không dây** | Module Bluetooth **HM-10** | UART1 ($9600\text{ bps}$, tốc độ mặc định của HM-10), nhận lệnh điều khiển thủ công ở Lượt 1 |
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
| **PA9** | `UART1_TX` | **USART1_TX** (AF7) | Truyền dữ liệu telemetry Bluetooth ($9600\text{ baud}$) |
| **PA10** | `UART1_RX` | **USART1_RX** (AF7) | Nhận lệnh điều khiển thủ công Lượt 1 từ máy tính |
| **PA15** | `BTN_START` | GPIO Input (Pull-up) | Nút SW4 trên bo; `firmware/xe` không dùng nút này |
| **PB0** | `LINE_SENS_L` | **ADC1_IN8** | Tín hiệu tương tự cảm biến dò vạch mép mũi trái |
| **PB1** | `LINE_SENS_R` | **ADC1_IN9** | Tín hiệu tương tự cảm biến dò vạch mép mũi phải |
| **PB5** | `BTN_MODE` | GPIO Input (Pull-up) | Nút SW3: giữ $0,5\text{ s}$ để xe bắt đầu chạy tự động, bấm ngắn để chuyển chế độ |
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

## 5. KIẾN TRÚC PHẦN MỀM NHÚNG — `firmware/xe` (BARE-METAL C11 / C++17)

Firmware thi đấu nằm tại [`firmware/xe/`](firmware/xe/): tên hàm, tên biến và chú thích bằng tiếng Việt, không dùng RTOS và **không cấp phát động (0 heap)**. Thư viện ST HAL/CMSIS ([`firmware/vendor/`](firmware/vendor/)), toolchain ([`firmware/cmake/`](firmware/cmake/)) và file linker [`firmware/STM32F411CEUx_FLASH.ld`](firmware/STM32F411CEUx_FLASH.ld) dùng chung ở thư mục `firmware/`. Bản đồ các file và thứ tự nên đọc: [`firmware/xe/DOC_TRUOC.md`](firmware/xe/DOC_TRUOC.md).

```
firmware/xe/
├── main.c                 ← Điểm bắt đầu: dựng phần cứng → khởi động → lặp mãi
├── xe.h, cau_hinh.h       ← Khai báo chung; hằng số cấu hình (bánh xe, chân, ngưỡng, tốc độ, PI)
├── phan_cung.c            ← Clock 100 MHz, GPIO, ngắt 1 kHz, IWDG, PWM, encoder, ADC, I2C, UART, Flash
├── dong_co.c              ← Lái 2 động cơ qua DRV8833
├── cam_bien.c             ← 4 ToF VL53L0X, IMU MPU-6050, mắt dò vạch, đo pin
├── bluetooth.c            ← HM-10: lệnh chữ `$...` và giao thức nhị phân với Desktop Hub
├── dieu_khien_banh_xe.c   ← Ngắt 1 kHz: odometry, PI tốc độ bánh, bảng tham số chỉnh qua BLE
├── bam_duong.c            ← Pure Pursuit, hồ sơ tốc độ, tra cứu đường, mô hình tia ToF
├── du_lieu_duong_di.c     ← Bảng đường chính tính sẵn (sinh bằng firmware/tools/gen_golden_path.py)
├── tim_duong_astar.cpp    ← Tìm đường vòng A* trên chip (C++17, không exception/RTTI/heap)
├── lai_mau.c, ke_hoach.c  ← Chế độ học – lặp lại (dự phòng) và bản đồ ToF + tìm đường
├── an_toan.c              ← Lớp an toàn: phanh khi chạm vạch / gặp vật, lùi, thử lại
├── may_trang_thai.c       ← Máy trạng thái thi đấu 7 trạng thái, lái tay, lệnh Bluetooth
├── nut_bam_led.c          ← Nút bấm và kiểu nháy LED
├── nap_xe.ps1             ← Build + nạp (tự tìm cmake, ninja, arm-none-eabi-gcc, STM32CubeProgrammer)
└── kiem_thu/              ← Kiểm thử trên máy tính: chạy chính mã nguồn firmware với phần cứng giả lập
```

### Các tính năng nhúng nổi bật:
1. **Ngắt điều khiển 1 kHz:** encoder → odometry → PI tốc độ bánh → PWM, đo trên chip chỉ tốn $8$–$10\ \mu\text{s}$ mỗi lần (dưới 1% CPU); giao tiếp I2C với cảm biến chạy ở vòng lặp nền.
2. **Máy trạng thái 7 trạng thái** cho bài thi, kèm lái tay Lượt 1 qua Bluetooth; xe chạy tiếp được từ 24 vạch chia phần.
3. **34 tham số chỉnh qua BLE khi đang chạy**, lưu bền vào Flash Sector 6 (`$SAVE`, kèm tổng kiểm FNV-1a); dùng hai bộ đệm tĩnh để ngắt 1 kHz không bao giờ đọc bộ tham số nửa cũ nửa mới.
4. **Mẫu Lượt 1** (96 ô × 4 ToF) lưu vào Flash Sector 7 để nhận ra vật cản ngẫu nhiên ở Lượt 2.
5. **IWDG độc lập ($\approx 200\text{ ms}$):** tự khởi động lại nếu vòng lặp chính treo.
6. **Dùng FPU đúng cách:** toàn bộ phép tính dùng `float` đơn chính xác, biên dịch với `-Wdouble-promotion -Werror`.

### Build, nạp và kiểm thử
```powershell
# Chỉ build
.\firmware\xe\nap_xe.ps1 -ChiBuild

# Build + nạp lên xe qua ST-Link (bản thi: thêm -Thi)
.\firmware\xe\nap_xe.ps1

# Kiểm thử firmware trên máy tính (không cần xe)
python firmware/xe/kiem_thu/chay_test.py

# Kiểm thử Desktop Hub
cd desktop_hub; python -m pytest tests -q
```

---

## 6. BÁO CÁO HỌC THUẬT UET

Báo cáo chính thức của đề tài (**67 trang**) mô tả phần cứng, firmware `firmware/xe`, cách kiểm chứng và kết quả buổi thi:
*   File PDF: [**`report/Bao_Cao_Nhung_Micromouse.pdf`**](report/Bao_Cao_Nhung_Micromouse.pdf)
*   File Word: [`report/Bao_Cao_Nhung_Micromouse.docx`](report/Bao_Cao_Nhung_Micromouse.docx)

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
├── firmware/
│   ├── xe/                             ← Firmware thi đấu (C11/C++17, 0 heap) + kiem_thu/
│   ├── tools/gen_golden_path.py        ← Sinh bảng đường chính cho firmware từ trình mô phỏng
│   ├── vendor/                         ← Thư viện ST HAL/CMSIS
│   ├── cmake/                          ← Toolchain arm-none-eabi, kiểm tra không dùng heap
│   └── STM32F411CEUx_FLASH.ld          ← File linker
├── desktop_hub/                        ← Trạm điều khiển & Telemetry BLE (FastAPI Web + WASD/Xbox)
├── android_hub/                        ← Ứng dụng Android điều khiển qua BLE
├── tools/mm_rs/                        ← CLI Rust giao tiếp với xe
├── sim/                                ← Bộ mô phỏng sa bàn (Python) & layout chính thức
├── scripts/photo_to_layout.py          ← Số hóa ảnh sân thành layout
├── report/
│   ├── Bao_Cao_Nhung_Micromouse.pdf    ← Báo cáo PDF (67 trang)
│   └── Bao_Cao_Nhung_Micromouse.docx   ← Báo cáo Word
├── hardware/                           ← Thiết kế phần cứng trên KiCad 10
│   ├── Mircomouse.kicad_pcb            ← Bản vẽ mạch in PCB 2 lớp
│   ├── Mircomouse.kicad_pro            ← File dự án KiCad
│   ├── 01_Power.kicad_sch … 05_User_Interface.kicad_sch ← Nguyên lý theo khối
│   ├── Mircomouse.pretty/, 3dmodels/   ← Thư viện footprint & mô hình 3D
│   ├── Mircomouse_Gerber_JLCPCB.zip    ← Bộ Gerber gửi gia công
│   └── Assembly_Guide.html             ← Hướng dẫn lắp ráp
└── docs/                               ← Tài liệu kỹ thuật, ảnh thực tế & media
    ├── luot_chay_chinh_thuc.gif        ← Lượt chạy chính thức 4,22s (Top 2)
    ├── img_robot_real.jpg              ← Ảnh robot thành phẩm
    ├── img_pcb_top.png, img_pcb_bottom.png ← Ảnh render 3D bo mạch
    ├── Mircomouse_Schematic.pdf        ← Sơ đồ nguyên lý xuất từ KiCad 10
    ├── GPIO_MAP.md                     ← Sơ đồ chân chi tiết V3.0
    ├── TELEMETRY_PROTOCOL.md           ← Giao thức lệnh $-command qua Bluetooth
    ├── LUAT_THI_NHUNG_CHINH_THUC.md, Luat thi Nhung.pdf ← Luật thi
    ├── HUONG_DAN_CHAY_XE_CHO_NHOM.md   ← Hướng dẫn build, nạp và chạy xe cho nhóm
    └── DS_stm32f411ce.pdf, bluetooth40_en.pdf, n20 … ← Datasheet linh kiện
```
