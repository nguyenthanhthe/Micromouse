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
  #text(size: 14.5pt, weight: "bold", fill: rgb("0f172a"))[ĐIỀU HƯỚNG MOTOR & ĐỘNG HỌC VI SAI (DIFFERENTIAL DRIVE)]
  #v(1pt)
  #text(size: 8.8pt, style: "italic", fill: rgb("475569"))[Phân tách vận tốc góc, bảng trạng thái cầu H DRV8833 và vòng lặp điều khiển kín Closed-Loop PI 1 kHz]
]

#v(4pt)

#grid(
  columns: (1fr, 1.15fr),
  column-gutter: 10pt,

  // ================= CỘT TRÁI: ĐỘNG HỌC & NGOẠI VI =================
  stack(
    spacing: 5pt,

    // KHỐI 1: ĐỘNG HỌC VI SAI
    block(
      stroke: 1pt + rgb("0284c7"),
      radius: 4pt,
      fill: rgb("f0f9ff"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("0369a1"))[1. Mô hình Động học Vi sai (Differential Kinematics)]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *Hệ phương trình phân tách:* Bộ bám đường sinh vận tốc dài $v$ và vận tốc góc $omega$, chia xuống 2 bánh:
      ]
      #v(2pt)
      #align(center)[
        #block(fill: rgb("ffffff"), stroke: 0.5pt + rgb("bae6fd"), radius: 3pt, inset: 4pt)[
          #text(size: 8.2pt, weight: "bold", fill: rgb("0369a1"))[
            $v_L = v - (omega dot L_("track")) / 2$ #h(1.5em) | #h(1.5em) $v_R = v + (omega dot L_("track")) / 2$
          ]
        ]
      ]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *Thông số cơ khí thật:* Vệt bánh xe $L_("track") = 7.2" cm"$, đường kính bánh $D = 3.2" cm"$.\
        • *Độ phân giải di chuyển:* Encoder 440 xung/vòng (chế độ đếm x4) $arrow.r 0.228" mm" \/ "xung"$, cho phép kiểm soát quỹ đạo cực mịn.
      ]
    ],

    // KHỐI 2: PHÂN BỔ NGOẠI VI STM32
    block(
      stroke: 1pt + rgb("059669"),
      radius: 4pt,
      fill: rgb("f0fdf4"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("047857"))[2. Phân bổ Ngoại vi Điều khiển STM32F411]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *5 chân OUTPUT điều khiển DRV8833:*
          - TIM2 (32-bit, 20 kHz): PA0/PA1 (IN1/IN2 Motor Trái), PA2/PA3 (IN3/IN4 Motor Phải).
          - PA5: nSLEEP (bật / tắt toàn bộ driver, tiết kiệm pin khi dừng đỗ).
        • *4 chân INPUT đọc Encoder vi sai:*
          - TIM3 (Chế độ Encoder Mode x4): PA6, PA7 (Kênh A, B Motor Trái).
          - TIM4 (Chế độ Encoder Mode x4): PB6, PB7 (Kênh A, B Motor Phải).
          - Đếm trực tiếp bằng phần cứng Timer, tiêu tốn 0% thời gian xử lý CPU!
      ]
    ],
  ),

  // ================= CỘT PHẢI: BẢNG CẦU H & VÒNG LẶP PI =================
  stack(
    spacing: 5pt,

    // KHỐI 3: BẢNG CHÂN TRỊ CẦU H DRV8833
    block(
      stroke: 1pt + rgb("be123c"),
      radius: 4pt,
      fill: rgb("fff1f2"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("be123c"))[3. Bảng Chân Trị Logic Cầu H MOSFET (DRV8833)]
      #v(2pt)
      #table(
        columns: (1.2fr, 1fr, 1fr, 1.8fr),
        align: (center, center, center, left),
        stroke: 0.5pt + rgb("fecdd3"),
        fill: (col, row) => if row == 0 { rgb("fecdd3") } else if row == 3 { rgb("ffe4e6") } else { rgb("ffffff") },
        [#text(size: 7.5pt, weight: "bold")[Chế độ]],
        [#text(size: 7.5pt, weight: "bold")[IN1]],
        [#text(size: 7.5pt, weight: "bold")[IN2]],
        [#text(size: 7.5pt, weight: "bold")[Tác động động cơ]],

        [#text(size: 7.2pt)[Tiến]], [#text(size: 7.2pt)[PWM]], [#text(size: 7.2pt)[0]], [#text(size: 7.2pt)[Quay thuận theo Duty Cycle]],
        [#text(size: 7.2pt)[Lùi]], [#text(size: 7.2pt)[0]], [#text(size: 7.2pt)[PWM]], [#text(size: 7.2pt)[Quay nghịch theo Duty Cycle]],
        [#text(size: 7.2pt, weight: "bold", fill: rgb("b91c1c"))[Phanh]], [#text(size: 7.2pt, weight: "bold")[1]], [#text(size: 7.2pt, weight: "bold")[1]], [#text(size: 7.2pt, weight: "bold", fill: rgb("b91c1c"))[Active Brake (Ngắn mạch dập quán tính)]],
        [#text(size: 7.2pt)[Thả trôi]], [#text(size: 7.2pt)[0]], [#text(size: 7.2pt)[0]], [#text(size: 7.2pt)[Coast (Thả lỏng trục, quán tính trôi)]],
      )
      #v(1pt)
      #text(size: 7.3pt, style: "italic", fill: rgb("881337"))[
        *Điểm chốt:* Dùng Active Brake (IN1=IN2=1) khi gặp vạch đen để hãm dừng < 80 ms.
      ]
    ],

    // KHỐI 4: VÒNG LẶP KÍN CLOSED-LOOP PI
    block(
      stroke: 1pt + rgb("d97706"),
      radius: 4pt,
      fill: rgb("fffbeb"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("b45309"))[4. Vòng Lặp Kín Điều Khiển Tốc Độ (Closed-Loop PI 1 kHz)]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *Ngắt định thời TIM10 chu kỳ 1 ms (1000 Hz):*
          1. Lấy mẫu xung Timer Encoder $arrow.r$ Tính vận tốc thực tế $v_("meas") = (Delta "pulse" dot 0.228) / (0.001)$.
          2. So sánh với vận tốc đặt $v_("target")$ từ thuật toán bám quỹ đạo $arrow.r e(k) = v_("target") - v_("meas")$.
          3. Bộ tính toán PI: $u(k) = K_p dot e(k) + K_i dot sum e(k)$.
          4. Chia cho điện áp pin thực tế $V_("pin")$ (đo từ PA4) để bù trừ suy hao pin và ghi trực tiếp vào thanh ghi TIM2 CCR.
      ]
    ],
  )
)

#v(4pt)

// DÒNG TỔNG KẾT
#block(
  width: 100%,
  stroke: 0.8pt + rgb("0284c7"),
  radius: 3pt,
  fill: rgb("f0f9ff"),
  inset: (x: 6pt, y: 3.5pt),
)[
  #align(center)[
    #text(size: 8pt, weight: "bold", fill: rgb("0369a1"))[KHÉP KÍN PHẦN CỨNG: ]
    #text(size: 7.8pt, fill: rgb("0c4a6e"))[Phần cứng Timer Encoder đếm xung độc lập + Cầu H MOSFET dập phanh tích cực + Ngắt PI 1 kHz bù điện áp pin tạo thành hệ điều khiển vận tốc chính xác tuyệt đối.]
  ]
]
