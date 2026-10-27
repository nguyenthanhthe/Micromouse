#set page(
  paper: "presentation-16-9",
  margin: (x: 0.6cm, top: 0.5cm, bottom: 0.5cm),
  fill: rgb("ffffff"),
)

#set text(
  font: "Times New Roman",
  size: 9.5pt,
  fill: rgb("0f172a"),
  lang: "vi",
)

// Macro vẽ Card linh kiện
#let card(title, items, head-bg: rgb("334155"), border-col: rgb("cbd5e1"), text-size: 8.5pt) = [
  #block(
    width: 100%,
    stroke: 1.2pt + border-col,
    radius: 4pt,
    fill: rgb("ffffff"),
    clip: true,
  )[
    #block(
      width: 100%,
      fill: head-bg,
      inset: (x: 6pt, y: 3.5pt),
      align(center)[#text(size: 9.2pt, weight: "bold", fill: rgb("ffffff"))[#title]]
    )
    #block(
      inset: (x: 8pt, top: 4pt, bottom: 5pt),
    )[
      #set text(size: text-size, fill: rgb("1e293b"))
      #list(
        tight: true,
        marker: text(fill: head-bg)[•],
        spacing: 3.5pt,
        ..items.map(it => text(weight: "regular")[#it])
      )
    ]
  ]
]

