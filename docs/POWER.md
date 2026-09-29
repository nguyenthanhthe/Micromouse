# SƠ ĐỒ NGUỒN ĐIỆN — Carrier PCB Micromouse

> Nguồn: LiPo 2S (6.0 V cạn → 8.4 V đầy) qua J11, công tắc SW1 → rail `+BATT`
> Không có mạch sạc trên board (giống nguyên mẫu) — sạc ngoài.

---

## 1. SƠ ĐỒ KHỐI

```
                    ┌──────────────────────────────────────────────────┐
  [LiPo 2S           │              CARRIER PCB                         │
   6.0–8.4 V]        │                                                  │
      │              │                                                  │
   ┌──┴──┐           │                                                  │
   │ J11 │ 2 chân    │                                                  │
   └──┬──┘           │                                                  │
      │              │                                                  │
   ┌──┴──┐           │                                                  │
   │ SW1 │ SPDT      │                                                  │
   └──┬──┘           │                                                  │
      │              │                                                  │
   +BATT ────────────┼──────┬───────────────────────────────────┐       │
      │              │      │                                   │       │
      │              │      ▼                                   ▼       │
      │              │   ┌─────────────────┐          ┌────────────────┐│
      │              │   │  J2  DRV8833    │          │  J12  BUCK     ││
      │              │   │  VM = +BATT     │          │  IN+ ← +BATT   ││
      │              │   │  C1 100µF C2 100n          │  OUT+ → +5V0   ││
      │              │   │                 │          │  C3 100µF      ││
      │              │   │  OUT1/2 → N20-A │          │  3 A, bản 5 V  ││
      │              │   │  OUT3/4 → N20-B │          └───────┬────────┘│
      │              │   └─────────────────┘                  │         │
      │              │                                        +5V0       │
      │              │                                          │        │
      │              │        ┌─────────────────────────────────┼────────┤
      │              │        │                                 │        │
      │              │        ▼                                 ▼        │
      │              │  ┌───────────────┐              ┌───────────────┐ │
      │              │  │ J1 KIT F401   │              │ LED2–LED4     │ │
      │              │  │ chân 5V       │              │ R17–R19 390Ω  │ │
      │              │  │ AMS1117       │              │ (Vf 3.0 V)    │ │
      │              │  │ 4.6–15V→3.3V  │              └───────────────┘ │
      │              │  └───────┬───────┘                                │
      │              │          │                                        │
      │              │        +3V3 ────────────────────────────────┐     │
      │              │          │                                 │     │
      │              │          ├──► J3–J6  VCC 4× VL53L0X (3V3)  │     │
      │              │          ├──► J7,J8  chân 2 encoder (3V3)  │     │
      │              │          ├──► R5,R6 4.7k pull-up I2C → 3V3 │     │
      │              │          ├──► R1 100k (phân áp pin)        │     │
      │              │          ├──► R4 10k (pull-up nFAULT)      │     │
      │              │          ├──► R7 470Ω → LED1 xanh          │     │
      │              │          ├──► R8–R16 10k pull-up nút/DIP   │     │
      │              │          └──► C15 10µF bulk                │     │
      └──────────────┴────────────────────────────────────────────┘     │
                                                                          │
                    └──────────────────────────────────────────────────┘
```

---

## 2. RAIL & ĐẶC TÍNH

| Rail | Nguồn gốc | Điện áp | Dòng tối đa | Cấp cho |
|---|---|---|---|---|
| `+BATT` | LiPo 2S qua J11 + SW1 | 6.0–8.4 V | theo pin | J2 VM (motor), J12 IN+ |
| `+5V0` | J12 buck, bản 5 V | 5.0 V ± 0.1 | 3 A (đỉnh 4 A) | Chân 5V của kit, R17–R19 → 3 LED trắng |
| `+3V3` | AMS1117 onboard kit | 3.3 V | ~1 A | 4× ToF, 2× encoder, pull-up I2C/nút/DIP, LED1, phân áp pin |

---

## 3. TẠI SAO CHỌN BUCK BẢN **5 V** (không phải 3.3 V)

Ba lý do, theo thứ tự quan trọng:

1. **Sẽ backfeed AMS1117 nếu cấp 3.3 V vào chân 3V3.** Regulator tuyến tính không chịu được
   điện áp ngược ở ngõ ra; nhiều module AMS1117 bị hỏng hoặc rò khi làm vậy.
2. **Sẽ mất rail 5 V** — mà 3 LED trắng (Vf ≈ 3.0 V) **cần** rail này. Nếu chỉ có 3.3 V thì
   (3.3 − 3.0) = 0.3 V không đủ để đặt một điện trở hạn dòng ổn định (dòng sẽ trôi mạnh theo
   nhiệt độ và theo bin của LED).
3. **Đúng cách dùng của kit**: kit được thiết kế để nhận 5 V qua USB hoặc chân 5V, rồi tự hạ
   xuống 3.3 V. Đưa 5 V vào là dùng nó theo thiết kế.

