// ==============================================================================
// UET TYPST REPORT TEMPLATE — PHỎNG THEO UET-GRADUATION-LATEX (LÊ DUY QUANG)
// Thiết kế dành cho Báo cáo môn học & Đồ án tốt nghiệp tại Trường ĐH Công nghệ (UET)
// ==============================================================================

#let uet_report(
  title: "THIẾT KẾ VÀ CHẾ TẠO ROBOT MICROMOUSE TỰ HÀNH GIẢI MÊ CUNG VÀ NÉ VẬT CẢN",
  course: "NHẬP MÔN HỆ THỐNG NHÚNG",
  course_id: "2627I_ELT3240_1",
  instructor: "TS. Phạm Đức Quang",
  authors: (
    (name: "Nguyễn Thanh Thế", id: "24022911"),
    (name: "Phạm Quốc Hưng", id: "24022877"),
    (name: "Nguyễn Tài Đức", id: "24021737"),
  ),
  year: "Hà Nội — 2026",
  body,
) = {
  // Cấu hình ngôn ngữ và font chữ chuẩn học thuật: Times New Roman, Regular, Màu Đen, Size 14pt
  set text(
    font: "Times New Roman",
    size: 14pt,
    fill: rgb("#000000"),
    weight: "regular",
    lang: "vi",
  )

  // Cấu hình ngắt trang và tiêu đề chương
  show heading.where(level: 1): it => {
    pagebreak(weak: true)
    v(0.8cm)
    align(center)[
      #text(size: 17pt, weight: "bold", fill: rgb("#000000"))[
        #upper(it.body)
      ]
    ]
    v(0.6cm)
  }

  show heading.where(level: 2): it => {
    v(0.5cm)
    text(size: 15pt, weight: "bold", fill: rgb("#000000"))[#it]
    v(0.3cm)
  }

  show heading.where(level: 3): it => {
    v(0.4cm)
    text(size: 14pt, weight: "bold", fill: rgb("#000000"))[#it]
    v(0.2cm)
  }

  // Cấu hình đoạn văn thụt đầu dòng 1cm, giãn dòng chuẩn học thuật 1.35 - 1.4
  set par(
    justify: true,
    leading: 0.95em,
    first-line-indent: 1cm,
  )

  // Định dạng bảng và hình ảnh
  show figure.caption: it => [
    #v(0.2cm)
    #text(size: 12pt, style: "italic", fill: rgb("#000000"))[
      #it
    ]
  ]

  // ============================================================================
  // TRANG BÌA NGOÀI CÓ KHUNG VIỀN ĐÔI CHUẨN UET
  // ============================================================================
  set page(
    paper: "a4",
    margin: (top: 2cm, bottom: 2cm, left: 2.5cm, right: 2cm),
    header: none,
    footer: none,
  )

  // Vẽ khung viền đôi nghệ thuật UET
  rect(
    width: 100%,
    height: 100%,
    stroke: 2.5pt + rgb("#002855"), // Viền ngoài đậm xanh UET
    inset: 4pt,
  )[
    #rect(
      width: 100%,
      height: 100%,
      stroke: 0.8pt + rgb("#002855"), // Viền trong mảnh
      inset: (x: 1.2cm, top: 1.2cm, bottom: 1.2cm),
    )[
      #align(center)[
        #text(size: 13pt, weight: "bold")[ĐẠI HỌC QUỐC GIA HÀ NỘI]\
        #text(size: 14pt, weight: "bold")[TRƯỜNG ĐẠI HỌC CÔNG NGHỆ]\
        #v(0.2cm)
        #line(length: 40%, stroke: 1pt + black)
        
        #v(2.5cm)
        #text(size: 14pt, weight: "bold")[BÁO CÁO BÀI TẬP LỚN MÔN HỌC]\
        #v(0.2cm)
        #text(size: 16pt, weight: "bold", fill: rgb("#002855"))[#upper(course)]\
        #text(size: 12pt, style: "italic")[Lớp học phần: #course_id]\
        
        #v(1.8cm)
        #text(size: 13pt)[ĐỀ TÀI:]\
        #v(0.3cm)
        #text(size: 17pt, weight: "bold")[#title]\
        
        #v(2.5cm)
      ]

      #align(left)[
        #grid(
          columns: (1fr, 1.2fr),
          gutter: 0.8cm,
          [
            #text(weight: "bold")[Giảng viên hướng dẫn:]\
            #instructor
          ],
          [
            #text(weight: "bold")[Sinh viên thực hiện:]\
            #for a in authors [
              #a.name #h(0.3cm) -- #h(0.3cm) #a.id\
            ]
          ]
        )
      ]

      #v(1fr)
      #align(center)[
        #text(size: 13pt, weight: "bold")[#year]
      ]
    ]
  ]

  // ============================================================================
  // CẤU HÌNH TRANG NỘI DUNG (ĐÁNH SỐ TRANG TỪ ĐÂY)
  // ============================================================================
  set page(
    paper: "a4",
    margin: (top: 2.5cm, bottom: 2.5cm, left: 3cm, right: 2cm),
    header: context {
      let page_number = counter(page).get().first()
      if page_number > 1 [
        #grid(
          columns: (1fr, auto),
          align: (left, right),
          [#text(size: 9pt, style: "italic")[Báo cáo môn học: #course -- Nhóm Micromouse]],
          [#text(size: 9pt, style: "italic")[UET -- ĐHQGHN]],
        )
        #v(-0.2cm)
        #line(length: 100%, stroke: 0.5pt + luma(150))
      ]
    },
    footer: context {
      let page_number = counter(page).get().first()
      if page_number > 1 [
        #align(center)[#text(size: 11pt)[#page_number]]
      ]
    },
  )

  // Khởi tạo lại bộ đếm trang từ sau trang bìa
  counter(page).update(1)

  body
}
