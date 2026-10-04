# KẾT QUẢ ĐO LẠI NGUYÊN MẪU & CHECKLIST GATE V1

> Sinh ra ở Phase 1 khi dựng thư viện footprint. Mọi số đo dưới đây **đo lại từ
> `recon/pcb_full.png`**, không sao chép từ PLAN.
> Phương pháp: hiệu chuẩn px/mm từ bounding box lớp `Edge.Cuts`, cross-check 2 trục.

---

## 1. HIỆU CHUẨN SCALE (cross-check độc lập)

| Nguồn | Kết quả |
|---|---|
| PLAN §1.1 (3 cách) | 7.165 px/mm |
| Đo lại, trục X (90.0 mm) | **7.1889 px/mm** |
| Đo lại, trục Y (81.5 mm) | **7.1656 px/mm** |

Lệch tối đa 0.33 % → **hai phép đo độc lập khớp nhau**. Board 90.0 × 81.5 mm được xác nhận.

Bounding box outline đo được: 647 × 584 px tại (206, 132)–(852, 715).

---

## 2. KÍCH THƯỚC CÒN CHỜ — ĐÃ ĐO ĐƯỢC

### 2.1 J12 — pad buck SMD (PLAN §2 mục 1)

| Thông số | PLAN (mặc định) | **Đo lại** | Lệch |
|---|---|---|---|
| Pitch tâm pad ngang | 16.6 mm | **16.48 mm** | −0.12 mm |
| Pitch tâm pad dọc | 7.8 mm | **8.44 mm** | **+0.64 mm** ⚠️ |
| Kích thước pad | chưa có | **3.76 × 1.67 mm** | — |

→ Footprint dùng **16.5 × 8.4 mm**, pad **3.8 × 1.8 mm**.
Cột pad tại X = 48.76 và 65.24 mm; hàng pad tại Y = 11.79 và 3.35 mm.

### 2.2 J11 — connector pin LiPo (PLAN §2 mục 3)

| Thông số | Đo lại |
|---|---|
| Số pad | **2 pad SMD** (không phải xuyên lỗ) |
| Kích thước pad | **2.5 × 2.3 mm** |
| Pitch dọc tâm pad | **4.4 mm** |
| Ký hiệu cực tính | có dấu **`+`** trên silkscreen, cạnh pad trên |
| Khe pad (PLAN) | 3.3 mm — **không khớp JST-PH 2.0 / XH 2.5** |

→ Footprint: 2 pad SMD 2.5 × 2.3 mm @ 4.4 mm, body 6 × 8 mm, pin1 = `+`.

### 2.3 Tụ tantalum — không phân giải được

Không tìm thấy pad tantalum 7.9 mm nào tách biệt được ở scale này: vùng
`(32.8, 30.4)` mm là **2 tụ 0805**, không phải tantalum.
→ Footprint dùng **EIA 7343-31 (Case D)** làm mặc định hợp lý; **chốt ở V1**.

---

## 3. ⚠️ PHÁT HIỆN QUAN TRỌNG — SILKSCREEN J1 LÀ **F103C**, KHÔNG PHẢI F401

Ảnh `recon/pcb_full.png` (crop phóng 4×) đọc được rõ silkscreen của J1:

```
Hàng A (trái)         Hàng B (phải)
  VBAT                  3V3
  PC13                  GND
  PC14                  5V
  PC15                  PB0
  PA0                   PB1
  PA1                   PB2
  PA2                   PB3
  PA3                   PB4
  PA4                   PB5
  PA5                   ...
  (giữa ký hiệu: "...F103C...")
```

**Ba kết luận:**

1. Nguyên mẫu vẽ cho **STM32F103C** (đúng như PLAN §1.3 đã cảnh báo) — silkscreen
   ghi `F103C`, không phải F401RCT6.
2. **Hàng B vị trí 1–3 = `3V3` / `GND` / `5V`** trên board thật, còn PLAN §1.3 xếp
   `PB12` / `PB13` / `PB14` vào 3 vị trí đó. → **PLAN SAI Ở ĐIỂM NÀY.**
3. Thứ tự hàng B (`PB0, PB1, PB2, PB3, PB4, PB5` ngay sau chân nguồn) **cũng không
   khớp Blue Pill chuẩn** (Blue Pill: `PB9, PB8, PB7, PB6, PB5, PB4`). Silkscreen này
   do người thiết kế gốc tự vẽ.

**Hệ quả:** cột "Pos" trong `docs/GPIO_MAP.md` §2 phải coi là **chưa kiểm chứng**.
Vị trí vật lý thật của `PB12–PB15` (XSHUT) và các chân khác **chỉ xác định được bằng
cách cắm kit thật** — đây chính là nội dung GATE V1.

