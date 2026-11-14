// Vector technical diagrams for the UET Micromouse report (CeTZ 0.5.2, offline-safe).
// Exported symbols:
//   - fig_clock_tree()
//   - fig_hw_block_diagram()
//   - fig_interrupt_timeline()
//   - fig_fsm_states()
// Sized for A4 printable text width (16.0 cm -> canvases <= 15.6 cm wide).

#import "@preview/cetz:0.5.2": canvas, draw

// ---------------------------------------------------------------------------
// Shared typography, color palette & drawing primitives
// ---------------------------------------------------------------------------
#let _font_ui = ("Be Vietnam Pro", "Segoe UI", "Arial")
#let _font_mono = ("Consolas", "DejaVu Sans Mono", "Courier New")

#let _c_ink = rgb("#0f172a")
#let _c_muted = rgb("#475569")
#let _c_border = rgb("#94a3b8")

#let _c_blue = rgb("#1d4ed8")
#let _c_blue_bg = rgb("#eff6ff")
#let _c_cyan = rgb("#0284c7")
#let _c_cyan_bg = rgb("#f0f9ff")
#let _c_green = rgb("#15803d")
#let _c_green_bg = rgb("#f0fdf4")
#let _c_amber = rgb("#b45309")
#let _c_amber_bg = rgb("#fffbeb")
#let _c_red = rgb("#b91c1c")
#let _c_red_bg = rgb("#fef2f2")
#let _c_violet = rgb("#6d28d9")
#let _c_violet_bg = rgb("#f5f3ff")
#let _c_slate = rgb("#334155")
#let _c_slate_bg = rgb("#f8fafc")

#let _lbl(title, subtitle: none, tsize: 7.0pt, ssize: 5.95pt, tcol: _c_ink, scol: _c_slate, gap: 2.5pt) = {
  align(center, stack(
    dir: ttb,
    spacing: gap,
    text(font: _font_ui, size: tsize, weight: "bold", fill: tcol, title),
    ..if subtitle != none {
      (text(font: _font_ui, size: ssize, fill: scol, subtitle),)
    } else {
      ()
    },
  ))
}

#let _wrap(body) = block(
  width: 100%,
  breakable: false,
  align(center, {
    set par(first-line-indent: 0pt, justify: false, leading: 0.28em, spacing: 0.18em)
    set text(font: _font_ui, size: 6.4pt, fill: _c_ink, lang: "vi")
    show raw: set text(font: _font_mono, size: 0.88em)
    body
  }),
)

#let _draw_box(x1, y1, x2, y2, fill: _c_slate_bg, stroke: 0.9pt + _c_slate, radius: 0.12, body: none) = {
  draw.rect((x1, y1), (x2, y2), fill: fill, stroke: stroke, radius: radius)
  if body != none {
    draw.content(
      ((x1 + x2) / 2, (y1 + y2) / 2),
      anchor: "center",
      box(width: (x2 - x1 - 0.18) * 1cm, inset: (x: 1pt, y: 1pt), align(center, body)),
    )
  }
}

#let _arrow(pts, col: _c_slate, lw: 0.9pt, dash: none, both: false) = {
  let st = if dash == none { lw + col } else { (paint: col, thickness: lw, dash: dash) }
  let mk = if both {
    (start: "stealth", end: "stealth", fill: col, scale: 0.55)
  } else {
    (end: "stealth", fill: col, scale: 0.55)
  }
  draw.line(..pts, stroke: st, mark: mk)
}

#let _tag(x, y, body, fill: white, stroke: 0.55pt + _c_border, pad_x: 3pt, pad_y: 1.8pt) = {
  draw.content(
    (x, y),
    anchor: "center",
    box(
      fill: fill,
      stroke: stroke,
      radius: 2pt,
      inset: (x: pad_x, y: pad_y),
      align(center, body),
    ),
  )
}

