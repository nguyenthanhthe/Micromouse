# CẨM NANG THỰC CHIẾN NGÀY BRING-UP & TUNING PID — MICROMOUSE STM32F411CEU6

> **Phạm vi:** carrier board + Blackpill V3.1 (STM32F411CEU6), DRV8833, 4× VL53L0X, MPU-6050, 2× ITR1502, HM-10, pin 2S LiPo 7,4 V.
> **Mục tiêu:** ngày cấp điện đầu tiên không cháy linh kiện, và tinh chỉnh PID đến chạy được trong ~1 giờ.
> **Quy tắc vàng:** *Nguồn trước — tín hiệu sau. Nâng xe trước — đặt xe sau. Open-loop trước — closed-loop sau.*

**Công cụ chuẩn bị:** VOM (đồng hồ vạn năng), ST-Link/USB, pin 2S + sạc, điện thoại có terminal Bluetooth (Serial Bluetooth Terminal), máy tính chạy `python firmware/tools/hardware_bringup.py`, băng keo giấy, kính lúp + mỏ hàn.

**Bộ lệnh CLI dùng trong tài liệu** (gửi qua HM-10, cần checksum, chỉ nhận khi xe ở `TT_SAN_SANG`):

| Lệnh | Phản hồi | Dùng để |
|---|---|---|
| `$TEST,MOTOR,<L\|R>,<±pct>` | `ACK,TEST,MOTOR,1500MS` | Quay 1 bánh open-loop, **tự ngắt sau 1500 ms** (dead-man) |
| `$TEST,ENC` | `$ENC,<dL>,<dR>,<totalL>,<totalR>*CS` | Kiểm tra phân cực encoder (đẩy xe bằng tay) |
| `$TEST,TOF` | `$TOF,<L45>,<L10>,<R10>,<R45>*CS` | Khoảng cách mm tức thời 4 cảm biến |
| `$TEST,LINE` | `$LINE,<adcL>,<adcR>,<is_white>*CS` | ADC thô 2 mắt dò vạch |
| `$TEST,IMU` | `$IMU,<gyro_z>,<yaw_deg>*CS` | Tốc độ góc + hướng yaw |
| `$STAT` / `$GET` / `$SET,<NAME>,<val>` | ... | Trạng thái / đọc / ghi tham số (xem Chương 3) |

---

## Chương 1 — QUY TRÌNH "SMOKE TEST" (CẤP ĐIỆN LẦN ĐẦU)

### 1.1. Đo kháng điện TRƯỚC KHI cắm pin (SW1 = OFF, chưa cắm USB)

Đặt VOM ở thang đo điện trở (Ω). Kết quả nằm ngoài cột "Chuẩn" ⇒ **dừng, tìm ngắn mạch, không cấp điện**.

| Đo giữa 2 điểm | Chuẩn | Ngắn mạch nếu | Ghi chú |
|---|---|---|---|
| VBAT(+) ↔ GND | > 100 kΩ | < 10 Ω | tụ lọc sẽ sạc nhẹ — số tăng dần là bình thường |
| VBAT(+) ↔ 5V | > 100 kΩ | ~0 Ω | buck MP2315 bị đánh thủng |
| 5V ↔ GND | > 10 kΩ | < 10 Ω | |
| 5V ↔ 3V3 | > 10 kΩ | ~0 Ω | |
| 3V3 ↔ GND | > 10 kΩ | < 5 Ω | MCU/tof có tụ, số tăng dần OK |
| Đầu vào DRV8833 (AO1/AO2) ↔ GND | ∞ (không thông) | ~0 Ω | dây motor chạm mảng |

Lặp lại bảng trên với **SW1 = ON** (mạch qua công tắc tổng — kiểm tra luôn SW1 dẫn tốt).

### 1.2. Cấp điện giai đoạn 1: USB (chưa cắm pin)

1. Cắm USB/ST-Link. Ngửi + quan sát 5 giây; rút ngay nếu có mùi/cháy.
2. Đo bằng VOM (thang DC V):