Symbol `Mircomouse:STM32F401RCT6_Kit` hiện dùng mapping của PLAN/GPIO_MAP (hàng A = chân
lẻ, hàng B = chân chẵn theo bảng §2). **Sẽ sửa sau V1** nếu kit thật khác.

---

## 4. PINOUT J2 (DRV8833) — đọc từ silkscreen, đã dùng cho symbol

```
Trái (pin 1,3,5,7,9,11)      Phải (pin 2,4,6,8,10,12)
  EEP    (= nSLEEP)            IN4
  OUT1                         IN3
  OUT2                         GND
  OUT3                         VCC   (= VM)
  OUT4                         IN2
  FLT    (= nFAULT)            IN1
```

Hàng cách **15.2 mm** (đo: khớp PLAN). Ghi chú nối dây:

- `EEP` = nSLEEP, pull-up 47 kΩ nội bộ **lên VM** → cần **R3 2.2 kΩ nối tiếp** (PLAN §1.4).
- `FLT` = nFAULT, open-drain **không có pull-up nội** → cần **R4 10 kΩ lên 3V3**.

---

## 5. CHECKLIST GATE V1 — USER CẦM MODULE THẬT ĐỐI CHIẾU

### 5.1 Cơ khí (cắm thử)

| # | Kiểm tra | Footprint đã dựng | Kỳ vọng |
|---|---|---|---|
| 1 | Kit F401RCT6 cắm vừa socket 2×20 | `Socket_2x20_P2.54mm_Mircomouse` | 2 hàng cách **15.24 mm**, 20 chân/hàng |
| 2 | **Pinout thật của kit** ⚠️ | — | Đọc silkscreen kit, đối chiếu `docs/GPIO_MAP.md` §2. **Sửa bảng nếu lệch** |
| 3 | PC14/PC15 có bị chiếm bởi thạch anh LSE 32.768 kHz? | — | Nếu có → J9 chỉ còn 2 chân dùng được |
| 4 | Buck 17.5 × 12 × 4.5 mm vừa outline + 4 pad? | `Buck_Module_17.5x12mm_Mircomouse` | pad **16.5 × 8.4 mm** (đo lại; PLAN ghi 16.6 × 7.8) |
| 5 | Cực tính pad buck: `+` ở **hàng dưới**, `−` ở **hàng trên**? | pin1=IN+ (dưới-trái), pin3=OUT+ (dưới-phải) | xác nhận theo module thật |
| 6 | DRV8833 cắm vừa socket 2×6? | `Socket_2x06_P2.54mm_Mircomouse` | hàng cách 15.2 mm |
| 7 | ToF 1×6 cắm vừa? Thứ tự `VCC GND SCL SDA`? | `PinHeader_1x06_P2.54mm_Mircomouse` | user đã chốt thứ tự |
| 8 | N20 1×6 cắm vừa? Thứ tự `M+ 3V3 A B GND M−`? | `PinHeader_1x06_P2.54mm_Mircomouse` | user đã chốt thứ tự |
| 9 | **J11**: connector thật có khớp 2 pad SMD 2.5 × 2.3 mm @ 4.4 mm? | `Connector_J11_LiPo_2pad_Mircomouse` | nếu là JST-PH/XH thì **phải sửa** |
| 10 | Tụ tantalum: case thật là gì? | `CP_Tantalum_7343-31_Mircomouse` (Case D) | đo lại body thật (kỳ vọng ~7.3 × 4.3 mm) |
| 11 | DIP-3 vừa 7.62 mm? | `SW_DIP_x03_Mircomouse` | mặt dưới board |
| 12 | Nút nhấn SMD: kích thước thật? | `SW_Push_SMD_Mircomouse` | pad ±4.45 × ±2 mm |
| 13 | Công tắc trượt SPDT vừa? | `SW_SPDT_Slide_Mircomouse` | 3 pad @ 2.54 mm + 2 lỗ định vị Ø1.0 |

### 5.2 Số lượng LED (PLAN §5 — rủi ro đã biết)

Ảnh KiCad nguyên mẫu cho thấy **3** footprint LED; ảnh vật lý cho thấy **4** gói.
PLAN chốt **4 LED**. → V1: đếm lại trên board thật.

### 5.3 Ngân sách chân

32 GPIO breakout, 30 đã dùng. → V1 xác nhận pinout thật; nếu thiếu chân thì
ưu tiên lại theo PLAN §5.

---

