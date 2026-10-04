# 🐭 Mircomouse — Carrier Board cho Micromouse (STM32F401RCT6)

Bo mạch mẹ (carrier board) 2 lớp cho robot Micromouse dùng kit **STM32F401RCT6**,
thiết kế bằng **KiCad 10**. Toàn bộ linh kiện công suất lớn (MCU, driver động cơ,
cảm biến ToF, IMU) dùng dạng **module cắm rời qua socket/header 2.54 mm** — hàn bo
xong là cắm module vào chạy, không cần hàn QFP.

> **Trạng thái: SẴN SÀNG GIA CÔNG.** Kiểm tra bằng KiCad 10.0 (`kicad-cli pcb drc`):
> **0 lỗi (error)** · **0 kết nối hở (unconnected)** · 29 cảnh báo — tất cả đều là
> lỗi *hình thức in lụa* (chữ đè lên mối hàn, chữ nhỏ hơn chuẩn), không ảnh hưởng
> chức năng hay khả năng gia công. Báo cáo đầy đủ: [`gerber/drc_final.rpt`](gerber/drc_final.rpt).

---

## 1. HÌNH ẢNH BO MẠCH

### Mặt trên (Top)
![Mặt trên bo mạch Mircomouse](docs/img_pcb_top.png)

### Mặt dưới (Bottom)
![Mặt dưới bo mạch Mircomouse](docs/img_pcb_bottom.png)

---

## 2. THÔNG SỐ KỸ THUẬT

| Hạng mục | Giá trị |
|---|---|
| Kích thước bo | **90.0 × 81.5 mm** (đường bao Edge.Cuts) |
| Số lớp đồng | **2 lớp** (F.Cu / B.Cu) |
| Độ dày | 1.6 mm |
| Đường kính lỗ nhỏ nhất | 0.30 mm (via) |
| Via | 0.6 / 0.3 mm |
| Clearance tối thiểu | 0.25 mm |
| Bề rộng track tối thiểu | 0.20 mm |
| Lỗ gá | 4 × Ø5.0 mm |

> File `gerber/Mircomouse-job.gbrjob` ghi kích thước bao gerber **90.15 × 81.65 mm**
> (bao gồm cả bề rộng nét vẽ đường bao), 2 lớp.

---

## 3. KIẾN TRÚC PHẦN CỨNG

### 3.1 Khối xử lý
| Ref | Linh kiện | Ghi chú |
|---|---|---|
| U1 | **Kit STM32F401RCT6** (lkcg.vn) | Cắm qua socket 2×20 @ 2.54 mm, hai hàng cách 15.24 mm |
| U2 | **Module MPU6050** | Header 1×8; `MPU_INT` → PC13 |

> 🔌 **HƯỚNG CẮM KIT — BẮT BUỘC ĐỌC:** đầu **USB-C của kit phải quay về mép TRÊN**
> của board (phía silkscreen ghi `39:5V` / `40:B12`). Cắm ngược chiều sẽ đưa chân
> **5V của kit vào lỗ +3V3** → 5 V lên rail 3.3 V → **cháy AMS1117 và MCU**.
> Trước khi cấp nguồn lần đầu, đo `VBAT ↔ 3V3` trên header kit để chắc chắn.

### 3.2 Nguồn
| Ref | Linh kiện | Ghi chú |
|---|---|---|
| J11 | Connector LiPo 2 chân | **+BATT = 6.0–8.4 V** (LiPo 2S) |
| D1 | Diode SS34 (SMA) | **Chống cắm ngược cực nguồn** |
| J12 | Module buck **5 V / 3 A** Type-C | 17.5 × 12 mm; tạo rail **+5V0** |
| SW1 | Công tắc trượt SPDT | Bật/tắt nguồn |
| — | AMS1117 trên kit | Tạo rail **+3V3** từ +5V0 |

Rail: `+BATT` (6.0–8.4 V) → `+5V0` (5.0 V) → `+3V3` (3.3 V).
Đo áp pin qua phân áp **R1 100 kΩ / R2 33 kΩ** → `VBAT_SENSE` (PA4, ADC1_IN4),
hệ số chia 4.03.

### 3.3 Động cơ
| Ref | Linh kiện | Ghi chú |
|---|---|---|
| J2 | Module **DRV8833** (socket 2×6) | Cầu H kép, VM 2.7–10.8 V, 1.2–1.5 A/kênh |
| J7, J8 | Động cơ **N20 + encoder** (1×6) | Trái / Phải |