// ===========================================================================
// 1. #fig_clock_tree() — STM32F411CEU6 Clock Tree & Peripheral Prescalers
// ===========================================================================
#let fig_clock_tree() = _wrap(canvas(length: 1cm, {
  import draw: *

  // Top system banner (single clean line)
  _draw_box(
    0.0, 10.65, 15.5, 11.30,
    fill: rgb("#eef2ff"),
    stroke: 0.85pt + _c_blue,
    radius: 0.1,
    body: align(center)[
      #text(size: 7.0pt, weight: "bold", fill: _c_blue)[STM32F411CEU6 Clock Tree (`clock_init()` @ `bsp_system.c`)]
      #h(0.4em) · #h(0.4em)
      #text(size: 6.1pt, fill: _c_slate)[FPU `FPv4-SP-D16` (`CP10/11`) · C11 (GNU) / C++17 · Zero-Heap]
    ],
  )

  // Column headers
  _tag(1.45, 10.30, text(size: 6.4pt, weight: "bold", fill: _c_muted)[1. Nguồn xung], fill: none, stroke: none, pad_x: 1pt, pad_y: 1pt)
  _tag(4.65, 10.30, text(size: 6.4pt, weight: "bold", fill: _c_muted)[2. Khối PLL], fill: none, stroke: none, pad_x: 1pt, pad_y: 1pt)
  _tag(7.90, 10.30, text(size: 6.4pt, weight: "bold", fill: _c_muted)[3. SYSCLK & AHB/Flash], fill: none, stroke: none, pad_x: 1pt, pad_y: 1pt)
  _tag(12.65, 10.30, text(size: 6.4pt, weight: "bold", fill: _c_muted)[4. Bus ngoại vi & Bộ định thời], fill: none, stroke: none, pad_x: 1pt, pad_y: 1pt)

  // --- Col 1: Oscillators (x: 0.0 .. 2.90) ---
  _draw_box(
    0.0, 7.65, 2.90, 9.95,
    fill: _c_blue_bg, stroke: 1.05pt + _c_blue,
    body: _lbl(
      [Thạch anh HSE (Chính)],
      subtitle: [
        *25,0 MHz* (`RCC_HSE_ON`) \
        `HSE_VALUE = 25000000U` \
        UART ổn định cao \
        (`bsp_clock_is_hse()`)
      ],
      tcol: _c_blue,
    ),
  )

  _draw_box(
    0.0, 4.70, 2.90, 7.05,
    fill: _c_amber_bg, stroke: (paint: _c_amber, thickness: 0.95pt, dash: "dashed"),
    body: _lbl(
      [RC Nội HSI (Dự phòng)],
      subtitle: [
        *16,0 MHz* (`s_hse_ok==false`) \
        `HSI_VALUE = 16000000U` \
        Tự chuyển nếu HSE lỗi \
        (sai số baud UART cao hơn)
      ],
      tcol: _c_amber,
    ),
  )

  _draw_box(
    0.0, 0.20, 2.90, 2.55,
    fill: _c_slate_bg, stroke: 0.9pt + _c_slate,
    body: _lbl(
      [RC Nội LSI],
      subtitle: [
        *32,0 kHz* (`LSI_VALUE`) \
        Độc lập với HSE/PLL \
        Cấp xung riêng cho IWDG
      ],
      tcol: _c_slate,
    ),
  )

  // --- Col 2: Main PLL (x: 3.40 .. 5.90) ---
  _draw_box(
    3.40, 7.15, 5.90, 9.75,
    fill: _c_cyan_bg, stroke: 1.0pt + _c_cyan,
    body: _lbl(
      [Bộ chia đầu vào PLLM],
      subtitle: [
        HSE: `/ M = 25` \
        HSI: `/ M = 16` \
        #std.line(length: 1.9cm, stroke: 0.5pt + _c_border) \
        *`VCO_in` = 1,0 MHz* \
        #text(size: 5.5pt, fill: _c_muted)[(Đồng nhất cho cả 2 nguồn)]
      ],
      tcol: _c_cyan,
    ),
  )

  _draw_box(
    3.40, 3.80, 5.90, 6.45,
    fill: _c_cyan_bg, stroke: 1.0pt + _c_cyan,
    body: _lbl(
      [Nhân & Chia PLL],
      subtitle: [
        `PLLN = ×400 -> 400 MHz` \
        `PLLP = /4 -> 100,0 MHz` \
        `PLLQ = /8 ->  50,0 MHz` \
        #text(size: 5.5pt, fill: _c_muted)[(`PLL48CLK` không dùng)]
      ],
      tcol: _c_cyan,
    ),
  )

  // --- Col 3: SYSCLK, Flash, HCLK (x: 6.45 .. 9.35) ---
  _draw_box(
    6.45, 7.05, 9.35, 9.95,
    fill: _c_blue_bg, stroke: 1.15pt + _c_blue,
    body: _lbl(
      [SYSCLK = 100 MHz],
      subtitle: [
        `PWR_SCALE1` · `FLASH_LATENCY_3` \
        (3 Wait States + Bộ tăng tốc *ART*: \
        Prefetch + I-Cache + D-Cache) \
        `VTOR = 0x08000000`
      ],
      tcol: _c_blue,
    ),
  )

  _draw_box(
    6.45, 3.70, 9.35, 6.35,
    fill: _c_green_bg, stroke: 1.0pt + _c_green,
    body: _lbl(
      [AHB / HCLK = 100 MHz],
      subtitle: [
        Bộ chia AHB: `/ 1` \
        • *DWT->CYCCNT*: 100 MHz (10 ns) \
        • *SysTick*: / 100k = *1 kHz* \
        • Core Cortex-M4F & SRAM
      ],
      tcol: _c_green,
    ),
  )

  // --- Col 4: APB1, APB1 Timer, APB2 (x: 9.95 .. 15.50) ---
  _draw_box(
    9.95, 8.20, 15.50, 9.95,
    fill: _c_slate_bg, stroke: 0.95pt + _c_slate,
    body: _lbl(
      [APB1 Peripheral: PCLK1 = 50 MHz (`HCLK / 2`)],
      subtitle: [
        • *I2C1 (`PB8/PB9`, AF4)*: Fast Mode *400 kHz* (`R5/R6=4,7kΩ`) \
        • Quét 4× VL53L0X (`1/ms`, tải \~29–32%) + MPU-6050 (`500 Hz`)
      ],
      tcol: _c_slate,
    ),
  )

  _draw_box(
    9.95, 5.65, 15.50, 7.85,
    fill: _c_violet_bg, stroke: 1.0pt + _c_violet,
    body: _lbl(
      [APB1 Timer (`×2` khi PPRE1 > 1): TIMCLK1 = 100 MHz],
      subtitle: [
        • *TIM2 (32-bit, `PA0..3`)*: `PSC=0, ARR=4999` -> PWM *20 kHz* (0,02%) \
        • *TIM3 (`PA6/7`) & TIM4 (`PB6/7`)*: QEI `SMS=3` (×4 = 840 xung/vòng) \
        • *TIM5 (32-bit)*: `PSC=99` -> 1 MHz (1 us/tick, `bsp_micros()`)
      ],
      tcol: _c_violet,
    ),
  )

  _draw_box(
    9.95, 2.95, 15.50, 5.30,
    fill: _c_green_bg, stroke: 1.0pt + _c_green,
    body: _lbl(
      [APB2 (`HCLK / 1`): PCLK2 = TIMCLK2 = 100 MHz],
      subtitle: [
        • *TIM10*: `PSC=99, ARR=999` -> Ngắt *1 kHz* (đo DWT 8–10 us / 350 us) \
        • *USART1 (`PA9/10`)*: `9600 bps` (HM-10 BLE, ngắt vòng 1024/256 B) \
        • *ADC1*: `ADCPRE /4 = 25 MHz` (quét `PA4 + PB0/1` = 684 cyc = 27,36 us)
      ],
      tcol: _c_green,
    ),
  )

  // --- Bottom Row: IWDG & Stretch (y: 0.20 .. 2.55) ---
  _draw_box(
    3.40, 0.20, 8.90, 2.55,
    fill: _c_amber_bg, stroke: 0.95pt + _c_amber,
    body: _lbl(
      [Watchdog Độc lập (IWDG) — Chế độ chạy],
      subtitle: [
        `PR = /64 (500 Hz) | RLR = 99 -> ~200 ms` \
        Kích hoạt cuối `app_init()`, nạp `0xAAAA` mỗi `app_loop()` \
        Treo/Fault -> Reset MCU (`# boot: reset=IWDG`)
      ],
      tcol: _c_amber,
    ),
  )

  _draw_box(
    9.40, 0.20, 15.50, 2.55,
    fill: _c_red_bg, stroke: 0.95pt + _c_red,
    body: _lbl(
      [`iwdg_stretch()` — Ngoại lệ Xóa/Ghi Flash (S6 / S7)],
      subtitle: [
        `PR = /256 (125 Hz) | RLR = 4095 -> ~32,768 s` \
        Đợi cờ `SR.(PVU|RVU) == 0` trước khi ghi `0xAAAA` \
        (tránh nạp `RLR=99` cũ gây reset sau 0,8 s khi xóa #box[`1–2 s`])
      ],
      tcol: _c_red,
    ),
  )

  // --- Connections ---
  _arrow(((2.90, 8.80), (3.40, 8.80)), col: _c_blue)
  _arrow(((2.90, 5.85), (3.15, 5.85), (3.15, 7.80), (3.40, 7.80)), col: _c_amber, dash: "dashed")
  _arrow(((4.65, 7.15), (4.65, 6.45)), col: _c_cyan)
  _arrow(((5.90, 5.15), (6.18, 5.15), (6.18, 8.50), (6.45, 8.50)), col: _c_blue, lw: 1.05pt)
  _arrow(((7.90, 7.05), (7.90, 6.35)), col: _c_green, lw: 1.05pt)

  // HCLK -> APB branches
  _arrow(((9.35, 5.45), (9.60, 5.45), (9.60, 9.05), (9.95, 9.05)), col: _c_slate)
  _arrow(((9.35, 5.05), (9.76, 5.05), (9.76, 6.75), (9.95, 6.75)), col: _c_violet)
  _arrow(((9.35, 4.65), (9.65, 4.65), (9.65, 4.12), (9.95, 4.12)), col: _c_green)

  // LSI -> IWDG -> Stretch
  _arrow(((2.90, 1.38), (3.40, 1.38)), col: _c_slate)
  _arrow(((8.90, 1.38), (9.40, 1.38)), col: _c_red, dash: "dashed")
}))

