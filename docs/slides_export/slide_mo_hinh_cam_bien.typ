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
  #text(size: 14.5pt, weight: "bold", fill: rgb("0f172a"))[BỐ TRÍ CẢM BIẾN & CHIẾN LƯỢC PHÒNG VỆ AN TOÀN]
  #v(1pt)
  #text(size: 8.8pt, style: "italic", fill: rgb("475569"))[Mô hình hình học 4 cảm biến Laser ToF VL53L0X và 2 mắt dò vạch ITR1502 trên khung xe 9.3 × 8.2 cm]
]

#v(4pt)

#grid(
  columns: (1.2fr, 1fr),
  column-gutter: 10pt,

  // ================= CỘT TRÁI: HÌNH ẢNH MÔ HÌNH CẢM BIẾN =================
  block(
    stroke: 1pt + rgb("cbd5e1"),
    radius: 5pt,
    fill: rgb("f8fafc"),
    inset: 6pt,
    width: 100%,
  )[
    #block(
      width: 100%,
      fill: rgb("be123c"),
      inset: (y: 3.5pt),
      radius: 3pt,
      align(center)[#text(size: 9pt, weight: "bold", fill: rgb("ffffff"))[HÌNH HỌC VÙNG QUÉT KHÔNG GIAN (FOV 25° TOF & DÒ VẠCH BIÊN)]]
    )
    #v(4pt)

    #align(center)[
      #image("../../docs/slides_export/mo_hinh_cam_bien_xe.png", width: 92%)
    ]

    #v(3pt)
    #block(fill: rgb("f1f5f9"), stroke: 0.5pt + rgb("cbd5e1"), radius: 3pt, inset: 4pt)[
      #grid(
        columns: (1fr, 1fr, 1fr, 1fr),
        align: center,
        [#text(size: 7.8pt, weight: "bold", fill: rgb("b91c1c"))[ToF mũi: ±10°]],
        [#text(size: 7.8pt, weight: "bold", fill: rgb("0369a1"))[ToF hông: ±40°]],
        [#text(size: 7.8pt, weight: "bold", fill: rgb("047857"))[Dò vạch: 6.54 cm]],
        [#text(size: 7.8pt, weight: "bold", fill: rgb("4338ca"))[ToF: ≈ 50 mẫu/s]],
      )
    ]
  ],

  // ================= CỘT PHẢI: 3 LUẬN ĐIỂM KỸ THUẬT =================
  stack(
    spacing: 5pt,

    // KHỐI 1: TOF MŨI TRƯỚC
    block(
      stroke: 1pt + rgb("be123c"),
      radius: 4pt,
      fill: rgb("fff1f2"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("be123c"))[1. Cặp ToF Mũi Trước (±10°, FoV 25°): Nhận diện vật cản]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *Tia Laser hồng ngoại 940 nm:* Dải đo 30 – 1200 mm, góc chụm ±10° tập trung chùm tia thẳng về phía trước mũi xe.\
        • *Bỏ phiếu đa giả thuyết (Multi-Hypothesis):* Đối chiếu khoảng cách với 4 vị trí R1..R4, cần 3 mẫu liên tiếp ở 15–25 cm để xác thực vật cản.\
        • *Kích hoạt né tránh:* Nếu có khối ngẫu nhiên cản đường $->$ Ra lệnh rẽ nhánh kịp thời.
      ]
    ],

    // KHỐI 2: TOF CHÉO 45 ĐỘ
    block(
      stroke: 1pt + rgb("0284c7"),
      radius: 4pt,
      fill: rgb("f0f9ff"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("0369a1"))[2. Cặp ToF Chéo Hai Bên (±40°, FoV 25°): Cân tâm hành lang]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *Đo cự ly vách chữ U:* Đo đồng thời khoảng cách tới vách trái (dL) và vách phải (dR).\
        • *Vòng lặp Re-alignment (100 Hz):* Tính độ lệch tâm $Delta d = d_L - d_R$ và bù trừ góc lái $Delta theta$, giữ xe luôn chạy chính giữa hành lang an toàn.\
        • *Triệt tiêu trôi Odometry:* Bù sai số trượt vi sai tích lũy từ bánh xe cơ học.
      ]
    ],

    // KHỐI 3: DÒ VẠCH ITR1502
    block(
      stroke: 1pt + rgb("059669"),
      radius: 4pt,
      fill: rgb("f0fdf4"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("047857"))[3. Cặp Mắt Dò Vạch ITR1502 (Span 6.54 cm): Phanh khẩn cấp (chưa hàn)]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *Tầng bảo vệ an toàn (Safety Guard):* Đặt cách mặt sàn 4.0 mm, đọc phản xạ quang học mép ngoài bằng ADC1 (2.4 MSPS).\
        • *Phanh khẩn cấp tích cực:* Khi xe chớm lẹm ra vạch biên đen $->$ ngắt xung PWM, hãm động cơ. Sẽ bật trong firmware sau khi hàn và hiệu chuẩn.\
        • *Bảo toàn điểm số:* Triệt tiêu nguy cơ bị trừ điểm đè vạch (-5đ/lần) và bảo vệ xe không rơi khỏi sàn.
      ]
    ],
  )
)

#v(4pt)

// DÒNG TỔNG KẾT
#block(
  width: 100%,
  stroke: 0.8pt + rgb("be123c"),
  radius: 3pt,
  fill: rgb("fff1f2"),
  inset: (x: 6pt, y: 3.5pt),
)[
  #align(center)[
    #text(size: 8pt, weight: "bold", fill: rgb("9f1239"))[Ý NGHĨA PHẦN CỨNG: ]
    #text(size: 7.8pt, fill: rgb("4c0519"))[Bố trí góc cảm biến hình học chuẩn xác giúp giải quyết trọn vẹn bài toán định vị không gian thời gian thực mà không cần LiDAR đắt tiền, nặng nề.]
  ]
]