4 kênh PWM nằm **cùng TIM2** → đồng bộ, 20 kHz. Bảo vệ phần cứng:
**R3 2.2 kΩ** nối tiếp chân `EEP` (nSLEEP), **R4 10 kΩ** pull-up `nFAULT` lên 3V3.

### 3.4 Cảm biến khoảng cách
| Ref | Linh kiện | Vị trí |
|---|---|---|
| J3 | VL53L0X / GY-530 | Trước — trái |
| J4 | VL53L0X / GY-530 | Trước — giữa |
| J5 | VL53L0X / GY-530 | Chéo — phải |
| J6 | VL53L0X / GY-530 | Phải |

4 cảm biến dùng chung **I2C1** (PB8/PB9, 400 kHz), đổi địa chỉ bằng 4 chân
**XSHUT** (PB12–PB15) thả lần lượt lúc khởi động → địa chỉ 0x30…0x33.
Pull-up ngoài **R5/R6 4.7 kΩ** song song pull-up onboard module ≈ 2.35 kΩ.
Decoupling 100 nF tại chân VCC **mỗi** module (C4, C8–C10).

### 3.5 Giao tiếp & giao diện người dùng
| Ref | Linh kiện | Ghi chú |
|---|---|---|
| J10 | Header **HC-05 Bluetooth** (1×6) | UART1 |
| J9 | Header 1×4 + 4 jumper | 3V3 / PC14 / PC15 / GND |
| SW2 | **DIP switch 3 vị trí** | Mặt dưới, góc trái-dưới |
| SW3, SW4 | Nút nhấn SMD | `BTN_MODE` (PB5), `BTN_START` (PA15) |
| LED1 | Xanh lá | Đèn báo nguồn 3V3 (R7 470 Ω) |
| LED2–LED6 | Trắng | Trạng thái, điều khiển bằng GPIO |

---

## 4. BẢNG CHÂN (PINOUT)

Bảng đầy đủ 40 chân socket, phân bổ ngoại vi, và cảnh báo về chân LSE/JTAG nằm ở
**[`docs/GPIO_MAP.md`](docs/GPIO_MAP.md)**.

Đã đối chiếu lại toàn bộ **40/40 pad** của socket U1 trên PCB so với bảng chân:
khớp hoàn toàn (sau khi sửa lỗi soi gương cột chân CHẴN ngày 2026-10-04).

Tóm tắt ngoại vi:

| Chức năng | Chân MCU | Peripheral |
|---|---|---|
| PWM 4 kênh động cơ | PA0–PA3 | TIM2 CH1–CH4 @ 20 kHz |
| Encoder trái | PA6 / PA7 | TIM3 CH1/CH2 (AF2) |
| Encoder phải | PB6 / PB7 | TIM4 CH1/CH2 (AF2) |
| I2C cho 4× ToF | PB8 / PB9 | **I2C1** (AF4) @ 400 kHz |
| XSHUT 4× ToF | PB12–PB15 | GPIO out |
| Đo áp pin | PA4 | ADC1_IN4 |
| UART (HC-05) | PA9 / PA10 | USART1 (AF7) |
| Cho phép / báo lỗi driver | PA5 / PB2 | qua R3 2.2 kΩ / R4 10 kΩ |
| Nút nhấn | PB5 / PA15 | GPIO in, pull-up 10 kΩ |
| DIP switch | PA8 / PB3 / PB4 | GPIO in, pull-up 10 kΩ |
| IMU | PC13 (`MPU_INT`) | GPIO in |

> ⚠️ **PB3 (JTDO) và PB4 (NJTRST):** dùng được làm GPIO nhưng firmware **bắt buộc**
> gọi `__HAL_AFIO_REMAP_SWJ_NOJTAG()` ở đầu `main()` để tắt JTAG (giữ SWD).
> Kit nạp qua header SWD riêng nên an toàn.
>
> ⚠️ **PC14 / PC15** đi ra header J9 — nếu kit hàn thạch anh LSE 32.768 kHz thì hai
> chân này **không dùng được** làm GPIO. Kiểm tra trước khi dùng.

**Ngân sách chân: 32 GPIO breakout · 31 đã dùng · hết chân dự trữ.**

---

## 5. BÓC TÁCH LINH KIỆN (đếm trực tiếp trên PCB)