| Điểm đo | Chuẩn | Sai → nghi ngờ |
|---|---|---|
| 3V3 tại chân C của LM1117 / tụ 3V3 | 3,10 – 3,40 V | < 3,0 V: LDO yếu hoặc ngắn tải |
| Dòng tổng từ USB | ≤ 60 mA | > 150 mA: có IC hỏng |

3. Nếu board có LED nguồn: sáng, không nhấp nháy.

### 1.3. Cấp điện giai đoạn 2: pin 2S qua SW1

1. Kiểm tra điện áp pin trực tiếp: **7,0 – 8,4 V**. Dưới 6,8 V ⇒ sạc trước.
2. Đặt SW1 = ON. Nghe "tách" nhẹ của buck là bình thường; im lặng tuyệt đối + nóng = ngắn.
3. Đo:

| Điểm đo | Chuẩn | Sai → nghi ngờ |
|---|---|---|
| VBAT sau SW1 | = điện áp pin | thấp hơn > 0,3 V: SW1/contact kém |
| 5V ra khỏi buck MP2315 | 4,90 – 5,15 V | gợn/nhấp nháy: tụ đầu vào/ra buck |
| 3V3 (LM1117) | 3,20 – 3,35 V | tụt khi ToF đo: nguồn yếu |
| Dòng tổng đứng yên (firmware chạy) | 60 – 150 mA | > 300 mA: DRV8833 cháy ngắn 1 kênh |

4. Thiết bị kết nối HM-10 (BLE), mở terminal, bấm RESET MCU:
   - Thấy `# Mircomouse firmware (...)` ⇒ firmware sống.
   - `?` hoặc `$STAT` → kiểm: `vbat` ≥ 7000 mV, `hse=1`, `imu=1`, `tof_mask=0xF`, `i2c_err=0`.
   - Không phản hồi: kiểm jumper HM-10 (baud 115200), LED nhấp nháy của HM-10.

### 1.4. Test điểm nhiệt (sau 5 phút chạy idle)

Dùng **mặt muốt ngón tay** chạm 2–3 giây (chạm được ≥ 5 giây ⇒ < ~50 °C = an toàn):

| IC | Vị trí trên board | Chuẩn | Nguy hiểm |
|---|---|---|---|
| DRV8833 | cạnh đầu nối motor | ấm nhẹ (≤ 40 °C) | nóng nhanh ở idle ⇒ kênh output ngắn với VM ⇒ **cắt nguồn, đo lại AO ↔ GND** |
| MP2315 (buck 5V) | gần VBAT | ấm (≤ 45 °C) | quá 60 °C: kiểu loads ngắn/quá tải |
| LM1117 (3V3) | cạnh buck | ấm (≤ 50 °C) | LDODrop lớn là bình thường, nhưng chạm không nổi ⇒ quá tải |
| STM32F411 | Blackpill | nguội – ấm nhẹ | nóng ⇒ chân PWM ngắn ra khung |

### 1.5. Tiêu chí PASS để sang Chương 2

- [ ] Cả 3 rail đúng điện áp, không rail nào nóng bất thường.
- [ ] `$STAT`: hse=1, imu=1, tof_mask=0xF, i2c_err=0.
- [ ] LED trạng thái nhấp nháy chậm (đang học gyro bias) rồi SOLID.
- [ ] `$TEST,TOF`: 4 giá trị thay đổi khi đưa tay qua từng cảm biến.
- [ ] `$TEST,LINE`: ADC > 2500 trên sàn trắng, tụt mạnh trên băng đen.

---

## Chương 2 — PHÂN CỰC ĐỘNG CƠ & CHIỀU ENCODER (PHASE ALIGNMENT)

### 2.1. Các macro quyết định dấu (trong `xe/cau_hinh.h`)

| Macro | Giá trị mặc định | Ý nghĩa |
|---|---|---|
| `DONG_CO_TRAI_DAU` / `DONG_CO_PHAI_DAU` | +1 / +1 | Dấu duty đưa vào DRV8833 |
| `ENCODER_TRAI_DAU` / `ENCODER_PHAI_DAU` | +1 / **−1** | Dấu delta encoder (động cơ gá đối xứng nên 1 bên mặc định âm) |
| `IMU_GYRO_Z_DAU` | +1 | +1 khi quay TRÁI (CCW) đọc dương |

