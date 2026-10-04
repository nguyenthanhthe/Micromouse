# SƠ ĐỒ CHÂN GPIO — STM32F401RCT6 (Kit lkcg.vn, Black Pill V3.1, 2×20 @ 2.54 mm)

> Nguồn: kit phát triển STM32F401RCT6 Type-C (BOOT/RESET), lkcg.vn
> Socket trên carrier: 2 hàng × 20 chân, pitch 2.54 mm, **hai hàng cách nhau 15.24 mm** (user đo)
> Cấp nguồn: chân **5V** (từ buck module J12) hoặc 3V3 trực tiếp; onboard AMS1117 (4.6–15 V → 3.3 V / 1 A)
>
> ⚠️ **Cột "Vị trí header" là TẠM THỜI** — theo layout Black Pill V3.1 chuẩn (WeAct).
> Pinout thật của kit lkcg.vn **phải đối chiếu ở GATE V1**. Cột "Chân MCU" là chốt cứng
> theo datasheet STM32F401RCT6 và không đổi.

---

## 1. PHÂN BỔ THEO CHÂN MCU (chốt cứng)

### 1.1 Động cơ & driver DRV8833

| Chân MCU | Chức năng | Net | Peripheral |
|---|---|---|---|
| PA0 | PWM kênh A chiều 1 | `MOTOR_A_IN1` | TIM2_CH1 (AF1) |
| PA1 | PWM kênh A chiều 2 | `MOTOR_A_IN2` | TIM2_CH2 (AF1) |
| PA2 | PWM kênh B chiều 1 | `MOTOR_B_IN1` | TIM2_CH3 (AF1) |
| PA3 | PWM kênh B chiều 2 | `MOTOR_B_IN2` | TIM2_CH4 (AF1) |
| PA5 | Cho phép driver | `DRV_SLEEP` | GPIO out — **qua R3 2.2 kΩ** |
| PB2 | Báo lỗi driver | `DRV_FAULT` | GPIO in — **qua R4 10 kΩ lên 3V3** |

> Cả 4 kênh PWM nằm trên **cùng TIM2** → đồng bộ, 20 kHz, một lần cấu hình.
> PA5 không dùng SPI1_SCK nên không xung đột.

### 1.2 Encoder 2 động cơ N20

| Chân MCU | Chức năng | Net | Peripheral |
|---|---|---|---|
| PA6 | Encoder A pha A | `ENC_A_A` | TIM3_CH1 (AF2) |
| PA7 | Encoder A pha B | `ENC_A_B` | TIM3_CH2 (AF2) |
| PB6 | Encoder B pha A | `ENC_B_A` | TIM4_CH1 (AF2) |
| PB7 | Encoder B pha B | `ENC_B_B` | TIM4_CH2 (AF2) |

### 1.3 I2C cho 4× VL53L0X

| Chân MCU | Chức năng | Net | Peripheral |
|---|---|---|---|
| PB8 | Xung nhịp I2C | `TOF_SCL` | **I2C1_SCL (AF4)** |
| PB9 | Dữ liệu I2C | `TOF_SDA` | **I2C1_SDA (AF4)** |

> ⚠️ **Đây là điểm đã sửa so với bản nháp.** Bản nháp dùng PB10 (I2C2_SCL) nhưng lại cấp PB9
> cho nút nhấn → **mất hoàn toàn I2C phần cứng**. Nay chuyển sang **I2C1 trên PB8/PB9** (AF4),
> cả hai chân cùng một AF, không xung đột với encoder (PB6/PB7) hay DIP (PB3/PB4).

### 1.4 XSHUT 4 cảm biến (gán địa chỉ I2C)

| Chân MCU | Net | Ghi chú |
|---|---|---|
| PB12 | `XSHUT_1` | GPIO out, khởi động LOW |
| PB13 | `XSHUT_2` | GPIO out, khởi động LOW |
| PB14 | `XSHUT_3` | GPIO out, khởi động LOW |
| PB15 | `XSHUT_4` | GPIO out, khởi động LOW |

### 1.5 Đo điện áp pin

| Chân MCU | Net | Peripheral |
|---|---|---|
| PA4 | `VBAT_SENSE` | ADC1_IN4 — phân áp R1 100 kΩ / R2 33 kΩ |