// ===========================================================================
// 2. #fig_hw_block_diagram() — System Hardware Architecture & Errata
// ===========================================================================
#let fig_hw_block_diagram() = _wrap(canvas(length: 1cm, {
  import draw: *

  // --- LEFT COLUMN: Power & Actuators (x: 0.0 .. 4.35) ---
  _draw_box(
    0.0, 9.45, 4.35, 11.80,
    fill: _c_amber_bg, stroke: 1.0pt + _c_amber,
    body: _lbl(
      [Pin 2S LiPo (`J11`) & Bảo vệ Ngược],
      subtitle: [
        *7,4 V* (`450 mAh 20C`) -> `SW1` -> *`Q1 AO3401A`* \
        (P-MOSFET sụt áp \~0 V) -> *`+BATT`* \
        Tụ lọc `2×100 uF + 10 uF + 100 nF`
      ],
      tcol: _c_amber,
    ),
  )

  _draw_box(
    0.0, 6.75, 4.35, 8.85,
    fill: _c_amber_bg, stroke: 0.95pt + _c_amber,
    body: _lbl(
      [Buck 5V 3A (`J12`: MP1584EN)],
      subtitle: [
        Hạ áp `+BATT` -> *`+5V0`* (`C16 10 uF`) \
        Cấp nguồn chân `+5V` của `U1` & LED/IR
      ],
      tcol: _c_amber,
    ),
  )

  _draw_box(
    0.0, 3.25, 4.35, 6.15,
    fill: _c_blue_bg, stroke: 1.0pt + _c_blue,
    body: _lbl(
      [Cầu H `J2` DRV8833 & 2× N20 (`J7/8`)],
      subtitle: [
        `PA0..3 (TIM2 20 kHz, ARR=4999)`, `PA5 nSLEEP` \
        2× N20 1:30 (`300 mA` stall/kênh, `r=1,71 cm`) \
        #text(size: 5.7pt, weight: "bold", fill: _c_amber)[*PCB chéo kênh L/R* -> Sửa bằng SW \ (`MOTOR_LEFT=-1, RIGHT=+1`)]
      ],
      tcol: _c_blue,
    ),
  )

  _draw_box(
    0.0, 0.15, 4.35, 2.75,
    fill: _c_violet_bg, stroke: 0.95pt + _c_violet,
    body: _lbl(
      [Encoder Từ Kép (`×4` QEI)],
      subtitle: [
        `TIM3 (PA6/7 AF2)` & `TIM4 (PB6/7 AF2)` \
        840 xung/vòng \ (\~78,18 LT · 78,03 thực đo / cm) \
        #text(size: 5.7pt, weight: "bold", fill: _c_amber)[*PCB chéo L/R* -> `TIM4->dl, TIM3->dr` \ (`ENC_RIGHT=-1, ENC_LEFT=+1`)]
      ],
      tcol: _c_violet,
    ),
  )

  // --- CENTER COLUMN: STM32F411CEU6 MCU (x: 5.50 .. 10.00, y: 4.95 .. 11.80) ---
  draw.rect((5.50, 4.95), (10.00, 11.80), fill: rgb("#f8fafc"), stroke: 1.35pt + _c_blue, radius: 0.14)
  draw.rect((5.50, 10.72), (10.00, 11.80), fill: _c_blue, stroke: none, radius: 0.10)
  draw.content(
    (7.75, 11.26),
    box(width: 4.40cm, align(center, stack(
      dir: ttb,
      spacing: 2pt,
      text(size: 6.9pt, weight: "bold", fill: white)[`U1`: STM32F411CEU6 (Black Pill)],
      text(size: 5.25pt, fill: rgb("#dbeafe"))[Cortex-M4F 100 MHz · +3V3 · #box[512 KB / 128 KB]],
    ))),
  )

  // Internal port slices of U1 aligned horizontally to left/right peripherals
  _draw_box(5.65, 9.65, 9.85, 10.55, fill: _c_green_bg, stroke: 0.6pt + _c_green, radius: 0.07,
    body: text(size: 5.75pt)[*I2C1 (`PB8/9`, `4,7 kΩ`, 400 kHz)* \ `PB12..15` (`XSHUT_1..4` Push-Pull)])
  _draw_box(5.65, 8.60, 9.85, 9.50, fill: _c_amber_bg, stroke: 0.6pt + _c_amber, radius: 0.07,
    body: text(size: 5.75pt)[*Nguồn `+5V -> +3V3` & Cổng `SWD`* \ *EXTI13 (`PC13`)*: `MPU_INT` cạnh lên (Prio 4)])
  _draw_box(5.65, 7.45, 9.85, 8.45, fill: _c_blue_bg, stroke: 0.6pt + _c_blue, radius: 0.07,
    body: text(size: 5.75pt)[*TIM2 PWM (`PA0..3`, AF1) & `PA5` (`EEP`)* \ Điều khiển chậm-suy giảm (Slow-Decay)])
  _draw_box(5.65, 6.30, 9.85, 7.30, fill: _c_cyan_bg, stroke: 0.6pt + _c_cyan, radius: 0.07,
    body: text(size: 5.75pt)[*ADC1 (25 MHz, Prio 0 `JAWDEN`)* \ `PA4` (`IN4 VBAT`), `PB0/1` (`IN8/9`), `PA8` (`Q2`)])
  _draw_box(5.65, 5.10, 9.85, 6.15, fill: _c_violet_bg, stroke: 0.6pt + _c_violet, radius: 0.07,
    body: text(size: 5.5pt)[*TIM3 (`PA6/7`) & TIM4 (`PB6/7`)* (QEI ×4) \ *USART1 (`PA9/10`, AF7)* · #box[*GPIO*: `PB5`, `PA15`, `PB10`]])

  // UI & Errata block below U1 (x: 5.50 .. 10.00, y: 0.15 .. 4.15)
  _draw_box(
    5.50, 0.15, 10.00, 4.15,
    fill: _c_slate_bg, stroke: 1.0pt + _c_slate,
    body: stack(
      dir: ttb,
      spacing: 3.5pt,
      align(center, text(size: 6.8pt, weight: "bold", fill: _c_slate)[Giao tiếp Người dùng (UI) & Errata PCB]),
      align(left, text(size: 5.75pt)[
        • *`SW3` (`PB5`, Pull-up `10k`)*: Nút chính (`10 ms` lọc dội; nhấn nhanh = chọn vạch; giữ `500 ms` = RUN). \
        • #text(fill: _c_red, weight: "bold")[*`SW4` (`PA15`)*: Chạm GND trên mạch] -> khóa SW `bsp_btn_start_down() = false`. \
        • *`LED2` (`PB10`)*: Active-low qua `R17 = 220 Ω`; *`LED1`* PWR qua `R7 = 470 Ω`. Không có còi.
      ]),
    ),
  )

  // --- RIGHT COLUMN: Sensors & BLE (x: 11.15 .. 15.50) ---
  _draw_box(
    11.15, 9.25, 15.50, 11.80,
    fill: _c_green_bg, stroke: 1.0pt + _c_green,
    body: _lbl(
      [4× Cảm biến ToF VL53L0X],
      subtitle: [
        Định địa chỉ lần lượt qua `XSHUT`: \
        `J3` Diag-L (`0x30`) · `J4` Front-L (`0x31`) \
        `J5` Front-R (`0x32`) · `J6` Diag-R (`0x33`) \
        #text(size: 5.5pt, fill: _c_muted)[PCB góc `±45°/±10°` vs FW `±40°/±10°`]
      ],
      tcol: _c_green,
    ),
  )

  _draw_box(
    11.15, 6.60, 15.50, 8.75,
    fill: _c_green_bg, stroke: 0.95pt + _c_green,
    body: _lbl(
      [IMU `U2` MPU-6050 (`0x68`)],
      subtitle: [
        `I2C1` 400 kHz + `INT -> PC13 (EXTI13)` \
        500 Hz (`±500 dps`, `±4 g`, DLPF 42 Hz) \
        Hệ số `IMU_GYRO_SCALE = 1,035` + ZUPT
      ],
      tcol: _c_green,
    ),
  )

  _draw_box(
    11.15, 3.25, 15.50, 6.15,
    fill: _c_red_bg, stroke: (paint: _c_red, thickness: 1.0pt, dash: "dashed"),
    body: _lbl(
      [Đo Áp Pin & Dò Vạch (`ADC1`)],
      subtitle: [
        • *Cầu phân áp `/ 4,03`*: `100k / 33k -> PA4` \
        FW nhân `×4,03` (ngưỡng `6,6 / 6,1 / 5,6 V`) \
        #std.line(length: 3.4cm, stroke: (paint: _c_red, thickness: 0.5pt, dash: "dashed")) \
        #text(size: 5.9pt, weight: "bold", fill: _c_red)[*2× ITR1502 (`PB0/1` + `PA8 Q2 AO3400A`)*] \
        #text(size: 5.7pt, weight: "bold", fill: _c_red)[CHƯA HÀN trên xe v3 (`LINE_GUARD_ENABLE=0`)]
      ],
      tcol: _c_red,
    ),
  )

  _draw_box(
    11.15, 0.15, 15.50, 2.75,
    fill: _c_cyan_bg, stroke: 0.95pt + _c_cyan,
    body: _lbl(
      [BLE `J10` HM-10 (`USART1`)],
      subtitle: [
        `PA9 (TX) / PA10 (RX)` · *9600 bps* \
        `AT+NAME=UET-Team16` · 0 DMA \
        Ngắt vòng `TX 1024 B / RX 256 B` \
        Binary `8 B/20 B` (`binlink`) + ASCII `$TAG`
      ],
      tcol: _c_cyan,
    ),
  )

  // --- Wiring Gutter Connections (strictly inside gutters 4.35..5.50 & 10.00..11.15) ---
  _arrow(((2.18, 9.45), (2.18, 8.85)), col: _c_amber, lw: 1.05pt)
  _arrow(((4.35, 10.20), (4.65, 10.20), (4.65, 5.20), (4.35, 5.20)), col: _c_amber, lw: 0.95pt)
  _tag(4.65, 7.15, text(size: 5.4pt, weight: "bold", fill: _c_amber)[+BATT], fill: _c_amber_bg, stroke: 0.4pt + _c_amber, pad_x: 2pt, pad_y: 1.2pt)

  // +5V0 Buck -> U1 5V
  _arrow(((4.35, 7.90), (5.00, 7.90), (5.00, 9.10), (5.50, 9.10)), col: _c_amber, lw: 1.0pt)
  _tag(5.00, 8.50, text(size: 5.4pt, weight: "bold", fill: _c_amber)[+5V], fill: white, stroke: 0.4pt + _c_amber, pad_x: 2pt, pad_y: 1.2pt)

  // U1 TIM2 -> DRV8833
  _arrow(((5.50, 7.95), (5.25, 7.95), (5.25, 4.65), (4.35, 4.65)), col: _c_blue, lw: 0.95pt)

  // Encoders -> U1 TIM3/4
  _arrow(((4.35, 1.45), (5.25, 1.45), (5.25, 5.70), (5.50, 5.70)), col: _c_violet, lw: 0.95pt)

  // +BATT -> PA4 ADC divider (clean overhead arc avoiding USART1 at y=5.45)
  _arrow(((4.35, 11.05), (4.95, 11.05), (4.95, 12.00), (10.65, 12.00), (10.65, 5.78), (11.15, 5.78)), col: _c_amber, dash: "dotted", lw: 0.8pt)

  // U1 I2C1 / XSHUT -> 4x ToF & MPU-6050
  _arrow(((10.00, 10.10), (11.15, 10.10)), col: _c_green, both: true, lw: 1.0pt)
  _arrow(((10.78, 10.10), (10.78, 7.95), (11.15, 7.95)), col: _c_green, both: true, lw: 0.95pt)
  // EXTI13 MPU INT -> U1
  _arrow(((11.15, 7.20), (10.30, 7.20), (10.30, 8.95), (10.00, 8.95)), col: _c_amber, lw: 0.9pt)

  // ADC1 -> U1
  _arrow(((11.15, 4.35), (10.78, 4.35), (10.78, 6.80), (10.00, 6.80)), col: _c_cyan, lw: 0.95pt)

  // U1 USART1 <-> HM-10
  _arrow(((10.00, 5.45), (10.50, 5.45), (10.50, 1.45), (11.15, 1.45)), col: _c_cyan, both: true, lw: 1.0pt)

  // U1 GPIO <-> UI
  _arrow(((7.75, 4.95), (7.75, 4.15)), col: _c_slate, both: true, lw: 0.95pt)
}))

