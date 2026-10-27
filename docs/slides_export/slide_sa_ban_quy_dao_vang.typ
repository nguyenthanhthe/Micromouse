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
  #text(size: 14.5pt, weight: "bold", fill: rgb("0f172a"))[BÀI TOÁN SA BÀN & QUỸ ĐẠO VÀNG (GOLDEN PATH)]
  #v(1pt)
  #text(size: 8.8pt, style: "italic", fill: rgb("475569"))[Quy hoạch đường chạy tối ưu cho 17 vật cản tĩnh bằng thuật toán Dijkstra + String-Pulling trên sa bàn 180 × 120 cm]
]

#v(4pt)

#grid(
  columns: (1.2fr, 1fr),
  column-gutter: 10pt,

  // ================= CỘT TRÁI: HÌNH ẢNH MÔ PHỎNG SA BÀN =================
  block(
    stroke: 1pt + rgb("cbd5e1"),
    radius: 5pt,
    fill: rgb("f8fafc"),
    inset: 6pt,
    width: 100%,
  )[
    #block(
      width: 100%,
      fill: rgb("0284c7"),
      inset: (y: 3.5pt),
      radius: 3pt,
      align(center)[#text(size: 9pt, weight: "bold", fill: rgb("ffffff"))[MÔ PHỎNG QUỸ ĐẠO THỰC TẾ TRÊN SA BÀN CHỮ U (180 × 120 cm)]]
    )
    #v(4pt)

    #align(center)[
      #image("../../sim/out/golden_path.png", width: 92%)
    ]

    #v(3pt)
    #block(fill: rgb("f1f5f9"), stroke: 0.5pt + rgb("cbd5e1"), radius: 3pt, inset: 4pt)[
      #grid(
        columns: (1fr, 1fr, 1fr, 1fr),
        align: center,
        [#text(size: 7.8pt, weight: "bold", fill: rgb("0369a1"))[Chiều dài: ~420 cm]],
        [#text(size: 7.8pt, weight: "bold", fill: rgb("047857"))[Vận tốc: 28 cm/s]],
        [#text(size: 7.8pt, weight: "bold", fill: rgb("b91c1c"))[Thời gian: ~15 s]],
        [#text(size: 7.8pt, weight: "bold", fill: rgb("d97706"))[Tốc độ: +37.5đ]],
      )
    ]
  ],

  // ================= CỘT PHẢI: 3 LUẬN ĐIỂM KỸ THUẬT =================
  stack(
    spacing: 5pt,

    // KHỐI 1: QUY HOẠCH TĨNH
    block(
      stroke: 1pt + rgb("0284c7"),
      radius: 4pt,
      fill: rgb("f0f9ff"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("0369a1"))[1. Quy hoạch quỹ đạo tĩnh (Dijkstra + String-Pulling)]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *Biết trước 17 vật cản tĩnh:* Quỹ đạo vàng được giải toán tối ưu trên máy tính trước giờ thi, nạp sẵn mảng tọa độ Waypoints ($1" cm"$/điểm) vào Flash STM32F411.\
        • *Biên an toàn hình học:* Bán kính né vật cản $R_(s a f e) = 6.5" cm"$ (thân xe rộng $8.2" cm"$).\
        • *Bo mượt góc cua:* Bán kính cua tối thiểu $R_c = 12" cm"$ phù hợp vi sai, chống giật khựng.
      ]
    ],

    // KHỐI 2: VẬN TỐC & BÁM ĐƯỜNG
    block(
      stroke: 1pt + rgb("059669"),
      radius: 4pt,
      fill: rgb("f0fdf4"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("047857"))[2. Tối ưu vận tốc hành trình ($v = 28" cm/s"$)]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *Động cơ N20 1:30:* Tốc độ tối đa $83.8" cm/s"$ ($600" RPM"$). Nhóm chọn chạy ở $33\%$ công suất ($v = 28" cm/s"$) để triệt tiêu trượt bánh cao su khi cua gấp.\
        • *Gia tốc ly tâm:* Khống chế $a_n = v^2 / R_c approx 0.65" m/s"^2$, giữ tâm xe luôn bám chính xác.\
        • *Thời gian chạy:* $t approx 15" giây" arrow.r$ Đoạt tối đa điểm thưởng tốc độ ($+37.5" điểm"$).
      ]
    ],

    // KHỐI 3: XỬ LÝ KHỐI NGẪU NHIÊN
    block(
      stroke: 1pt + rgb("d97706"),
      radius: 4pt,
      fill: rgb("fffbeb"),
      inset: 6pt,
      width: 100%,
    )[
      #text(size: 8.8pt, weight: "bold", fill: rgb("b45309"))[3. Xử lý bất định: 4 Kịch bản ngẫu nhiên ($R_1..R_4$)]
      #v(2pt)
      #text(size: 7.8pt, fill: rgb("1e293b"))[
        • *Vật cản thứ 18:* Bốc thăm 1 trong 4 vị trí ($R_1..R_4$). Nếu khối rơi vào quỹ đạo vàng, ToF mũi trước sẽ phát hiện ở cự ly $25" cm"$.\
        • *Nhánh rẽ dự phòng (Sub-branch):* Vi điều khiển tự động chuyển sang đường né phụ tính sẵn, không cần giải toán lại từ đầu, bảo toàn tài nguyên CPU.
      ]
    ],
  )
)

#v(4pt)

// DÒNG TỔNG KẾT THANG ĐIỂM
#block(
  width: 100%,
  stroke: 0.8pt + rgb("6366f1"),
  radius: 3pt,
  fill: rgb("eef2ff"),
  inset: (x: 6pt, y: 3.5pt),
)[
  #align(center)[
    #text(size: 8pt, weight: "bold", fill: rgb("3730a3"))[MỤC TIÊU THANG ĐIỂM KỊCH KHUNG (272.5 / 275 ĐIỂM): ]
    #text(size: 7.8pt, fill: rgb("1e1b4b"))[Vượt 17 khối tĩnh (+170đ) + Khối ngẫu nhiên (+15đ) + Về đích (+40đ) + Chạy sạch (+10đ) + Tốc độ 15s (+37.5đ)]
  ]
]
