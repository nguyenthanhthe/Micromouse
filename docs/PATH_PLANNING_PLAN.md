# KẾ HOẠCH PATH PLANNING & SIMULATOR — UET MICROMOUSE (sa bàn chữ U)

> Nguồn luật: [`docs/Luat thi Nhung chinh thuc.pdf`](Luat thi Nhung chinh thuc.pdf) (bản 04/10/2026)
> và [`docs/Q&A.md`](Q&A.md). Bản này **thay thế** giả định trong
> [`docs/SIMULATOR_AND_PATH_PLANNING_STRATEGY.md`](SIMULATOR_AND_PATH_PLANNING_STRATEGY.md)
> ở những điểm được liệt kê ở §1 — bản cũ viết trước khi có luật chính thức.
> Mã nguồn simulator: [`sim/`](../sim) — chạy `python -m sim.main`.

---

## 0. TL;DR

- Sa bàn **KHÔNG có tường**. Biên là **băng dính đen** dán trên sàn gạch. Vì vậy
  bài toán đổi từ "maze có vách" sang **né vật cản trên một hành lang chữ U**.
- 4 mắt **VL53L0X vẫn dùng được nhưng đổi vai trò**: không còn để dò vách/đo
  tường, mà để **phát hiện khối xốp 10×10 cm** và **bám tường ngoài khi cần**.
- **Bắt buộc thêm cảm biến dò vạch đen** (line sensor) dưới gầm — luật phạt
  `−5` mỗi lần "1 bánh ra hẳn ngoài vạch đen", và **ra khỏi map = hủy kết quả**.
  Đây là ràng buộc cứng, không phải tùy chọn.
- Thuật toán: **occupancy grid + inflation + floodfill/A\* + làm mượt + Pure Pursuit**.
  Vật cản tĩnh cố định suốt buổi → tính **Golden Path** một lần ở Lượt 1.
  2 vật cản ngẫu nhiên (chỉ Lượt 2, thả **sau khi khoá xe**) → **phát hiện bằng ToF
  rồi floodfill lại cục bộ**. Cả 2 **chỉ nằm trên nhánh phải** (Hộp A ô góc phải +
  Hộp B ô đích, mỗi hộp 6 vị trí) → **60% đầu lộ trình tất định**. Xem §5.4.
- Simulator trong `sim/` đã tái hiện được cả 2 lượt và xuất hình minh hoạ.

---

## 1. LUẬT CHÍNH THỨC — ĐỌC KỸ VÀ CÁC ĐIỂM SAI TRONG TÀI LIỆU CŨ

| # | Điểm | Luật chính thức (04/10/2026) | Tài liệu cũ nói | Hệ quả |
|:-:|---|---|---|---|
| 1 | Biên sa bàn | **Băng dính đen**, không tường | "băng dính" nhưng mô tả như vách | Phải dò vạch, không dò vách |
| 2 | Vùng cấm | **Giữa chữ U là "CẤM ĐI TẮT"** — đi vào tính như **ra khỏi map** | không nói rõ | Lưới phải chặn hẳn khối giữa |
| 3 | Vật cản tĩnh | **8 khối** 10×10×10 cm, cố định suốt buổi, **kể cả ô góc phải & ô đích** | 4 khối | Lập bản đồ 8 khối, có khối nằm trong cột đích |
| 4 | Vật cản ngẫu nhiên | **2 khối**, **chỉ Lượt 2**, **thả sau khi khoá xe**; bốc thăm: 1 ở **Hộp A = ô góc phải**, 1 ở **Hộp B = ô đích**, mỗi hộp **6 vị trí** | "thả ngẫu nhiên" | **Cả 2 hộp nằm trên NHÁNH PHẢI** → 60% đầu lộ trình tất định; xem §5.4 |
| 5 | Số lượt | **2 lượt**: Lượt 1 quét map (thủ công, 3'), Lượt 2 thi (tự động, 4') | 2 lượt, đúng | Giữ |
| 6 | Chỉ tính điểm | **Chỉ Lượt 2** | "chỉ lượt tự động" | Lượt 1 tối ưu cho thời gian, không cần đẹp |
| 7 | Thời gian | Lượt 1 chạy sớm bao nhiêu **cộng dồn vào Lượt 2** | không nói | Lượt 1 phải **nhanh** |
| 8 | Chấm điểm | `+10`/vật tĩnh, `+15`/vật ngẫu nhiên, `+40` về đích, `(240−t)/6` tốc độ, `+10` chạy sạch, `−5` ra vạch, `−5` xô vật cản, `−10` chỉnh xe | khác | Xem §7 — **an toàn > tốc độ** |
| 9 | Kích thước xe | **≤ 15 × 10 cm** | "9.0 × 8.15" | Board hiện tại **hợp lệ**, còn dư |
| 10 | Kết nối Lượt 1 | Không dây, dùng **SPI/I2C/UART** | HC-05 UART | HC-05 hợp lệ |