### 1.6 LED, nút nhấn, DIP, UART

| Chân MCU | Chức năng | Net | Ghi chú |
|---|---|---|---|
| PB0 | LED trắng 2 | `LED2` | TIM3_CH3 nếu cần dimming |
| PB1 | LED trắng 3 | `LED3` | TIM3_CH4 |
| PB10 | LED trắng 4 | `LED4` | GPIO thường |
| PB5 | Nút chế độ | `BTN_MODE` | GPIO in, pull-up R 10 kΩ |
| PA15 | Nút khởi động | `BTN_START` | GPIO in, pull-up R 10 kΩ |
| PA8 | DIP vị trí 1 | `DIP1` | GPIO in, pull-up R 10 kΩ |
| PB3 | DIP vị trí 2 | `DIP2` | **JTDO** — xem ghi chú firmware |
| PB4 | DIP vị trí 3 | `DIP3` | **NJTRST** — xem ghi chú firmware |
| PA9 | UART TX | `UART_TX` | USART1_TX (AF7) |
| PA10 | UART RX | `UART_RX` | USART1_RX (AF7) |
| NRST | Reset | `NRST` | ra J10 + nút reset ngoài |

### 1.7 Header phụ & chân dự trữ

| Chân MCU | Net | Ghi chú |
|---|---|---|
| PC14 | `J9-3` | ⚠️ **có thể là chân LSE** nếu kit hàn thạch anh 32.768 kHz → **kiểm tra ở V1** |
| PC15 | `J9-4` | ⚠️ **có thể là chân LSE** — kiểm tra ở V1 |
| PC13 | NC | LED onboard của kit |
| PA11 / PA12 | NC | **Giữ USB DFU** để nạp firmware |
| PA13 / PA14 | NC | SWD — ra header riêng của kit |
| VBAT | +3V3 | hoặc NC tuỳ kit |

---

## 2. BẢNG VỊ TRÍ HEADER 2×20 — ĐÃ SỬA (xác nhận theo WeAct V3.1)

> ✅ **ĐÃ SỬA — 2026-10-04 (lần 2):** bản sửa lần 1 đảo NHẦM cột. Kết luận đúng sau khi
> đối chiếu lại poster WeAct + hình học footprint:
> **cột chân LẺ (pad 1,3,…,39) nằm bên PHẢI board và VỐN ĐÃ ĐÚNG** — không đụng tới.
> **Cột chân CHẴN (pad 2,4,…,40) nằm bên TRÁI và mới là cột bị soi gương** — đã đảo lại.
>
> ⚠️ **Routing đồng trên cột CHẴN (even-pad copper, pads 2–40) phải re-route lại** trước khi gửi fab.
>
> 🔌 **HƯỚNG CẮM KIT:** đầu **USB-C của kit phải quay về mép TRÊN của board** (phía
> pad 39/40, nơi silkscreen ghi `39:5V` / `40:B12`). Cắm ngược chiều sẽ đưa chân 5V của kit
> vào lỗ `+3V3` của board → **5V lên rail 3.3V, cháy AMS1117 + MCU**. Đo `VBAT ↔ 3V3`
> trên header kit trước khi cấp nguồn lần đầu.

Quy ước: nhìn board từ **mặt trên (F.Cu)**. Hàng **phải** = socket phải (pad lẻ 1,3,…,39),
Hàng **trái** = socket trái (pad chẵn 2,4,…,40). Pad 1 ở góc **dưới-phải**.