**Quy tắc ưu tiên sửa:** đảo **dây động cơ** tại đầu nối DRV8833 trước (vật lý, không lo quên); đảo encoder bằng **macro** (hàn lại dây encoder khó); tuyệt đối không "sửa cả hai" cho cùng 1 lỗi.

### 2.2. Ma trận chẩn đoán nhanh

| # | Triệu chứng | Chẩn đoán | Hành động |
|---|---|---|---|
| 1 | `$TEST,MOTOR,L,25` → bánh trái chạy **lùi** | Cực động cơ trái ngược | Đảo 2 dây motor trái tại AO1/AO2 của DRV8833. Nếu không tiện hàn: `DONG_CO_TRAI_DAU = -1` |
| 2 | Cả 2 bánh tiến đúng, nhưng **đẩy xe tiến 10 cm** rồi `$TEST,ENC` → total **âm** | Encoder đếm ngược | Đảo dấu `ENCODER_TRAI_DAU` (hoặc `ENCODER_PHAI_DAU` — riêng từng bánh, kiểm bằng 1 bánh một) |
| 3 | Đẩy xe tiến: total **dương** nhưng khi chạy PID xe **tăng tốc mất kiểm soát / quay tròn** | Phản hồi âm quay thành dương: measured ngược dấu target → PID = tích cực | Nguyên nhân gốc là lỗi mục 2 chưa được sửa. KHÔNG tăng gain — quay lại mục 2 |
| 4 | `$TEST,MOTOR,L,25` → bánh **phải** quay | Dây hai motor hoán đổi trên DRV8833 | Đổi 2 cặp dây A/B giữa hai kênh (không sửa code) |
| 5 | Open-loop đúng, nhưng bật PID → **một bánh** chạy ngược, bánh kia đúng | Dây A/B của encoder BÁNH ĐÓ bị đảo (x4 đếm ngược) | Đổi dấu `ENC_..._SIGN` của bánh đó — hoặc hoán đổi 2 dây A/B |
| 6 | Quay xe 90° trái: `$TEST,IMU` gyro **âm** / yaw giảm | Gyro ngược trục | `IMU_GYRO_Z_DAU = -1` |
| 7 | Đẩy xe tiến 10 cm: delta chỉ ~±5 thay vì ~835 | Encoder không đọc (1 kênh đứt) | Kiểm tra dây A hoặc B, kênh TIM3/TIM4, điện trở pull-up |

### 2.3. Quy trình xác minh 5 phút (bắt buộc trước khi bật PID)

1. **Nâng xe** (2 góc cẩm/ly nhựa hoặc hộp), băng dính cố định.
2. `$TEST,MOTOR,L,25` → ghi lại chiều; `$TEST,MOTOR,L,-25` → phải ngược chiều; lặp với `R`. Kỳ vọng: **L và R cùng quay "tiến"** theo định nghĩa: bánh trái CCW nhìn từ bên trái, bánh phải CW nhìn từ bên phải.
3. Đặt xe xuống sàn, **đẩy tiến đúng 10 cm** (kẻ vạch). Gõ `$TEST,ENC` hai lần liên tiếp:
   - Kỳ vọng: `delta ≈ +835` cho mỗi bánh (10 cm ÷ 0,01197 cm/count), total tăng cùng dấu.
   - Lặp khi **đẩy lùi 10 cm**: delta phải âm đúng bằng.
4. Xoay xe 90° trái tại chỗ: `$TEST,IMU` → `gyro_z` dương trong lúc quay, `goc_quay_do` ≈ +90 sau khi dừng.
5. Đặt lại `$TEST,ENC` (tổng) — không cần, delta tự tính từ lần hỏi trước.

> ⚠️ Nếu mục 3 sai dấu: KHÔNG bật PID (Chương 3). Sai dấu encoder + PID = xe húc tường ngay lập tức.

---

## Chương 3 — 3 BƯỚC TINH CHỈNH PID MOTOR TRÊN SÀN THẬT

### 3.0. Cấu trúc vòng điều khiển thực tế (để không chỉnh mù)

Vòng tốc độ bánh xe 200 Hz (`motor_pid.c`):

