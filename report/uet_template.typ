// ==============================================================================
// MẪU BÁO CÁO UET (Typst) — phỏng theo uet-graduation-latex của Lê Duy Quang
// Quy chuẩn trình bày:
//   - Times New Roman 13pt, chữ thường, đen tuyền; leading 0.75em; thụt đầu dòng 1cm
//   - A4, lề trái 3.0cm, phải 2.0cm, trên 2.5cm, dưới 2.5cm
//   - Bìa có khung viền đôi (lề trái 2.5cm), không đánh số trang
// Cách dùng trong main.typ:
//   #show: uet_report.with(...)   // bìa + phần mở đầu (đánh số i, ii, iii...)
//   ...
//   #show: mainmatter             // các chương (đánh số 1, 2, 3...)
//   ...
//   #show: backmatter             // kết luận, tài liệu tham khảo (tiêu đề không đánh số)
// ==============================================================================

#let uet-blue = rgb("#002855")
#let body-font = "Times New Roman"

// Bảng số liệu dùng chung: chữ 10.5pt, hàng tiêu đề in đậm nền xám nhạt.
// Mặc định không ngắt trang giữa bảng; dùng #long-table-figure cho bảng nhiều trang.
#let data-table(columns: (), align: left, inset: (x: 5pt, y: 4pt), ..cells) = {
  let n = columns.len()
  let c = cells.pos()
  table(
    columns: columns,
    align: align,
    stroke: 0.5pt + luma(40),
    inset: inset,
    fill: (_, row) => if row == 0 { luma(228) },
    table.header(repeat: true, ..c.slice(0, n)),
    ..c.slice(n),
  )
}

// Bảng dài nhiều trang (vd. Bảng phân bổ chân GPIO): cho phép ngắt trang & lặp tiêu đề.
#let long-table-figure(caption: none, body) = {
  show figure.where(kind: table): set block(breakable: true)
  figure(kind: table, caption: caption, body)
}

// Số chương hiện tại, dùng để đánh số Hình/Bảng/Công thức theo chương.
#let chapter-number() = counter(heading).get().first()

#let cover-page(title, course, course_id, instructor, authors, year, repo: "https://github.com/nguyenthanhthe/Micromouse") = page(
  paper: "a4",
  margin: (top: 2cm, bottom: 2cm, left: 2.5cm, right: 2cm),
  numbering: none,
  header: none,
  footer: none,
)[
  #set par(first-line-indent: 0pt, justify: false, leading: 0.75em)
  // Khung viền đôi: nét ngoài 2.5pt, nét trong 0.8pt cách 4pt, nội dung lùi 1.0cm.
  #rect(width: 100%, height: 100%, stroke: 2.5pt + uet-blue, inset: 4pt)[
    #rect(width: 100%, height: 100%, stroke: 0.8pt + uet-blue, inset: 1.0cm)[
      #align(center)[
        #text(size: 13pt)[ĐẠI HỌC QUỐC GIA HÀ NỘI] \
        #text(size: 14pt, weight: "bold")[TRƯỜNG ĐẠI HỌC CÔNG NGHỆ] \
        #text(size: 13pt, weight: "bold")[KHOA ĐIỆN TỬ -- VIỄN THÔNG]
        #v(0.1cm)
        #line(length: 38%, stroke: 1pt + black)

        #v(0.5fr)
        #image("images/logo_uet.svg", width: 2.8cm)
        #v(0.5fr)

        #text(size: 16pt, weight: "bold")[BÁO CÁO BÀI TẬP LỚN]
        #v(0.15cm)
        #text(size: 13pt)[Môn học:] #text(size: 13pt, weight: "bold")[#upper(course)] \
        #text(size: 12pt)[Lớp học phần: #course_id]

        #v(0.6fr)
        #text(size: 13pt)[ĐỀ TÀI]
        #v(0.15cm)
        #block(width: 96%)[
          #set par(leading: 0.75em)
          #text(size: 16pt, weight: "bold")[#title]
        ]
        #v(0.8fr)
      ]

      #align(center)[
        #block(width: 100%)[
          #set align(left)
          #grid(
            columns: (auto, 1fr, auto),
            column-gutter: 0.35cm,
            row-gutter: 0.4cm,
            text(weight: "bold")[Giảng viên hướng dẫn:], grid.cell(colspan: 2)[#instructor],
            ..authors
              .enumerate()
              .map(((i, a)) => (
                if i == 0 { text(weight: "bold")[Sinh viên thực hiện:] } else { [] },
                [#a.name],
                [MSSV: #a.id],
              ))
              .flatten(),
            ..if repo != none {
              (
                text(weight: "bold")[Kho mã nguồn (Git):],
                grid.cell(colspan: 2)[
                  #box[#link(repo)[#text(size: 10pt, font: ("Consolas", "DejaVu Sans Mono"), hyphenate: false)[#repo]]]
                ],
              )
            } else { () },
          )
        ]
      ]

      #v(1.2fr)
      #align(center)[#text(size: 13pt, weight: "bold")[#year]]
    ]
  ]
]

