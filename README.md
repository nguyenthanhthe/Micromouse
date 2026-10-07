# 🐭 Mircomouse — Carrier Board cho Micromouse (STM32F401RCT6)

Bo mạch mẹ (carrier board) 2 lớp cho robot Micromouse dùng kit **STM32F401RCT6**,
thiết kế bằng **KiCad 10**. Toàn bộ linh kiện công suất lớn (MCU, driver động cơ,
cảm biến ToF, IMU) dùng dạng **module cắm rời qua socket/header 2.54 mm** — hàn bo
xong là cắm module vào chạy, không cần hàn QFP.

> **Trạng thái: HOÀN TẤT ROUTING & REVIEW TRƯỚC GIA CÔNG (Cập nhật 07/10/2026)**
> - **KiCad DRC:** **0 lỗi (error)** · **0 kết nối hở (unconnected)** · 29 cảnh báo in lụa (không ảnh hưởng gia công).
> - **Công tắc nguồn SW1:** Đã nâng cấp sang **SD1200 / SS12D00 hàn xuyên lỗ (THT) 3 chân** chắc chắn.
> - ⚠️ **2 LỖI CHẶN PHẢI XỬ LÝ TRƯỚC KHI GIA CÔNG / CHẠY THẬT:**
>   1. **Thiếu cảm biến dò vạch:** Luật thi chính thức bắt buộc vạch biên & vạch đích là băng dính đen, bánh xe ra ngoài vạch = huỷ kết quả. Cần 2 loại cảm biến (khoảng cách + ánh sáng). Khắc phục không sửa bo: Dùng module **ADS1115 (I2C 0x48)** + thanh 4 mắt TCRT5000 tap từ header I2C (J6). Nếu làm lại bo: Bỏ DIP switch & thu hồi chân LED (PB0, PB1 làm ADC; PA8, PB3, PB4 làm GPIO số).
>   2. **Chân PB2 (BOOT1) & R4 kéo cao:** PB2 là chân **BOOT1** trên STM32F401. Trở pull-up R4 10k lên 3V3 trên `DRV_FAULT` sẽ làm PB2=1 khi ấn giữ BOOT0, khiến chip khởi động vào SRAM thay vì System Bootloader (DFU). **BẮT BUỘC: KHÔNG HÀN R4 (DNP)** và bỏ qua tín hiệu `DRV_FAULT`.
> - ⚠️ **Lưu ý kích thước track & sụt áp:** Dây +BATT thực tế 0.8 mm (~2 A), dây ra motor 0.25 mm (cần tránh kẹt động cơ lâu). Diode D1 SS34 sụt 0.4–0.5 V nên cần đặt ngưỡng cảnh báo pin yếu quanh **6.6 V** (thay vì 6.0 V).
> Báo cáo DRC đầy đủ: [`gerber/drc_final.rpt`](gerber/drc_final.rpt).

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
| D1 | Diode SS34 (SMA) | **Chống cắm ngược cực nguồn** (sụt áp ~0.4–0.5 V) |
| J12 | Module buck **5 V / 3 A** Type-C | 17.5 × 12 mm; tạo rail **+5V0** |
| SW1 | Công tắc trượt SPDT **SD1200 / SS12D00 (THT)** | Bật/tắt nguồn (3 chân xuyên lỗ pitch 2.54 mm) |
| — | AMS1117 trên kit | Tạo rail **+3V3** từ +5V0 |

Rail: `+BATT` (6.0–8.4 V) → qua D1 → `+5V0` (5.0 V) → `+3V3` (3.3 V).
Đo áp pin qua phân áp **R1 100 kΩ / R2 33 kΩ** → `VBAT_SENSE` (PA4, ADC1_IN4), hệ số chia 4.03.
> ⚠️ **Lưu ý sụt áp D1 SS34:** Diode Schottky sụt khoảng 0.4–0.5 V, do đó khi pin 2S chạm mức cạn 6.0 V thì ngõ vào buck chỉ còn ~5.5 V. **Cài đặt ngưỡng báo pin yếu trong firmware quanh 6.6 V** (3.3 V/cell) để đảm bảo buck không rơi vào vùng sụt áp (dropout) và tránh chai pin.

### 3.3 Động cơ
| Ref | Linh kiện | Ghi chú |
|---|---|---|
| J2 | Module **DRV8833** (socket 2×6) | Cầu H kép, VM 2.7–10.8 V, 1.2–1.5 A/kênh |
| J7, J8 | Động cơ **N20 + encoder** (1×6) | Trái / Phải |

