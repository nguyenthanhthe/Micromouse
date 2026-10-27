#set page(
  paper: "presentation-16-9",
  margin: (x: 0.8cm, top: 0.5cm, bottom: 0.4cm),
  fill: rgb("ffffff"),
)

#set text(
  font: "Times New Roman",
  size: 8.8pt,
  fill: rgb("0f172a"),
  lang: "vi",
)

// Header Slide
#align(center)[
  #text(size: 14.5pt, weight: "bold", fill: rgb("0f172a"))[THAY ĐỔI XUNG PWM NHƯ THẾ NÀO? (MOTOR SPEED MODULATION)]
  #v(1pt)
  #text(size: 8.8pt, style: "italic", fill: rgb("475569"))[Nguyên lý điều chế độ rộng xung 20 kHz trên Timer 2 STM32F411 và cơ chế bù trừ sụt áp pin thời gian thực]
]

#v(4pt)

// ================= KHỐI TRÊN: SƠ ĐỒ DẠNG SÓNG PWM & ĐIỆN ÁP TRUNG BÌNH =================
#block(
  stroke: 1pt + rgb("cbd5e1"),
  radius: 5pt,
  fill: rgb("f8fafc"),
  inset: 6pt,
  width: 100%,
)[
  #grid(
    columns: (1.4fr, 1fr),
    column-gutter: 10pt,
    [
      #block(width: 100%, fill: rgb("0284c7"), inset: (y: 3pt), radius: 2pt, align(center)[
        #text(size: 8.2pt, weight: "bold", fill: rgb("ffffff"))[DẠNG SÓNG XUNG ĐIỀU RỘNG (PWM WAVEFORM TẠI f = 20 kHz)]
      ])
      #v(3pt)
      // Minh họa dạng sóng
      #align(center)[
        #block(stroke: 0.6pt + rgb("94a3b8"), fill: rgb("ffffff"), radius: 3pt, inset: 5pt)[
          #grid(
            columns: (1fr, 1fr),
            align: center,
            [
              #text(size: 7.8pt, weight: "bold", fill: rgb("b91c1c"))[Duty = 40% (Chạy chậm / Ôm cua)]\
              #text(size: 7.2pt, fill: rgb("475569"))[Ton = 20 µs | Toff = 30 µs]\
              #text(size: 7.5pt, weight: "bold", fill: rgb("0f172a"))[V_tb = 40% × 8.0V = 3.2V]
            ],
            [
              #text(size: 7.8pt, weight: "bold", fill: rgb("047857"))[Duty = 80% (Bứt tốc đoạn thẳng)]\
              #text(size: 7.2pt, fill: rgb("475569"))[Ton = 40 µs | Toff = 10 µs]\
              #text(size: 7.5pt, weight: "bold", fill: rgb("0f172a"))[V_tb = 80% × 8.0V = 6.4V]
            ]
          )
        ]
      ]
    ],
    [
      #block(width: 100%, fill: rgb("475569"), inset: (y: 3pt), radius: 2pt, align(center)[
        #text(size: 8.2pt, weight: "bold", fill: rgb("ffffff"))[ĐIỆN ÁP TRUNG BÌNH ĐẶT VÀO MOTOR]
      ])
      #v(3pt)
      #block(stroke: 0.6pt + rgb("94a3b8"), fill: rgb("ffffff"), radius: 3pt, inset: 5pt)[
        #text(size: 7.8pt, fill: rgb("1e293b"))[
          Cuộn cảm động cơ N20 ($L approx 1.2" mH"$) đóng vai trò mạch lọc thông thấp tích phân xung:\
        ]
        #align(center)[
          #text(size: 8.5pt, weight: "bold", fill: rgb("0284c7"))[
            $V_("tb") = (t_("on") / T) dot V_("pin") = "Duty (%)" dot V_("pin")$
          ]
        ]
        #text(size: 7.3pt, style: "italic", fill: rgb("64748b"))[
          *Tần số f = 20 kHz (T = 50 µs):* Cao hơn dải tần nghe của tai người (< 20 kHz), loại bỏ hoàn toàn tiếng rít chói tai của cuộn dây motor.
        ]
      ]
    ]
  )
]

#v(4pt)