#let uet_report(
  title: "",
  course: "NHẬP MÔN HỆ THỐNG NHÚNG",
  course_id: "",
  instructor: "",
  authors: (),
  year: "Hà Nội – 2026",
  repo: "https://github.com/nguyenthanhthe/Micromouse",
  body,
) = {
  set document(title: title, author: authors.map(a => a.name))

  // ---- Chữ và đoạn văn -------------------------------------------------------
  set text(
    font: body-font,
    size: 13pt,
    fill: rgb("#000000"),
    weight: "regular",
    lang: "vi",
    costs: (widow: 500%, orphan: 500%),
  )
  set par(
    justify: true,
    leading: 0.75em,
    spacing: 1.05em,
    first-line-indent: (amount: 1cm, all: true),
  )
  set list(indent: 1cm, body-indent: 0.4em)
  set enum(indent: 1cm, body-indent: 0.4em)
  show link: set text(hyphenate: false)

  // ---- Mã nguồn trích dẫn (inline & block C/C++) ----------------------------
  show raw.where(block: false): it => context {
    // Giữ nguyên cỡ chữ nhỏ bên trong sơ đồ vector CeTZ (< 9pt).
    if text.size >= 9pt {
      text(font: ("Consolas", "DejaVu Sans Mono"), size: calc.min(10pt, text.size * 0.82), it)
    } else {
      it
    }
  }
  show raw.where(block: true): it => block(
    width: 100%,
    fill: luma(247),
    stroke: (left: 2.5pt + uet-blue, rest: 0.4pt + luma(210)),
    radius: (right: 2pt),
    inset: (x: 8pt, y: 6pt),
    breakable: false,
  )[
    #set par(justify: false, leading: 0.52em, first-line-indent: 0pt)
    #set text(font: ("Consolas", "DejaVu Sans Mono"), size: 9.5pt)
    #it
  ]

  // ---- Tiêu đề các cấp -------------------------------------------------------
  set heading(numbering: none)
  show heading: set text(fill: rgb("#000000"), weight: "bold")
  show heading.where(level: 1): it => {
    pagebreak(weak: true)
    // Hình, bảng, công thức đánh số lại theo từng chương.
    counter(figure.where(kind: image)).update(0)
    counter(figure.where(kind: table)).update(0)
    counter(math.equation).update(0)
    v(0.4cm)
    align(center)[
      #set par(first-line-indent: 0pt, justify: false, leading: 0.75em)
      #text(size: 16pt, weight: "bold")[
        #if it.numbering != none [#upper(counter(heading).display(it.numbering)) \ ]
        #upper(it.body)
      ]
    ]
    v(0.4cm)
  }
  show heading.where(level: 2): set text(size: 14pt)
  show heading.where(level: 2): set block(above: 1.3em, below: 0.75em, sticky: true)
  show heading.where(level: 3): set text(size: 13pt)
  show heading.where(level: 3): set block(above: 1.1em, below: 0.65em, sticky: true)

  // ---- Hình, bảng, công thức --------------------------------------------------
  set figure(numbering: n => numbering("1.1", chapter-number(), n))
  set figure.caption(separator: [. ])
  show figure.where(kind: image): set figure(supplement: [Hình])
  show figure.where(kind: image): set block(breakable: false)
  show figure.where(kind: table): set figure(supplement: [Bảng])
  show figure.where(kind: table): set figure.caption(position: top)
  // Mặc định giữ bảng nguyên khối để tránh trang trống/mồ côi 1-2 dòng.
  show figure.where(kind: table): set block(breakable: false)
  show figure.caption: it => text(size: 11pt, style: "italic")[#it]
  show figure: set block(above: 1.0em, below: 1.0em)
  show table: set text(size: 10.5pt)
  show table: set par(justify: false, leading: 0.55em, first-line-indent: 0pt)
  show table.cell.where(y: 0): strong
  set math.equation(numbering: n => numbering("(1.1)", chapter-number(), n))
  show math.equation.where(block: true): set block(above: 1.0em, below: 1.0em)

  // ---- Mục lục ----------------------------------------------------------------
  show outline.entry.where(level: 1): it => if it.element.func() == heading {
    set text(weight: "bold")
    it
  } else {
    it
  }
  show outline: set par(first-line-indent: 0pt, leading: 0.32em, spacing: 0.28em)
  show outline.entry: set block(above: 0.24em, below: 0.24em)
  show outline.entry.where(level: 1): set block(above: 0.36em, below: 0.26em)

  // ---- Trang bìa (không đánh số) ---------------------------------------------
  cover-page(title, course, course_id, instructor, authors, year, repo: repo)

  // ---- Phần mở đầu: đánh số La Mã ở giữa chân trang ---------------------------
  set page(
    paper: "a4",
    margin: (top: 2.5cm, bottom: 2.5cm, left: 3cm, right: 2cm),
    numbering: "i",
    number-align: center,
  )
  counter(page).update(1)

  body
}

// Phần nội dung chính: chương được đánh số, trang đánh số Ả Rập từ 1,
// có tiêu đề chạy mảnh ở đầu các trang tiếp theo.
#let mainmatter(body) = {
  set heading(numbering: (..n) => {
    let p = n.pos()
    if p.len() == 1 { "Chương " + str(p.first()) } else { numbering("1.1.", ..p) }
  })
  set page(
    numbering: "1",
    number-align: center,
    header: context {
      let cur-page = here().page()
      let on-ch-start = query(heading.where(level: 1)).any(h => h.location().page() == cur-page)
      if not on-ch-start {
        let prev-chs = query(heading.where(level: 1).before(here()))
        let ch-title = if prev-chs.len() > 0 { prev-chs.last().body } else { [] }
        set par(first-line-indent: 0pt, justify: false)
        set text(size: 9pt, fill: luma(105))
        block(width: 100%, inset: (bottom: 3pt))[
          #grid(
            columns: (auto, 1fr),
            align: (left, right),
            [Nhập môn Hệ thống nhúng (ELT3240)],
            [#ch-title],
          )
          #v(-0.55em)
          #line(length: 100%, stroke: 0.4pt + luma(175))
        ]
      }
    },
  )
  counter(page).update(1)
  body
}

// Kết luận, tài liệu tham khảo: tiêu đề không đánh số, vẫn nằm trong mục lục.
#let backmatter(body) = {
  set heading(numbering: none)
  body
}