Module buck user mua có 3 phiên bản ra (3.3 V / 5 V / 12 V) và vào 4.5–30 V → **bản 5 V** khớp.

---

## 4. TẠI SAO MOTOR LẤY TRỰC TIẾP TỪ PIN (không qua buck)

| Phương án | Ưu | Nhược |
|---|---|---|
| **Motor ← +BATT (đã chọn)** | Không sụt áp qua buck; giữ mô-men khi khởi động / rẽ gấp; buck không bị quá tải xung | Điện áp motor giảm dần khi pin cạn (6.0–8.4 V) — bù bằng PWM |
| Motor ← +5V0 (qua buck) | Điện áp motor ổn định | Buck 3 A phải gánh cả 2 motor (đỉnh >2 A) + kit + LED → quá tải; sụt áp làm reset MCU |

**Kiểm tra an toàn:** DRV8833 có **VM tối đa 10.8 V** → 8.4 V của LiPo 2S đầy nằm trong giới hạn,
còn dư 2.4 V biên. Không cần buck riêng cho motor.

**Bù điện áp pin:** firmware đọc `VBAT_SENSE` (PA4) và scale duty PWM theo
`duty_eff = duty × 7.4 / V_batt` để tốc độ không đổi khi pin cạn.

---

## 5. TỤ LỌC & VỊ TRÍ ĐẶT

| Tụ | Vị trí | Lý do |
|---|---|---|
| C1 100 µF | Sát chân VM của J2 | Bulk cho xung dòng motor; tránh sụt rail làm reset MCU |
| C2 100 nF | Song song C1, sát chân VM | Lọc cao tần / nhiễu chổi than |
| C3 100 µF | Sát IN+ của J12 | Buck switching lấy dòng xung → cần bulk tại ngõ vào |
| C4–C7 100 nF | Sát VCC mỗi J3–J6 | Decoupling module ToF (VL53L0X có laser driver xung) |
| C8–C11 100 nF | Sát chân 2 mỗi J7, J8 | Decoupling encoder từ |
| C12, C13 100 nF | Sát nút nhấn | Chống dội (kết hợp pull-up 10 kΩ → RC = 1 ms) |
| C14 100 nF | Sát chân PA4 | Lọc nhiễu ADC phân áp pin |
| C15 10 µF | Gần J1 chân 3V3 | Bulk rail 3.3 V |
| C16 10 µF | Gần J1 chân 5V | Bulk rail 5 V |

---

## 6. CẢNH BÁO AN TOÀN (ghi vào silkscreen)

| # | Cảnh báo | Lý do |
|---|---|---|
| 1 | **"BATT 6–8.4V"** + dấu **+** ở J11 | Không có bảo vệ ngược cực (giống nguyên mẫu) — cắm ngược sẽ hỏng buck và kit |
| 2 | **"5V"** + dấu **+** ở đầu ra J12 | Cấp 3.3 V vào chân 3V3 sẽ backfeed AMS1117 |
| 3 | **"ToF 3V3 ONLY"** ở J3–J6 | Cấp 5 V vào VIN của VL53L0X → pull-up I2C onboard kéo lên 5 V → vượt mức chịu của chân MCU |
| 4 | **"VM ≤ 10.8V"** ở J2 | Giới hạn tuyệt đối của DRV8833 |
| 5 | Cực tính LED1–LED4 | LED phân cực, ghi rõ cathode |

---

## 7. TÍNH TOÁN DÒNG TẢI

| Tải | Dòng điển hình | Dòng đỉnh |
|---|---|---|
| 2× N20 motor (qua DRV8833) | 2 × 0.15 A = 0.3 A | 2 × 1.2 A = **2.4 A** (khởi động / kẹt) |
| 4× VL53L0X | 4 × 20 mA = 80 mA | 4 × 40 mA = 160 mA |
| 2× encoder từ | 2 × 10 mA = 20 mA | 20 mA |
| Kit F401 (không USB) | ~50 mA | ~80 mA |
| 3× LED trắng @5 mA | 15 mA | 15 mA |
| LED1 + pull-ups | ~10 mA | 10 mA |
| **Tổng rail +BATT** | **~0.48 A** | **~2.7 A** |
| **Tổng rail +5V0** | ~0.15 A | ~0.28 A |
| **Tổng rail +3V3** | ~0.17 A | ~0.29 A |

**Kết luận:** buck 3 A dư sức cho rail 5 V (chỉ ~0.28 A đỉnh). Toàn bộ dòng đỉnh 2.7 A đi trên
rail `+BATT` → **trace nguồn/motor phải là 1.2–1.5 mm** (đúng như đo được trên nguyên mẫu), và
C1 100 µF là bắt buộc để hấp thụ xung này.

**Kiểm tra trace 1.5 mm, 1 oz (35 µm), ΔT = 10 °C:**
I_max ≈ 3.0 A ✓ (đủ cho 2.7 A đỉnh).

**Kiểm tra pin:** LiPo 2S 500 mAh, dòng xả 20C = 10 A ≫ 2.7 A ✓