| Pos (từ trên xuống) | Hàng phải — pad lẻ | Net | Hàng trái — pad chẵn | Net |
|:---:|---|---|---|---|
| 1 (đầu USB) | +5V (pad 39) | +5V0 | PB12 (pad 40) | XSHUT_1 |
| 2 | GND (pad 37) | GND | PB13 (pad 38) | XSHUT_2 |
| 3 | +3V3 (pad 35) | +3V3 | PB14 (pad 36) | XSHUT_3 |
| 4 | PB10 (pad 33) | LED4 | PB15 (pad 34) | XSHUT_4 |
| 5 | PB2 (pad 31) | DRV_FAULT (R4 10 kΩ↑3V3) | PA8 (pad 32) | DIP1 |
| 6 | PB1 (pad 29) | LED3 | PA9 (pad 30) | UART_TX |
| 7 | PB0 (pad 27) | LED2 | PA10 (pad 28) | UART_RX |
| 8 | PA7 (pad 25) | ENC_A_B | PA11 (pad 26) | NC (USB D−) |
| 9 | PA6 (pad 23) | ENC_A_A | PA12 (pad 24) | NC (USB D+) |
| 10 | PA5 (pad 21) | DRV_SLEEP (R3 2.2 kΩ) | PA15 (pad 22) | BTN_START |
| 11 | PA4 (pad 19) | VBAT_SENSE | PB3 (pad 20) | DIP2 |
| 12 | PA3 (pad 17) | MOTOR_B_IN2 | PB4 (pad 18) | DIP3 |
| 13 | PA2 (pad 15) | MOTOR_B_IN1 | PB5 (pad 16) | BTN_MODE |
| 14 | PA1 (pad 13) | MOTOR_A_IN2 | PB6 (pad 14) | ENC_B_A |
| 15 | PA0 (pad 11) | MOTOR_A_IN1 | PB7 (pad 12) | ENC_B_B |
| 16 | NRST (pad 9) | NC (kit đã có nút reset onboard) | PB8 (pad 10) | TOF_SCL |
| 17 | PC15 (pad 7) | J9-3 ⚠️ LSE | PB9 (pad 8) | TOF_SDA |
| 18 | PC14 (pad 5) | J9-2 ⚠️ LSE | +5V (pad 6) | +5V0 |
| 19 | PC13 (pad 3) | MPU_INT (IMU) | GND (pad 4) | GND |
| 20 (cuối kit) | **VBAT** (pad 1) | NC | +3V3 (pad 2) | +3V3 |

**Ngân sách chân:** 32 GPIO breakout · **31 đã dùng** · không còn dự trữ
(PC14/PC15 bị thạch anh LSE 32.768 kHz chiếm; PC13 đã dùng cho `MPU_INT`).
→ **Hết chân.** Phải re-route cột chẵn (trái) sau khi mở lại KiCad PCB.

---

## 3. Trả lời câu hỏi PB2 / PB3

- **PB2** = **hàng B, vị trí 16**. Trên STM32F103 PB2 là **BOOT1**; trên STM32F401 nó là
  **GPIO thường** → dùng làm `DRV_FAULT`.
- **PB3** = **hàng A, vị trí 11** trên Blue Pill, **hàng B vị trí 11** trên Black Pill
  = **JTDO / TRACESWO**. PB4 = **NJTRST**.
  Vẫn dùng được làm GPIO nhưng **firmware bắt buộc gọi `__HAL_AFIO_REMAP_SWJ_NOJTAG()`** —
  giữ SWD, tắt JTAG. An toàn vì kit nạp qua header SWD riêng của nó.

## 4. Khác biệt Blue Pill ↔ Black Pill (lý do phải vẽ lại silkscreen)

| Vị trí | STM32F103C8T6 (Blue Pill) | STM32F401RCT6 (Black Pill V3.1) |
|:---:|---|---|
| Hàng B, pos 16 | PB11 | **PB2** |
| Hàng B, pos 17 | PB3 | **PB8** (Black Pill) |
| Hàng A, pos 5 | NRST | NRST (giống) |

---

## 5. Ghi chú firmware

1. **Bắt buộc**: `__HAL_AFIO_REMAP_SWJ_NOJTAG()` ở đầu `main()` để PB3/PB4 thành GPIO.
2. PWM motor: **TIM2 CH1–CH4 @ 20 kHz** → PA0/PA1/PA2/PA3, một lần cấu hình cả 4 kênh.
3. Encoder mode: **TIM3** (PA6/PA7), **TIM4** (PB6/PB7) — chế độ quadrature ×4.
4. **I2C1** (PB8/PB9) @ 400 kHz cho bus ToF. Pull-up ngoài R5/R6 4.7 kΩ song song với
   pull-up onboard module → 2.35 kΩ, vẫn > R_min 967 Ω.
5. ADC1_IN4 (PA4) đọc phân áp pin — 12-bit, VREF = 3.3 V, hệ số chia 133/33 = 4.03.
6. Trình tự khởi động ToF: kéo tất cả XSHUT LOW → thả lần lượt từng con, gán địa chỉ 0x30…0x33.