```
duty = (KV·target + KS·sign(target))      ← feed-forward (chiếm ~90% công việc)
     + KP·(target − measured)             ← tỉ lệ
     + KI·∫(target − measured)·dt          ← tích phân, có anti-windup
SLEW giới hạn Δduty mỗi bước 5 ms          ← hạn dòng cảm
```

**Lưu ý quan trọng:** firmware này **không có hệ số KD riêng**. Vai trò "damping" của KD được đảm nhiệm bởi **SLEW** (giới hạn tốc độ biến thiên duty) — chỉnh KD nghĩa là chỉnh SLEW. Đừng tìm `$SET,KD`.

Chuẩn bị: pin ≥ 7,6 V; `$TLM,20` (bắt đầu stream 20 Hz để xem `tl/tr` (lệnh) vs `vl/vr` (đo)); lệnh `$DEF` khôi phục mặc định bất cứ lúc nào.

### 3.1. Bước 1 — KP (tỷ lệ): đủ nhanh nhưng bắt đầu "rùng mình"

1. Nâng xe. `$SET,KP,0.020` (khởi điểm ½ mặc định 0,045).
2. Chạy thẳng trên sàn với `MAN_V` nhỏ, hoặc quan sát `$T`: so `vl` với `tl`.
3. Tăng KP ×1,5 mỗi lần: `0.020 → 0.030 → 0.045 → 0.065 → 0.10`:
   - Xe đạt setpoint nhanh hơn, sai số xác lập nhỏ dần.
   - **Dừng lại ngay khi** `vl` dao động quanh `tl` đều đều (hunting) hoặc nghe tiếng motor "ù ù" đổi chiều nhỏ.
4. Ghi KP_hunting, sau đó **lùi về 60–70 %** giá trị đó: `KP_final ≈ 0.7 × KP_hunting`.

| Dấu hiệu | Nghĩa | Thao tác |
|---|---|---|
| `vl` bám chậm, trễ rõ | KP quá nhỏ | Tăng tiếp |
| `vl` vượt `tl` rồi tụt lại, lặp lại | Hunting — KP vượt giới hạn | Lùi 1 bước, rồi ×0,7 |
| Motor kêu to, duty nhảy biên | KP quá xa | `$SET,KP,0.02` và bắt đầu lại |

### 3.2. Bước 2 — SLEW (vai trò KD): dập dao động, dừng êm

1. Nếu Bước 1 còn overshoot nhẹ: `$SET,SLEW,0.10` (mặc định 0,20 = tối đa 20 % duty mỗi 5 ms).
2. Giảm dần `0.20 → 0.15 → 0.10 → 0.07`:
   - Overshoot/rung giảm, xe tăng tốc "mềm" hơn, dừng không nảy.
   - **Quá thấp** (≤ 0,05): xe ì, phản ứng với lệnh chậm rõ rệt, không theo kịp profile → dừng giảm.
3. Kiểm tra "dừng êm": chạy `MAN_V` rồi nhả (Space/`S`): xe phải dừng không giật ngược.

```
Bám sau setpoint (Underdamped — KP quá cao, SLEW quá lỏng):
target ────────────────────────────────
measured      ──╱╲    ╱╲    ╱╲
                 ╱  ╲__╱  ╲__╱  ╲___      → dao động kéo dài, motor ù

Ì (Overdamped — KP quá thấp hoặc SLEW quá chặt):
target ────────────────────────────────
measured    ______─────────────           → tới chậm, sai số kéo dài

Chuẩn (Critically damped — mục tiêu):
target ────────────────────────────────
measured       ────────╲                  → bám nhanh, vượt < 10 %, không rung
                        ╲─────────
```

### 3.3. Bước 3 — KI (tích phân): triệt tiêu sai số tĩnh khi pin sụt

1. `$SET,KI,0.10` (mặc định 0,50 — khởi điểm thấp).
2. Chạy đường thẳng dài ≥ 2 m (hoặc nâng xe để wheel 20 % duty liên tục): so `vl` cuối với `tl`:
   - Còn chậm 0,5–1 cm/s ⇒ KI chưa đủ: tăng `0.10 → 0.20 → 0.30`.
   - Bắt đầu vượt rồi tụt (overshoot khi đổi chiều) ⇒ KI quá cao: lùi 1 bước.
