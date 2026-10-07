# BOM & GIÁ TRỊ LINH KIỆN — Carrier PCB Micromouse

> Mọi giá trị đều kèm công thức. Không có giá trị nào "đoán".
> Điện áp làm việc: +BATT = 6.0–8.4 V (LiPo 2S) · +5V0 = 5.0 V · +3V3 = 3.3 V

---

## 1. MODULE CẮM RỜI (không hàn trên carrier)

| Ref | Module | SL | Nguồn | Ghi chú |
|---|---|---|---|---|
| **J1** | Kit STM32F401RCT6 Type-C (BOOT/RESET) | 1 | lkcg.vn | 2×20 @ 2.54 mm, hàng cách 15.24 mm; AMS1117 onboard |
| **J2** | Module DRV8833 dual H-bridge | 1 | đã có | VM 2.7–10.8 V, 1.2–1.5 A/kênh |
| **J3–J6** | Module VL53L0X / GY-530 ToF | 4 | — | **cấp 3.3 V**, pin 1=VCC 2=GND 3=SCL 4=SDA |
| **J7, J8** | Động cơ N20 + encoder | 2 | — | 1=M+ 2=3V3 3=A 4=B 5=GND 6=M− |
| **J12** | Module buck DC-DC 3 A | 1 | Shopee | 17.5 × 12 × 4.5 mm; vào 4.5–30 V; **bản ra 5 V** |

---

## 2. ĐIỆN TRỞ (Tất cả điện trở dán trên PCB là cỡ **0603**)

| Ref | Giá trị | Package | Chức năng | Ghi chú & Kiểm chứng |
|---|---|---|---|---|
| R1 | **100 kΩ** | **0603** | Phân áp pin (trên) | Chọn theo dòng tiêu thụ: 8.4 V / 133 kΩ = **63 µA** |
| R2 | **33 kΩ** | **0603** | Phân áp pin (dưới) | 8.4 × 33/133 = **2.084 V** < 3.3 V ✓ · hệ số chia 4.03 |
| R3 | **2.2 kΩ** | **0603** | Nối tiếp PA5 → nSLEEP | Bảo vệ MCU khỏi pull-up 47 kΩ lên rail pin của DRV8833 |
| R4 | **10 kΩ** | **0603** | Pull-up nFAULT → 3V3 | ⚠️ **KHÔNG HÀN (DNP)**. Chân PB2 là BOOT1; hàn kéo cao sẽ làm hỏng chế độ nạp USB DFU |
| R5, R6 | **4.7 kΩ** | **0603** | Pull-up I2C1 → 3V3 | Song song pull-up onboard module (~4.7 kΩ) → 2.35 kΩ |
| R7 | **470 Ω** | **0603** | LED xanh LED1 | (3.3 − 2.1) / 470 = **2.6 mA** |
| R8, R9 | **10 kΩ** | **0603** | Pull-up nút nhấn | BTN_MODE, BTN_START nối GND |
| R10–R12 | **10 kΩ** | **0603** | Pull-up DIP1–DIP3 | Nối DIP switch |
| R13–R16 | **10 kΩ** | **0603** | Pull-up 4× XSHUT | Giữ XSHUT HIGH khi MCU chưa kéo LOW |
| R17–R21 | **390 Ω** / **470 Ω** | **0603** | Hạn dòng LED2–LED6 | Điều khiển LED trạng thái |

> ⚠️ **LƯU Ý ĐẶT HÀNG:** Linh kiện điện trở thực tế trên bo mạch là cỡ **0603 (1608 Metric)**, KHÔNG đặt mua 0805 cho điện trở vì sẽ không vừa pad! Riêng **R4 BỎ TRỐNG (DNP)**.

---

## 3. TỤ ĐIỆN

| Ref | Giá trị | Package | SL | Chức năng |
|---|---|---|---|---|
| C1 | 100 µF / 16 V | Tantalum Case D (7343) | 1 | Bulk tại chân VM của DRV8833 |
| C2 | 100 nF | **0603** | 1 | Lọc cao tần tại VM của DRV8833 |
| C3 | 100 µF / 16 V | Tantalum Case D (7343) | 1 | Bulk tại đầu vào buck (J12 IN+) |
| C4–C7 | 100 nF | **0603** | 4 | Decoupling tại chân VCC mỗi module ToF (J3–J6) |
| C8–C11 | 100 nF | **0603** | 4 | Decoupling tại chân VCC encoder mỗi motor (J7, J8) |
| C12, C13 | 100 nF | **0603** | 2 | Lọc nút nhấn BTN_MODE, BTN_START |
| C14 | 100 nF | **0603** | 1 | Lọc ADC tại PA4 (VBAT_SENSE) |
| C15 | 10 µF | **0805** | 1 | Bulk rail +3V3 |
| C16 | 10 µF | **0805** | 1 | Bulk rail +5V0 |

