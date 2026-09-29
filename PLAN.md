# KẾ HOẠCH: Reverse-engineer & thiết kế lại PCB Micromouse (KiCad 10)

> Dự án: `D:\Project\Mircomouse`
> Phiên bản tài liệu: 1.0 — 2026-09-29
> Trạng thái: **đã duyệt khung — sẵn sàng Phase 1**

---

## 0. QUY TẮC BẤT BIẾN (constraints)

| # | Quy tắc | Nguồn |
|---|---|---|
| C1 | **KHÔNG** dùng lại project `D:\Project\uet micromouse` | yêu cầu user |
| C2 | **Mọi** thay đổi file KiCad (`*.kicad_sch` / `.kicad_pcb` / `.kicad_pro` / `.kicad_sym` / `.kicad_mod`) đi qua **Konnect MCP** — không sửa text trực tiếp | skill konnect |
| C3 | **Mọi** thay đổi lưu vào **git**, commit theo từng bước / gate | yêu cầu user |
| C4 | Mọi giá trị linh kiện phải kèm **công thức + datasheet**, không "đoán" | yêu cầu user |
| C5 | Quy trình **Requirement → Designing → Verification**; mỗi phase có **gate** chờ user duyệt | yêu cầu user |
| C6 | Đúng layout nguyên mẫu trong ảnh; không tự ý "cải tiến" hình học | yêu cầu user |

---

## 1. DỮ LIỆU ĐÃ CHỐT

### 1.1 Board (đo từ ảnh, scale 7.165 px/mm, cross-check 3 cách)

```
Board: 90.0 × 81.5 mm, origin = góc dưới-trái
  + notch trên  : X 17.5→41.8, sâu 8.9 mm
  + notch dưới  : X 17.5→41.8, sâu 8.7 mm
  + 2 chamfer 45°: góc phải-trên & phải-dưới  (tối ưu động học khi rẽ — user xác nhận)
Lỗ gá động cơ : 4 × Ø5.0 mm, lưới 2×2, 17.8 mm ngang × 54.5 mm dọc
Đồng          : 2 lớp, 2 vùng GND pour (cả 2 mặt)
  - trace nguồn / motor 1.2–1.5 mm
  - trace tín hiệu       0.25 mm
```

### 1.2 Danh mục module & footprint

| Ref | Module thật | Footprint | Kích thước / ghi chú |
|---|---|---|---|
| **J1** | Kit STM32F401RCT6 Type-C (lkcg.vn) | `Socket_2x20_P2.54mm` | 2 hàng × 20, pitch 2.54, **hàng cách 15.24 mm**; onboard AMS1117 (4.6–15 V → 3.3 V / 1 A); cấp nguồn qua chân 5V **hoặc** 3V3; USB ↔ PA11/PA12 |
| **J2** | DRV8833 dual H-bridge | `Socket_2x06_P2.54mm` | 15.2 mm; VM 2.7–10.8 V, 1.2–1.5 A/kênh; nSLEEP kéo lên 47 kΩ nội bộ **lên VM**; nFAULT open-drain **KHÔNG** có pull-up |
| **J3–J6** | VL53L0X / GY-530 ToF | `PinHeader_1x06_P2.54mm` ×4 | thứ tự **1=VCC 2=GND 3=SCL 4=SDA** (user chốt); 5=XSHUT, 6=GPIO/NC; **bắt buộc cấp 3.3 V** (pull-up I2C onboard tham chiếu VIN) |
| **J7 / J8** | N20 gearmotor + encoder | `PinHeader_1x06_P2.54mm` ×2 | **1=M+ · 2=3V3 enc · 3=A · 4=B · 5=GND enc · 6=M−** (ảnh user); encoder chạy 3.3 V |
| **J9** | 1×4 header + 4 jumper xanh | `PinHeader_1x04_P2.54mm` | 3V3 / PC14 / PC15 / GND |
| **J10** | 2×3 header | `PinHeader_2x03_P2.54mm` | 3V3 / GND / TX / RX / SCL / SDA (debug) |
| **J11** | Connector pin LiPo | TBD — chờ user (mục 2.3) | khe pad đo được 3.3 mm |
| **J12** | Buck module 17.5 × 12 × 4.5 mm | 4 pad SMD **hàn trực tiếp** (user chốt, module không cắm chân) | pad cách 16.6 × 7.8 mm (đo từ PCB nguyên mẫu) |
| **SW1** | Công tắc trượt SPDT | `SW_SPDT` | góc phải-dưới |
| **SW2** | DIP switch 3 vị trí | `SW_DIP_x03` | **mặt dưới**, góc trái-dưới, silkscreen "ON DIP / 1 2 3" |
| **LED1–4** | 1 xanh + 3 trắng | 0805 | user chốt **4 LED** theo PCB |
| **Passives** | 19× 0805, 2× 0603, 2× tantalum 7.9 mm | — | xem §1.4 |