// ============================================================
// BỐ CỤC TỔNG THỂ: 16:9 KHÔNG HEADER SLIDE
// ============================================================
#grid(
  rows: (1fr, auto),
  row-gutter: 8pt,

  // ----------------------------------------------------------
  // HÀNG TRÊN: 3 CỘT (INPUT -> MCU CORE -> OUTPUT)
  // ----------------------------------------------------------
  grid(
    columns: (1fr, 1.25fr, 1fr),
    column-gutter: 8pt,

    // CỘT 1: CẢM BIẾN & TÍN HIỆU ĐẦU VÀO (5 Ô RIÊNG BIỆT)
    [
      #block(
        stroke: 1.2pt + rgb("94a3b8"),
        radius: 5pt,
        fill: rgb("f8fafc"),
        inset: 6pt,
        width: 100%,
      )[
        #align(center)[#text(size: 10.5pt, weight: "bold", fill: rgb("334155"))[1. KHỐI CẢM BIẾN & TÍN HIỆU VÀO]]
        #v(4pt)
        #card(
          "2x ENCODER ĐỘNG CƠ (TIM3 / TIM4)",
          (
            [Đĩa từ Hall 7 PPR × 30 = 840 xung/vòng],
            [Timer phần cứng TI12 giải mã x4 (không tốn CPU)],
            [Độ phân giải di chuyển cực mịn: 0.12 mm/xung],
          ),
          head-bg: rgb("334155"),
          border-col: rgb("64748b"),
        )
        #v(4.5pt)
        #card(
          "2x MẮT DÒ VẠCH ITR1502 (ADC1 IN8/IN9)",
          (
            [Mép mũi xe, tiêu cự sàn 4.0 mm (span 6.54 cm)],
            [Đọc thẳng ADC1 2.4 MSPS, bù sáng tự động],
            [MOSFET Q2 (PA8) đóng/ngắt LED phát tiết kiệm pin],
          ),
          head-bg: rgb("b91c1c"),
          border-col: rgb("ef4444"),
        )
        #v(4.5pt)
        #card(
          "MẢNG 4x LASER TOF VL53L0X (I2C1)",
          (
            [Khẩu độ nón FoV 25° hẹp (±45°, ±10°)],
            [Fast-mode 400 kHz (PB8/PB9), dải đo 30–1200 mm],
            [4 chân XSHUT (PB12–PB15) đổi địa chỉ 0x30–0x33],
          ),
          head-bg: rgb("ea580c"),
          border-col: rgb("f97316"),
        )
        #v(4.5pt)
        #card(
          "IMU 6-DoF MPU-6050 (I2C1 & EXTI13)",
          (
            [Gyro Z đo trực tiếp vận tốc góc quay ωz (0x68)],
            [Ngắt EXTI13 (PC13) báo Data Ready 1 kHz],
            [Triệt tiêu sai số trôi trượt bánh khi vào cua gấp],
          ),
          head-bg: rgb("ca8a04"),
          border-col: rgb("eab308"),
        )
        #v(4.5pt)
        #card(
          "GIAO DIỆN & ĐO PIN LiPo (GPIO & ADC1)",
          (
            [Nút bấm START (PA15) & MODE (PB5) pull-up 10k],
            [Cầu phân áp 100k/33k đo điện áp Pin LiPo (PA4)],
            [Cảnh báo điện áp thấp ngưỡng an toàn 6.6 V],
          ),
          head-bg: rgb("475569"),
          border-col: rgb("64748b"),
        )
      ]
    ],

    // CỘT 2: KHỐI XỬ LÝ TRUNG TÂM (MCU STM32F411)
    [
      #block(
        stroke: 1.4pt + rgb("0284c7"),
        radius: 5pt,
        fill: rgb("f0f9ff"),
        inset: 6pt,
        width: 100%,
      )[
        #align(center)[#text(size: 11pt, weight: "bold", fill: rgb("0369a1"))[2. KHỐI XỬ LÝ TRUNG TÂM (STM32F411CEU6)]]
        #v(4pt)
        #card(
          "PHẦN CỨNG STM32F411 (BLACK PILL V3.1)",
          (
            [100 MHz Cortex-M4F (Single-Precision FPU)],
            [Bộ nhớ: 512 KB Flash | 128 KB SRAM],
            [TIM2 32-bit: 4 kênh PWM 20 kHz đồng bộ pha (PA0..PA3)],
            [TIM3 & TIM4: Bộ đếm phần cứng Encoder Mode TI12],
            [ADC1 12-bit SAR: Lấy mẫu kênh đôi siêu tốc 2.4 MSPS],
            [I2C1 400 kHz (Pull-up 4.7 kΩ) & USART1 115200 bps],
            [Mạch nạp SWD & cổng USB-C DFU tiêu chuẩn],
          ),
          head-bg: rgb("0369a1"),
          border-col: rgb("0284c7"),
          text-size: 8.8pt,
        )
        #v(6pt)
        #card(
          "KIẾN TRÚC FIRMWARE THỜI GIAN THỰC",
          (
            [Ngắt Timer 1 kHz (TIM1 ISR, T_budget < 350 µs):
              - Cập nhật Odometry vi sai & Ước lượng vị trí (x, y, θ)
              - Tích phân con quay hồi chuyển Gyro Z (ωz)],
            [Vòng điều khiển Vận tốc PID Bánh xe (200 Hz):
              - Feed-forward: V_ff = Kv·v + Ks (Bù ma sát tĩnh/động)],
            [Vòng bám quỹ đạo Pure Pursuit & ToF Re-align (50 Hz):
              - Lookahead thích ứng: Ld = clamp(7.5 + 0.18·v, 7.5, 12 cm)
              - Cân tâm hành lang vách chữ U qua cặp ToF ±45°],
            [Tầng phòng vệ Safety Guard: Phanh khẩn cấp < 80 ms],
          ),
          head-bg: rgb("1e293b"),
          border-col: rgb("334155"),
          text-size: 8.5pt,
        )
      ]
    ],

    // CỘT 3: KHỐI CHẤP HÀNH & GIAO TIẾP (4 Ô)
    [
      #block(
        stroke: 1.2pt + rgb("f43f5e"),
        radius: 5pt,
        fill: rgb("fff1f2"),
        inset: 6pt,
        width: 100%,
      )[
        #align(center)[#text(size: 10.5pt, weight: "bold", fill: rgb("be123c"))[3. KHỐI CHẤP HÀNH & GIAO TIẾP]]
        #v(4pt)
        #card(
          "DRIVER CẦU H KÉP DRV8833",
          (
            [Cấu trúc Dual N-Channel DMOS (Rds = 360 mΩ)],
            [Dòng định mức: 1.5 A RMS / kênh (Peak 2.0 A)],
            [Điều khiển PWM 20 kHz & nSLEEP (PA5) bảo vệ],
            [Chế độ hãm: Slow Decay phanh tích cực tức thì],
            [Tụ lọc Low-ESR 100µF || 100nF dập Back-EMF],
          ),
          head-bg: rgb("be123c"),
          border-col: rgb("f43f5e"),
        )
        #v(2.5pt)
        #align(center)[
          #text(size: 8.2pt, weight: "bold", fill: rgb("be123c"))[▼ OUT1..OUT4 (Dòng Động Lực Động Cơ)]
        ]
        #v(2.5pt)
        #card(
          "2x ĐỘNG CƠ DC N20 & BÁNH XE",
          (
            [Hộp số kim loại 1:30 (500 RPM @ 6V)],
            [Bánh xe cao su đúc: Ø32 mm (r = 1.6 cm)],
            [Tụ gốm MLCC 100 nF dập tia lửa chổi than],
            [Tốc độ cực đại: 83.8 cm/s @ 6V | An toàn: 28 cm/s],
          ),
          head-bg: rgb("1e293b"),
          border-col: rgb("475569"),
        )
        #v(4.5pt)
        #card(
          "MODULE BLUETOOTH HC-05 (UART1)",
          (
            [Giao tiếp USART1 TX/RX (PA9/PA10, 115200 bps)],
            [Nhận lệnh lái tay quét bản đồ ở Lượt 1],
            [Truyền dữ liệu đo xa Telemetry 50 Hz],
          ),
          head-bg: rgb("0284c7"),
          border-col: rgb("38bdf8"),
        )
        #v(4.5pt)
        #card(
          "ĐÈN BÁO TRẠNG THÁI (LED STATUS)",
          (
            [1x LED_STATUS tại chân PB10 (Chớp 1Hz)],
            [1x LED_PWR xanh lá báo nguồn 3.3V sẵn sàng],
          ),
          head-bg: rgb("475569"),
          border-col: rgb("94a3b8"),
        )
      ]
    ],
  ),

  // ----------------------------------------------------------
  // HÀNG DƯỚI: KHỐI NGUỒN CÁCH LY 2 MIỀN & STAR-GROUNDING
  // ----------------------------------------------------------
  [
    #block(
      stroke: 1.2pt + rgb("16a34a"),
      radius: 5pt,
      fill: rgb("f0fdf4"),
      inset: (x: 8pt, top: 5pt, bottom: 6pt),
      width: 100%,
    )[
      #align(center)[#text(size: 10.5pt, weight: "bold", fill: rgb("15803d"))[4. HỆ THỐNG NGUỒN CÁCH LY 2 MIỀN & STAR-GROUNDING TOPOLOGY (CHỐNG SỤT ÁP RESET MCU)]]
      #v(4pt)
      #grid(
        columns: (1fr, auto, 1fr, auto, 1.1fr, auto, 1fr, 1.1fr),
        column-gutter: 5pt,
        align: horizon,

        // 1. Pin LiPo
        card(
          "PIN LiPo 2S (7.4V)",
          (
            [7.4 V – 8.4 V (1000 mAh)],
            [Xả dòng tức thời 25 A],
            [Cực âm nối Star-GND],
          ),
          head-bg: rgb("b91c1c"),
          border-col: rgb("ef4444"),
          text-size: 8.2pt,
        ),

        // Mũi tên 1 -> 2
        text(size: 13pt, weight: "bold", fill: rgb("b91c1c"))[➔],

        // 2. P-MOSFET
        card(
          "P-MOSFET AO3401A",
          (
            [Chống ngược cực pin],
            [Rds = 44 mΩ (ΔV ≈ 44 mV)],
            [Thay Schottky sụt 0.5V],
          ),
          head-bg: rgb("047857"),
          border-col: rgb("10b981"),
          text-size: 8.2pt,
        ),

        // Mũi tên 2 -> 3
        text(size: 13pt, weight: "bold", fill: rgb("047857"))[➔],

        // 3. Buck MP1584
        card(
          "BUCK MP1584EN (5V/3A)",
          (
            [f = 1.5 MHz, Eff 92%],
            [L=4.7µH + C=22µF Tan],
            [Hạ áp 7.4V ➔ 5.0 V],
          ),
          head-bg: rgb("047857"),
          border-col: rgb("10b981"),
          text-size: 8.2pt,
        ),

        // Mũi tên 3 -> 4
        text(size: 13pt, weight: "bold", fill: rgb("0369a1"))[➔],

        // 4. LDO 3.3V
        card(
          "LDO 3.3V ONBOARD",
          (
            [RT9193 / ME6211],
            [5.0 V ➔ 3.3 V / 500mA],
            [Cấp rail siêu phẳng MCU],
          ),
          head-bg: rgb("0369a1"),
          border-col: rgb("0284c7"),
          text-size: 8.2pt,
        ),

        // 5. Star Grounding
        card(
          "STAR-GROUNDING",
          (
            [Tách Power & Logic GND],
            [Nối 1 điểm tại cực âm pin],
            [Triệt sụt áp reset MCU],
          ),
          head-bg: rgb("d97706"),
          border-col: rgb("f59e0b"),
          text-size: 8.2pt,
        ),
      )
    ]
  ]
)