4 kênh PWM nằm **cùng TIM2** → đồng bộ, 20 kHz. Bảo vệ phần cứng:
- **R3 2.2 kΩ** nối tiếp chân `EEP` (nSLEEP).
- **R4 10 kΩ**: ⚠️ **KHÔNG HÀN R4 (DNP - Do Not Populate)**. Chân PB2 trên STM32F401 chính là **BOOT1**. Nếu hàn R4 kéo lên 3V3, khi ấn giữ nút BOOT0 để vào chế độ nạp USB DFU, chip sẽ thấy BOOT0=1 và BOOT1=1 → **khởi động vào Embedded SRAM thay vì System Bootloader (DFU)**. Hãy bỏ trống R4 và không đọc tín hiệu `DRV_FAULT` (bỏ qua hoặc dùng polling phần mềm).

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
| J10 | Header **HC-05 Bluetooth** (1×6) | UART1 (dùng cho điều khiển thủ công không dây Lượt 1) |
| J9 | Header 1×4 + 4 jumper | 3V3 / PC14 / PC15 / GND |
| SW2 | **DIP switch 3 vị trí** | Mặt dưới, góc trái-dưới |
| SW3, SW4 | Nút nhấn SMD | `BTN_MODE` (PB5), `BTN_START` (PA15) |
| LED1 | Xanh lá | Đèn báo nguồn 3V3 (R7 470 Ω) |
| LED2–LED6 | Trắng | Trạng thái, điều khiển bằng GPIO |

### 3.6 Cảm biến dò vạch (Bắt buộc theo luật thi chính thức)
Theo giải đáp Q&A chính thức của Giảng viên, sa bàn giới hạn bằng **băng dính màu đen** và **bắt buộc dùng 2 loại cảm biến** (khoảng cách ToF/Sonar và ánh sáng/dò vạch). Bánh xe ra khỏi vạch biên là bị hủy kết quả. Vạch đích cũng là băng dính đen. Bo mạch hiện tại có 31/32 GPIO đã kín chân.
- **Phương án 1 (Khuyên dùng — Không cần làm lại bo):**
  - Mua module ADC ngoài **ADS1115 (16-bit, địa chỉ I2C 0x48)**, cắm chung vào bus I2C1 có sẵn (lấy 4 chân `3V3`, `GND`, `SCL`, `SDA` từ header ToF J6).
  - Lắp thanh **4 mắt TCRT5000 analog** ở mũi xe dưới gầm, nối 4 ngõ ra analog về AIN0–AIN3 của ADS1115.
  - Tốc độ lấy mẫu ADS1115 đạt 860 SPS (mẫu/giây), hoàn toàn đáp ứng phản xạ phanh/bẻ lái của xe ở tốc độ ~0.3 m/s. Không tốn bất kỳ chân GPIO nào của MCU.
- **Phương án 2 (Nếu thiết kế làm lại bo mạch):**
  - Bỏ DIP switch SW2 (giải phóng PA8, PB3, PB4 làm ngõ vào cảm biến vạch số).
  - Thay đổi mạch 3 LED trắng (giải phóng PB0, PB1 làm ngõ vào tương tự ADC12_IN8 và ADC12_IN9).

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
| I2C cho 4× ToF (+ ADS1115) | PB8 / PB9 | **I2C1** (AF4) @ 400 kHz |
| XSHUT 4× ToF | PB12–PB15 | GPIO out |
| Đo áp pin | PA4 | ADC1_IN4 |
| UART (HC-05 điều khiển) | PA9 / PA10 | USART1 (AF7) |
| Cho phép driver / nFAULT | PA5 / PB2 | PA5 qua R3 2.2 kΩ; **PB2 để trống R4 (DNP)** |
| Nút nhấn | PB5 / PA15 | GPIO in, pull-up 10 kΩ |
| DIP switch | PA8 / PB3 / PB4 | GPIO in, pull-up 10 kΩ |
| IMU | PC13 (`MPU_INT`) | GPIO in |

> ⚠️ **ĐÍNH CHÍNH VỀ FIRMWARE PB3 / PB4 / PA15 (Sửa lỗi tài liệu cũ):**  
> Tài liệu cũ hướng dẫn gọi macro `__HAL_AFIO_REMAP_SWJ_NOJTAG()`. **Macro này chỉ có trên STM32F1 (do có khối ngoại vi AFIO).**  
> Trên **STM32F401 không có AFIO**. Để sử dụng PB3 (JTDO), PB4 (NJTRST) và PA15 (JTDI) làm GPIO, bạn **chỉ cần gọi `HAL_GPIO_Init()` thông thường** cấu hình chân là GPIO Input/Output; phần cứng STM32F4 sẽ tự động chuyển cổng sang GPIO độc lập mà vẫn giữ nguyên cổng nạp SWD (PA13/PA14).
>
> ⚠️ **PC14 / PC15** đi ra header J9 — nếu kit hàn thạch anh LSE 32.768 kHz thì cần tắt LSE trong thanh ghi `RCC_BDCR` trước khi khởi tạo GPIO (xem hướng dẫn tại `docs/LINE_SENSOR_INTEGRATION.md`).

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