**Trên carrier KHÔNG có**: diode, inductor, thạch anh, IC hàn — đúng như nguyên mẫu (mọi thứ nằm trên module cắm rời).

### 1.3 Sơ đồ chân GPIO — STM32F401RCT6 (Black Pill V3.1, 2×20)

⚠️ Cột vị trí header là **tạm thời** (theo layout Black Pill V3.1 chuẩn); pinout thật của kit
lkcg.vn phải đối chiếu ở **GATE V1**. Cột chân MCU là chốt cứng theo datasheet. Bảng đầy đủ
theo nhóm chức năng: [`docs/GPIO_MAP.md`](docs/GPIO_MAP.md).

| Pos | Hàng A (trái) | Net | Hàng B (phải) | Net |
|---|---|---|---|---|
| 1 | VBAT | +3V3 | PB12 | XSHUT_1 |
| 2 | PC13 | NC (LED kit) | PB13 | XSHUT_2 |
| 3 | PC14 | J9-3 ⚠️ | PB14 | XSHUT_3 |
| 4 | PC15 | J9-4 ⚠️ | PB15 | XSHUT_4 |
| 5 | NRST | NRST → J10 | PA8 | DIP1 |
| 6 | PA0 | MOTOR_A_IN1 | PA9 | UART_TX |
| 7 | PA1 | MOTOR_A_IN2 | PA10 | UART_RX |
| 8 | PA2 | MOTOR_B_IN1 | PA11 | NC (USB D−) |
| 9 | PA3 | MOTOR_B_IN2 | PA12 | NC (USB D+) |
| 10 | PA4 | VBAT_SENSE | PA15 | BTN_START |
| 11 | PA5 | DRV_SLEEP (R3 2.2 kΩ) | PB3 | DIP2 |
| 12 | PA6 | ENC_A_A | PB4 | DIP3 |
| 13 | PA7 | ENC_A_B | PB5 | BTN_MODE |
| 14 | PB0 | LED2 | PB6 | ENC_B_A |
| 15 | PB1 | LED3 | PB7 | ENC_B_B |
| 16 | PB2 | DRV_FAULT (R4 10 kΩ↑3V3) | PB8 | TOF_SCL |
| 17 | PB10 | LED4 | PB9 | TOF_SDA |
| 18 | +3V3 | +3V3 | +5V | +5V0 |
| 19 | GND | GND | GND | GND |
| 20 | +5V | +5V0 | +3V3 | +3V3 |

> **Đã sửa so với bản nháp:** bản nháp để PB10 = TOF_SCL và PB9 = BTN_START → **mất I2C phần cứng**.
> Nay I2C1 nằm trên **PB8/PB9** (AF4), PB10 chuyển sang LED4, BTN_START sang PA15.
> Ngân sách chân: 32 GPIO breakout, **30 đã dùng** → rất sát, nên GATE V1 là bắt buộc.

**Trả lời câu hỏi PB2 / PB3:**

- **PB2** = chân **hàng B vị trí 16**. Trên F103 PB2 là BOOT1; trên F401 nó là GPIO thường → dùng làm `DRV_FAULT`.
- **PB3** = chân **hàng A vị trí 11** = **JTDO/TRACESWO**; PB4 = **NJTRST**. Vẫn dùng được làm GPIO nhưng **firmware bắt buộc gọi `__HAL_AFIO_REMAP_SWJ_NOJTAG()`** (giữ SWD, tắt JTAG). An toàn vì kit nạp qua header SWD riêng của nó.
- **Khác biệt Blue Pill ↔ Black Pill**: hàng B vị trí 16–17 là `PB11 / PB3` (F103) **vs** `PB2 / PB8` (F401). → Sẽ **dùng pinout F401RCT6 và vẽ lại silkscreen** của socket (user đã cho phép).