> ⚠️ **LƯU Ý ĐẶT HÀNG:** Tụ 100 nF là cỡ **0603**; tụ 10 µF là cỡ **0805**; tụ 100 µF là **Tantalum SMD Case D (7.3 × 4.3 mm)**.

---

## 4. DIODE & LED

| Ref | Loại | Màu | Package | Chức năng |
|---|---|---|---|---|
| D1 | **SS34** (Schottky 40V/3A) | — | **SMA (DO-214AC)** | Chống cắm ngược cực pin LiPo (sụt áp ~0.45 V) |
| LED1 | LED SMD | Xanh lá | **0805** | Báo nguồn +3V3 |
| LED2–LED6 | LED SMD | Trắng | **0805** | Đèn chỉ thị trạng thái GPIO |

---

## 5. CONNECTOR, CÔNG TẮC & MODULE BỔ SUNG

| Ref | Loại | SL | Ghi chú |
|---|---|---|---|
| J1 | Socket cái 2×20 @ 2.54 mm | 1 | Cắm kit STM32F401RCT6 (lkcg.vn) |
| J2 | Socket cái 2×6 @ 2.54 mm | 1 | Cắm module DRV8833 |
| J3–J6 | Header đực 1×6 @ 2.54 mm | 4 | Cắm module VL53L0X ToF |
| J7, J8 | Header đực 1×6 @ 2.54 mm | 2 | Nối cáp động cơ N20 + encoder |
| J9 | Header đực 1×4 @ 2.54 mm | 1 | Breakout 3V3 / PC14 / PC15 / GND |
| J10 | Header cái 1×6 @ 2.54 mm | 1 | Cắm module Bluetooth HC-05 (UART1) |
| J11 | Connector nguồn LiPo 2-pin | 1 | Đầu nối pin 2S (JST-XH hoặc KF2510) |
| J12 | 4 pad SMD hàn trực tiếp | 1 | Module Buck DC-DC Mini 5V/3A (17.5 × 12 mm) |
| SW1 | **Công tắc trượt SD1200 / SS12D00** | 1 | **THT 3 chân xuyên lỗ, pitch 2.54 mm** (hàn chắc chắn) |
| SW2 | DIP switch 3 vị trí | 1 | THT, mặt dưới board |
| SW3, SW4 | Nút nhấn SMD 4 chân | 2 | BTN_MODE, BTN_START |
| — | **Module ADS1115 (16-bit ADC I2C)** | 1 | **Bổ sung cho cảm biến dò vạch:** nối vào bus I2C1 tại J6 (địa chỉ 0x48) |
| — | **Thanh 4 mắt TCRT5000 Analog** | 1 | **Bổ sung:** gắn mũi xe, nối 4 kênh analog về ADS1115 để dò vạch đen |

---

## 6. TỔNG KẾT BÓC TÁCH LINH KIỆN MUA HÀNG

| Hạng mục | Quy cách đóng gói (Package) | Số lượng | Ghi chú |
|---|---|---|---|
| Điện trở dán | **0603** | 20 con | R1–R3, R5–R21 (R4 không hàn DNP) |
| Tụ dán 100 nF | **0603** | 13 con | C2, C4–C14 |
| Tụ dán 10 µF | **0805** | 2 con | C15, C16 |
| Tụ Tantalum 100 µF/16V | **SMD Case D (7343)** | 2 con | C1, C3 |
| Diode SS34 | **SMA** | 1 con | D1 |
| LED dán | **0805** | 6 con | 1 xanh lá, 5 trắng |
| Công tắc trượt nguồn | **SD1200 / SS12D00 THT 3 chân** | 1 con | SW1 |
| DIP switch 3P | **THT 2.54 mm** | 1 con | SW2 |
| Nút nhấn SMD | **6×6 mm hoặc 3×6 mm** | 2 con | SW3, SW4 |
| Module ADC dò vạch | **ADS1115 I2C** | 1 module | Giải pháp không cần sửa PCB |
| Mắt dò vạch | **Thanh TCRT5000 analog 4 kênh** | 1 thanh | Đọc vạch biên & vạch đích |