## 8. GHI CHÚ THIẾT KẾ & ĐỐI CHIẾU THỰC TẾ

- **Chống cắm ngược nguồn & sụt áp Diode:** D1 SS34 (Schottky) mắc nối tiếp đường +BATT. Do diode sụt áp ~0.4–0.5 V, khi pin 2S xuống 6.0 V ngõ vào buck chỉ còn ~5.5 V. Đặt ngưỡng cảnh báo pin yếu ở **6.6 V** trong firmware để bảo vệ cell pin và tránh buck sụt áp.
- **Bảo vệ Driver động cơ & Lỗi chân PB2 (BOOT1):**
  - R3 2.2 kΩ trên `nSLEEP` bảo vệ chân GPIO PA5 khỏi pull-up 47 kΩ trên rail pin của module DRV8833.
  - ⚠️ **R4 10 kΩ pull-up `nFAULT` về +3V3:** Chân PB2 trên STM32F401 là chân cấu hình boot **BOOT1**. Khi người dùng ấn giữ BOOT0 để nạp qua USB DFU, nếu PB2 bị R4 kéo lên HIGH thì MCU sẽ chuyển sang boot từ **Embedded SRAM** thay vì System Bootloader (DFU). **BẮT BUỘC: KHÔNG HÀN R4 (DNP)** và bỏ qua tín hiệu `DRV_FAULT`.
- **Độ rộng đường mạch (Track Widths) trên file PCB thật:**
  - Đường nguồn pin `+BATT`: thực tế đi nét **0.8 mm** (chịu được dòng liên tục ~2.0 A, đủ cho điều kiện chạy thông thường nhưng nhỏ hơn con số 1.2–1.5 mm trong lý thuyết của `POWER.md`).
  - Đường ngõ ra động cơ `MOT_L_N/P` và `MOT_R_N/P`: thực tế đi nét **0.25 mm**. Với nét 0.25 mm trên lớp ngoài 1 oz, dòng định mức chịu được khoảng 0.8–1.0 A. Cần tránh để kẹt bánh (stall >1.2 A) kéo dài. Nếu có đợt respin PCB tiếp theo, **khuyến nghị nới rộng các nét motor lên tối thiểu 0.5–0.8 mm**.
- **ToF đổi địa chỉ bằng XSHUT:** cả 4 module xuất xưởng cùng địa chỉ 0x29, phải kéo
  XSHUT LOW rồi thả lần lượt để gán 0x30…0x33. R13–R16 10 kΩ giữ XSHUT HIGH khi MCU
  chưa cấu hình để module không tự chạy.
- **Silkscreen:** mỗi pad socket U1 đều in `số_pad:tên_chức_năng` (ví dụ `39:5V`,
  `21:A5`) để cắm dây và kiểm tra không cần mở schematic.
- **29 cảnh báo DRC còn lại** đều thuộc 2 nhóm hình thức: `silk_over_copper`
  (chữ in lụa bị mặt nạ hàn cắt) và `text_height`/`text_thickness` (chữ nhỏ hơn
  chuẩn 0.8 mm). Không nhóm nào ảnh hưởng chức năng hay khả năng gia công.
- **Chiến lược thi đấu (Theo Q&A và Luật thi chính thức):**
  - **Lượt 1 (Thủ công không dây):** Điều khiển từ máy tính / tay cầm qua Bluetooth HC-05 (giao thức UART1), kiểm tra tính năng truyền thông không dây và quan sát vị trí 8 vật cản tĩnh.
  - **Lượt 2 (Tự động tính điểm):** Xe xuất phát tự động. Ban tổ chức thả ngẫu nhiên 2 vật cản động vào sân (chỉ nằm ở nhánh phải; sau khi thả sẽ đứng yên). Xe dùng ToF phản xạ né vật cản kết hợp thanh dò vạch giữ xe trong ranh giới băng dính đen và dừng lại khi vượt qua vạch đích. Bánh xe ra khỏi vạch = huỷ kết quả.

---

## 9. TÀI LIỆU THAM KHẢO

- **Giáo trình IEEE at UCLA** — <https://projects.ieeebruins.com/micromouse/>
- **Peter Harrison / micromouseonline** — <https://micromouseonline.com/>
- **UKMARSBOT (phần cứng mở)** — <https://ukmars.org/>
- **STM32F401RC datasheet** — STMicroelectronics
- **DRV8833 datasheet** — Texas Instruments
- **VL53L0X datasheet** — STMicroelectronics