## 6. TRẠNG THÁI THƯ VIỆN ĐÃ DỰNG (Phase 1)

`hardware/Mircomouse.pretty` — **16 footprint**, tổng **101 pad**, tất cả parse OK,
tất cả có courtyard:

| Footprint | Pad | Nguồn hình học |
|---|---|---|
| `Socket_2x20_P2.54mm_Mircomouse` | 40 | KiCad chuẩn + hàng cách 15.24 mm (user đo) |
| `Socket_2x06_P2.54mm_Mircomouse` | 12 | KiCad chuẩn + 15.2 mm (PLAN) |
| `PinHeader_1x06_P2.54mm_Mircomouse` | 6 | KiCad chuẩn |
| `PinHeader_2x03_P2.54mm_Mircomouse` | 6 | KiCad chuẩn |
| `PinHeader_1x04_P2.54mm_Mircomouse` | 4 | KiCad chuẩn |
| `SW_DIP_x03_Mircomouse` | 6 | KiCad chuẩn (7.62 mm) |
| `SW_SPDT_Slide_Mircomouse` | 5 | KiCad chuẩn (3 pad + 2 NPTH) |
| `SW_Push_SMD_Mircomouse` | 4 | KiCad chuẩn (KSC6xxG) |
| `Buck_Module_17.5x12mm_Mircomouse` | 4 | **đo lại từ recon** |
| `Connector_J11_LiPo_2pad_Mircomouse` | 2 | **đo lại từ recon** |
| `R_0805_2012Metric_Mircomouse` | 2 | KiCad chuẩn |
| `R_0603_1608Metric_Mircomouse` | 2 | KiCad chuẩn |
| `C_0805_2012Metric_Mircomouse` | 2 | KiCad chuẩn |
| `C_0603_1608Metric_Mircomouse` | 2 | KiCad chuẩn |
| `LED_0805_2012Metric_Mircomouse` | 2 | KiCad chuẩn + dấu cathode |
| `CP_Tantalum_7343-31_Mircomouse` | 2 | KiCad chuẩn (Case D) — **chốt ở V1** |

`hardware/Mircomouse.kicad_sym` — **9 symbol** module (có tên chân thật):

| Symbol | Pin | Ghi chú |
|---|---|---|
| `STM32F401RCT6_Kit` | 40 | pinout theo `docs/GPIO_MAP.md` — **sửa sau V1** |
| `DRV8833_Module` | 12 | tên chân **đọc từ silkscreen nguyên mẫu** |
| `VL53L0X_ToF_Module` | 6 | thứ tự user chốt |
| `N20_Motor_Encoder` | 6 | thứ tự user chốt |
| `Buck_Module_17.5x12mm` | 4 | IN+/IN−/OUT+/OUT− |
| `LiPo_Conn_2P` | 2 | pin1 = `+` |
| `DIP_Switch_x03` | 6 | 1–3 = DIP, 4–6 = GND |
| `SW_SPDT_Slide` | 3 | pin2 = COM |
| `SW_Push_SMD` | 2 | — |

Cả hai bảng thư viện đã đăng ký ở scope **project** (`${KIPRJMOD}`):
`hardware/fp-lib-table` (nickname `Mircomouse`) và `hardware/sym-lib-table` (nickname `Mircomouse`).

---

## 7. DESIGN RULES ĐÃ ÁP (JLCPCB 2 lớp, 1 oz)

| Rule | Giá trị |
|---|---|
| `min_clearance` | 0.15 mm |
| `min_track_width` | 0.15 mm |
| `min_through_hole_diameter` | 0.3 mm |
| `min_via_diameter` | 0.6 mm |
| `min_hole_to_hole` | 0.25 mm |

Board: 2 lớp (F.Cu / B.Cu), thickness **1.6 mm**.

---

## 8. KẾT QUẢ NGHIỆM THU ĐỘC LẬP & QUYẾT ĐỊNH DỪNG LÀM PCB V2 (30/09/2026)

### 8.1. Đánh giá chất lượng thực tế của Coding Agent trước
1. **Trạng thái định tuyến (Routing):**
   * Báo cáo trong commit `11c3823` ghi "DRC 0 violations" nhưng thực tế: `Tracks count = 0`, `Zones count = 0`, `Unconnected items = 148`. Toàn bộ mạch chưa hề được đi dây.
2. **Lỗi nghiêm trọng về Pinout MCU:**
   * Đối chiếu nguyên mẫu: Mạch gốc dùng **STM32F103C8T6 Blue Pill** (chân nguồn 3.3V, GND, 5V ở đầu hàng B).
   * Agent trước cố ép sang STM32F401 nhưng bị đảo lộn đối xứng, gán chân nguồn 3.3V/5V vào chân I/O (PB12, PB13, PB14 của ToF). Nếu cắm vào sẽ chập nguồn làm cháy MCU và cảm biến ngay lập tức.