| Loại | SL | Chi tiết |
|---|---|---|
| Điện trở | **21** | R1–R21, package 0603 |
| Tụ điện | **18** | 100 nF (0603) · 10 µF 0805 · 100 µF/16 V tantalum |
| LED | **6** | LED1 xanh lá (0805) + LED2–LED6 trắng (0805) |
| Diode | **1** | D1 SS34 (SMA) — chống ngược cực |
| Công tắc | **4** | SW1 SPDT trượt · SW2 DIP ×3 · SW3/SW4 nút nhấn SMD |
| Connector / socket | **11** | J2–J12 |
| Module cắm rời | **2** | U1 (kit STM32) · U2 (MPU6050) |
| **Tổng footprint đã đặt** | **63** | + logo UET + 4 lỗ gá Ø5.0 mm |

Giá trị và công thức chọn từng linh kiện (kèm kiểm chứng dòng/áp) nằm ở
**[`docs/BOM.md`](docs/BOM.md)**.

> 📌 `docs/BOM.md` được viết ở giai đoạn lên kế hoạch; một vài con số đếm passive
> trong đó đã cũ so với board cuối (ví dụ BOM ghi 4 LED, board thực tế có 6).
> **Bảng đếm ở trên là số đúng theo PCB hiện tại.**

---

## 6. CẤU TRÚC THƯ MỤC

```
.
├── README.md                        ← file này
├── gerber/                          ← bộ file gia công, nộp thẳng cho JLCPCB
│   ├── Mircomouse-F_Cu.gtl          ·  B_Cu.gbl      (đồng 2 lớp)
│   ├── Mircomouse-F_Mask.gts        ·  B_Mask.gbs    (mặt nạ hàn)
│   ├── Mircomouse-F_Paste.gtp       ·  B_Paste.gbp   (kem hàn / stencil)
│   ├── Mircomouse-F_Silkscreen.gto  ·  B_Silkscreen.gbo
│   ├── Mircomouse-Edge_Cuts.gm1     (đường bao bo mạch)
│   ├── Mircomouse-PTH.drl           ·  NPTH.drl      (lỗ khoan, Excellon mm)
│   ├── Mircomouse-job.gbrjob        (mô tả job Gerber)
│   ├── Mircomouse_JLCPCB_gerber.zip (12 file, gói sẵn để upload)
│   └── drc_final.rpt                (báo cáo DRC lúc xuất gerber)
├── hardware/
│   ├── Mircomouse.kicad_pro         ← mở file này bằng KiCad 10
│   ├── Mircomouse.kicad_sch         (schematic gốc, có 5 sheet con)
│   ├── 01_Power.kicad_sch
│   ├── 02_MCU_Socket.kicad_sch
│   ├── 03_Motor_Drive.kicad_sch
│   ├── 04_Sensors_ToF.kicad_sch
│   ├── 05_User_Interface.kicad_sch
│   ├── Mircomouse.kicad_pcb         (layout PCB)
│   ├── Mircomouse.pretty/           (thư viện footprint + symbol tự tạo)
│   ├── fp-lib-table · sym-lib-table (đăng ký thư viện, dùng ${KIPRJMOD})
│   └── 3dmodels/                    (xem ghi chú bên dưới)
└── docs/
    ├── Mircomouse_Schematic.pdf     ← SƠ ĐỒ NGUYÊN LÝ (bản in, 6 trang)
    ├── GPIO_MAP.md                  ← BẢNG CHÂN đầy đủ 40 chân
    ├── BOM.md                       (BOM + công thức chọn linh kiện)
    ├── POWER.md                     (thiết kế khối nguồn)
    ├── PCB_ROUTING_PLAN.md          (kế hoạch routing & net class)
    ├── PLAN.md · SCHEMATIC_PLAN.md · HANDOVER_SCHEMATIC.md
    ├── TOF_SENSOR_ARRAY_SPECIFICATION.md
    ├── COMPONENT_PLACEMENT_AND_COG_REVISION_PLAN.md
    ├── SIMULATOR_AND_PATH_PLANNING_STRATEGY.md
    ├── RECON_FINDINGS.md · Q&A.md · map.md
    └── img_pcb_top.png · img_pcb_bottom.png
```

