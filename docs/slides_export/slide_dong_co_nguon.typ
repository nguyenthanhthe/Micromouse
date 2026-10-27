#set page(
  paper: "presentation-16-9",
  margin: (x: 1.0cm, top: 0.7cm, bottom: 0.6cm),
  fill: rgb("ffffff"),
)

#set text(
  font: "Times New Roman",
  size: 10.2pt,
  fill: rgb("000000"),
  lang: "vi",
)

// Slide Header
#align(center)[
  #text(size: 17pt, weight: "bold")[HỆ THỐNG TRUYỀN ĐỘNG & QUẢN LÝ NGUỒN ĐIỆN]
  #v(1pt)
  #text(size: 10pt, style: "italic", fill: rgb("334155"))[Thiết kế phần cứng bảo vệ vi điều khiển và tối ưu hóa hiệu suất động lực học]
]

#v(8pt)

#grid(
  columns: (1fr, 1fr),
  column-gutter: 14pt,

  // ================= CỘT 1: HỆ TRUYỀN ĐỘNG =================
  [
    #block(
      stroke: 1.0pt + rgb("000000"),
      inset: 8pt,
      radius: 3pt,
      width: 100%,
      fill: rgb("ffffff"),
    )[
      #align(center)[#text(size: 11pt, weight: "bold")[1. KHỐI TRUYỀN ĐỘNG & DRIVER CẦU H]]
      #v(4pt)
      
      // Card 1.1: Động cơ N20
      #block(stroke: 0.5pt + rgb("666666"), inset: 6pt, radius: 2pt, width: 100%)[
        #text(weight: "bold")[A. Động cơ DC N20 & Encoder Tích Hợp]
        #v(3pt)
        #table(
          columns: (52%, 48%),
          stroke: 0.4pt + rgb("999999"),
          fill: rgb("ffffff"),
          inset: 3.5pt,
          align: (left, left),
          [Điện áp định mức / Vận tốc:], [6.0 V | 500 RPM (No-load)],
          [Tỷ số truyền hộp số kim loại:], [1 : 30],
          [Đĩa từ Encoder Hall:], [7 xung/vòng (PPR)],
          [Giải mã phần cứng TIM3/4 x4:], [840 xung / vòng bánh xe],
          [Độ phân giải dịch chuyển:], [0.12 mm/xung (Bánh Ø32 mm)],
        )
      ]

      #v(5pt)

      // Card 1.2: Driver DRV8833
      #block(stroke: 0.5pt + rgb("666666"), inset: 6pt, radius: 2pt, width: 100%)[
        #text(weight: "bold")[B. Driver Cầu H Kép MOSFET (DRV8833)]
        #v(3pt)
        #table(
          columns: (52%, 48%),
          stroke: 0.4pt + rgb("999999"),
          fill: rgb("ffffff"),
          inset: 3.5pt,
          align: (left, left),
          [Cấu trúc công tắc cầu H:], [Dual N-Channel DMOS],
          [Nội trở dẫn RDS(on):], [0.36 #math.Omega (tổng cầu cao + thấp)],
          [Dòng điện liên tục / Đỉnh:], [1.5 A RMS / 2.0 A peak mỗi kênh],
          [Tần số băm xung PWM:], [20 kHz (Center-aligned TIM2)],
          [Chế độ điều khiển hãm:], [Slow Decay (tiêu tán qua MOSFET)],
        )
      ]

      #v(5pt)

      // Card 1.3: Dập nhiễu
      #block(stroke: 0.5pt + rgb("666666"), inset: 6pt, radius: 2pt, width: 100%)[
        #text(weight: "bold")[C. Mạch Lọc Nhiễu Điện Từ & Xung Cảm Ứng (EMI)]
        #v(2pt)
        - *Tại chổi than động cơ:* Tụ gốm MLCC 100 nF dập tia lửa điện và xung cảm ứng cao tần trực tiếp tại 2 cực động cơ.
        - *Tại chân nguồn VM driver:* Tụ hóa Low-ESR 100 µF song song tụ gốm 100 nF dập xung phản hồi (inductive kickback) khi đảo chiều.
      ]
    ]
  ],

  // ================= CỘT 2: NGUỒN CÁCH LY =================
  [
    #block(
      stroke: 1.0pt + rgb("000000"),
      inset: 8pt,
      radius: 3pt,
      width: 100%,
      fill: rgb("ffffff"),
    )[
      #align(center)[#text(size: 11pt, weight: "bold")[2. QUẢN LÝ NGUỒN & PHÂN TÁCH MIỀN NĂNG LƯỢNG]]
      #v(4pt)

      // Card 2.1: Bảo vệ ngược cực
      #block(stroke: 0.5pt + rgb("666666"), inset: 6pt, radius: 2pt, width: 100%)[
        #text(weight: "bold")[A. Mạch Bảo Vệ Phân Cực Ngược (P-MOSFET)]
        #v(3pt)
        #table(
          columns: (52%, 48%),
          stroke: 0.4pt + rgb("999999"),
          fill: rgb("ffffff"),
          inset: 3.5pt,
          align: (left, left),
          [Linh kiện chuyển mạch:], [P-MOSFET AO3401A (SOT-23)],
          [Điện áp chịu đựng VDS:], [-30 V (Dòng liên tục Id = -4.0 A)],
          [Nội trở dẫn RDS(on):], [44 m#math.Omega (@ Vgs = -4.5 V)],
          [Sụt áp phân cực thuận:], [#math.Delta V = Id #math.times RDS(on) #math.approx 44 mV @ 1 A],
          [So sánh với Schottky:], [Tổn hao ~44 mW vs ~450 mW diode],
        )
      ]

      #v(5pt)

      // Card 2.2: Phân tách nguồn
      #block(stroke: 0.5pt + rgb("666666"), inset: 6pt, radius: 2pt, width: 100%)[
        #text(weight: "bold")[B. Phân Tách Hai Miền Nguồn (Power Domain Isolation)]
        #v(3pt)
        #table(
          columns: (45%, 55%),
          stroke: 0.4pt + rgb("999999"),
          fill: rgb("ffffff"),
          inset: 3.5pt,
          align: (left, left),
          [Miền Động Lực (Power):], [Pin LiPo 2S 7.4 V #math.arrow cấp trực tiếp VM cho DRV8833 và motor.],
          [Miền Logic (Digital/Sensors):], [LiPo 2S #math.arrow Buck MP1584EN 5.0 V / 3 A #math.arrow LDO 3.3 V cấp STM32, ToF, IMU.],
          [Tần số đóng ngắt Buck:], [1.5 MHz (cho độ gợn áp ripple nhỏ)],
        )
      ]

      #v(5pt)

      // Card 2.3: Ổn định logic
      #block(stroke: 0.5pt + rgb("666666"), inset: 6pt, radius: 2pt, width: 100%)[
        #text(weight: "bold")[C. Cơ Chế Ổn Định & Chống Sụt Áp Vi Điều Khiển]
        #v(2pt)
        - *Phân tách mặt mass:* Ground plane công suất và tín hiệu tách biệt, nối điểm chung tại cực âm nguồn pin để tránh vòng lặp ground.
        - *Chống Brown-out:* Tụ Tantalum đệm ngõ ra Buck MP1584EN duy trì ổn định rail 3.3 V khi dòng khởi động motor đạt đỉnh (I_stall 1.6 A).
      ]
    ]
  ]
)