// ================= KHỐI DƯỚI: 3 CỘT THÔNG SỐ CỐT LÕI =================
#grid(
  columns: (1fr, 1fr, 1fr),
  column-gutter: 8pt,

  // CỘT 1: ĐỘ RỘNG XUNG
  block(
    stroke: 1pt + rgb("0284c7"),
    radius: 4pt,
    fill: rgb("f0f9ff"),
    inset: 6pt,
    width: 100%,
  )[
    #text(size: 8.8pt, weight: "bold", fill: rgb("0369a1"))[1. Độ Rộng Xung (Duty Cycle)]
    #v(2pt)
    #text(size: 7.8pt, fill: rgb("1e293b"))[
      • *Thời gian BẬT ($t_("on")$):* Quyết định điện áp hiệu dụng đưa vào motor.\
      • *Thanh ghi TIM2_CCR:* Giá trị từ $0 -> 5000$ tương ứng độ rộng $0% -> 100%$.\
      • *Bù trừ điện áp Pin (PA4):* Bộ PI tính điện áp cần cấp $u(k)$, sau đó chia tỷ lệ theo $V_("pin")$ thực tế đo từ ADC:
      $ "CCR" = 5000 dot (u(k) / V_("pin")) $
      Khi pin yếu ($8.4" V" -> 7.0" V"$), CCR tự động tăng để giữ vận tốc ổn định.
    ]
  ],

  // CỘT 2: TẦN SỐ XUNG
  block(
    stroke: 1pt + rgb("059669"),
    radius: 4pt,
    fill: rgb("f0fdf4"),
    inset: 6pt,
    width: 100%,
  )[
    #text(size: 8.8pt, weight: "bold", fill: rgb("047857"))[2. Tần Số Xung (Frequency = 20 kHz)]
    #v(2pt)
    #text(size: 7.8pt, fill: rgb("1e293b"))[
      • *Công thức cấu hình Timer:*
      $ f_("PWM") = f_("clock") / ((P S C + 1)(A R R + 1)) $
      • *Cấu hình trên STM32F411:*
        - Xung clock Timer: $100" MHz"$.
        - Prescaler ($P S C$): $0$ (chạy hết tốc độ).
        - Auto-Reload ($A R R$): $4999$ ($5000$ bước).
        $ arrow.r f = 100" MHz" / 5000 = 20" kHz" $.
      • *Lợi ích:* Triệt tiêu tiếng ồn âm thanh, dòng điện liên tục ít gợn mô-men xoắn.
    ]
  ],

  // CỘT 3: BIÊN ĐỘ XUNG
  block(
    stroke: 1pt + rgb("d97706"),
    radius: 4pt,
    fill: rgb("fffbeb"),
    inset: 6pt,
    width: 100%,
  )[
    #text(size: 8.8pt, weight: "bold", fill: rgb("b45309"))[3. Biên Độ Xung (Voltage Amplitude)]
    #v(2pt)
    #text(size: 7.8pt, fill: rgb("1e293b"))[
      • *Biên độ đỉnh ($V_("peak"$)):* Do điện áp pin LiPo 2S quyết định ($7.4" V" -- 8.4" V"$).\
      • *Không đổi được bằng phần mềm:* Vi điều khiển Black Pill chỉ cấp xung logic $3.3" V"$ kích van cổng MOSFET của cầu H DRV8833.\
      • *Bảo vệ sụt áp (Brown-out):* Khi động cơ khởi động, dòng tức thời kéo áp pin sụt $Delta V$. Mạch tách nhánh và tụ Low-ESR 100 µF giữ điện áp cấp cho MCU không bị reset.
    ]
  ],
)

#v(4pt)

// DÒNG TỔNG KẾT
#block(
  width: 100%,
  stroke: 0.8pt + rgb("059669"),
  radius: 3pt,
  fill: rgb("f0fdf4"),
  inset: (x: 6pt, y: 3.5pt),
)[
  #align(center)[
    #text(size: 8pt, weight: "bold", fill: rgb("047857"))[KẾT LUẬN KỸ THUẬT: ]
    #text(size: 7.8pt, fill: rgb("064e3b"))[PWM 20 kHz với độ phân giải 5000 bước kết hợp thuật toán bù sụt áp pin qua ADC1 (PA4) giúp robot duy trì vận tốc chính xác tuyệt đối suốt thời gian thi đấu.]
  ]
]