> **Kết luận quan trọng nhất:** đây **không phải** bài micromouse "maze + floodfill
> theo vách". Đây là bài **né vật cản trên hành lang chữ U** — vẫn dùng floodfill
> nhưng trên **occupancy grid**, và **dò vạch là ràng buộc sống còn**.

---

## 2. MÔ HÌNH SA BÀN (đã hiện thực trong `sim/arena.py`)

```
  Y=120 +---------------------------------------------------+
        |                                                   |
        |              DẢI NGANG TRÊN (60 cm)               |
        |                                                   |
  Y=60  +--------------+                    +---------------+
        |  NHÁNH TRÁI  |  ┌── CẤM ĐI TẮT ──┐ |  NHÁNH PHẢI   |
        |  (xuất phát) |  │  60 × 60 cm   │ |  (đích)       |
        |              |  └───────────────┘ |               |
  Y=0   +--- mở -------+   (đóng, có vạch)  +--- mở ---------+
       X=0            X=60   X=120                    X=180
              XUẤT PHÁT            ĐÍCH
              (30,0)↑              (150,0)↓
```

- Gốc `(0,0)` góc dưới-trái; `X∈[0,180]`, `Y∈[0,120]` cm.
- Khối cấm `(x0,y0,x1,y1) = (60,0,120,60)`.
- Mép dưới **hở** trên nhánh xuất phát `x∈[0,60]` và nhánh đích `x∈[120,180]`;
  chỉ đoạn giữa `x∈[60,120]` bị khối cấm chặn.
- Xuất phát `(30,0)` hướng `+90°` (lên); đích `(150,0)` hướng `−90°` (xuống).
- Băng dính có **bề rộng thật** (`TAPE_HALF ≈ 1.5 cm`); lưới phải trừ thêm phần này.

**Đường đi bắt buộc:** lên hết nhánh trái → sang ngang ở dải trên → xuống nhánh
phải → cán vạch đích. Xe **phải để cả thân vượt qua vạch đích** mới tính.

---

## 3. TÁC ĐỘNG PHẦN CỨNG (⚠️ cần chốt trước khi gia công/đặt linh kiện)

### 3.1 Cảm biến dò vạch — **bắt buộc, hiện chưa có trong thiết kế**
- Luật: "1 bánh ra hẳn ngoài vạch đen = −5"; "ra khỏi map = hủy kết quả".
  ToF **không** nhìn thấy băng dính dán phẳng dưới sàn → **phải** có line sensor.