**Dự phòng**: PC13 (LED onboard kit), và 1 trong PC14/PC15 nếu kit đã hàn thạch anh LSE.
**Tránh**: PA13 / PA14 (chỉ ra ở header SWD rời của kit), PA11 / PA12 (giữ USB DFU), PC0–PC12 (kit không breakout).

### 1.4 Giá trị linh kiện (kèm công thức)

| Ref | Giá trị | Công thức / lý do |
|---|---|---|
| R1 / R2 | 100 kΩ / 33 kΩ | Phân áp pin: 8.4 × 33/133 = **2.084 V** < 3.3 V; 3.25 mV/count; dòng 63 µA |
| R3 | **2.2 kΩ** nối tiếp PA5 → nSLEEP | Bảo vệ chân MCU khỏi pull-up 47 kΩ **lên rail pin (tới 8.4 V)**: MCU LOW → 0.376 V (V_IL 0.8 ✓); HIGH → 3.53 V (V_IH 2.0 ✓); high-Z → 2.0 mA (< ±5 mA ✓) |
| R4 | 10 kΩ → 3V3 | Pull-up nFAULT (module open-drain, không có pull-up nội) |
| R5 / R6 | 4.7 kΩ → 3V3 | I2C 400 kHz @ 3.3 V; song song pull-up onboard → 2.35 kΩ > R_min 967 Ω ✓ |
| R7 | 470 Ω | LED xanh: (3.3 − 2.1) / 2.6 mA |
| R8–R16 | 10 kΩ | Pull-up nút nhấn / DIP / encoder |
| R17–R19 | 390 Ω | LED trắng: (5 − 3.0) / 5 mA — **phải lấy từ +5V** (Vf 3.0 V quá sát rail 3.3 V) |
| C | 100 nF ×14, 100 µF ×3, 10 µF ×2, 100 nF ×1 (lọc ADC) | Decoupling: MCU ×4, ToF ×4, encoder ×4, nút ×2 |

### 1.5 Kiến trúc nguồn

```
[LiPo 2S 6.0–8.4 V] ── J11 ── SW1 ── +BATT
   ├──► +BATT ──► VM của DRV8833 ──► OUT1..4 ──► 2× N20   (lấy trực tiếp từ pin để giữ mô-men)
   │        └─ C 100µF + C 100nF
   └──► [J12 buck 3A, bản 5V]  IN+ ← +BATT ,  OUT+ → +5V0
              └──► chân 5V của kit ──► AMS1117 onboard ──► +3V3
        ┌───────────┬──────────────┬──────────────┴─────────┐
     4× VL53L0X   VCC encoder     pull-up I2C          phân áp pin
     (VIN=3V3)    (VCC=3V3)       4.7k→3V3             100k/33k → PA4
```

**Chọn bản buck 5 V** (không phải 3.3 V): cấp 3.3 V thẳng vào chân 3V3 sẽ backfeed AMS1117, và sẽ **mất rail 5 V** — mà 3 LED trắng (Vf 3.0 V) cần rail này. Bản 5 V cho cả hai rail, đúng cách dùng của kit. Không có mạch sạc onboard (giống nguyên mẫu). DRV8833 max 10.8 V nên 8.4 V an toàn.

---

## 2. CÒN LẠI CHỜ USER

| # | Nội dung | Trạng thái |
|---|---|---|
| 1 | Khoảng cách tâm pad buck | **CHỜ** — mặc định đo từ PCB: 16.6 × 7.8 mm |
| 2 | Pad buck SMD hay xuyên lỗ | ✅ **CHỐT: SMD, hàn trực tiếp, module không cắm chân** |
| 3 | Loại connector pin | **CHỜ** — khe pad 3.3 mm không khớp JST-PH 2.0 / XH 2.5 |
| 4 | Thứ tự chân ToF | ✅ **CHỐT: VCC GND SCL SDA (trái → phải)** |
| 5 | Thứ tự dây N20 | ✅ **CHỐT: 1=M+ 2=3V3 3=A 4=B 5=GND 6=M−** |

