#set page(
  paper: "presentation-16-9",
  margin: (x: 0.8cm, top: 0.6cm, bottom: 0.6cm),
  fill: rgb("ffffff"),
)

#set text(
  font: "Times New Roman",
  size: 9.5pt,
  fill: rgb("0f172a"),
  lang: "vi",
)

// Macro vẽ Header Slide
#align(center)[
  #text(size: 16pt, weight: "bold", fill: rgb("0f172a"))[SƠ ĐỒ NGUYÊN LÝ — CÁC CỤM MẠCH PHẦN CỨNG CỐT LÕI]
  #v(2pt)
  #text(size: 9.5pt, style: "italic", fill: rgb("475569"))[Trích xuất từ thiết kế KiCad All-in-One: Tối ưu bảo vệ, dập nhiễu công suất và điều khiển ngoại vi]
]

#v(8pt)

#grid(
  columns: (1fr, 1fr, 1fr),
  column-gutter: 10pt,

  // ================= CỤM 1: NGUỒN & BẢO VỆ =================
  block(
    stroke: 1.2pt + rgb("047857"),
    radius: 5pt,
    fill: rgb("f0fdf4"),
    inset: 8pt,
    width: 100%,
    clip: true,
  )[
    #block(
      width: 100%,
      fill: rgb("047857"),
      inset: (y: 4pt),
      align(center)[#text(size: 10pt, weight: "bold", fill: rgb("ffffff"))[1. MẠCH NGUỒN & BẢO VỆ (01_POWER)]]
    )
    #v(6pt)
    
    // Khung sơ đồ mạch khối
    #block(stroke: 0.8pt + rgb("10b981"), radius: 3pt, inset: 6pt, fill: rgb("ffffff"))[
      #align(center)[
        #text(size: 8.5pt, weight: "bold", fill: rgb("b91c1c"))[Pin LiPo 2S (7.4V)]
        #text(size: 8.5pt)[ ➔ ]
        #text(size: 8.5pt, weight: "bold", fill: rgb("047857"))[P-MOSFET AO3401A]
        #text(size: 8.5pt)[ ➔ ]
        #text(size: 8.5pt, weight: "bold", fill: rgb("0369a1"))[Buck MP1584]
      ]
      #v(2pt)
      #line(length: 100%, stroke: 0.5pt + rgb("cbd5e1"))
      #v(2pt)
      #text(size: 8.2pt, fill: rgb("334155"))[
        • *Chống cắm ngược pin:* P-MOSFET Q1 ($R_(d s) = 44" m"Omega$), sụt áp chỉ $Delta V approx 44" mV"$ (thay vì Schottky mất $0.45" V"$).\
        • *Hạ áp Logic:* Buck MP1584EN hạ $7.4" V" -> 5.0" V" / 3"A"$ ($f = 1.5" MHz"$, hiệu suất $92%$ ít nóng).\
        • *Đo điện áp Pin (PA4):* Cầu phân áp $100" k"Omega \/ 33" k"Omega$ (tỷ lệ $div 4.03$). Báo pin yếu khi pin $< 6.6" V"$.\
        • *Star-Grounding:* Mass công suất & mass tín hiệu tách rời, quy tụ 1 điểm tại cực âm pin.
      ]
    ]

    #v(5pt)
    #block(fill: rgb("ecfdf5"), stroke: 0.6pt + rgb("a7f3d0"), radius: 3pt, inset: 5pt)[
      #text(size: 7.8pt, style: "italic", fill: rgb("065f46"))[
        *Điểm chốt kỹ thuật:* Bảo vệ vi điều khiển không bị sụt áp (Brown-out) và triệt tiêu tổn hao nhiệt.
      ]
    ]
  ],

  // ================= CỤM 2: CẦU H DRV8833 =================
  block(
    stroke: 1.2pt + rgb("be123c"),
    radius: 5pt,
    fill: rgb("fff1f2"),
    inset: 8pt,
    width: 100%,
    clip: true,
  )[
    #block(
      width: 100%,
      fill: rgb("be123c"),
      inset: (y: 4pt),
      align(center)[#text(size: 10pt, weight: "bold", fill: rgb("ffffff"))[2. DRIVER CẦU H & DẬP NHIỄU (03_DRV)]]
    )
    #v(6pt)
    
    // Khung sơ đồ mạch khối
    #block(stroke: 0.8pt + rgb("f43f5e"), radius: 3pt, inset: 6pt, fill: rgb("ffffff"))[
      #align(center)[
        #text(size: 8.5pt, weight: "bold", fill: rgb("0369a1"))[TIM2 PWM (PA0..PA3)]
        #text(size: 8.5pt)[ ➔ ]
        #text(size: 8.5pt, weight: "bold", fill: rgb("be123c"))[DRV8833]
        #text(size: 8.5pt)[ ➔ ]
        #text(size: 8.5pt, weight: "bold", fill: rgb("1e293b"))[2x N20 Motor]
      ]
      #v(2pt)
      #line(length: 100%, stroke: 0.5pt + rgb("cbd5e1"))
      #v(2pt)
      #text(size: 8.2pt, fill: rgb("334155"))[
        • *Đồng bộ pha 100%:* 4 kênh PWM nằm trọn trên cùng Timer 32-bit TIM2 ($20" kHz"$), triệt tiêu lệch tần số.\
        • *Dập xung Back-EMF:* Cụm tụ bulk Low-ESR $100 mu"F" \/ / 100" nF"$ đặt sát chân VM dập điện áp ngược từ cuộn dây.\
        • *Tụ gốm 100 nF:* Hàn trực tiếp tại 2 cực động cơ dập tia lửa chổi than và nhiễu sóng cao tần.\
        • *Bảo vệ chân nSLEEP (PA5):* Nối tiếp trở $R_3 = 2.2" k"Omega$ chống điện áp pin dội ngược vào chân MCU.
      ]
    ]

    #v(5pt)
    #block(fill: rgb("fff1f2"), stroke: 0.6pt + rgb("fecdd3"), radius: 3pt, inset: 5pt)[
      #text(size: 7.8pt, style: "italic", fill: rgb("9f1239"))[
        *Điểm chốt kỹ thuật:* Chế độ hãm chủ động Slow Decay phanh tức thì, không bị trôi xe quán tính.
      ]
    ]
  ],

  // ================= CỤM 3: NGOẠI VI & CẢM BIẾN =================
  block(
    stroke: 1.2pt + rgb("0284c7"),
    radius: 5pt,
    fill: rgb("f0f9ff"),
    inset: 8pt,
    width: 100%,
    clip: true,
  )[
    #block(
      width: 100%,
      fill: rgb("0369a1"),
      inset: (y: 4pt),
      align(center)[#text(size: 10pt, weight: "bold", fill: rgb("ffffff"))[3. NGOẠI VI & BUS CẢM BIẾN (04_SENS)]]
    )
    #v(6pt)
    
    // Khung sơ đồ mạch khối
    #block(stroke: 0.8pt + rgb("38bdf8"), radius: 3pt, inset: 6pt, fill: rgb("ffffff"))[
      #align(center)[
        #text(size: 8.5pt, weight: "bold", fill: rgb("ea580c"))[4x ToF (I2C1)]
        #text(size: 8.5pt)[ | ]
        #text(size: 8.5pt, weight: "bold", fill: rgb("ca8a04"))[MPU-6050]
        #text(size: 8.5pt)[ | ]
        #text(size: 8.5pt, weight: "bold", fill: rgb("b91c1c"))[ITR1502 Line]
      ]
      #v(2pt)
      #line(length: 100%, stroke: 0.5pt + rgb("cbd5e1"))
      #v(2pt)
      #text(size: 8.2pt, fill: rgb("334155"))[
        • *Giải quyết xung đột I2C:* Cả 4 cảm biến ToF trùng địa chỉ `0x29`. Dùng 4 chân GPIO (PB12..PB15) nối XSHUT bật tuần tự và đổi địa chỉ thành `0x30..0x33`.\
        • *Bus I2C Fast-mode:* Trở kéo pull-up $R_5 \/ R_6 = 4.7" k"Omega$ ngoài, đảm bảo xung nhịp $400" kHz"$ chuẩn xác.\
        • *Đóng cắt LED dò vạch:* Cực Catot nối qua N-MOSFET Q2 (PA8 điều khiển) bật/tắt theo chu kỳ quét.\
        • *Encoder Mode TI12:* Đọc trực tiếp phần cứng TIM3/TIM4 giải phóng $100%$ tải tính toán CPU.
      ]
    ]

    #v(5pt)
    #block(fill: rgb("f0f9ff"), stroke: 0.6pt + rgb("bae6fd"), radius: 3pt, inset: 5pt)[
      #text(size: 7.8pt, style: "italic", fill: rgb("0369a1"))[
        *Điểm chốt kỹ thuật:* Tối ưu số chân pinout vi điều khiển và quét dữ liệu cảm biến thời gian thực.
      ]
    ]
  ],
)