- Module cân nhắc: **5 mắt TCRT5000** ([5 kênh v5](https://lkcg.vn/module-do-duong-line-5-kenh-v5), 30.000₫)
  hoặc **3 mắt** ([3 kênh v4](https://lkcg.vn/module-do-line-3-kenh-v4), 35.000₫) — cả hai đều hợp lệ,
  so sánh ở [`LINE_SENSOR_INTEGRATION.md`](LINE_SENSOR_INTEGRATION.md) §2.
- **Không cần nhiều kênh**: băng dính là **biên sân**, không phải đường bám →
  chỉ cần **2–3 mắt** phát hiện mép. Xem [`LINE_SENSOR_INTEGRATION.md`](LINE_SENSOR_INTEGRATION.md).
- Ràng buộc: nhóm **không sửa PCB** → đấu vào header sẵn có (J9) hoặc mở rộng I2C.

### 3.2 Ngân sách GPIO — **đã hết chân**, nhưng có lối ra
- 30 GPIO đã dùng hết (xác nhận từ netlist). Chân còn lại chỉ có **PC14/PC15 → header J9**.
- **`J9` = `+3V3 · PC14 · PC15 · GND`** — đúng dạng VCC/GND/2 GPIO cho module dò vạch.
- ⚠️ Kit **có mạch LSE** (footprint 32.768 kHz nối PC14/PC15), nhưng hàng TQ thường
  **để trống thạch anh**. **Dù đã hàn hay chưa, PC14/PC15 vẫn đọc được làm INPUT** —
  chỉ cần **tắt LSE trong firmware** trước khi cấu hình GPIO (thạch anh hở mạch với DC).
- Ba phương án (chi tiết ở [`LINE_SENSOR_INTEGRATION.md`](LINE_SENSOR_INTEGRATION.md) §5):
  1. **J9 trực tiếp** (2 chân) — **ưu tiên**, 0 sửa mạch, dù thạch anh hàn hay không.
  2. **PCF8574 qua I2C** (0 chân) — dự phòng nếu PC14/PC15 đọc không ổn định.
  3. **Thu hồi chân LED/DIP** (PB0/PB1/PB10 hoặc PA8/PB3/PB4) — GPIO trực tiếp, tin cậy nhất.
- → **Việc cần làm:** soi mặt sau kit tìm thạch anh 32 kHz (Y2/BX1) hoặc test cờ `LSERDY`.
  Phương án 1–2 **không đụng board**; chỉ phương án 3 mới cần mở lại KiCad (bỏ LED/DIP).

### 3.3 ToF — đổi vai trò, không cần đổi phần cứng
- 4 mắt chevron (±15° trong, ±45° ngoài) **giữ nguyên**.
- Nhiệm vụ mới:
  - ±15° (J4/J5 theo as-built): **phát hiện khối xốp phía trước** (vật cản tĩnh & ngẫu nhiên).
  - ±45° (J3/J6): **đo khoảng cách tới biên** (tường ngoài giả định) để bám làn khi
    chạy dải trên / vào cua, và **so sánh hai bên để chọn phía lách**.
- ⚠️ ToF đo được **mép khối xốp cao 10 cm**, nhưng **không** đo được băng dính.

### 3.4 Encoder — **nguồn định vị chính**
- MPU6050 chỉ cho hướng; **vị trí phải tích phân từ encoder** (đã chốt trong
  [`memory: firmware-algorithm-plan`]). Sai số tích luỹ là rủi ro số 1 → phải
  **reset vị trí bằng landmark**: vạch xuất phát/đích (line sensor) và biên (ToF).

---

## 4. KIẾN TRÚC SIMULATOR (`sim/`)

```
sim/
  arena.py    # hình học sa bàn, vùng cấm, vạch băng dính, layout JSON
  grid.py     # occupancy grid + inflation theo bán kính robot
  planner.py  # floodfill (Dijkstra), A*, string-pull, Chaikin, độ dài
  robot.py    # động học vi sai + Pure Pursuit
  sensors.py  # mô hình 4 ToF chevron + line sensor
  plot.py     # vẽ sa bàn / lưới / quỹ đạo
  main.py     # chạy 3 kịch bản: run1, run2-offline, run2-online
  layouts/demo.json   # vị trí MINH HOẠ (thay khi có layout thật)
  out/*.png           # hình xuất ra
```

Chạy:
```bash
python -m sim.main                                  # mặc định: layouts/demo.json, res 2 cm, R 6 cm
python -m sim.main --robot-radius 5.0 --method astar
python -m sim.arena                                 # self-check hình học
```

### 4.1 Vì sao là **occupancy grid** mà không phải lưới ô maze?
Không có vách, nên không có khái niệm "ô có tường Đông/Tây". Đại lượng đúng là
**vùng đi được** (hành lang chữ U trừ vật cản), nên biểu diễn tự nhiên là lưới
chiếm chỗ `2 cm/ô` (90 × 60 ô). Floodfill cổ điển vẫn dùng — chỉ đổi **đồ thị**:
thay vì "ô kề qua cạnh hở", là "ô kề 8 hướng còn trống".

### 4.2 Inflation (bắt buộc)
Khối xốp 10 cm + thân xe: phình mỗi vật cản thêm **bán kính robot**. Mặc định
`robot_radius = 6 cm` (= nửa chiều dài 15 cm − dự phòng), cộng `extra_margin 1 cm`.
Nếu phình quá tay, hành lang 60 cm bị bịt kín → planner báo **"không nối được"**
(đã kiểm tra và raise lỗi rõ ràng thay vì trả đường rỗng).

### 4.3 Kết quả chạy mẫu (layout minh hoạ)
| Kịch bản | Waypoints | Dài | Thời gian mô phỏng | Kết quả |
|---|---:|---:|---:|---|
| Run 1 (8 tĩnh) | 32 | 216.8 cm | 5.2 s | tới đích |
| Run 2 offline (đã biết 2 ngẫu nhiên) | 36 | 226.8 cm | — | đường mới |
| Run 2 online (ToF phát hiện) | — | — | 6.1 s | tới đích, phát hiện 2/2 |

---

## 5. THUẬT TOÁN PATH PLANNING (chốt)

```
      LƯỢT 1 (thủ công + quét)                LƯỢT 2 (tự động, tính điểm)
   ┌───────────────────────────┐         ┌────────────────────────────────┐
   │ Lái tay bằng HC-05/UART   │         │ Nạp Golden Path + 8 vật tĩnh    │
   │ ToF quét → ghi toạ độ 8   │         │ Pure Pursuit bám quỹ đạo        │
   │ vật cản tĩnh về laptop    │  ────▶  │ ToF ±15° phát hiện khối ngẫu    │
   │ Simulator tính Golden Path│         │  → chèn vật cản vào lưới        │
   │ Xuất 10–20 waypoints      │         │  → floodfill LẠI từ vị trí hiện │
   └───────────────────────────┘         │  → nối lại đoạn quỹ đạo         │
                                          │ Line sensor canh vạch (ngắt an  │
                                          │  toàn khi chớm ra ngoài)        │
                                          └────────────────────────────────┘
```

### 5.1 Lượt 1 — quét map & Golden Path
1. Lái tay (bàn phím → UART/Bluetooth) chạy vòng chữ U, ToF ±15° phát hiện 8 khối tĩnh.
2. Ước lượng vị trí bằng encoder + IMU, ghi toạ độ khối vào bản đồ (đã có ở sim).
3. **Tính Golden Path**: `grid → floodfill → descend → string_pull → chaikin`.
4. **Nén waypoints**: lấy mẫu đều theo cung (vd. 10–20 điểm) + lưu cả độ cong để
   điều tốc (vào cua chậm, ra cua nhanh).
5. Nạp xuống STM32 (RAM) hoặc giữ trên laptop phát qua UART.
6. **Chạy nhanh** — thời gian dư ở Lượt 1 cộng vào Lượt 2.

### 5.2 Lượt 2 — bám quỹ đạo + né vật cản ngẫu nhiên
1. **Pure Pursuit** bám waypoints (đã mô phỏng trong `robot.py`):
   `w = 2 v sin(α) / L_d`, `L_d ≈ 12 cm`, `v_max` điều chỉnh theo góc cua.
2. **Phát hiện**: mỗi chu kỳ đọc ToF ±15°; nếu khoảng cách tới một vật **chưa có
   trong bản đồ** `< 60 cm` và góc trong fan → **chèn vật cản vào lưới** (inflation).
3. **Floodfill lại**: chỉ cần tính lại **từ ô hiện tại** (không phải toàn bản đồ) →
   chi phí nhỏ, chạy được cả trên STM32 hoặc trên laptop.
4. **Lách**: vì biết **vùng rơi** (góc phải & ô đích), có thể chuẩn bị sẵn 2 nhánh
   đường: một đi sát biên, một đi lệch vào trong. So sánh ToF trái/phải để chọn.
5. **Canh vạch**: line sensor là **ngắt an toàn mức thấp nhất** — nếu 1 bánh chớm
   ra ngoài, bẻ lái ngược lại và giảm tốc. Ưu tiên tuyệt đối: **không ra khỏi map**.

### 5.3 Monte-Carlo để chọn Golden Path bền vững
Mỗi vùng ngẫu nhiên có **6 vị trí ứng viên** → tổng **6 × 6 = 36 tổ hợp**. Chạy
simulator quét cả 36 tổ hợp, chọn Golden Path **ít bị chặn nhất** (và chuẩn bị
nhánh lách cho từng tổ hợp). Việc này đưa vào như bước mở rộng (§8).

### 5.4 ⭐ Chiến lược 2 vật cản ngẫu nhiên (câu hỏi trọng tâm)

#### Sự thật từ luật (Điều 1 + Điều 2 + Hộp A/B)
- 2 vật ngẫu nhiên **chỉ có ở Lượt 2**, và được **thả SAU khi đã khoá xe** (tức
  sau khi nạp code) → **không thể hard-code vị trí**.
- Bốc thăm: **1 khối ở Hộp A = "ô góc phải"**, **1 khối ở Hộp B = "ô đích"**;
  mỗi hộp có **6 vị trí** ứng viên (đánh số 1–6). Mỗi nhóm bốc riêng.
- Sau khi thả → **đứng yên** (không di chuyển).
- **Điểm mấu chốt: cả Hộp A và Hộp B đều nằm trên NHÁNH PHẢI.**

#### Hệ quả — phân vùng "chắc chắn" / "bất định"
```
  XUẤT PHÁT (dưới-trái)
    → lên NHÁNH TRÁI              ← 100% ĐÃ BIẾT (quét ở Lượt 1)
    → DẢI NGANG TRÊN (sang phải)  ← 100% ĐÃ BIẾT
    → Ô GÓC PHẢI (Hộp A)          ← ⚠️ BẤT ĐỊNH: 1 khối, 6 vị trí
    → xuống NHÁNH PHẢI
    → Ô ĐÍCH (Hộp B)              ← ⚠️ BẤT ĐỊNH: 1 khối, 6 vị trí
```
→ **~60% đầu lộ trình là tất định**; bất định **chỉ tập trung ở ~40% cuối**
(nhánh phải). Đây là cơ sở để chia chiến lược thành 3 lớp.

#### Phương án 3 lớp

**Lớp 1 — Chạy nhanh trên phần đã biết (nhánh trái + dải trên).**
- Bám Golden Path đã tính ở Lượt 1, **tốc độ cao**, không do dự.
- 8 vật tĩnh đã có trong bản đồ → Pure Pursuit cho xe đi qua đúng **"vạch vượt"**
  của từng khối để ăn `+10` (xem §7).

**Lớp 2 — "Vùng nghi ngờ" (nhánh phải): hạ tốc + bật cảm biến.**
- Vào ô góc phải (Hộp A): **giảm tốc**, quét ToF ±15° tìm khối.
- Thấy khối **chưa có trong bản đồ** ở khoảng cách an toàn (`< 60 cm`) → chèn vật
  cản vào lưới (kèm inflation) → **floodfill lại cục bộ từ ô hiện tại** → nối lại
  đoạn quỹ đạo.
- Chọn phía lách bằng **so sánh ToF trái/phải (±45°)**: bên nào còn khe rộng hơn
  thì lách bên đó.
- **Tra bảng thay vì tính lại:** vì mỗi vùng chỉ có 6 vị trí, **tiền tính offline**
  đường lách cho cả 6 → lúc chạy chỉ cần nhận diện vị trí rồi tra bảng → phản xạ
  nhanh, không tốn thời gian tính toán trên xe.

**Lớp 3 — Lưới an toàn (bắt buộc).**
- Line sensor canh vạch = **ưu tiên tuyệt đối**: chớm ra ngoài → phanh + bẻ ngược.
  Ra khỏi map = **0 điểm**, thảm hoạ.
- Nếu **không còn khe nào** (vật ngẫu nhiên bịt kín lối): **dừng an toàn bên trong
  map**, không cố vượt → giữ điểm đã kiếm, tránh mất trắng cả lượt.

#### Tối ưu thêm — "nhìn trước"
- Ở cuối dải trên (trước khi vào ô góc phải), ToF chế độ **long-range** có thể thấy
  khối Hộp A từ ~1 m → replan **trước khi chui vào vùng hẹp** (có thời gian và
  không gian để lách, thay vì phải xử lý gấp trong góc).
- Tương tự, khi đang ở Hộp A, hướng xuống nhánh phải có thể thấy trước khối Hộp B.

#### Trả lời trực tiếp: "chỉ dựa vào vật cản + băng dính có đủ không?"
**Không đủ** nếu chỉ có 2 thứ đó. Cần **3 nguồn bổ trợ nhau**:
1. **Odometry (encoder + IMU)** = định vị chính — biết đang ở đâu để biết đang ở
   vùng nào (§3.4).
2. **ToF** = phát hiện vật cản **và** đo khoảng cách biên để lách đúng phía.
3. **Line sensor** = chốt biên (không ra ngoài) + **reset vị trí** bằng landmark
   vạch xuất phát/đích.
→ Vì bất định **chỉ nằm ở 2 vùng biết trước**, tải nhận thức rất nhẹ: chỉ cần trả
lời "vùng này có khối không?" và "khối nằm ở vị trí nào trong 6?" — không phải
dò toàn bản đồ như maze cổ điển.

---

## 6. ĐỘNG HỌC & ĐIỀU KHIỂN

- Vi sai: `v = R(ω_R+ω_L)/2`, `ω = R(ω_R−ω_L)/L`, `R = 1.6 cm`, `L = 7.2 cm`.
- PWM TIM2 4 kênh @ 20 kHz (PA0–PA3); encoder TIM3/TIM4 quadrature ×4.
- Pure Pursuit với lookahead thích nghi: `L_d` nhỏ khi cua gấp, lớn khi thẳng.
- Giới hạn: `v ≤ 45 cm/s` cruise (tinh chỉnh sau khi đo thực), `ω ≤ 4 rad/s`,
  gia tốc ≤ 150 cm/s² (tránh trượt bánh → mất vị trí encoder).

---

## 7. CHIẾN LƯỢC ĐIỂM SỐ (Lượt 2)

Điểm tối đa lý thuyết ≈ `8×10 + 2×15 + 40 + (240−t)/6 + 10`.

| Hạng mục | Điểm | Hàm ý thiết kế |
|---|---:|---|
| Vượt 1 vật cản tĩnh | +10 | Đi qua **tất cả** 8 khối, đừng né xa vô ích |
| Vượt 1 vật cản ngẫu nhiên | +15 | Phải **đi qua** khối mới, không né hẳn ra ngoài |
| Về đích | +40 | Bắt buộc; cả thân qua vạch |
| Tốc độ `(240−t)/6` | tối đa ~+40 | t=0 → 40; t=48s → 32; ≥240s → 0 |
| Chạy sạch | +10 | 0 lỗi, 0 lần chỉnh xe |
| Ra vạch | −5/lần | **Tránh tuyệt đối** |
| Xô/lệch vật cản | −5 | Không chạm khối |
| Chỉnh xe | −10/lần | Xe phải tự chạy được |

> **Đọc vị luật:** ví dụ trong luật cho thấy nhóm chậm 30 s nhưng sạch (187) **thắng**
> nhóm nhanh mà 2 lỗi vạch + xô vật cản (157). Mỗi lỗi vạch (−5) tương đương **30 s**.
> ⇒ **Ưu tiên: về đích & né vật cản > không phạm lỗi > nhanh.**

### 7.1 "Vượt vật cản" — đủ **cả 3** điều kiện mới tính điểm (Điều 4)
1. **Cả xe đã qua "vạch vượt".** Vạch vượt = đường tưởng tượng **vuông góc với chiều
   đường đua, đi qua MÉP XA của vật cản**. Đầu xe qua mà **đuôi chưa qua thì chưa
   tính** → Golden Path phải cho xe **cắt ngang qua** khối, đi đủ xa để cả thân vượt.
2. **Vật cản vẫn đúng dấu.** Chạm nhẹ mà vật không lệch dấu → **vẫn tính**. Lệch dấu
   hoặc đổ → **mất điểm vật đó** `−5`.
3. **Xe đi bên trong map.** Đi tắt giữa chữ U, hoặc vòng ra ngoài map để né vật →
   **không tính**. (Nên đừng "né vòng ngoài" — phải vượt qua bên trong.)

> Hệ quả thiết kế: **đừng né xa vật cản vô ích** — phải đi qua nó (bên trong map).
> Khối ở **ô đích (Hộp B)**: vẫn phải "vượt" nó (cả xe qua mép xa) **trước khi cán
> vạch đích**.

### 7.2 Điều chỉnh thiết kế
- **Chạm/lấn một phần bánh qua vạch đen = OK**, không phạt. Chỉ `−5` khi **1 bánh ra
  HẲN ngoài** (không còn phần nào chạm vạch). ⇒ Biên cho phép "dung sai mềm": line
  sensor nên báo **sớm** (lúc mắt ngoài vừa thấy vạch), không phải lúc đã ra ngoài.
- Đừng chạy sát mép để tiết kiệm quãng đường — biên sai số lớn, dễ mất 5 điểm.
- **Chỉnh xe `−10`**: bất kỳ lần nào phải nhấc/đặt lại xe → mất luôn `+10` chạy sạch
  → tổng thiệt 20. Xe phải tự chạy được, không được chết giữa đường.

---

## 8. VIỆC CẦN LÀM & QUYẾT ĐỊNH MỞ

**Quyết định cần chốt (chặn phần cứng):**
1. **Soi mặt sau kit tìm thạch anh 32 kHz (Y2/BX1)** hoặc test cờ `LSERDY` → nhưng
   **dù kết quả nào PC14/PC15 vẫn dùng được** (chỉ cần tắt LSE trong firmware).
   Xem [`LINE_SENSOR_INTEGRATION.md`](LINE_SENSOR_INTEGRATION.md) §5–6.
   Phương án J9 và PCF8574 **không sửa PCB**; chỉ phương án "thu hồi chân LED/DIP" mới cần mở KiCad.
2. **Số mắt dùng thật** (khuyến nghị 2–3, không cần 5) & khoảng cách ngang khi gá.
3. **Cơ cấu gá module** dưới mũi xe (keo/3D-print), chiều cao 3–8 mm.

**Việc kỹ thuật:**
- [ ] Cập nhật `sim/layouts/` bằng **layout thật** khi thầy chốt toạ độ 8 khối tĩnh.
- [ ] Tích hợp cảm biến dò vạch: kiểm tra LSE → chốt phương án chân → gá → hiệu chỉnh
      (theo [`LINE_SENSOR_INTEGRATION.md`](LINE_SENSOR_INTEGRATION.md)).
- [ ] Thêm **Monte-Carlo** quét tổ hợp 2 khối ngẫu nhiên → chọn Golden Path bền vững.
- [ ] Thêm **mô hình nhiễu**: sai số encoder/IMU, trễ ToF, dead-reckoning drift.
- [ ] Thêm **mô phỏng line sensor** vào vòng lặp run2 (đã có hàm, chưa nối vào controller).
- [ ] Xuất **waypoint nén** (định dạng gửi xuống STM32) + script nạp qua UART.
- [ ] Viết **firmware**: đọc 4 ToF (I2C1, XSHUT 0x30–0x33), MPU6050, encoder,
      Pure Pursuit, floodfill cục bộ, ngắt line sensor.

**Rủi ro chính:**
- Dead-reckoning trôi vị trí → cần reset bằng landmark (vạch + biên).
- Vật cản ngẫu nhiên rơi đúng chỗ hẹp → không còn khe qua → cần **nhánh dự phòng**
  và tiêu chí "không còn đường thì dừng an toàn trong map" (không cố vượt → mất hết điểm).
- ToF đọc mép khối ở cự ly gần có thể nhiễu → lọc + xác nhận nhiều mẫu trước khi replan.

---

## 9. THAM CHIẾU

- Luật: [`docs/Luat thi Nhung chinh thuc.pdf`](Luat thi Nhung chinh thuc.pdf)
- Hỏi đáp: [`docs/Q&A.md`](Q&A.md)
- Mô tả map: [`docs/map.md`](map.md), [`docs/map image1.jpg`](map%20image1.jpg), [`docs/map image2.jpg`](map%20image2.jpg)
- Chiến lược cũ (đọc kèm cảnh báo §1): [`docs/SIMULATOR_AND_PATH_PLANNING_STRATEGY.md`](SIMULATOR_AND_PATH_PLANNING_STRATEGY.md)
- Chân MCU: [`docs/GPIO_MAP.md`](GPIO_MAP.md)
- Dàn ToF: [`docs/TOF_SENSOR_ARRAY_SPECIFICATION.md`](TOF_SENSOR_ARRAY_SPECIFICATION.md)