Mục **1** và **3** không chặn Phase 1 → sẽ dựng footprint theo số đo nguyên mẫu và **xác nhận ở Gate V1** (đối chiếu module thật). Nếu lệch, sửa footprint trước khi route — chi phí gần bằng 0.

**6 mục đã có mặc định hợp lý**: J9 (1×4 + jumper) → 3V3 / PC14 / PC15 / GND; J10 (2×3) → 3V3 / GND / TX / RX / SCL / SDA; 2 pad góc chamfer → NC; 5 pad trái-dưới (2+3) → NC; LED1 xanh → cứng vào 3V3; không bảo vệ ngược cực (giống nguyên mẫu).

---

## 3. PIPELINE THỰC THI

### PHASE 0 — Khung dự án & git  *(tự động, không gate)*

- **0.1** `git init` tại `D:\Project\Mircomouse`; tạo `.gitignore`
  (bỏ `*-backups/`, `*.kicad_prl`, `fp-info-cache`, `_autosave-*`, `*.lck`;
  **giữ** `*.kicad_sch` / `.kicad_pcb` / `.kicad_pro` / `.kicad_sym` / `.kicad_mod`; giữ `recon/`)
- **0.2** Ghi `PLAN.md` (tài liệu này) + `docs/GPIO_MAP.md` + `docs/BOM.md` + `docs/POWER.md`
- **0.3** Commit `chore: init repo + plan/GPIO/BOM/power docs`

### PHASE 1 — Project KiCad + thư viện footprint  *(GATE V1)*

- **1.1** Tạo project `Mircomouse` tại `D:\Project\Mircomouse\hardware` qua `create_project`;
  2 lớp, 1.6 mm FR-4, 1 oz; design rules JLCPCB (clearance 0.15 / trace 0.15 / via drill 0.3)
- **1.2** Dựng thư viện footprint riêng `Mircomouse.pretty` (toolset `library`) cho:
  socket 2×20 (silkscreen F401RCT6), socket 2×6, header 1×6, header 2×3, header 1×4,
  DIP-3, công tắc trượt, nút nhấn, **pad buck SMD 16.6 × 7.8 mm**, connector pin J11,
  LED / passives 0603 & 0805
- **1.3** Kiểm tra `fp-lib-table` / `sym-lib-table` đã đăng ký thư viện
- **1.4** Commit `feat(hw): kicad project + custom footprint library`
- 🚦 **GATE V1 — USER ĐỐI CHIẾU MODULE THẬT**: kit F401RCT6 cắm vừa socket? ·
  buck 17.5 × 12 × 4.5 vừa outline + pad? · ToF 1×6 vừa? · N20 1×6 vừa? · J11 vừa?
  → **dừng chờ duyệt trước khi vẽ schematic**

### PHASE 2 — Schematic  *(GATE V2, V3)*

- **2.1** 5 sheet: `MCU` · `Power` · `Drive` · `Sensors` · `Misc` (dùng `sch_hierarchy`)
- **2.2** Đặt linh kiện (`sch_components` + `sch_batch`), điền value đúng §1.4
- **2.3** Đi dây + net label + power symbol (`sch_wiring`), bus I2C nếu cần (`sch_bus`)
- **2.4** Chạy **ERC** (`run_erc`) → sửa tới khi 0 lỗi
- **2.5** Export SVG / PDF (`sch_export`) để user xem trực quan; mở live viewer
- **2.6** Commit `feat(sch): 5-sheet schematic, ERC clean`
- 🚦 **GATE V2 — user duyệt schematic**
- 🚦 **GATE V3 — user duyệt BOM + bảng giá trị**

### PHASE 3 — PCB layout  *(GATE V4, V5)* — **cần bật KiCad GUI + IPC**