// ===========================================================================
// 3. #fig_interrupt_timeline() — (a) NVIC Priority & (b) 1 ms Execution Timeline
// ===========================================================================
#let fig_interrupt_timeline() = _wrap(canvas(length: 1cm, {
  import draw: *

  // -------------------------------------------------------------------------
  // Part (a): NVIC Priority Hierarchy & Invariant Rules (y: 6.50 .. 12.25)
  // -------------------------------------------------------------------------
  draw.rect((0.0, 6.50), (15.5, 12.25), fill: rgb("#fcfcfd"), stroke: 0.75pt + _c_border, radius: 0.12)
  draw.content((0.25, 11.95), anchor: "west",
    text(size: 7.2pt, weight: "bold", fill: _c_blue)[(a) Phân tầng Ưu tiên Ngắt (`NVIC_PRIORITYGROUP_4`: 4-bit Preemption, 0-bit Subpriority) & Xử lý Lỗi])

  let tiers = (
    (11.00, 11.64, rgb("#450a0a"), rgb("#fef2f2"), [Fault Core], [`NMI/HardFault` (`-2/-1`), `Mem/Bus/Usage` (khả trình `0–15`; tắt -> `HardFault`) -> `fault_stop()` (`CCR=0`, `PA5=0`, nháy `PB10`)]),
    (10.28, 10.90, _c_red, _c_red_bg, [Prio 0 (Cao nhất)], [`ADC_IRQn` — `JAWDEN` phanh khẩn `drv8833_brake()` (`AWDIE=0` khi `LINE=0`; `ADC1` & NVIC vẫn bật)]),
    (9.56, 10.18, _c_amber, _c_amber_bg, [Prio 1], [`TIM1_UP_TIM10_IRQn` — 1 kHz Odom + Guard; 200 Hz PID (/5 tick) ghi PWM trong `bsp_irq_save()`]),
    (8.84, 9.46, _c_cyan, _c_cyan_bg, [Prio 3], [`USART1_IRQn` — 9600 bps (`RXNE|ORE` đẩy ring 256 B, `TXE` kéo ring 1024 B, 0 DMA)]),
    (8.12, 8.74, _c_violet, _c_violet_bg, [Prio 4], [`EXTI15_10_IRQn` — `PC13 MPU_INT` chỉ dựng cờ `volatile s_imu_int = true` (0 I2C trong ISR)]),
    (7.40, 8.02, _c_slate, _c_slate_bg, [Prio 15 (Thấp nhất)], [`SysTick_IRQn` — 1 kHz `HAL_IncTick()`; an toàn cho `HAL_GetTick()` ở Main vì ISR không gọi delay]),
  )
  for (y1, y2, col, bg, ptxt, desc) in tiers {
    _draw_box(0.22, y1, 2.50, y2, fill: col, stroke: none, radius: 0.08,
      body: text(size: 6.0pt, weight: "bold", fill: white, ptxt))
    _draw_box(2.58, y1, 10.22, y2, fill: bg, stroke: 0.75pt + col, radius: 0.08,
      body: align(left, text(size: 5.75pt, fill: _c_ink, desc)))
  }
  _draw_box(0.22, 6.64, 10.22, 7.26, fill: rgb("#f1f5f9"), stroke: 0.65pt + _c_slate, radius: 0.08,
    body: text(size: 5.7pt)[*Thread Mode (Superloop nền)*: `sensor_hub_poll()` (I2C bottom-half) #h(2pt)|#h(2pt) `ui_update()` #h(2pt)|#h(2pt) `service_link()` #h(2pt)|#h(2pt) `app_fsm` (100 Hz) #h(2pt)|#h(2pt) `A*`])

  // Right callout card in (a)
  _draw_box(
    10.42, 6.64, 15.32, 11.64,
    fill: _c_blue_bg, stroke: 0.9pt + _c_blue, radius: 0.10,
    body: stack(
      dir: ttb,
      spacing: 3.5pt,
      align(center, text(size: 6.55pt, weight: "bold", fill: _c_blue)[Số liệu Đo DWT & Đồng bộ Thực tế]),
      std.line(length: 4.50cm, stroke: 0.5pt + _c_border),
      align(left, {
        set par(leading: 0.52em, spacing: 0.42em)
        text(size: 5.7pt)[
          • *Chu kỳ `TIM10` (log `$L` thật 04–09/11)*: \
            `avg = 8 us`, `max = 9..10 us` \
            (\~*0,8–1,0%* tải CPU `1 ms`; *2,3–2,9%* ngân sách `350 us`), `over_budget = 0`, `overruns = 0`. \
          • *Critical Section*: `control_tick()` bọc `drv8833_set/brake()` trong `bsp_irq_save()` (`PRIMASK`), tránh ghi đè phanh Prio 0. \
          • *Double Buffer & Ring*: `params.c` (`s_buf[2]`, 29 tham số) + SPSC ring UART. \
          • *Tải nền I2C1 (400 kHz)*: `bus_pm` \~29–32% · *Không bật*: I2C EV/ER, DMA.
        ]
      }),
    ),
  )

  // -------------------------------------------------------------------------
  // Part (b): Real-Time 1 ms Execution & Preemption Window (y: 0.0 .. 6.20)
  // -------------------------------------------------------------------------
  draw.rect((0.0, 0.0), (15.5, 6.20), fill: rgb("#fcfcfd"), stroke: 0.75pt + _c_border, radius: 0.12)
  draw.content((0.25, 5.90), anchor: "west",
    text(size: 7.2pt, weight: "bold", fill: _c_blue)[(b) Dòng thời gian Chiếm quyền & Chạy nền trong Cửa sổ `1 ms` (phóng đại theo pha) và Ngoại lệ Flash])

  let x0 = 2.35
  let x_end = 14.95
  let rows = (
    (4.92, [Prio 0: `ADC_IRQn`], _c_red),
    (4.24, [Prio 1: `TIM10 1kHz`], _c_amber),
    (3.56, [Prio 3: `USART1`], _c_cyan),
    (2.88, [Prio 4: `EXTI13`], _c_violet),
    (2.10, [Superloop (Nền)], _c_slate),
  )

  // Grid guides at time landmarks (350 us budget sits cleanly between tof_service & ui_update)
  for (xt, tlbl) in ((2.45, [0 us]), (3.85, [10 us]), (8.18, [350 us (Budget)]), (14.45, [1000 us])) {
    let st = if xt == 8.18 { (paint: _c_red, thickness: 0.8pt, dash: "dashed") } else { 0.45pt + rgb("#cbd5e1") }
    draw.line((xt, 1.85), (xt, 5.38), stroke: st)
    draw.content((xt, 5.45), anchor: "south", text(size: 5.8pt, weight: "bold", fill: if xt == 8.18 { _c_red } else { _c_muted }, tlbl))
  }

  for (ry, rlbl, rcol) in rows {
    draw.content((2.22, ry + 0.18), anchor: "east", text(size: 6.0pt, weight: "bold", fill: rcol, rlbl))
    draw.line((x0, ry), (x_end, ry), stroke: 0.45pt + rgb("#e2e8f0"))
  }

  // TIM10 pulse 0..10 us & budget zone
  draw.rect((2.45, 4.26), (3.85, 4.64), fill: _c_amber, stroke: 0.7pt + _c_ink, radius: 0.04)
  draw.content((3.15, 4.45), text(size: 5.3pt, weight: "bold", fill: white)[8–10 us])
  draw.rect((3.85, 4.28), (8.18, 4.62), fill: rgb("#fef3c7"), stroke: (paint: _c_amber, thickness: 0.6pt, dash: "dotted"), radius: 0.04)
  draw.content((5.78, 4.45), text(size: 5.2pt, fill: _c_amber)[Dư `340 us` (Mỗi 5 tick: 200 Hz PID)])
  draw.rect((14.45, 4.26), (14.95, 4.64), fill: _c_amber, stroke: 0.7pt + _c_ink, radius: 0.04)
  draw.content((14.70, 4.45), text(size: 5.0pt, weight: "bold", fill: white)[t+1])

  // ADC_IRQn Prio 0 preempting inside TIM10 PID window (stays left of 350 us red dashed line!)
  draw.rect((3.08, 4.94), (3.52, 5.28), fill: _c_red, stroke: 0.7pt + _c_ink, radius: 0.04)
  draw.line((3.30, 4.94), (3.30, 4.64), stroke: 0.9pt + _c_red, mark: (end: "stealth", fill: _c_red, scale: 0.42))
  draw.content((3.62, 5.12), anchor: "west",
    box(fill: rgb("#fcfcfd"), inset: (x: 2pt, y: 0pt),
      text(size: 5.3pt, fill: _c_red, weight: "bold")[Cắt ngang `TIM10`: Phanh (`AWDIE=0` khi `LINE=0`)]))

  // USART1 RX/TX burst
  draw.rect((8.95, 3.58), (9.70, 3.92), fill: _c_cyan, stroke: 0.7pt + _c_ink, radius: 0.04)
  draw.content((9.32, 3.75), text(size: 5.3pt, weight: "bold", fill: white)[RX/TX])
  draw.content((9.82, 3.75), anchor: "west", text(size: 5.6pt, fill: _c_cyan)[Ring `256/1024 B` (\~1,04 ms/byte @ 9600)])

  // EXTI13 flag-only top-half + bottom-half handoff
  draw.rect((4.45, 2.90), (4.82, 3.24), fill: _c_violet, stroke: 0.7pt + _c_ink, radius: 0.04)
  draw.content((4.63, 3.07), text(size: 5.2pt, weight: "bold", fill: white)[Flag])
  draw.content((4.92, 3.07), anchor: "west",
    box(fill: rgb("#fcfcfd"), inset: (x: 2pt, y: 0pt),
      text(size: 5.3pt, fill: _c_violet)[`s_imu_int=true` -> nhường nền I2C]))
  draw.line((4.63, 2.90), (4.63, 2.52), stroke: (paint: _c_violet, thickness: 0.85pt, dash: "dashed"), mark: (end: "stealth", fill: _c_violet, scale: 0.42))

  // Superloop execution slices (350 us guide cleanly in the gap between tof_service & ui_update!)
  draw.rect((3.90, 2.12), (6.02, 2.50), fill: rgb("#e0f2fe"), stroke: 0.7pt + _c_blue, radius: 0.04)
  draw.content((4.96, 2.31), text(size: 5.15pt, weight: "bold", fill: _c_blue)[`imu_service()` (500Hz)])

  draw.rect((6.10, 2.12), (8.02, 2.50), fill: rgb("#dcfce7"), stroke: 0.7pt + _c_green, radius: 0.04)
  draw.content((7.06, 2.31), text(size: 5.15pt, weight: "bold", fill: _c_green)[`tof_service()` (1/ms)])

  draw.rect((8.34, 2.12), (11.35, 2.50), fill: rgb("#ede9fe"), stroke: 0.7pt + _c_violet, radius: 0.04)
  draw.content((9.84, 2.31), text(size: 5.2pt, weight: "bold", fill: _c_violet)[`ui_update()` + `service_link()`])

  draw.rect((11.43, 2.12), (14.40, 2.50), fill: _c_slate_bg, stroke: 0.7pt + _c_slate, radius: 0.04)
  draw.content((12.92, 2.31), text(size: 5.2pt, weight: "bold", fill: _c_slate)[`app_fsm` (10ms) + `iwdg_feed()`])

  // Bottom Flash Exception strip (generous 1.50 cm tall box!)
  _draw_box(
    0.22, 0.16, 15.28, 1.70,
    fill: _c_red_bg, stroke: 0.9pt + _c_red, radius: 0.10,
    body: stack(
      dir: ttb,
      spacing: 3.0pt,
      align(left, text(size: 6.2pt, weight: "bold", fill: _c_red)[Ngoại lệ Blocking Flash (`bsp_store_write()` — Sector 6 #text(font: _font_mono, size: 6.2pt, fill: _c_red)[0x08040000] Tham số / Sector 7 #text(font: _font_mono, size: 6.2pt, fill: _c_red)[0x08060000] Lộ trình):]),
      align(left, {
        set par(leading: 0.42em)
        text(size: 5.8pt, fill: _c_ink)[
          Khi xóa/ghi 128 KB Flash nội, CPU bị chặn nạp lệnh *1–2 giây* (tạm dừng mọi ngắt & `SysTick`). Chỉ được ghi lúc xe đứng yên (`$SAVE` ở `ST_ARMED`, `leave_manual()`/`$REC,STOP`, `$REC,CLEAR` — không ghi ở `CAL_DONE` hay `ST_FINISHED`), và bắt buộc gọi `iwdg_stretch()` (`/256, RLR=4095 -> ~32,768 s`, đợi `PVU|RVU`) trước khi xóa để tránh IWDG reset MCU giữa chừng.
        ]
      }),
    ),
  )
}))

// ===========================================================================
// 4. #fig_fsm_states() — 7-State Finite State Machine & CAL Sub-states
// ===========================================================================
#let fig_fsm_states() = _wrap(canvas(length: 1cm, {
  import draw: *

  // --- TOP BAND (y: 8.05 .. 11.48) ---
  // Expanded compound ST_CALIBRATE container (x: 0.30 .. 5.22, y: 8.05 .. 11.48)
  draw.rect((0.30, 8.05), (5.22, 11.48), fill: _c_cyan_bg, stroke: 1.1pt + _c_cyan, radius: 0.14)
  draw.content((2.76, 11.18), align(center)[
    #text(size: 6.9pt, weight: "bold", fill: _c_cyan)[`ST_CALIBRATE` (Hiệu chuẩn 4 bước)]
  ])
  let cal_steps = (
    (0.44, 9.72, 2.74, 10.74, [1. `CAL_WAIT_RELEASE`], [Đợi nhả hết nút]),
    (3.00, 9.72, 5.08, 10.74, [2. `CAL_GYRO`], [`250×4` mẫu (\~2 s)]),
    (3.00, 8.25, 5.08, 9.27, [3. `CAL_LINE`], [Chụp mẫu sàn 2 s \ (luôn chạy 2 s)]),
    (0.44, 8.25, 2.74, 9.27, [4. `CAL_DONE`], [LED sáng liên tục 1 s]),
  )
  for (cx1, cy1, cx2, cy2, ct, cs) in cal_steps {
    _draw_box(cx1, cy1, cx2, cy2, fill: white, stroke: 0.75pt + _c_cyan, radius: 0.08,
      body: _lbl(ct, subtitle: cs, tsize: 5.45pt, ssize: 5.15pt, tcol: _c_cyan))
  }
  _arrow(((2.74, 10.23), (3.00, 10.23)), col: _c_cyan, lw: 0.8pt)
  _arrow(((4.04, 9.72), (4.04, 9.27)), col: _c_cyan, lw: 0.8pt)
  _arrow(((3.00, 8.76), (2.74, 8.76)), col: _c_cyan, lw: 0.8pt)

  // ST_START_DELAY (x: 6.55 .. 10.35, y: 8.65 .. 10.85)
  _draw_box(
    6.55, 8.65, 10.35, 10.85,
    fill: _c_amber_bg, stroke: 1.1pt + _c_amber, radius: 0.14,
    body: _lbl(
      [`ST_START_DELAY` (`1,5 s`)],
      subtitle: [
        Đếm ngược LED ổn định đầu vạch \
        Khóa E-STOP & kiểm *LiPo ≥ 6,6 V* \
        (`VBAT_PREFLIGHT_MIN_V`)
      ],
      tcol: _c_amber,
    ),
  )

  // --- MIDDLE BAND (y: 4.65 .. 6.95) ---
  draw.circle((0.32, 6.25), radius: 0.12, fill: _c_ink, stroke: none)
  draw.content((0.32, 6.52), text(size: 5.8pt, weight: "bold", fill: _c_ink)[Boot])
  _arrow(((0.44, 6.25), (0.88, 6.25)), col: _c_ink, lw: 1.0pt)

  // ST_ARMED (x: 0.88 .. 5.16, y: 4.65 .. 6.95)
  _draw_box(
    0.88, 4.65, 5.16, 6.95,
    fill: _c_green_bg, stroke: 1.25pt + _c_green, radius: 0.14,
    body: _lbl(
      [`ST_ARMED` (Sẵn sàng)],
      subtitle: [
        Tải S6/S7 · Học Gyro bias · `$SAVE`: lưu S6 \
        `SW3` nhấn nhanh: chọn vạch phần `0..23` \
        (`LINK_BENCH_MODE=1`: mở `MANUAL`)
      ],
      ssize: 5.5pt,
      tcol: _c_green,
    ),
  )

  // ST_RUN (x: 11.45 .. 15.48, y: 4.65 .. 6.95)
  _draw_box(
    11.45, 4.65, 15.48, 6.95,
    fill: _c_blue_bg, stroke: 1.25pt + _c_blue, radius: 0.14,
    body: _lbl(
      [`ST_RUN` (Chạy Tự hành 100 Hz)],
      subtitle: [
        Pure Pursuit (`10 cm/s`) + PID 200 Hz \
        Golden Path + `bp0..3` + `A* 2 cm` \
        Hoặc Taught Replay (`tof_fix` + `detour`)
      ],
      tcol: _c_blue,
    ),
  )

  // --- BOTTOM BAND (y: 0.85 .. 3.15) ---
  // ST_MANUAL (x: 0.65 .. 4.65, y: 0.85 .. 3.15)
  _draw_box(
    0.65, 0.85, 4.65, 3.15,
    fill: _c_violet_bg, stroke: 1.05pt + _c_violet, radius: 0.14,
    body: _lbl(
      [`ST_MANUAL` (Lái BLE / Dạy đường)],
      subtitle: [
        `binlink` `8 B` (failsafe `1200 ms`) \
        Ghi quỹ đạo + ToF (`path_rec`, `<= 512` điểm) \
        Thoát -> `leave_manual()`/`$REC,STOP` lưu *S7*
      ],
      ssize: 5.55pt,
      tcol: _c_violet,
    ),
  )

  // ST_RECOVERY (x: 5.90 .. 10.55, y: 0.85 .. 3.15)
  _draw_box(
    5.90, 0.85, 10.55, 3.15,
    fill: _c_red_bg, stroke: 1.15pt + _c_red, radius: 0.14,
    body: _lbl(
      [`ST_RECOVERY` (An toàn / Dừng Khẩn)],
      subtitle: [
        Phanh 1 s -> `nSLEEP=0`, `PA8=0` (`battery_cut`: 0 s) \
        LED chớp `10 Hz` báo nguyên nhân dừng \
        `SW3` nhấn nhanh: chọn vạch phần `s_ckpt`
      ],
      ssize: 5.45pt,
      tcol: _c_red,
    ),
  )

  // ST_FINISHED (x: 11.45 .. 15.48, y: 0.85 .. 3.15)
  _draw_box(
    11.45, 0.85, 15.48, 3.15,
    fill: _c_green_bg, stroke: 1.1pt + _c_green, radius: 0.14,
    body: _lbl(
      [`ST_FINISHED` (Hoàn thành)],
      subtitle: [
        Qua vạch đích -> `drv8833_brake()` #box[(1 s -> coast)] \
        Xuất log `# FINISH` qua BLE (0 ghi Flash) \
        Giữ trạng thái tới khi bấm `SW3` / `$ARM`
      ],
      ssize: 5.55pt,
      tcol: _c_green,
    ),
  )

  // -------------------------------------------------------------------------
  // Transitions (clean non-crossing lanes & spaced labels)
  // -------------------------------------------------------------------------
  // ARMED <-> CALIBRATE
  _arrow(((1.90, 6.95), (1.90, 8.05)), col: _c_cyan, lw: 0.95pt)
  _tag(1.90, 7.50, text(size: 5.7pt, weight: "bold", fill: _c_cyan)[`$C` / Hub Calib], stroke: 0.5pt + _c_cyan)

  _arrow(((4.15, 8.05), (4.15, 6.95)), col: _c_green, lw: 0.95pt)
  _tag(4.15, 7.50, text(size: 5.7pt, weight: "bold", fill: _c_green)[`CAL_DONE`], stroke: 0.5pt + _c_green)

  // ARMED <-> MANUAL
  _arrow(((1.80, 4.65), (1.80, 3.15)), col: _c_violet, lw: 0.95pt)
  _tag(1.80, 3.90, text(size: 5.6pt, weight: "bold", fill: _c_violet)[`$M` / `binlink` \ (`SW3` bench)], stroke: 0.5pt + _c_violet)

  _arrow(((3.75, 3.15), (3.75, 4.65)), col: _c_green, lw: 0.95pt)
  _tag(3.75, 3.90, text(size: 5.6pt, weight: "bold", fill: _c_green)[`SW3` / `$ARM` \ (`leave_manual`)], stroke: 0.5pt + _c_green)

  // ARMED <-> START_DELAY (gutter x: 5.22 .. 6.55, clears ST_CALIBRATE edge 5.22!)
  _arrow(((5.16, 6.35), (5.52, 6.35), (5.52, 10.15), (6.55, 10.15)), col: _c_amber, lw: 1.05pt)
  _tag(5.52, 7.65, text(size: 5.3pt, weight: "bold", fill: _c_amber)[Giữ `SW3` `0,5 s` \ / `$RUN` / `hub`], stroke: 0.5pt + _c_amber)

  _arrow(((6.55, 9.10), (6.20, 9.10), (6.20, 5.45), (5.16, 5.45)), col: _c_slate, lw: 0.9pt, dash: "dashed")
  _tag(6.20, 6.65, text(size: 5.4pt, weight: "bold", fill: _c_slate)[`SW3` tap \ (Hủy)], stroke: 0.5pt + _c_slate)

  // START_DELAY -> RUN
  _arrow(((10.35, 9.75), (13.45, 9.75), (13.45, 6.95)), col: _c_blue, lw: 1.1pt)
  _tag(12.35, 9.75, text(size: 5.8pt, weight: "bold", fill: _c_blue)[Hết `1,5 s` -> Vào chạy vòng kín], stroke: 0.5pt + _c_blue)

  // RUN -> FINISHED
  _arrow(((13.65, 4.65), (13.65, 3.15)), col: _c_green, lw: 1.15pt)
  _tag(13.65, 3.85, text(size: 5.6pt, weight: "bold", fill: _c_green)[Về đích \ (`s >= len` / `detour`)], stroke: 0.5pt + _c_green)

  // MANUAL -> RECOVERY
  _arrow(((4.65, 2.00), (5.90, 2.00)), col: _c_red, lw: 0.95pt)
  _tag(5.27, 2.00, text(size: 5.3pt, weight: "bold", fill: _c_red)[LiPo \ `<5,6/6,1V`], stroke: 0.5pt + _c_red)

  // RECOVERY -> ARMED
  _arrow(((6.22, 3.15), (6.22, 3.90), (4.82, 3.90), (4.82, 4.65)), col: _c_green, lw: 0.95pt)
  _tag(5.52, 3.90, text(size: 5.4pt, weight: "bold", fill: _c_green)[`$ARM` / `binlink ARM`], stroke: 0.5pt + _c_green)

  // RECOVERY -> START_DELAY (Rule 5 resume along clean spine x = 7.55)
  _arrow(((7.55, 3.15), (7.55, 8.65)), col: _c_amber, lw: 1.05pt)
  _tag(7.55, 5.12, text(size: 5.55pt, weight: "bold", fill: _c_amber)[Giữ `SW3` `0,5 s` / `$RESUME` \ Chạy tiếp từ vạch `s_ckpt` \ (Kiểm LiPo ≥ `6,6 V`)], fill: _c_amber_bg, stroke: 0.6pt + _c_amber)

  // START_DELAY -> RECOVERY (x = 9.05)
  _arrow(((9.05, 8.65), (9.05, 3.15)), col: _c_red, lw: 0.9pt, dash: "dashed")
  _tag(9.05, 7.60, text(size: 5.5pt, weight: "bold", fill: _c_red)[`$!` / `BRAKE`], stroke: 0.5pt + _c_red)

  // RUN -> RECOVERY (x = 10.35, label at 10.45 cleanly clear of x=9.05 and below ST_RUN!)
  _arrow(((11.45, 5.45), (10.35, 5.45), (10.35, 3.15)), col: _c_red, lw: 1.05pt)
  _tag(10.48, 3.95, text(size: 5.25pt, weight: "bold", fill: _c_red)[LiPo `<5,6 / 6,1V(300ms)` \ ToF 3× / Nhấc / `SW3` / `$!`], fill: _c_red_bg, stroke: 0.5pt + _c_red)

  // FINISHED -> ARMED (clean outer perimeter rail y = 0.28 -> left x = 0.22 -> ARMED left)
  _arrow(((13.40, 0.85), (13.40, 0.28), (0.22, 0.28), (0.22, 5.35), (0.88, 5.35)), col: _c_green, lw: 0.95pt)
  _tag(8.15, 0.28, text(size: 5.7pt, weight: "bold", fill: _c_green)[`SW3` nhấn nhanh / `$ARM` / `binlink ARM` -> Quay về `ST_ARMED`], stroke: 0.5pt + _c_green)
}))
