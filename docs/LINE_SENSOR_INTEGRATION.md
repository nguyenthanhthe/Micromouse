# TÍCH HỢP CẢM BIẾN DÒ VẠCH — TƯ VẤN CHÂN / VỊ TRÍ / LẬP TRÌNH

> Ràng buộc của nhóm: **KHÔNG sửa mạch PCB** — gia công theo kế hoạch hiện có.
> Hai module lkcg.vn đang cân nhắc:
> [`5 kênh v5`](https://lkcg.vn/module-do-duong-line-5-kenh-v5) (30.000₫) và
> [`3 kênh v4`](https://lkcg.vn/module-do-line-3-kenh-v4) (35.000₫). So sánh ở §2.
> Liên quan: [`PATH_PLANNING_PLAN.md`](PATH_PLANNING_PLAN.md) §3, [`GPIO_MAP.md`](GPIO_MAP.md).

---

## 0. KẾT LUẬN NHANH

1. **Không cần nhiều kênh.** Trong luật này băng dính đen là **biên sân**, không phải
   đường để bám theo. Việc cần làm là **phát hiện mép** (bánh sắp ra ngoài), nên
   **2–3 mắt là đủ**. Cả module 3 kênh lẫn 5 kênh đều dùng tốt.
2. **3 kênh KHÔNG "tốt hơn" 5 kênh cho bài toán này** — chúng gần như tương đương,
   mỗi cái nhỉnh một mặt (§2). Yếu tố quyết định **không phải số kênh, mà là chân GPIO**.
3. **PC14/PC15 VẪN RA ĐƯỢC HEADER J9** trên kit này (nhãn `C14`/`C15` trên silkscreen,
   xác nhận từ netlist). Đây **không phải** board NUCLEO — không cần đóng cầu chì
   SB48/SB49 nào. Câu hỏi duy nhất còn lại là **thạch anh 32.768 kHz đã hàn chưa**.
4. **Quan trọng — kể cả khi thạch anh ĐÃ hàn, PC14/PC15 vẫn dùng được làm GPIO vào.**
   Ta chỉ cần **đọc mức logic** từ module (chân **INPUT**), không cần kéo dòng.
   - Thạch anh là **hở mạch với DC** → không tải dòng cho tín hiệu vào.
   - Tụ tải của thạch anh chỉ ~10–22 pF → không ảnh hưởng mức logic.
   - Điều kiện duy nhất: **tắt LSE trước khi cấu hình GPIO** (xem §8.1) — nếu không
     chân sẽ không "ăn" như bạn đã lưu ý.
5. **Vì vậy Phương án A (đấu thẳng J9) là ưu tiên**, không còn phụ thuộc chuyện có
   thạch anh hay không. **PCF8574 (Phương án B)** chỉ là dự phòng nếu đo thực tế thấy
   PC14/PC15 không dùng được.

> ⚠️ **Giới hạn điện của PC13–PC15 (miền backup):** khi nuôi bằng VDD, các chân này
> chỉ **kéo được ~3 mA**, tốc độ **≤ 2 MHz**, tải **≤ 30 pF**. Với **ngõ vào số**
> (đọc mức logic) thì không vướng gì. **Không** dùng chúng để kéo LED, làm nguồn dòng,
> hay xuất xung nhanh.

---

## 1. VÌ SAO KHÔNG CẦN NHIỀU KÊNH (điểm cốt lõi)

Module dò line sinh ra để **bám line** (giữ xe giữa vạch). Nhưng ở cuộc thi này:

- Băng dính đen = **giới hạn sân** (ra ngoài = hủy kết quả, 1 bánh ra = −5).
- Xe **không đi theo vạch**; nó chạy quỹ đạo đã tính trong lòng chữ U.
- ⇒ Cảm biến dò vạch ở đây là **lưới an toàn mép**, không phải bộ bám line.

Vì vậy giá trị thực chỉ là:
- **Mép trái** → bánh trái sắp ra ngoài → bẻ phải.
- **Mép phải** → bánh phải sắp ra ngoài → bẻ trái.
- (tùy chọn) **Giữa** → dùng làm **mốc vị trí** khi vượt vạch xuất phát / vạch đích.

⇒ **2 chân là đủ tối thiểu, 3 chân là đủ thoải mái.** Cả 2 module đều đáp ứng.
Kênh dư **không gây hại** — chỉ đấu 2–3 ngõ ra cần thiết, phần còn lại để trống.

> Ghi chú: nếu sau này muốn dùng để bám line thật (ví dụ chạy dọc mép), mới cần
> nhiều kênh hơn — nhưng luật hiện tại không yêu cầu.

---

## 2. SO SÁNH HAI MODULE LKCG.VN

| Hạng mục | **5 kênh v5** (PVN4606) | **3 kênh v4** (PVN4166) | Ai nhỉnh hơn |
|---|---|---|---|
| Giá | **30.000₫** | 35.000₫ | 5 kênh |
| Số mắt / kênh dùng được | 5 | 3 | 5 kênh (linh hoạt) |
| Tầm phát hiện | **~1–25 mm** | ~2–15 mm | 5 kênh |
| Ngõ ra | Digital (LM393) | Digital (LM393/op-amp) | ngang nhau |
| Nguồn | 3.3–5 V | 3.3–5 V | ngang nhau |
| Chỉnh ngưỡng | biến trở từng kênh | biến trở từng kênh | ngang nhau |
| Kích thước | "nhỏ gọn" (không ghi) | "nhỏ gọn" (không ghi) | 3 kênh (kỳ vọng nhẹ/gọn hơn) |
| **Số chân cần cho 2 kênh mép** | **2** | **2** | ngang nhau |
| Số chân cần cho 3 kênh | 3 | 3 | ngang nhau |

**Đọc bảng này:**
- Với **J9 chỉ có 2 chân GPIO**, cả hai module đều chỉ đấu được **2 kênh** →
  **bằng nhau về yêu cầu chân**. Chọn cái nào không giúp tiết kiệm chân.
- Nếu lấy **2 mép ngoài cùng** để cảnh báo sớm: module 5 kênh cho cặp mắt **xa nhau
  hơn** (OUT1/OUT5) → mắt ngoài gần mép thân xe hơn → phát hiện mép sớm hơn.
  Đây là **lợi thế thật** của 5 kênh cho mục đích an toàn.
- 5 kênh **rẻ hơn 5.000₫** và **tầm xa hơn** (25 mm vs 15 mm).
- 3 kênh chỉ nhỉnh ở chỗ **gọn/nhẹ hơn** — mà với micromouse thì nhẹ là điểm cộng thật.

### 2.1 Khuyến nghị

| Ưu tiên của bạn | Chọn |
|---|---|
| Linh hoạt nhất, rẻ nhất, cảnh báo mép sớm nhất | **5 kênh** (giữ nguyên đề xuất cũ) |
| Gọn nhẹ nhất (micromouse cần nhẹ), đủ dùng | **3 kênh** — hoàn toàn hợp lệ |

**Cả hai đều dùng được.** Nếu bạn muốn gọn nhẹ thì 3 kênh là lựa chọn tốt và không
mất gì về mặt kỹ thuật cho bài toán này. Nếu muốn tối đa linh hoạt (sau này thu hồi
thêm chân để dùng 5 kênh bám line) thì lấy 5 kênh.

> **Quan trọng hơn cả:** dù chọn module nào, **việc phải làm vẫn là kiểm tra kit có
> LSE không** (§5). Số kênh không giải quyết được bài toán chân.

---

## 3. THÔNG SỐ MODULE & ĐIỀU CẦN ĐO LẠI KHI NHẬN HÀNG

| Hạng mục | 5 kênh | 3 kênh |
|---|---|---|
| Cảm biến | 5 × TCRT5000 | 3 × TCRT5000 |
| So sánh | LM393 → digital 0/1 | LM393/op-amp → digital 0/1 |
| Nguồn | 3.3–5 V DC | 3.3–5 V DC |
| Tầm | ~1–25 mm | ~2–15 mm |
| Gắn khuyến nghị | **3–8 mm** trên mặt sàn | **3–8 mm** trên mặt sàn |
| Chân | `VCC · GND · OUT1…OUT5` | `VCC · GND · OUT1…OUT3` |

**Phải tự đo khi nhận (nhà bán không ghi):**
- [ ] **Kích thước board** (dài × rộng mm) → để gá.
- [ ] **Khoảng cách giữa các mắt** (bước mắt, mm) — quan trọng để biết mắt ngoài
      cách mép thân xe bao xa.
- [ ] **Cực tính ngõ ra**: nền trắng → OUT = 0 hay 1? nền đen → ?
      (TCRT5000 thường: trắng phản xạ → OUT mức thấp; **phải đo thực tế**).
- [ ] Ngõ ra **open-collector có pull-up trên module** hay không (đo bằng VOM).

---

## 4. NGÂN SÁCH CHÂN — BOARD HIỆN CÒN GÌ?

Kiểm tra từ **netlist thật** (`hardware/Mircomouse.kicad_sch`), 30 GPIO đã dùng hết.

| Chân MCU | Trạng thái | Ra header nào | Dùng được? |
|---|---|---|---|
| **PC14** (pad 5) | Nối `JUMP_PC14` → **J9 pin 2** | J9 | ⚠️ **Có thể bị LSE chiếm** |
| **PC15** (pad 7) | Nối `JUMP_PC15` → **J9 pin 3** | J9 | ⚠️ **Có thể bị LSE chiếm** |
| PA11 (pad 26) | NC, **không route** | không | ❌ (phải hàn vào chân socket) |
| PA12 (pad 24) | NC, **không route** | không | ❌ (phải hàn vào chân socket) |
| NRST (pad 9) | NC | không | ❌ (không phải GPIO) |
| VBAT (pad 1) | NC | không | ❌ (không phải GPIO) |
| PA8 / PB3 / PB4 | DIP_SW1/2/3 → SW2 | SW2 | ♻️ thu hồi nếu bỏ DIP |
| PB0 / PB1 / PB10 | LED_STATUS_1/2/3 | LED2/3/4 | ♻️ thu hồi nếu bỏ LED |
| PB8 / PB9 | I2C1 SCL/SDA | J3–J6, U2 | 🔌 **bus I2C** — dùng mở rộng |

**Header J9 (xác nhận từ netlist):** `1 = +3V3 · 2 = PC14 · 3 = PC15 · 4 = GND`
→ đúng dạng **VCC · GPIO · GPIO · GND** cho module dò vạch.

---

## 5. BA PHƯƠNG ÁN ĐẤU CHÂN (chọn 1)

| | Phương án | Chân MCU tốn | Cần làm gì | Ưu | Nhược |
|---|---|---|---|---|---|
| **A** | **J9 trực tiếp** | 2 (PC14, PC15) | Đấu 4 dây vào J9 + tắt LSE trong firmware | Đơn giản nhất, 0 module thêm, 0 sửa mạch | ⚠️ Chân miền backup (chỉ dùng làm **input**) |
| **B** | **PCF8574 qua I2C** | **0** | Thêm module mở rộng + 4 dây vào bus I2C | Đủ kênh, 0 sửa mạch, chân GPIO thường | Chung bus với 4 ToF (rủi ro treo bus) |
| **C** | **Thu hồi chân LED/DIP** | 0 (dùng lại) | Bỏ LED2/3/4 hoặc DIP SW2, hàn dây vào pad | GPIO trực tiếp, tin cậy nhất | Phải hàn pad nhỏ / mất LED-DIP |

### 5.1 Khuyến nghị

- **Ưu tiên Phương án A** (đấu thẳng J9) — vì kể cả khi thạch anh 32 kHz đã hàn,
  PC14/PC15 vẫn đọc được mức logic sau khi tắt LSE (§0 điểm 4). **0 sửa mạch.**
  - Dùng 2 mắt ngoài (trái/phải). Nếu muốn thêm mắt giữa → kết hợp **C**
    (thu hồi 1 chân LED, ví dụ PB10/LED4).
- **Dự phòng:** nếu thực nghiệm thấy PC14/PC15 nhiễu hoặc không đọc ổn định
  (thạch anh + tụ tải gây méo mức logic) → chuyển **B** (PCF8574): chân GPIO thường,
  không vướng miền backup, dùng trọn cả 3/5 kênh.
- **Chỉ dùng C** khi muốn chân GPIO "sạch" và chấp nhận hàn pad nhỏ / mất LED-DIP.

### 5.2 Sơ đồ đấu dây

**Phương án A — J9 trực tiếp (2 kênh, dùng cho cả 2 module):**
```
   Module dò vạch (mặt dưới gầm, mũi xe)          Header J9 trên board
   ┌───────────────────────────┐                  ┌──────────────┐
   │ VCC ──────────────────────┼──────────────────┤ 1  +3V3      │
   │ GND ──────────────────────┼──────────────────┤ 4  GND       │
   │ OUT1 (mắt TRÁI  ngoài) ───┼──────────────────┤ 2  PC14      │
   │ OUT còn lại (mắt PHẢI) ───┼──────────────────┤ 3  PC15      │
   │ các OUT giữa  ── bỏ trống                     └──────────────┘
   └───────────────────────────┘
```
- **Module 5 kênh:** mắt phải = `OUT5` (mép ngoài cùng bên kia) → cặp mắt xa nhau nhất.
- **Module 3 kênh:** mắt phải = `OUT3` (mép ngoài cùng bên kia).

**Phương án B — PCF8574 qua I2C (3 hoặc 5 kênh):**
```
   Module dò vạch            PCF8574 (0x20)              Bus I2C sẵn có
   ┌──────────────┐          ┌──────────────┐           (tap ở header ToF J3–J6)
   │ VCC ─────────┼──────────┤ VCC          │
   │ GND ─────────┼──────────┤ GND          │
   │ OUT1 ────────┼──────────┤ P0           │
   │ OUT2 ────────┼──────────┤ P1           │
   │ OUT3 ────────┼──────────┤ P2           │
   │ OUT4 ────────┼──────────┤ P3           │  ← chỉ module 5 kênh
   │ OUT5 ────────┼──────────┤ P4           │  ← chỉ module 5 kênh
   └──────────────┘          │ SDA ─────────┼──── J3/J4/J5/J6 pin 4 (SDA)
                             │ SCL ─────────┼──── J3/J4/J5/J6 pin 3 (SCL)
                             └──────────────┘
```
> Tap I2C: dùng **jack chia 4 chân** cắm vào 1 header ToF (pin 1–4 = VCC/GND/SCL/SDA),
> hoặc hàn vào pad điện trở kéo `R5`/`R6`. **Không cần đụng board.**
> Địa chỉ PCF8574 mặc định `0x20` (A0–A2 nối GND) — không trùng 4 ToF (`0x30–0x33`)
> hay MPU6050 (`0x68`).

**Lưu ý điện áp:** cấp module ở **3.3 V** để ngõ ra đúng mức 3.3 V.
Nếu buộc cấp 5 V, **chỉ được đấu vào chân 5V-tolerant** (PB0/PB1/PB10/PA8/PB3/PB4).
**PC14/PC15 KHÔNG chịu 5 V** (thuộc miền VBAT) → nếu dùng J9 thì **bắt buộc 3.3 V**.

---

## 6. KIỂM TRA TRÊN KIT THẬT (xác nhận trước khi hàn dây)

Bối cảnh: kit này **có mạch LSE** (footprint 32.768 kHz nối PC14/PC15), nhưng hàng
TQ thường **để trống thạch anh** để giảm giá — trang sản phẩm ghi "LSE 32.768 kHz
(tùy cấu hình)". PC14/PC15 **vẫn được đưa ra header** (nhãn `C14`/`C15`).

1. **Soi mặt sau board tìm thạch anh 32 kHz** — linh kiện nhỏ **hình bầu dục/kim loại**,
   ký hiệu thường là **Y2 / BX1**, nằm cạnh chip. Có = đã hàn; trống = chưa hàn.
2. **Test bằng phần mềm (chắc chắn nhất):** bật LSE rồi chờ cờ `LSERDY` trong `RCC_BDCR`:
   - `LSERDY` lên **ready** → thạch anh có và chạy được.
   - **Timeout** (không bao giờ ready) → **chưa hàn thạch anh** (lỗi rất phổ biến trên
     board TQ/clone) → PC14/PC15 hoàn toàn tự do.
3. **Dù kết quả nào → vẫn dùng được Phương án A.** Chỉ khác nhau ở chỗ:
   - Chưa hàn thạch anh → chân sạch, không cần lưu ý gì thêm.
   - Đã hàn → **tắt LSE** (`LSEON = 0`, §8.1) trước khi cấu hình GPIO. Thạch anh hở
     mạch với DC nên không tải tín hiệu vào; chỉ cần để ý nếu thấy mức logic bị méo
     thì chuyển sang Phương án B.
4. **Không cần tháo thạch anh** kể cả khi nó đã hàn — ta không dùng RTC, chỉ cần tắt LSE.
5. **Đo cực tính ngõ ra module dò vạch** (nền trắng vs nền đen) → ghi vào firmware.
6. **Chỉnh biến trở ngưỡng** từng kênh trên đúng **băng dính đen + nền gạch** thật.

> **Lưu ý VBAT:** muốn RTC chạy khi mất nguồn chính thì phải cấp pin vào chân VBAT
> (board có pad pin CMOS 4.8 mm). **Dự án này không dùng RTC** nên bỏ qua — chỉ cần
> nhớ PC13–PC15 nằm ở miền backup (giới hạn dòng/tốc độ, xem §0).

---

## 7. VỊ TRÍ GẮN CƠ KHÍ

**Kích thước thật (module 5 kênh v5): 95 × 20 mm, 5 mắt, pitch ≈ 22 mm.**

| | Module 5 kênh | Thân xe |
|---|---|---|
| Ngang | **95 mm** | 100 mm |
| Sâu | 20 mm | 150 mm |

→ Hai mắt ngoài cùng cách tim xe **≈ ±44 mm**, tức chỉ **~6 mm trong mép thân xe**
(±50 mm). Đây là con số rất tốt: mắt ngoài gần như nằm trên vệt bánh → phát hiện vạch
**sớm**, đúng nguyện vọng. (Module 3 kênh dàn hẹp hơn → mắt ngoài lùi vào trong →
cảnh báo trễ hơn.)

```
        HƯỚNG CHẠY ▲ (+X thân xe)
   ┌─────────────────────────────────────┐
   │   [ToF trái]  [ToF] [ToF]  [ToF phải] │  ← mũi xe (các mắt ToF)
   │                                         │
   │   ▓    ▓    ▓    ▓    ▓                 │  ← DÀN DÒ VẠCH (5 mắt, 95 mm)
   │   │    │    │    │    │                 │     cách sàn 3–8 mm
   │  OUT1              OUT5                 │
   │   ▲         ▲         ▲                 │
   │  TRÁI     GIỮA      PHẢI                │
   │   ├──────── 95 mm ────────┤             │
   │   (bánh trái)            (bánh phải)    │
   └─────────────────────────────────────┘
```

### 7.1 Nguyên tắc
1. **Đặt ở MŨI xe, mặt mắt hướng thẳng xuống sàn.** ToF nhìn ngang ở trên, dàn dò
   vạch nhìn xuống ở dưới — không che nhau. Đặt ở mũi = báo trước; nhớ có
   **"lead distance"** từ dàn tới trục bánh, phải tính vào `safety_guard`.
2. **Cao 3–8 mm** so với sàn, hiệu chỉnh trên **nền gạch sa bàn thật** (không phải
   bàn). Lệch 2–3 mm là đổi mức logic rồi.
3. **Hai mắt ngoài (OUT1 & OUT5) ngang vệt bánh** — xem bảng kích thước ở trên.
4. **Mắt giữa (OUT3)** trên tim xe — nếu đấu được thì dùng báo mốc vạch xuất phát/đích.
5. Chắn **vách chống chói** (ống nhựa đen ngắn) quanh mỗi mắt để loại nhiễu sáng phòng
   — luật chạy trong giảng đường, ánh sáng thay đổi.

### 7.2 ⚠️ Chỉ đọc được **2 trong 5** kênh
J9 chỉ cho **PC14 + PC15** → tối đa **2 kênh**. Phải chọn:
- **Đấu 2 mắt ngoài cùng: OUT1 + OUT5** (trái/phải) → làm lưới an toàn mép. 3 mắt
  giữa để trống.
- Muốn dùng đủ 5 kênh → **bắt buộc Phương án B (PCF8574)**, không thì phí.

> **Phân biệt rõ:** "dán băng dính cho cân bằng" là sửa **cơ khí** (thanh bị nghiêng),
> **không** liên quan tới số kênh. Hai chuyện khác nhau — đừng lẫn.

### 7.3 ⚠️ Cố định cao độ — băng dính KHÔNG đủ
Thanh dài **95 mm** gá ở mũi sẽ bị **võng/nghiêng**; băng dính chỉ giữ tạm và
**không giữ được cao độ lặp lại** giữa các lần tháo/lắp. Module có **2 khe bầu dục ở
hai đầu** → dùng **vít M2 + trụ standoff** cố định cao độ ở **cả 2 điểm**, rồi mới dán
chống rung. Không có ốc thì in bracket 3D **2 điểm tựa**. **Không** chỉ dán 1 điểm
giữa — sẽ vênh.

### 7.4 ⚠️ Kiểm tra mặt header 5 chân
Trong ảnh, **chân header chĩa ra một mặt của board**. Xác định:
- Chân **cùng mặt với mắt** → khi gá mắt xuống sàn, chân cũng chĩa xuống → phải chừa
  khoảng hở, hoặc **hàn header góc vuông** hướng ra sau, hoặc uốn jumper ra sau.
- Chân **ở mặt đối diện** (chĩa lên gầm xe) → không vướng, nhưng chừa chỗ cho dây.

### 7.5 Dây jumper J9 ↔ module
- Dùng **đầu cắm có vỏ** (DuPont 4P / JST) thay vì jumper rời → không rung mất tiếp xúc.
- **Cố định dây** bằng dây rút/keo; chừa đủ dài để tháo lắp.
- Đi dây **tránh xa dây động cơ** (nhiễu PWM).

### 7.6 Bảo vệ mắt
Dàn nằm dưới gầm, thấp → là điểm chạm **đầu tiên** khi húc khối xốp. Gá hơi **lùi vào
trong mũi** hoặc thêm **thanh chắn mỏng** phía trước để không đập vào mắt.

> ⚠️ **Tầm module** (5 kênh: 1–25 mm; 3 kênh: 2–15 mm) — gá sao cho khoảng cách
> mắt↔sàn nằm trong dải đó. Xốp/vải nền tối màu làm giảm tầm; hiệu chỉnh lại biến
> trở sau khi gá.

---

## 8. LẬP TRÌNH

### 8.1 Khởi tạo
```c
// Phương án A: PHẢI tắt LSE trước, nếu không PC14/PC15 sẽ không "ăn"
// (chân thuộc miền backup, mặc định gắn với dao động 32.768 kHz)
RCC_LSEConfig(RCC_LSE_OFF);              // LSEON = 0 trong RCC_BDCR
while (RCC_GetFlagStatus(RCC_FLAG_LSERDY) != RESET) { /* chờ tắt hẳn */ }
RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR, ENABLE);
PWR_BackupAccessCmd(ENABLE);             // cho phép ghi miền backup
RCC_BackupResetCmd(ENABLE); RCC_BackupResetCmd(DISABLE);   // reset domain (tuỳ chọn)

// 2 chân GPIO vào, pull-up nội (ngõ ra module thường open-collector)
GPIO_Init(PC14, INPUT, PULLUP);
GPIO_Init(PC15, INPUT, PULLUP);

// Phương án B: khởi tạo PCF8574 trên I2C1 @400kHz, địa chỉ 0x20
pcf8574_init(0x20);
pcf8574_write(0xFF);      // đặt tất cả làm input (quasi-bidirectional cần ghi 1)
```

> **Chỉ dùng PC14/PC15 làm INPUT.** Đây là chân miền backup: kéo được ~3 mA,
> ≤ 2 MHz, tải ≤ 30 pF. Đọc mức logic thì OK; **không** dùng để xuất xung/LED.

### 8.2 Đọc + lọc nhiễu
```c
#define N_SAMP 3                     // lấy 3 mẫu, đa số thắng
bool read_edge_left(void);           // true = mắt trái đang trên vạch đen
bool read_edge_right(void);

bool debounce(bool (*read)(void)) {
    int cnt = 0;
    for (int i = 0; i < N_SAMP; i++) { cnt += read(); delay_us(200); }
    return cnt >= 2;                 // 2/3
}
```
- **Ghi lại cực tính đã đo**: `#define TAPE_IS_LOW 1` (hoặc 0) — sửa 1 chỗ.
- Đọc ở **tần số cao** (≥ 500 Hz) trong vòng điều khiển chính, **không** đọc trong
  ngắt nặng.

### 8.3 Logic bảo hiểm (chạy DƯỚI bộ điều khiển Pure Pursuit)
```c
// Lớp an toàn: ghi đè lệnh lái nếu chớm ra vạch
void safety_guard(void) {
    if (in_start_zone || in_goal_zone) return;   // vùng hợp lệ để cắt vạch

    bool L = debounce(read_edge_left);
    bool R = debounce(read_edge_right);

    if (L && R) {                 // cả hai mép → sắp ra ngoài
        motor_stop();             // dừng khẩn, rồi lùi nhẹ
        // hoặc: bẻ lái mạnh về phía ngược hướng trôi gần nhất
    } else if (L) {
        steer_right(5.0f);        // bánh trái chớm vạch → bẻ phải
    } else if (R) {
        steer_left(5.0f);         // bánh phải chớm vạch → bẻ trái
    }
}
```
- **Ưu tiên tuyệt đối**: giữ xe trong sân > bám quỹ đạo > tốc độ.
- `in_start_zone` / `in_goal_zone`: tắt bảo hiểm khi **cố ý** cắt vạch xuất phát/đích
  (nếu không sẽ tự phanh khi vượt vạch đích!).

### 8.4 Dùng làm mốc vị trí (giảm trôi encoder)
```c
// Khi mắt giữa (OUT3) chuyển trắng→đen ở gần y=0 → vượt vạch xuất phát
if (mid_edge_detected && pose.y < 15) { pose.y = 0; }

// Khi mắt giữa chuyển trắng→đen ở nhánh phải → vượt vạch đích
if (mid_edge_detected && pose.x > 120) { goal_reached = true; }
```
Đây là cách **hiệu chỉnh dead-reckoning** rẻ nhất (xem `PATH_PLANNING_PLAN.md` §3.4).

### 8.5 Tích hợp với vòng điều khiển
```
        ┌────────────────────────────────────────────┐
        │  Mỗi chu kỳ điều khiển (100–500 Hz):       │
        │  1. Đọc encoder + IMU  → cập nhật vị trí   │
        │  2. Đọc ToF            → phát hiện vật cản │
        │  3. Đọc dàn dò vạch    → trạng thái mép    │
        │  4. Pure Pursuit       → lệnh lái dự kiến  │
        │  5. safety_guard()     → GHI ĐÈ nếu chớm   │
        │     ra vạch                                 │
        │  6. Xuất PWM động cơ                        │
        └────────────────────────────────────────────┘
```

---

## 9. CHECKLIST TRIỂN KHAI

- [ ] **Chốt module**: 5 kênh (30k, tầm xa, dàn rộng) hay 3 kênh (35k, gọn nhẹ) — §2.
- [ ] Nhận module → đo kích thước, bước mắt, lỗ gá, cực tính ngõ ra.
- [ ] Soi mặt sau kit tìm thạch anh 32 kHz (Y2/BX1) hoặc test cờ `LSERDY` (§6).
- [ ] Firmware: **tắt LSE** trước khi cấu hình PC14/PC15 (§8.1).
- [ ] Gá module dưới mũi xe, cao 3–8 mm, 2 mắt ngoài ở hai mép rộng nhất.
- [ ] Chỉnh biến trở ngưỡng trên **băng dính đen + nền gạch thật**.
- [ ] Viết `read_edge_*()`, `debounce()`, `safety_guard()`, mốc vị trí.
- [ ] Thử trên sa bàn thật: cho xe cố tình trôi ra mép → kiểm tra guard kịp phanh.
- [ ] Đo lại tầm phát hiện sau khi gá (xốp tối màu làm giảm tầm).
- [ ] **Chỉ mua PCF8574 nếu** thực nghiệm thấy PC14/PC15 đọc không ổn định (§5.1).

---

## 10. RỦI RO & GIẢM THIỂU

| Rủi ro | Giảm thiểu |
|---|---|
| Quên tắt LSE → PC14/PC15 không "ăn" | `RCC_LSEConfig(RCC_LSE_OFF)` + chờ tắt hẳn trước khi `GPIO_Init` (§8.1) |
| Thạch anh đã hàn + tụ tải làm méo mức logic | Nếu đọc chập chờn → chuyển Phương án B (PCF8574) |
| Dùng PC14/PC15 để kéo dòng (LED/xuất xung) | **Không làm** — miền backup chỉ ~3 mA, ≤ 2 MHz; chỉ dùng làm **input** |
| Nhiễu ánh sáng phòng thi | Vách chống chói + chỉnh ngưỡng tại chỗ |
| Nền tối làm giảm tầm | Hạ chiều cao gá, tăng độ nhạy, đo lại |
| Guard phanh nhầm khi qua vạch đích | Tắt guard trong vùng xuất phát/đích |
| I2C treo (phương án B) → mất guard | Watchdog I2C + reset ToF qua XSHUT; hoặc ưu tiên phương án A/C |
| Cực tính ngõ ra ngược | Đo thực tế, tham số hoá `TAPE_IS_LOW` |