- **3.1** Board outline 90.0 × 81.5 + 2 notch + 2 chamfer (`pcb_board`)
- **3.2** 4 lỗ Ø5.0 mm
- **3.3** Đặt footprint đúng toạ độ đo được từ ảnh (§1.1 + bảng toạ độ J1–J12, SW1, SW2, LED)
- **3.4** Net class: `Power` (1.5 mm), `Motor` (1.5 mm), `Signal` (0.25 mm)
- **3.5** Route tay các net nguồn / motor trước, sau đó signal; via theo JLCPCB
- **3.6** 2 vùng GND pour (F.Cu + B.Cu), thermal relief
- **3.7** Silkscreen: refdes + nhãn chân + cảnh báo cực tính
- **3.8** **DRC** (`run_drc`) tới khi 0 lỗi; `run_design_review`
- **3.9** Commit `feat(pcb): layout + routing + pours, DRC clean`
- 🚦 **GATE V4 — user duyệt layout (ảnh render 2 mặt)**
- 🚦 **GATE V5 — user duyệt DRC + DFM**

### PHASE 4 — Xuất sản xuất  *(GATE V6)*

- **4.1** Gerber + drill + BOM + pick-and-place (`export_gerber`, BOM, CPL)
- **4.2** Kiểm tra gói JLCPCB (`validate for fab house`) + ước lượng giá
- **4.3** 3D render (STEP / GLB) để user xem
- **4.4** Commit `chore(fab): gerbers, BOM, CPL, 3D`
- 🚦 **GATE V6 — user duyệt gói sản xuất**

---

## 4. BẢNG GATE

| Gate | Nội dung | Ai duyệt |
|---|---|---|
| **V1** | Footprint khớp module thật (kit, buck, ToF, N20, J11) | **user** (cắm thử) |
| **V2** | Schematic đúng ý + ERC sạch | user |
| **V3** | BOM + mọi giá trị R/C có công thức | user |
| **V4** | Layout khớp nguyên mẫu + DRC sạch | user |
| **V5** | DFM JLCPCB (clearance, annular ring, via) | user |
| **V6** | Gói Gerber / BOM / CPL sẵn sàng đặt hàng | user |

---

## 5. RỦI RO & GIẢM THIỂU

| Rủi ro | Giảm thiểu |
|---|---|
| Pinout kit F401RCT6 khác Black Pill chuẩn | Silkscreen ghi rõ từng chân; **Gate V1** đối chiếu; firmware note `SWJ_NOJTAG` |
| nSLEEP 47 kΩ kéo lên rail pin → hỏng chân MCU | R3 2.2 kΩ nối tiếp (đã tính, §1.4) |
| nFAULT không có pull-up → chân float | R4 10 kΩ lên 3V3 |
| ToF chạy 5 V → mức I2C vượt 3.3 V | Cấp VIN = 3V3 (pull-up onboard theo VIN) |
| Xung đột LED 3 (KiCad) vs 4 (ảnh) | Theo **4 LED** như user chốt; footprint 0805 pitch 2.54 |
| Sụt áp motor khi rẽ gấp | Rail motor lấy trực tiếp từ pin + C 100 µF |
| 2 mục chưa có số đo (pad buck, J11) | Dùng số đo nguyên mẫu, chốt lại ở Gate V1 |
| **Ngân sách chân sát** (30 dùng / 32 có) | Ưu tiên theo thứ tự; PC13 + 1 chân dự trữ; GATE V1 xác nhận pinout thật |
| **PC14/PC15 có thể là chân LSE** (kit hàn thạch anh 32.768 kHz) | Kiểm tra ở V1; nếu bị chiếm thì J9 chỉ còn 2 chân hữu dụng |
| Kit có thể là Micro-USB dù tiêu đề ghi Type-C | Chỉ ảnh hưởng cơ khí ngoài board, không ảnh hưởng socket |

---

## 6. TRẠNG THÁI & VIỆC LÀM NGAY

**Trạng thái môi trường:**

| Hạng mục | Trạng thái |
|---|---|
| Konnect MCP | ✅ kết nối — v0.11.1, KiCad 10.0.0, 221 tool / 20 toolset |
| KiCad GUI + IPC | ⏸ chưa chạy (chỉ cần cho Phase 3) |
| git | ✅ sẵn sàng (`/mingw64/bin/git`) |
| Thư mục dự án | chỉ có `recon/` + tài liệu — **chưa có file KiCad nào** |

**Việc làm ngay:** Bước **0.1 → 0.2 → 0.3 → 1.1 → 1.2 → 1.3 → 1.4**, rồi **dừng ở GATE V1**
chờ user cắm thử module. Không route, không vẽ schematic trước khi qua V1.