3. **Thiếu sót linh kiện bảo vệ:**
   * Bỏ quên Diode Schottky chống ngược cực nguồn pin LiPo (SS34) trên đường cấp nguồn sau công tắc SW1.
   * Bỏ quên 2 đèn LED pha góc vát 45° ở mũi xe.
   * Kéo Anode của 3 LED trạng thái lên +5V vào chân PB0, PB1 (chân Analog không chịu được 5V - non 5V tolerant).
4. **Sai lệch cơ khí:**
   * Module Buck 5V 3A bị đặt sai vị trí (dời từ dưới chân USB MCU xuống sát cạnh Debug và ToF phải, gây cấn cơ khí).
   * 2 cảm biến ToF trung tâm bị đặt song song (0°) thay vì đặt chéo góc chữ V (15°-20°).

### 8.2. Quyết định của Người dùng & Hướng đi mới
* **Dừng chế tạo PCB v2:** Tránh lãng phí 5–7 ngày gia công và chi phí ship khi ngày thi cận kề.
* **Tận dụng 100% Robot phần cứng hiện có (`media_1790783586226.jpg`):** Robot đã ráp hoàn chỉnh và hoạt động tốt.
* **Bổ sung mod nhanh:** Gắn thêm thanh dò line TCRT5000 ở mũi xe để phát hiện vạch băng dính trên nền gạch, cắm module Bluetooth HC-05 vào cổng J10 UART.
* **Chuyển trọng tâm sang Map Simulator & Path Planning:** Xem chi tiết tại [`docs/SIMULATOR_AND_PATH_PLANNING_STRATEGY.md`](SIMULATOR_AND_PATH_PLANNING_STRATEGY.md).

---

## 9. PHYSICAL TOF BREAKOUT PINOUT & OUTWARD ORIENTATION AUDIT (01/10/2026)

### 9.1. Ground Truth from Breakout Module Photo (`media_1790792412348.png`)
Macro inspection of the physical sensor breakout board reveals:
1. **Module Identity:** Purple `VL53L0/1XV2` breakout board with an integrated 2.8V LDO, I2C level shifters, and dual M2 mounting ears.
2. **Component Face:** The black optical sensor package sits on the front face above the header pins.
3. **Outward Orientation Rule:** In order to measure distances to maze walls, the black optical aperture must point outward into the environment.
4. **Physical Pinout Sequence (Left to Right viewing the chip face):**
   - **Pin 1:** `VIN` (+3.3V Power Supply)
   - **Pin 2:** `GND` (Ground Reference)
   - **Pin 3:** `SCL` (I2C Clock line)
   - **Pin 4:** `SDA` (I2C Data line)
   - **Pin 5:** `GPIO1` (Interrupt output — Unconnected / NC in polled mode)
   - **Pin 6:** `XSHUT` (Hardware active-low shutdown — Connected to MCU GPIO for address sequencing)

### 9.2. Altium CAD Verification (`media_1790791709825.png`)
Pixel-level tracing of the original Altium PCB design confirms:
- **J4 (Front-Left Outer):** Pad 6 connects to trace `XSHUT_2` (routed to STM32 PB13). Pad 5 has no copper connection (NC).
- **J3 (Front-Left Center):** Pad 6 connects to `XSHUT_1` (routed to STM32 PB12).
- **J5 (Front-Right Center):** Pad 6 connects to `XSHUT_3` (routed to STM32 PB14).
- **J6 (Front-Right Outer):** Pad 6 connects to `XSHUT_4` (routed to STM32 PB15).

### 9.3. Schematic, Symbol & Silkscreen Rectification
1. **Symbol `VL53L0X_ToF_Module`:** Updated in `hardware/Mircomouse.kicad_sym` so Pin 1 is `VIN`, Pin 5 is `GPIO1` (passive), and Pin 6 is `XSHUT` (input).
2. **Schematic `04_Sensors_ToF.kicad_sch`:** Pin 5 terminated with explicit `no_connect`. Pin 6 wired to `{xshut}` label and $10\text{k}\Omega$ pull-up resistor.
3. **Silkscreen Legend:** Updated in `hardware/tools/silkscreen.py` to `[VIN | GND | SCL | SDA | GP1 | XSH]`.
4. **Validation:** KiCad ERC passed with 0 errors/warnings. KiCad DRC passed with 0 violations. Net-silk parity verified 100%.

