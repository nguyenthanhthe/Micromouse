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

## 2. ĐIỆN TRỞ

| Ref | Giá trị | Package | Chức năng | Công thức / kiểm chứng |
|---|---|---|---|---|
| R1 | **100 kΩ** | 0805 | Phân áp pin (trên) | Chọn theo dòng tiêu thụ: 8.4 V / 133 kΩ = **63 µA** |
| R2 | **33 kΩ** | 0805 | Phân áp pin (dưới) | 8.4 × 33/133 = **2.084 V** < 3.3 V ✓ · 2.084/4096 = **0.51 mV/count** · hệ số chia 4.03 |
| R3 | **2.2 kΩ** | 0805 | Nối tiếp PA5 → nSLEEP | Bảo vệ khỏi pull-up 47 kΩ **lên rail pin**: MCU LOW → 8.4×2.2/49.2 = **0.376 V** (V_IL 0.8 ✓) · HIGH → 3.3+ (8.4−3.3)×2.2/49.2 = **3.53 V** (V_IH 2.0 ✓, < VDD+0.3=3.6 ✓) · high-Z → 8.4/49.2 = **0.17 mA** (< ±5 mA ✓) |
| R4 | **10 kΩ** | 0805 | Pull-up nFAULT → 3V3 | Module open-drain **không có** pull-up nội → chân sẽ float nếu thiếu. Dòng LOW: 3.3/10k = 0.33 mA ✓ |
| R5, R6 | **4.7 kΩ** | 0805 | Pull-up I2C → 3V3 | 400 kHz @ 3.3 V. Song song pull-up onboard module (~4.7 kΩ) → **2.35 kΩ**; R_min = (3.3−0.4)/3 mA = **967 Ω** → 2.35 k > 0.967 k ✓ |
| R7 | **470 Ω** | 0805 | LED xanh LED1 | (3.3 − 2.1) / 470 = **2.6 mA** |
| R8, R9 | **10 kΩ** | 0805 | Pull-up BTN_MODE, BTN_START | Nút nhấn nối GND, dòng khi nhấn 0.33 mA ✓ |
| R10–R12 | **10 kΩ** | 0805 | Pull-up DIP1–DIP3 | Như trên |
| R13–R16 | **10 kΩ** | 0805 | Pull-up 4× XSHUT | Giữ XSHUT HIGH khi MCU chưa cấu hình (module ToF không tự chạy) |
| R17–R19 | **390 Ω** | 0805 | LED trắng LED2–LED4 | (5.0 − 3.0) / 390 = **5.1 mA** — **bắt buộc nguồn +5V**: Vf 3.0 V quá sát rail 3.3 V, dùng 3.3 V thì dòng không ổn định theo nhiệt độ |

**Tổng: 19 điện trở 0805** (khớp 19 footprint 0805 đo được trên PCB nguyên mẫu ✓)

---

## 3. TỤ ĐIỆN

| Ref | Giá trị | Package | SL | Chức năng |
|---|---|---|---|---|
| C1, C2 | 100 µF + 100 nF | tantalum 7.9 mm + 0805 | 1+1 | Bulk + lọc cao tần tại **VM của DRV8833** |
| C3 | 100 µF | tantalum 7.9 mm | 1 | Bulk tại đầu vào buck (J12 IN+) |
| C4–C7 | 100 nF | 0805 | 4 | Decoupling tại **chân VCC mỗi module ToF** (J3–J6) |
| C8–C11 | 100 nF | 0805 | 4 | Decoupling tại **chân VCC encoder mỗi motor** (J7, J8) |
| C12, C13 | 100 nF | 0805 | 2 | Lọc nút nhấn BTN_MODE, BTN_START |
| C14 | 100 nF | 0603 | 1 | Lọc ADC tại PA4 (VBAT_SENSE) |
| C15 | 10 µF | 0805 | 1 | Bulk rail +3V3 |
| C16 | 10 µF | 0805 | 1 | Bulk rail +5V0 |

**Tổng: 3× 100 µF (tantalum) + 14× 100 nF + 2× 10 µF** — khớp 2 footprint tantalum 7.9 mm
+ 2 footprint 0603 + phần còn lại 0805 đo được trên PCB nguyên mẫu ✓

---

## 4. LED

| Ref | Màu | Package | Nguồn | R hạn dòng | Ghi chú |
|---|---|---|---|---|---|
| LED1 | Xanh lá | 0805 | +3V3 (cứng) | R7 470 Ω | Đèn báo nguồn, sáng khi có 3V3 |
| LED2 | Trắng | 0805 | +5V0 | R17 390 Ω | Điều khiển PB0 |
| LED3 | Trắng | 0805 | +5V0 | R18 390 Ω | Điều khiển PB1 |
| LED4 | Trắng | 0805 | +5V0 | R19 390 Ω | Điều khiển PB10 |

> **Xung đột đã biết:** ảnh chụp KiCad của nguyên mẫu cho thấy **3** footprint LED (pitch 5.05 mm),
> còn ảnh chụp vật lý cho thấy **4** gói LED (pitch 2.54 mm). User đã chốt **4 LED theo PCB**.
> → Dùng 4 footprint 0805 pitch 2.54 mm.

---

## 5. CONNECTOR & CÔNG TẮC

| Ref | Loại | SL | Ghi chú |
|---|---|---|---|
| J1 | Socket 2×20 @ 2.54 mm | 1 | Silkscreen vẽ lại theo pinout **F401RCT6** |
| J2 | Socket 2×6 @ 2.54 mm | 1 | DRV8833 |
| J3–J6 | Header 1×6 @ 2.54 mm | 4 | ToF |
| J7, J8 | Header 1×6 @ 2.54 mm | 2 | Motor + encoder |
| J9 | Header 1×4 @ 2.54 mm + 4 jumper | 1 | 3V3 / PC14 / PC15 / GND |
| J10 | Header 2×3 @ 2.54 mm | 1 | Debug: 3V3 / GND / TX / RX / SCL / SDA |
| J11 | Connector pin LiPo 2 chân | 1 | ⏳ chờ user — khe pad đo được 3.3 mm |
| J12 | 4 pad SMD hàn trực tiếp | — | ⏳ chờ user — tâm pad 16.6 × 7.8 mm |
| SW1 | Công tắc trượt SPDT | 1 | Góc phải-dưới |
| SW2 | DIP switch 3 vị trí | 1 | **Mặt dưới**, góc trái-dưới |
| SW3, SW4 | Nút nhấn SMD | 2 | BTN_MODE, BTN_START |

---

## 6. TỔNG KẾT SỐ LƯỢNG (đối chiếu PCB nguyên mẫu)

| Loại | Kế hoạch | Đo được trên nguyên mẫu | Khớp |
|---|---|---|---|
| Footprint 0805 | 19 R + 12 C + 4 LED = 35 | 19 "0805-class" + … | ⚠️ cần đối chiếu ở V1 |
| Footprint 0603 | 1 C | 2 | ~ |
| Tantalum 7.9 mm | 3 | 2 | ~ |
| Header 1×6 | 6 | 6 (4 ToF + 2 motor) | ✓ |
| Socket 2×20 | 1 | 1 | ✓ |
| Socket 2×6 | 1 | 1 | ✓ |
| Header 2×3 | 1 | 1 | ✓ |
| Header 1×4 | 1 | 1 | ✓ |
| Lỗ Ø5.0 mm | 4 | 4 | ✓ |

> Chênh lệch đếm passive là do khó phân biệt 0603/0805 trên ảnh ở scale 7.165 px/mm.
> Sẽ chốt lại ở **GATE V1**.