### Ghi chú về thư viện
`hardware/Mircomouse.pretty/` chứa **toàn bộ 17 footprint** mà board tham chiếu
(cộng thêm `uet.kicad_mod` — logo UET) và file symbol `Mircomouse.kicad_sym`.
Hai file `fp-lib-table` / `sym-lib-table` trỏ tới thư mục này bằng `${KIPRJMOD}`
nên **repo clone về mở lên là chạy ngay**, không cần cấu hình đường dẫn.

`hardware/3dmodels/` hiện chứa 3 file STEP của động cơ và bánh xe, **không file nào
được footprint tham chiếu** (footprint module buck trỏ tới
`3dmodels/Buck_Module_17.5x12mm.wrl` — file này không có trong repo). Vì vậy thư mục
này chỉ có tác dụng tham khảo kích thước cơ khí, không ảnh hưởng việc mở board.

---

## 7. XUẤT LẠI FILE GIA CÔNG

Board **phải đã fill zone** trước khi xuất Gerber, nếu không lớp F.Cu/B.Cu sẽ thiếu
mảng đồng. Dùng `kicad-cli` của KiCad 10:

```bash
KICAD="/c/Program Files/KiCad/10.0/bin/kicad-cli.exe"

# 1) Gerber — 9 lớp + file job
"$KICAD" pcb export gerbers \
  --layers F.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts \
  --subtract-soldermask --output gerber/ hardware/Mircomouse.kicad_pcb

# 2) Lỗ khoan — Excellon, gốc toạ độ tuyệt đối, tách PTH/NPTH
"$KICAD" pcb export drill --format excellon --drill-origin absolute \
  --excellon-separate-th --output gerber/ hardware/Mircomouse.kicad_pcb
```

Sau đó gói 12 file sau vào zip để upload JLCPCB:
`*.gtl *.gbl *.gts *.gbs *.gtp *.gbp *.gto *.gbo *.gm1 *.drl *.gbrjob`
(không cần upload file `*-drl_map.pdf`).

**Bẫy đã gặp:**
- `kicad-cli pcb drc` trả **exit code 5** khi có violation (kể cả cảnh báo) — đây
  **không phải** lỗi chạy, mà là báo có vi phạm.
- Trong báo cáo DRC, pad tên `unconnected-(U1-NRST-Pad9)` là **tên net tự sinh**
  cho chân cố ý không nối (đã có no-connect) — **không phải** pad hở.
  Dòng `Found 0 unconnected pads` mới là chuẩn để đánh giá.
- `run_erc` qua MCP bị timeout 30 s trên schematic lớn → dùng
  `kicad-cli sch erc` chạy trực tiếp.

---

## 8. GHI CHÚ THIẾT KẾ

- **Chống cắm ngược nguồn:** D1 SS34 nối tiếp đường +BATT (phương án "Option-B"
  đã chốt trong `docs/POWER.md`).
- **Driver động cơ bảo vệ 2 lớp:** R3 2.2 kΩ trên `nSLEEP` giới hạn dòng khi MCU
  kéo LOW nhưng bị pull-up 47 kΩ trên rail pin; R4 10 kΩ pull-up `nFAULT` vì module
  open-drain không có pull-up nội.
- **ToF đổi địa chỉ bằng XSHUT:** cả 4 module xuất xưởng cùng địa chỉ 0x29, phải kéo
  XSHUT LOW rồi thả lần lượt để gán 0x30…0x33. R13–R16 10 kΩ giữ XSHUT HIGH khi MCU
  chưa cấu hình để module không tự chạy.
- **Silkscreen:** mỗi pad socket U1 đều in `số_pad:tên_chức_năng` (ví dụ `39:5V`,
  `21:A5`) để cắm dây và kiểm tra không cần mở schematic.
- **29 cảnh báo DRC còn lại** đều thuộc 2 nhóm hình thức: `silk_over_copper`
  (chữ in lụa bị mặt nạ hàn cắt) và `text_height`/`text_thickness` (chữ nhỏ hơn
  chuẩn 0.8 mm). Không nhóm nào ảnh hưởng chức năng hay khả năng gia công.

---

## 9. TÀI LIỆU THAM KHẢO

- **Giáo trình IEEE at UCLA** — <https://projects.ieeebruins.com/micromouse/>
- **Peter Harrison / micromouseonline** — <https://micromouseonline.com/>
- **UKMARSBOT (phần cứng mở)** — <https://ukmars.org/>
- **STM32F401RC datasheet** — STMicroelectronics
- **DRV8833 datasheet** — Texas Instruments
- **VL53L0X datasheet** — STMicroelectronics