3. Anti-windup đã tích hợp sẵn, không cần chỉnh: tích phân bị **kẹp theo headroom** sau feed-forward (back-calculation), **xóa khi đứng yên** (deadband 0,5 cm/s) và **xóa khi đảo chiều** — kiểm chứng: `$TEST,MOTOR,L,25` → `-25` liên tục, bánh phải đổi chiều gấp không húc qua.
4. Chạy lại test pin sụt: đo với pin 7,0 V so với 8,4 V — sai số xác lập phải như nhau (đây chính là công của KI).

> Sau khi ưng ý: ghi các giá trị vào `xe/cau_hinh.h` (tham số RAM sẽ mất khi reset) và chạy lại `build.sh`.

---

## Chương 4 — BẢNG THAM SỐ KHỞI ĐIỂM AN TOÀN (SAFE STARTING GAINS)

Triết lý: **chạy chậm để tìm lỗi cơ khí/phân cực; chỉ tăng tốc khi 3 chương trước PASS.** Áp bộ số dưới đây ngay sau bring-up, trước khi chạm đường đua:

| Tham số | An toàn khởi điểm | Mặc định firmware | Lý do |
|---|---|---|---|
| `CRUISE` | **20** cm/s | 28 | Đủ nhanh để PID có việc, đủ chậm để kịp can thiệp tay |
| `ACCEL` | **100** cm/s² (1,0 m/s²) | 60 | Theo spec; giảm về 60 nếu nguồn sụt áp lúc xuất phát |
| `DECEL` | 80 cm/s² | 80 | Phanh nhẹ, không húc đích |
| `ALAT` | **150** cm/s² (1,5 m/s²) | 350 | Giới hạn gia tốc ly tâm chặt: v_cua ≈ √(150×8,5) ≈ 36 cm/s |
| `KP` | **0.020** | 0.045 | Chỉnh lại theo Chương 3 |
| `KI` | **0.10** | 0.50 | Bật sau khi KP ổn |
| `KS` | 0.60 | 0.60 | Feed-forward ma sát tĩnh, giữ nguyên |
| `KV` | 0.0645 | 0.0645 | Từ bảng motor N20; chỉ đổi sau khi đo thực tế |
| `SLEW` | **0.10** | 0.20 | Damping chặt hơn mặc định |
| `LA_MIN` / `LA_MAX` | 10.0 / 15.0 cm | 7.5 / 12.0 | Lookahead dài hơn = vào cua trơn hơn khi chạy chậm |
| `LA_KV` | 0.10 | 0.18 | Ít co giãn lookahead theo tốc độ |
| `OMEGA_MAX` | 2.0 rad/s | 3.0 | Giới hạn quay tại chỗ |
| `XTEK` | 0.3 | 0.6 | Hồi tiếp XTE nhẹ tay khi đang verify phân cực |

**Thang tăng tốc 4 giai đoạn** — chỉ qua giai đoạn sau khi giai đoạn trước hoàn thành 3 lần liên tiếp không sự cố:

| Giai đoạn | Điều kiện | CRUISE | ALAT | Kiểm tra |
|---|---|---|---|---|
| 0 — Nâng xe | Chương 1–2 PASS | 20 | 150 | `$TEST,MOTOR` ±25 %, PID chạy `vl` bám `tl` không rung |
| 1 — Sàn, dây đũa | Giai đoạn 0 | 15 | 120 | Chạy thẳng 2 m, lệch < 2 cm, `$STAT` i2c_err = 0 |
| 2 — Sàn tự do | Giai đoạn 1 ×3 lần | 20 | 150 | Đi hết golden path chậm, không chạm cube |
| 3 — Tốc độ chuẩn | Giai đoạn 2 | 28 | 350 | Xoá bộ số an toàn, về mặc định, đo thời gian |

**Nguyên tắc dừng khẩn:** mọi hiện tượng bất thường (mùi, tiếng kêu lạ, duty max không di chuyển, `$L` báo `qua_ngan_sach` tăng) ⇒ `$STOP` (luôn được nhận, không cần checksum) ⇒ `SW1 = OFF` ⇒ chẩn đoán lại từ Chương 1.
