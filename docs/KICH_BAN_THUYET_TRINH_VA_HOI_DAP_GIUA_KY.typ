#set page(
  paper: "a4",
  margin: (top: 2.2cm, bottom: 2.2cm, left: 2.2cm, right: 2.2cm),
  header: context {
    if here().page() > 1 [
      #grid(
        columns: (1fr, auto),
        align(left)[#text(size: 8pt, fill: rgb("64748b"), font: "Be Vietnam Pro")[Báo cáo Giữa kỳ: Hệ thống Robot Micromouse Tự hành — Nhóm 16]],
        align(right)[#text(size: 8pt, fill: rgb("64748b"), font: "Be Vietnam Pro")[GVHD: TS. Phạm Đức Quang]]
      )
      #line(length: 100%, stroke: 0.5pt + rgb("cbd5e1"))
    ]
  },
  footer: context {
    grid(
      columns: (1fr, auto),
      align(left)[#text(size: 8pt, fill: rgb("94a3b8"), font: "Be Vietnam Pro")[Đại học Công nghệ - ĐHQGHN | Môn Nhập môn Hệ thống nhúng]],
      align(right)[#text(size: 8pt, fill: rgb("94a3b8"), font: "Be Vietnam Pro")[Trang #here().page() / #counter(page).final().at(0)]]
    )
  }
)

#set text(
  font: "Be Vietnam Pro",
  size: 10pt,
  fill: rgb("0f172a"),
  lang: "vi",
  spacing: 120%
)

#set par(justify: true, leading: 0.72em)

// ============================================================
// STYLED MACROS
// ============================================================
#let slide-card(num, title, speaker, time, takeaway, script, actions, pitfall: none) = block(
  width: 100%,
  stroke: 1pt + rgb("e2e8f0"),
  radius: 6pt,
  fill: rgb("ffffff"),
  inset: 10pt,
  breakable: false,
  [
    #grid(
      columns: (auto, 1fr, auto),
      gutter: 8pt,
      align: (center + horizon, left + horizon, right + horizon),
      rect(fill: rgb("0f172a"), radius: 4pt, inset: (x: 8pt, y: 4pt))[
        #text(fill: white, weight: "bold", size: 9pt)[SLIDE #num]
      ],
      [
        #text(weight: "bold", size: 11pt, fill: rgb("0f172a"))[#title] \
        #text(size: 8.5pt, fill: rgb("64748b"), style: "italic")[Key Takeaway: #takeaway]
      ],
      rect(fill: rgb("f1f5f9"), stroke: 0.8pt + rgb("cbd5e1"), radius: 4pt, inset: (x: 6pt, y: 3pt))[
        #text(size: 8pt, weight: "bold", fill: rgb("334155"))[👤 #speaker | ⏱ #time]
      ]
    )
    #v(4pt)
    #line(length: 100%, stroke: 0.5pt + rgb("f1f5f9"))
    #v(2pt)
    #text(weight: "bold", size: 9pt, fill: rgb("0369a1"))[🎙 Lời thoại thuyết trình (Verbatim):] \
    #block(fill: rgb("f8fafc"), inset: (x: 8pt, y: 6pt), radius: 4pt, stroke: (left: 2.5pt + rgb("0284c7")))[
      #text(size: 9.2pt, style: "italic", fill: rgb("1e293b"))[#script]
    ]
    #grid(
      columns: (1fr, if pitfall != none { 1fr } else { 0fr }),
      gutter: 8pt,
      [
        #text(weight: "bold", size: 8.5pt, fill: rgb("15803d"))[👉 Thao tác & Chỉ hình:] \
        #text(size: 8.5pt, fill: rgb("334155"))[#actions]
      ],
      if pitfall != none [
        #text(weight: "bold", size: 8.5pt, fill: rgb("b91c1c"))[⚠️ Lưu ý / Tránh nói:] \
        #text(size: 8.5pt, fill: rgb("7f1d1d"))[#pitfall]
      ]
    )
  ]
)

#let qa-card(num, category, q, a, ref-code: none) = block(
  width: 100%,
  stroke: 1pt + rgb("fed7aa"),
  radius: 6pt,
  fill: rgb("fffaf5"),
  inset: 10pt,
  breakable: false,
  [
    #grid(
      columns: (auto, 1fr),
      gutter: 8pt,
      align: (center + top, left + top),
      rect(fill: rgb("c2410c"), radius: 4pt, inset: (x: 6pt, y: 3pt))[
        #text(fill: white, weight: "bold", size: 8.5pt)[CÂU #num]
      ],
      [
        #text(size: 8pt, weight: "bold", fill: rgb("ea580c"))[#upper(category)] \
        #text(weight: "bold", size: 10pt, fill: rgb("9a3412"))[#q]
      ]
    )
    #v(4pt)
    #block(fill: white, inset: 8pt, radius: 4pt, stroke: 0.8pt + rgb("ffedd5"))[
      #text(weight: "bold", size: 8.5pt, fill: rgb("15803d"))[💡 Trả lời chuẩn kỹ thuật:] \
      #text(size: 9pt, fill: rgb("1f2937"))[#a]
      #if ref-code != none [
        #v(3pt)
        #text(size: 8pt, fill: rgb("6b7280"), style: "italic")[📁 Minh chứng mã nguồn: #ref-code]
      ]
    ]
  ]
)

// ============================================================
// COVER & TITLE
// ============================================================
#align(center)[
  #text(size: 11pt, weight: "bold", fill: rgb("0284c7"))[ĐẠI HỌC CÔNG NGHỆ – ĐẠI HỌC QUỐC GIA HÀ NỘI] \
  #text(size: 9.5pt, fill: rgb("64748b"))[KHOA ĐIỆN TỬ VIỄN THÔNG — BỘ MÔN HỆ THỐNG NHÚNG]
  #v(8pt)
  #line(length: 60%, stroke: 1.5pt + rgb("0284c7"))
  #v(14pt)
  #text(size: 20pt, weight: "bold", fill: rgb("0f172a"))[KỊCH BẢN THUYẾT TRÌNH & BỘ CÂU HỎI PHẢN BIỆN BÁO CÁO GIỮA KỲ] \
  #v(6pt)
  #text(size: 13pt, weight: "medium", fill: rgb("0369a1"))[Đề tài: Thiết kế và Chế tạo Robot Tự hành Micromouse Né Vật Cản]
  #v(12pt)
  #rect(fill: rgb("f8fafc"), stroke: 1pt + rgb("cbd5e1"), radius: 6pt, inset: (x: 14pt, y: 8pt))[
    #grid(
      columns: (auto, auto, auto),
      gutter: 20pt,
      [#text(weight: "bold")[Nhóm thực hiện:] Nhóm 16],
      [#text(weight: "bold")[GVHD:] TS. Phạm Đức Quang],
      [#text(weight: "bold")[Hình thức:] Trực tuyến (Online) | #text(weight: "bold")[Thời lượng:] 15 Phút + 10 Phút Q&A]
    )
  ]
]

#v(10pt)

// ============================================================
// PHẦN 1: TỔNG QUAN & BẢNG TRUY NGUYÊN MÃ NGUỒN
// ============================================================
= PHẦN 1: BẢNG TRUY NGUYÊN MÃ NGUỒN THỰC TẾ (TRACEABILITY MATRIX)

Toàn bộ thông số, thuật toán và giải pháp trình bày trong 27 slide báo cáo đều được *trích xuất 100% từ mã nguồn thực tế* của dự án tại thư mục `firmware/` và `sim/`. Bảng dưới đây giúp nhóm bảo vệ tính trung thực và chiều sâu thực chiến trước hội đồng:

#table(
  columns: (1.2fr, 2.2fr, 2.6fr),
  stroke: 0.5pt + rgb("cbd5e1"),
  fill: (col, row) => if row == 0 { rgb("0f172a") } else if calc.even(row) { rgb("f8fafc") } else { white },
  align: (center + horizon, left + horizon, left + horizon),
  table.header(
    text(fill: white, weight: "bold", size: 8.5pt)[Slide báo cáo],
    text(fill: white, weight: "bold", size: 8.5pt)[Mô-đun mã nguồn (`firmware/`, `sim/`)],
    text(fill: white, weight: "bold", size: 8.5pt)[Hàm & Cấu trúc kỹ thuật đối chiếu]
  ),
  [Slide 5, 6\ Sa bàn & Điểm], [`sim/rules.py`\ `sim/arena.py`], [Hàm `score_run2()`, sa bàn $180 times 120$ cm, 17 vật cản tĩnh, phạt chạm $-10$đ, phạt vạch $-5$đ, thưởng tốc độ $(240-t)/6$.],
  [Slide 6\ Quỹ đạo vàng], [`sim/planner.py`\ `firmware/navigation/golden_path_data.c`], [Thuật toán Dijkstra lưới 2 cm + String-Pulling bo góc $R_c = 8$ cm. Mảng `k_path_pts[272]` nạp trực tiếp vào Flash STM32F411.],
  [Slide 7\ Vùng quét ToF], [`firmware/app/robot_config.h`\ `sim/sensors.py`], [Khẩu độ FoV $25 degree$, góc lắp $plus.minus 10 degree$ (mũi) và $plus.minus 45 degree$ (hông), sải mắt dò line $L_"span" = 6.54$ cm.],
  [Slide 10, 14\ Nguồn & Star-GND], [`hardware/Mircomouse.kicad_pcb`\ `hardware/Mircomouse.kicad_sch`], [P-MOSFET AO3401A ($R_"ds" = 44" m"Omega$), Buck MP1584EN hạ $5"V"$, tụ bulk Low-ESR $100 mu"F"$, tách 2 miền Power/Logic GND.],
  [Slide 12\ Gá N20 in 3D], [`N20_Gearbox_Bracket.stl`\ `N20_Spacer_6mm.step`], [Hốc lục giác âm giữ đai ốc M2, miếng lót dày đúng $6.0$ mm hạ đáy PCB xuống $3.9$ mm, đưa ITR1502 cách sàn đúng $2.4$ mm.],
  [Slide 15, 16\ I2C & Ngoại vi], [`firmware/bsp/bsp_i2c.c`\ `firmware/app/sensor_hub.c`], [I2C1 Fast-mode $400" kHz"$, đổi địa chỉ tuần tự 4 ToF qua chân `XSHUT` (PB12..PB15) thành `0x30..0x33`, UART HC-05 115200 bps.],
  [Slide 17, 18\ PWM 20kHz], [`firmware/bsp/bsp_tim.c`\ `firmware/control/control_task.c`], [TIM2 PWM 20 kHz (`PSC=0`, `ARR=4999`), thuật toán bù sụt áp pin thời gian thực: $"CCR" = 5000 times (u(k) / V_"pin")$.],
  [Slide 20, 22\ Kiến trúc lai C/C++], [`firmware/navigation/nav_bridge.h`\ `a_star_grid.hpp` / `cpp`], [Kiến trúc lai: C99 Bare-metal (Driver/Control) kết hợp C++17 A\* không heap (Dial bucket queue, `static union Scratch` 35 KB) qua cầu nối `extern "C"` `nav_bridge`.],
  [Slide 21\ FSM 7 trạng thái], [`firmware/app/app_fsm.h`\ `firmware/app/app_fsm.c`], [Enum `fsm_state_t`: `ARMED`, `START_DELAY`, `RUN`, `FINISHED`, `CALIBRATE`, `RECOVERY`, `MANUAL`. Xử lý 2 nút bấm START/MODE.],
  [Slide 22\ Né vật cản], [`firmware/control/pure_pursuit.c`\ `firmware/navigation/tof_ray.c`], [Pure pursuit nhìn trước $7.5 - 12$ cm, cơ chế bỏ phiếu 4 mẫu ToF liên tiếp ($120$ ms) để rẽ nhánh tránh vật cản ngẫu nhiên.],
  [Slide 23\ Ưu tiên ngắt], [`firmware/app/robot_config.h`\ `firmware/bsp/bsp_adc.c`], [Ngắt ADC Analog Watchdog cấp 0 (phanh khẩn cấp vạch sàn), ngắt TIM10 1 kHz cấp 1 (Odometry), I2C đặt Polling chống kẹt ISR.],
  [Slide 25\ Kiểm thử SIL], [`firmware/tools/host_sim.c`\ `firmware/tools/test_matrix.c`], [Ma trận 12 kịch bản `TC_HW_01`..`TC_SW_03` (trượt bánh 20%, lệch motor 10%, trôi gyro, ToF mất 3 mẫu), chạy $100%$ code C thật.]
)

#v(8pt)

// ============================================================
// PHẦN 2: KỊCH BẢN THUYẾT TRÌNH CHI TIẾT
// ============================================================
= PHẦN 2: KỊCH BẢN THUYẾT TRÌNH CHI TIẾT TỪNG SLIDE (27 SLIDES)

#slide-card(
  1,
  [Trang Bìa Đề Tài],
  [Thế (Trưởng nhóm)],
  [30 giây],
  [Khẳng định đề tài kỹ thuật cao, không phải xe đồ chơi dò line đơn thuần.],
  [Kính thưa thầy cô trong hội đồng và các bạn. Hôm nay, Nhóm 16 xin phép được báo cáo tiến độ giữa kỳ đồ án môn Nhập môn Hệ thống nhúng với đề tài: 'Thiết kế và chế tạo Robot tự hành Micromouse né vật cản'. Đề tài của chúng em giải quyết bài toán định vị chính xác và điều hướng tốc độ cao trong không gian hẹp trên nền tảng vi điều khiển STM32F411, cảm biến Laser ToF và hệ thống cơ khí in 3D tùy biến.],
  [Bật webcam rõ mặt ngang tầm mắt, kiểm tra mic headset chống ồn, share màn hình ở chế độ Fullscreen PDF (`Ctrl + L`). Chào hội đồng đĩnh đạc, tự tin.],
  pitfall: [Không đọc ê a từng chữ trên slide, không nói 'nhóm em làm xe dò line'.]
)

#slide-card(
  2,
  [Bảng Phân Công Công Việc],
  [Thế],
  [25 giây],
  [Phân công rõ ràng theo thế mạnh, thể hiện tinh thần làm việc nhóm chặt chẽ.],
  [Để dự án đạt độ tin cậy cao nhất, nhóm phân công nhiệm vụ theo 3 mảng độc lập nhưng phối hợp khép kín: Bạn Thanh Thế chịu trách nhiệm phân tích luật thi, thiết kế phần cứng, vẽ mạch PCB All-in-One và cụm gá in 3D; Bạn Quốc Hưng phụ trách hệ thống nguồn, mạch driver và thuật toán mô phỏng sa bàn; Bạn Tài Đức đảm nhiệm kiến trúc firmware bare-metal, hệ thống ngắt và giải thuật điều khiển bám đường.],
  [Chỉ tay giới thiệu từng thành viên tương ứng với cột trách nhiệm.],
  pitfall: [Tránh nói chung chung 'ai cũng làm tất cả'.]
)

#slide-card(
  3,
  [Engineering Process],
  [Thế],
  [30 giây],
  [Quy trình công nghiệp khép kín: Thiết kế -> Lập trình -> Kiểm thử đa tầng.],
  [Nhóm không tiếp cận theo lối mò mẫm thử sai trên phần cứng, mà tuân thủ quy trình kỹ thuật chuẩn gồm 3 giai đoạn: Giai đoạn 1 - Phân tích luật thi, tính toán động học và thiết kế mạch in 2 lớp trên KiCad; Giai đoạn 2 - Lập trình Bare-metal từ tầng BSP driver đến máy trạng thái; Giai đoạn 3 - Kiểm thử đa tầng: kiểm tra từng khối bằng bench.ino, kiểm thử áp lực 14 kịch bản lỗi trên host_sim trước khi nạp mạch thật.],
  [Chỉ theo 3 mũi tên quy trình trên slide từ trái sang phải.],
  pitfall: [Nhấn mạnh mạch đang ở bước hàn ráp và kiểm thử phần mềm đã xong $100%$.]
)

#slide-card(
  4,
  [Phần 1: Thiết Kế Hardware],
  [Thế],
  [15 giây],
  [Chuyển tiếp mạch lạc sang phần phần cứng.],
  [Sau đây, em xin phép đi sâu vào Phần 1: Phân tích bài toán sa bàn và Thiết kế phần cứng hệ thống.],
  [Chuyển slide dứt khoát, giọng nói tự tin.],
  pitfall: [Không dừng lại quá lâu ở slide chuyển mục.]
)

#slide-card(
  5,
  [Bài Toán & Luật Thi],
  [Thế],
  [45 giây],
  [Chiến lược cốt lõi: 'Độ chính xác và an toàn là số 1, tốc độ là số 2'.],
  [Mổ xẻ luật thi, nhóm phát hiện điểm cốt lõi: Sa bàn chữ U 180 x 120 cm có tới 17 vật cản tĩnh mang lại 170 điểm, vật ngẫu nhiên mang lại 15 điểm; trong khi án phạt chạm vật lên tới -10 điểm mỗi lần và chạm vạch biên phạt -5 điểm. Điểm tốc độ tối đa chỉ 37.5 điểm. Đi nhanh mà chạm 2 lần là mất sạch lợi thế. Do đó, triết lý thiết kế của nhóm là: 'Chính xác tuyệt đối quan trọng hơn tốc độ thuần túy'. Thân xe được tối ưu siêu gọn 9.3 x 8.2 cm, nhỏ hơn nhiều so với quy định 15 x 15 cm để dễ dàng luồn lách qua các khe hẹp 18 cm.],
  [Chỉ vào bảng điểm (+170, +15, -10) và kích thước xe 9.3 x 8.2 cm.],
  pitfall: [Không được quên nhấn mạnh khe hở hẹp nhất là 18 cm.]
)

#slide-card(
  6,
  [Sa Bàn & Quỹ Đạo Vàng (Golden Path)],
  [Thế],
  [50 giây],
  [Đường chạy tối ưu hóa toàn cục, khống chế gia tốc ly tâm chống trượt bánh.],
  [Dựa trên bản đồ ban tổ chức công bố, nhóm sử dụng thuật toán Dijkstra kết hợp String-Pulling trên máy tính để tìm ra 'Quỹ đạo vàng' dài 272 cm. Để chống trượt bánh khi vào cua gấp, chúng em khống chế vận tốc xe ở mức 28 cm/s (chỉ 33% công suất motor N20), giữ gia tốc ly tâm $a_n = v^2 / R_c approx 0.65" m/s"^2$. Xe hoàn thành bài thi trong 15 giây, vừa bảo toàn tuyệt đối không va chạm, vừa lấy trọn vẹn điểm thưởng tốc độ, hướng tới mục tiêu 272.5 / 275 điểm kịch khung.],
  [Chỉ vào đường cong quỹ đạo màu xanh lam trên sa bàn chữ U.],
  pitfall: [Nhớ con số: 272 cm chiều dài, 28 cm/s vận tốc, 15 giây hoàn thành.]
)

#slide-card(
  7,
  [Bố Trí Cảm Biến & Vùng Quét Quang Học],
  [Thế],
  [50 giây],
  [Tổ hợp 4 ToF Laser + 2 ITR1502 giải quyết trọn vẹn định vị không gian.],
  [Hệ thống cảm biến được bố trí theo hình học tối ưu: Cặp ToF mũi trước góc $plus.minus 10 degree$ tập trung chùm tia laser 940 nm về phía trước để nhận diện vật cản từ cự ly 25 cm; Cặp ToF chéo hai bên $plus.minus 45 degree$ đo đồng thời khoảng cách tới 2 vách chữ U để liên tục căn tâm xe giữa hành lang; Cuối cùng là 2 mắt dò vạch ITR1502 ở mép ngoài mũi xe với sải rộng 6.54 cm, đóng vai trò là tầng bảo vệ an toàn khẩn cấp cấp tốc khi chớm chạm vạch đen biên sàn.],
  [Chỉ vào nón quét quang học màu cam ($plus.minus 45 degree$), nón xanh ($plus.minus 10 degree$) và 2 chấm đỏ ITR1502.],
  pitfall: [Nhấn mạnh FoV chùm tia hẹp 25 độ chống dội tường.]
)

#slide-card(
  8,
  [Vì Sao Chọn Những Linh Kiện Này?],
  [Thế],
  [45 giây],
  [Tối ưu tỷ số Hiệu năng / Chi phí và độ tin cậy phần cứng.],
  [Mọi linh kiện đều có lý do kỹ thuật rõ ràng: Nhóm chọn STM32F411 100 MHz vì có FPU phần cứng và Timer 32-bit phát PWM 20 kHz cực chuẩn, vượt trội so với F103; Driver DRV8833 dùng cầu H MOSFET nội trở chỉ 0.36 Ohm, sụt áp dưới 0.1V, không bị sụt áp 2V gây nóng rát như L298N cũ; Cảm biến VL53L0X dùng tia Laser ToF đo trực tiếp thời gian bay của photon, hoàn toàn không phụ thuộc màu sắc vật cản như cảm biến hồng ngoại thường. Đặc biệt, nhóm kiên quyết không dùng cảm biến siêu âm Sonar vì búp sóng siêu âm quá rộng (30° - 60°) gây dội tường tạo tín hiệu giả, và tốc độ sóng âm quá chậm (343 m/s) không đáp ứng được tần số điều khiển xe ở tốc độ cao.],
  [Chỉ lướt nhanh qua bảng so sánh các cặp linh kiện (F411 vs F103, DRV8833 vs L298N).],
  pitfall: [Không đọc lại toàn bộ bảng, chỉ nhấn 3 linh kiện chủ chốt: MCU, Driver, ToF.]
)

#slide-card(
  9,
  [Sơ Đồ Khối Chức Năng],
  [Thế],
  [45 giây],
  [Cấu trúc 4 khối chuẩn kiến trúc nhúng, tách biệt tuyệt đối tín hiệu và công suất.],
  [Hệ thống được module hóa thành 4 khối chức năng: Khối 1 - Cảm biến & Tín hiệu vào thu thập dữ liệu; Khối 2 - Xử lý trung tâm STM32F411 điều phối thuật toán; Khối 3 - Chấp hành motor và giao tiếp Bluetooth; Khối 4 - Hệ thống nguồn cách ly 2 miền với kỹ thuật Star-Grounding. Các bus ngoại vi I2C, SPI, UART, ADC và PWM được phân định độc lập trên các chân vi điều khiển.],
  [Chỉ vào 4 khối lớn có viền đứt màu sắc khác nhau, đi theo luồng mũi tên từ trái sang phải.],
  pitfall: [Không cần đọc từng chân pinout nhỏ xíu trên slide.]
)

#slide-card(
  10,
  [Sơ Đồ Nguyên Lý - Cụm Phần Cứng Cốt Lõi],
  [Thế],
  [45 giây],
  [Giải pháp bảo vệ phần cứng: Chống cắm ngược, dập xung motor, bus I2C.],
  [Trên sơ đồ nguyên lý, nhóm giải quyết 3 bài toán phần cứng kinh điển: Thứ nhất, dùng P-MOSFET AO3401A chống cắm ngược cực pin với sụt áp chỉ 44 mV thay vì mất 0.45V như diode; Thứ hai, đặt cụm tụ Low-ESR 100 uF song song 100 nF sát chân nguồn driver DRV8833 để dập xung ngược Back-EMF từ cuộn dây động cơ; Thứ ba, dùng trở kéo pull-up 4.7 kOhm ngoài chuẩn xác giúp đường I2C chạy ổn định ở 400 kHz.],
  [Chỉ vào 3 cụm đóng khung: Nguồn, Driver cầu H, Ngoại vi cảm biến.],
  pitfall: [Nhấn mạnh dòng chữ đỏ 'Điểm chốt kỹ thuật' dưới chân mỗi cột.]
)

#slide-card(
  11,
  [Mạch PCB Tích Hợp All-In-One],
  [Thế],
  [35 giây],
  [Bo mạch 2 lớp 9.3 x 8.2 cm thiết kế trên KiCad, loại bỏ hoàn toàn dây nối lộn xộn.],
  [Toàn bộ mạch điện được tích hợp trên một bo mạch in PCB 2 lớp duy nhất kích thước 9.3 x 8.2 cm thiết kế bằng phần mềm KiCad. Mặt trên bố trí MCU cắm header tiện thay thế, các cổng cắm module ToF và Bluetooth. Mặt dưới bố trí cảm biến dò line và phủ đồng toàn bộ cho đường mass công suất riêng biệt. Thiết kế All-in-One giúp xe loại bỏ hoàn toàn tình trạng lỏng dây cắm khi xe rung lắc.],
  [Dùng con trỏ Spotlight khoanh vào 2 mặt bo mạch trên slide; cầm bo mạch PCB thật giơ sát vào camera 5 giây cho hội đồng quan sát.],
  pitfall: [Tự hào khẳng định mạch tự thiết kế và đã xuất file Gerber sẵn sàng gia công.]
)

#slide-card(
  12,
  [Cơ Cấu Gá N20 In 3D & Tiêu Cự Quang Học],
  [Thế],
  [50 giây],
  [In 3D DFM giải quyết đồng thời: Khóa cứng trục motor và căn chuẩn tiêu cự 2.4 mm.],
  [Đây là điểm sáng cơ khí của nhóm: Chúng em tự thiết kế in 3D cụm gá động cơ N20 gồm gá kẹp trên và miếng lót đáy. Gá kẹp có hốc lục giác âm ôm chặt ê-cu M2 chống tuột ren khi đảo chiều xe. Đặc biệt, miếng lót dày đúng 6.0 mm nâng động cơ, hạ sàn PCB xuống cách sàn 3.9 mm. Nhờ đó, mắt đọc ITR1502 hàn mặt đáy được căn đúng tiêu cự vàng 2.4 mm tới mặt sàn — đây là khoảng cách đạt độ nhạy cực đại SNR theo datasheet, giúp xe phát hiện vạch đen và kích hoạt ngắt phanh tức thời dưới 10 ms.],
  [Cầm cụm gá in 3D N20 và miếng lót 6mm thật giơ sát vào camera để chứng minh tính hoàn thiện cơ khí; dùng con trỏ chuột laser ảo chỉ vào số 2.4 mm.],
  pitfall: [Nhấn mạnh con số 2.4 mm là khoảng cách quang học tối ưu từ mắt đọc xuống sàn.]
)

#slide-card(
  13,
  [Phần 2: Nguyên Lý Hệ Thống],
  [Hưng (Phần cứng / Nguồn)],
  [15 giây],
  [Chuyển tiếp sang phần nguyên lý điện tử và phân tách nguồn.],
  [Tiếp theo, em xin phép trình bày Phần 2: Nguyên lý phân tách nguồn và điều khiển động lực của hệ thống.],
  [Chuyển giao quyền nói cho bạn phụ trách nguồn/nguyên lý.],
  pitfall: [Chuyển tiếp nhanh, dứt khoát.]
)

#slide-card(
  14,
  [Tách Nhánh Động Lực Và Logic (Star-Grounding)],
  [Hưng],
  [50 giây],
  [Giải pháp triệt tiêu sụt áp Brown-out gây sập nguồn vi điều khiển.],
  [Robot sử dụng một pack pin LiPo 2S 7.4V duy nhất nhưng chia thành 3 nhánh hoàn toàn độc lập: Nhánh động lực dòng lớn cấp thẳng cho DRV8833 kéo motor; Nhánh logic hạ áp 2 tầng qua Buck MP1584 hiệu suất 92% xuống 5V, sau đó qua LDO 3.3V siêu phẳng cấp riêng cho MCU và cảm biến; Nhánh đo áp pin qua cầu phân áp 100k/33k đưa về PA4 để cảnh báo pin yếu dưới 6.6V. Kỹ thuật Star-Grounding quy tụ 2 miền mass về duy nhất cực âm pin, triệt tiêu 100% hiện tượng sụt mass gây reset chip khi động cơ khởi động.],
  [Chỉ vào sơ đồ 3 nhánh rẽ từ viên pin LiPo và điểm Star-GND.],
  pitfall: [Giải thích rõ hạ áp 2 tầng: Buck 5V ít nóng, LDO 3.3V lọc phẳng nhiễu.]
)

#slide-card(
  15,
  [Tín Hiệu Vào Của Hệ Thống (GPIO Pinout)],
  [Hưng],
  [40 giây],
  [Tối ưu hóa từng chân GPIO trên STM32F411 Black Pill.],
  [Bảng phân bổ chân ngoại vi thể hiện sự tính toán chặt chẽ: 2 chân ADC PB0, PB1 đọc mắt dò line; 4 chân Timer PA6, PA7 và PB6, PB7 đọc 2 encoder chế độ 4x phần cứng; PA15 và PB5 dùng cho 2 nút bấm có trở kéo nội; PC13 nhận ngắt báo dữ liệu mới từ IMU; PB8, PB9 làm bus I2C chung; và PA10 nhận lệnh UART từ Bluetooth. Toàn bộ tài nguyên GPIO được khai thác tối đa mà không bị trùng lặp.],
  [Lướt qua các nhóm màu: Cảm nhận, Xử lý, Hành động.],
  pitfall: [Chỉ nêu các chân chính, không cần đọc hết từng dòng.]
)

#slide-card(
  16,
  [Lựa Chọn Giao Thức Truyền Thông],
  [Hưng],
  [40 giây],
  [Lý do chọn I2C và UART thay vì SPI: Tiết kiệm chân và đáp ứng đủ băng thông.],
  [Nhóm cân nhắc kỹ lưỡng giữa các chuẩn truyền thông: Chúng em dùng I2C cho toàn bộ 5 module cảm biến vì chỉ tốn đúng 2 chân PB8 và PB9, trong khi nếu dùng SPI sẽ tốn tới 8 chân (thêm 5 chân CS chọn chip). Tốc độ 400 kHz của I2C hoàn toàn đáp ứng chu kỳ lấy mẫu 50 Hz của ToF. Với Bluetooth, nhóm chọn UART 115200 bps qua PA9, PA10 vì truyền nhận độc lập bằng ngắt, độ trễ dưới 5 ms và hoàn toàn không lo nghẽn sóng Wi-Fi tại hội trường thi đấu.],
  [Chỉ vào 2 cột so sánh I2C và UART, nhấn vào ô 'Vì sao không dùng SPI'.],
  pitfall: [Nhấn mạnh I2C Fast-mode 400 kHz đủ băng thông cho 50 Hz ToF.]
)

#slide-card(
  17,
  [Điều Hướng Motor & Động Học Vi Sai],
  [Hưng],
  [45 giây],
  [Mô hình toán học điều khiển vi sai phân tách vận tốc dài và tốc độ góc.],
  [Xe chuyển động theo nguyên lý vi sai 2 bánh với vệt bánh $L = 7.2$ cm. Vận tốc đặt của bánh trái và bánh phải được tính toán theo công thức giải tích: $v_L, v_R = v plus.minus (omega times L) / 2$. Cầu H DRV8833 được điều khiển linh hoạt qua 4 chế độ: Tiến thẳng, Ôm cua vi sai, Quay tại chỗ khi đảo cực đối xứng, và đặc biệt là chế độ Phanh chủ động (Active Brake) bằng cách kích mức 1/1 hai chân van để ngắn mạch cuộn dây, dừng xe đứng bánh trong chưa đầy 80 ms.],
  [Chỉ vào công thức vi sai và hàng 'Phanh khẩn cấp' (Active Brake).],
  pitfall: [Nhắc chế độ hãm chủ động Slow Decay của DRV8833.]
)

#slide-card(
  18,
  [Thay Đổi Xung PWM Điều Khiển Motor],
  [Hưng],
  [45 giây],
  [Tần số 20 kHz êm ái và thuật toán bù sụt áp pin thời gian thực.],
  [Cấu hình Timer 2 phát xung PWM ở tần số 20 kHz với clock 100 MHz (`PSC=0`, `ARR=4999`), giúp xe chuyển động mượt mà và triệt tiêu tiếng rít khó chịu của động cơ. Điểm đặc sắc là thuật toán bù sụt áp pin thời gian thực: Điện áp hiệu dụng tỷ lệ thuận với điện áp pin. Định kỳ, ADC đọc điện áp pin qua PA4; khi pin sụt từ 8.4V xuống 7.0V, bộ điều khiển tự động tăng giá trị nạp thanh ghi `CCR` theo công thức: $"CCR" = 5000 times (u(k) / V_"pin")$, đảm bảo vận tốc xe luôn ổn định không bị đuối theo thời gian.],
  [Chỉ vào đồ thị chu kỳ xung $T = 50 mu"s"$ và công thức bù điện áp pin.],
  pitfall: [Nhấn mạnh công thức bù áp pin giúp xe giữ đúng tốc độ 28 cm/s.]
)

#slide-card(
  19,
  [Phần 3: Lập Trình Firmware],
  [Đức (Phần mềm / Điều khiển)],
  [15 giây],
  [Chuyển tiếp sang phần kiến trúc firmware và giải thuật điều khiển.],
  [Sau đây, em xin phép trình bày Phần 3: Kiến trúc Firmware thời gian thực và Giải thuật né vật cản trên vi điều khiển.],
  [Chuyển giao quyền nói cho bạn phụ trách phần mềm.],
  pitfall: [Chuyển tiếp nhanh, dứt khoát.]
)

#slide-card(
  20,
  [Kiến Trúc Firmware Lai (C & C++17)],
  [Đức],
  [45 giây],
  [Kiến trúc lai đỉnh cao: C99 Bare-metal điều khiển thời gian thực + C++17 giải thuật không heap.],
  [Toàn bộ firmware của xe được tổ chức theo kiến trúc lai (Hybrid Architecture) 5 tầng module hóa: Các tầng điều khiển phần cứng thời gian thực — từ Driver ngoại vi STM32, ngắt Timer 1 kHz, Odometry đến FSM — được viết bằng ngôn ngữ C99 Bare-metal thuần túy để đảm bảo tính tất định 100%. Riêng tầng Giải thuật tìm đường động được viết bằng C++17 theo chuẩn nhúng khắt khe: Không dùng Heap, Không Exception, Không Virtuals, chạy trên vùng nhớ tĩnh `static union Scratch` 35 KB qua ranh giới cầu nối `extern "C"` `nav_bridge`. Thiết kế này vừa tối ưu hóa sức mạnh toán học, vừa bảo toàn tính an toàn thời gian thực.],
  [Dùng con trỏ Spotlight lướt qua 5 khối từ thấp lên cao; nhấn mạnh ranh giới `extern "C"` giữa C và C++17.],
  pitfall: [Khẳng định C++17 không dùng heap (no-malloc), không lo phân mảnh RAM vi điều khiển.]
)

#slide-card(
  21,
  [Máy Trạng Thái FSM Điều Khiển Lượt Thi],
  [Đức],
  [50 giây],
  [Quản lý toàn bộ vòng đời thi đấu chỉ bằng 2 nút bấm và 1 đèn LED.],
  [Trong file `app_fsm.c`, xe được điều khiển qua máy trạng thái 7 state cực kỳ tinh gọn: Tại `ARMED`, xe nằm yên tự đo bias Gyro và học ngưỡng sáng sàn; Nhấn START ngắn, xe vào `START_DELAY` trễ 300 ms để tay trọng tài rời hẳn xe rồi mới chuyển sang `RUN` bám đường; Khi qua đích chuyển sang `FINISHED`. Nếu xe bị nhấc lên hoặc gặp sự cố, FSM lập tức chuyển sang `RECOVERY` ngắt động cơ để bảo vệ xe; người thi chỉ cần bấm START là xe tiếp tục chạy từ phân đoạn an toàn gần nhất.],
  [Chỉ theo các mũi tên chuyển trạng thái từ ARMED -> START_DELAY -> RUN -> FINISHED/RECOVERY.],
  pitfall: [Nhắc cơ chế 300 ms trễ rất thực tế giúp tay không làm lệch hướng xe lúc xuất phát.]
)

#slide-card(
  22,
  [Micromouse Né Vật Cản Hiệu Quả Như Thế Nào?],
  [Đức],
  [55 giây],
  [Tư duy phân tách tác vụ đỉnh cao: PC giải toán tĩnh, MCU bám đường và A\* C++ động trên chip.],
  [Nhóm giải quyết bài toán né vật cản bằng sự kết hợp thông minh giữa PC và MCU: Sa bàn và 17 vật cản tĩnh đã biết trước, nên 'Quỹ đạo vàng' dài 272 cm được tối ưu trước trên PC và nạp mảng tọa độ vào Flash. Khi xe chạy thực tế, vi điều khiển chỉ chạy thuật toán Pure Pursuit cực nhẹ để bám đường. Khi cụm ToF phát hiện vật cản ngẫu nhiên (bỏ phiếu xác thực 4 mẫu liên tiếp trong $120$ ms), xe lập tức đổi con trỏ sang đường vòng tránh đã nạp sẵn. Nếu đường vòng dự phòng vẫn bị chặn, giải thuật Dynamic A\* C++17 (`a_star_grid.cpp`) trên chip sẽ được kích hoạt trong Main Loop: sử dụng hàng đợi Dial Bucket Queue tìm đường thoát trong chưa đầy $15$ ms mà không tốn dù chỉ 1 byte RAM heap!],
  [Dùng chuột Spotlight chỉ vào 2 cột phân chia PC vs MCU, và nhấn vào hộp cơ chế Dial Bucket Queue của A\* C++.],
  pitfall: [Nhấn mạnh: A\* chỉ chạy trong Main Loop khi xe dừng trước vật cản, tuyệt đối không chạy trong ngắt 1 kHz.]
)

#slide-card(
  23,
  [Interrupt & Polling (Bảng Ưu Tiên Ngắt)],
  [Đức],
  [50 giây],
  [Thiết kế phân bổ thời gian thực: Đảm bảo phanh khẩn cấp không bao giờ bị trễ.],
  [Đây là thiết kế sống còn của hệ thống nhúng: Tác vụ phanh khẩn cấp dò line dùng ngắt ADC Watchdog với độ ưu tiên cao nhất Cấp 0 — chớm chạm vạch là ngắt PWM tức thời; Ngắt nhịp Timer 10 nhịp 1 kHz chạy Odometry có độ ưu tiên Cấp 1; Ngắt nhận Bluetooth USART1 cấp 3. Ngược lại, đọc I2C cảm biến ToF và IMU được đưa ra Polling ở vòng lặp chính. Lý do là vì nếu I2C bị kẹt bus trong hàm ngắt ISR, toàn bộ CPU sẽ bị treo và xe sẽ mất luôn cả phanh khẩn cấp. Phân bổ này bảo đảm an toàn phần cứng tối đa.],
  [Chỉ vào cột 'Ưu tiên' (Màu đỏ Cấp 0, Cam Cấp 1) và hàng Polling I2C.],
  pitfall: [Giải thích rõ tại sao I2C dùng Polling: Tránh treo chip trong ISR.]
)

#slide-card(
  24,
  [Phần 4: Mô Phỏng & Kiểm Thử],
  [Thế (hoặc cả nhóm)],
  [15 giây],
  [Chuyển tiếp sang phần kết quả kiểm chứng mô phỏng SIL.],
  [Sau đây, nhóm xin báo cáo kết quả kiểm chứng hệ thống trên môi trường mô phỏng Software-in-the-Loop.],
  [Chuyển slide, chuẩn bị trình bày số liệu thực nghiệm.],
  pitfall: [Tự tin khẳng định mô phỏng chạy mã nguồn thật.]
)

#slide-card(
  25,
  [Kết Quả Kiểm Thử (Host_sim 14/14 Matrix)],
  [Đức / Thế],
  [50 giây],
  [Ma trận kiểm thử 14 kịch bản lỗi đạt 100%, 4/4 vị trí ngẫu nhiên về đích an toàn.],
  [Nhóm đã xây dựng chương trình `host_sim.c` biên dịch chính xác các file mã nguồn C của firmware trên máy tính. Chúng em thiết lập Ma trận kiểm thử 14 kịch bản lỗi khắc nghiệt: trượt bánh xe 20%, lệch motor 10%, trôi bias gyro, ToF mất 3 mẫu liên tiếp, và vật cản tĩnh xê dịch $plus.minus 2$ cm. Kết quả thực nghiệm: $14/14$ kịch bản đều hoàn thành an toàn; cả 4 vị trí vật cản ngẫu nhiên bốc thăm xe đều tự chuyển nhánh và về đích xuất sắc. Toàn bộ logic điều khiển đã được kiểm chứng an toàn tuyệt đối trước khi nạp vào mạch thật.],
  [Chỉ vào con số lớn 14/14 kịch bản đạt và 4/4 vị trí ngẫu nhiên về đích.],
  pitfall: [Khẳng định đây là mô phỏng Software-in-the-Loop chạy code C thật chứ không phải hoạt hình.]
)

#slide-card(
  26,
  [Kế Hoạch Đến Ngày Thi & Quản Trị Rủi Ro],
  [Thế],
  [50 giây],
  [Lộ trình 6 bước rõ ràng và 4 kịch bản dự phòng rủi ro thực tế.],
  [Lộ trình từ nay đến ngày thi đấu được nhóm vạch ra cụ thể gồm 6 bước: Bước 1 - Hàn linh kiện và chạy `bench.ino` thử từng module; Bước 2 - Hiệu chuẩn ngưỡng cảm biến và hệ số PID trên xe thật; Bước 3 - Chạy thử trên sa bàn tự dựng; Bước 4 - Lượt 1 lái tay đo vị trí ngẫu nhiên; Bước 5 - Cập nhật đường chạy; Bước 6 - Lượt 2 xe tự hành tính điểm. Bốn rủi ro lớn nhất (ra vạch, vật ngẫu nhiên, sụt áp pin, kẹt xe) đều đã được nhóm lập trình sẵn các kịch bản đối phó tự động.],
  [Chỉ vào trục tiến độ 6 mốc và 4 kịch bản xử lý rủi ro ở chân slide.],
  pitfall: [Khẳng định nhóm đang bám sát $100%$ tiến độ đề ra.]
)

#slide-card(
  27,
  [Kết Luận & Cảm Ơn],
  [Thế],
  [25 giây],
  [Khép lại bài báo cáo mạch lạc, sẵn sàng bước vào phần phản biện.],
  [Tóm lại, Nhóm 16 đã hoàn thành trọn vẹn mục tiêu giai đoạn giữa kỳ: Làm chủ bài toán sa bàn, hoàn tất thiết kế PCB All-in-One, in 3D cụm cơ cấu và kiểm chứng an toàn 100% thuật toán trên môi trường mô phỏng. Chúng em xin chân thành cảm ơn thầy cô đã lắng nghe và rất mong nhận được những nhận xét, góp ý quý báu của hội đồng!],
  [Cả 3 thành viên đồng loạt bật webcam, mỉm cười tự tin, nói lời cảm ơn rõ ràng và sẵn sàng chuyển sang phần hỏi đáp trực tuyến.],
  pitfall: [Nở nụ cười tự tin, sẵn sàng chuyển sang phần hỏi đáp.]
)

#v(10pt)

// ============================================================
// PHẦN 3: BỘ 20 CÂU HỎI PHẢN BIỆN "HẠ GỤC HỘI ĐỒNG"
// ============================================================
= PHẦN 3: BỘ 35 CÂU HỎI PHẢN BIỆN CHUYÊN SÂU (DEFENSE HANDBOOK)


== MẢNG A: CƠ KHÍ CHÍNH XÁC, IN 3D & QUANG HỌC (4 CÂU)

#qa-card(
  1,
  [Cơ khí & Quang học],
  [Tại sao nhóm lại thiết kế miếng lót dày đúng 6.0 mm mà không phải kích thước khác? Con số 2.4 mm có ý nghĩa gì?],
  [Dạ thưa thầy, chiều dày miếng lót 6.0 mm được tính toán ngược từ đặc tính quang học của cảm biến dò line Everlight ITR1502:
1. Bán kính bánh xe Pololu là R = 16.0 mm (tiếp địa tại Z = 0). Tâm trục motor N20 được nâng lên cao độ Z = 16.0 mm.
2. Khi dùng miếng lót 6.0 mm đặt trên mặt bo mạch PCB dày 1.6 mm, cao độ mặt đáy của PCB được cố định chính xác ở mức Z = 3.9 mm.
3. Cảm biến ITR1502 hàn ở mặt đáy có chiều cao cơ học 1.5 mm. Khoảng cách từ thấu kính quang học xuống mặt sàn thi đấu sẽ đạt đúng:
   d = 3.9 - 1.5 = 2.4 mm.
Theo datasheet nhà sản xuất, dải làm việc tối ưu của ITR1502 là 1.5 - 3.5 mm và đạt độ nhạy cực đại (Peak Sensitivity / Tỷ số SNR lớn nhất) chính xác tại 2.4 mm. Miếng lót 6.0 mm giúp cố định mắt đọc ở đúng điểm làm việc hoàn hảo nhất, triệt tiêu nguy cơ đọc sai do ánh sáng môi trường.],
  ref-code: [hardware/3dmodels/N20_Spacer_6mm.step, Mircomouse.kicad_pcb]
)

#qa-card(
  2,
  [Cơ khí chính xác],
  [Gá in 3D của nhóm dùng công nghệ gì, vật liệu gì? Có sợ bị gãy hoặc rung rơ khi xe phanh khẩn cấp không?],
  [Dạ thưa thầy, gá N20 được in bằng công nghệ FDM độ phân giải 0.12 mm với vật liệu nhựa PETG (hoặc in SLA nhựa Tough Resin). Nhóm chọn PETG vì có độ bền va đập và chịu nhiệt độ cao hơn PLA, không bị biến dạng nhiệt khi vỏ hộp số motor nóng lên lúc chạy lâu. Thiết kế gá có 2 điểm chốt kỹ thuật:
1. Biên dạng lòng trong ôm khít 100% vỏ hộp số N20 (10 $times$ 12 mm), có gờ khóa chống vặn xoắn trục khi đảo chiều motor.
2. Hai tai bắt ốc M2 được vát hốc lục giác âm giữ chết đai ốc M2 bên trong, chống tuột ren tuyệt đối khi xe rung lắc ở tần số cao.],
  ref-code: [N20_Gearbox_Bracket.stl]
)

#qa-card(
  3,
  [Động học cơ cấu],
  [Khoảng cách từ tâm trục bánh xe tới mắt dò line là 4.87 cm có tác dụng gì về mặt động học?],
  [Dạ, khoảng cách từ trục bánh tới mắt dò $Delta X$ = 4.87 cm đóng vai trò là 'khoảng nhìn trước hình học' (Geometric Lookahead). Nếu đặt mắt đọc quá xa mũi (> 8 cm), khi xe quay vòng sẽ sinh ra sai số quét góc (Abbe error) làm xe nhận diện nhầm mép vạch lúc ôm cua. Ngược lại, nếu đặt mắt đọc quá gần bánh (< 2 cm), khi bánh chớm chạm vạch thì quán tính xe đã lao ra khỏi sàn thi đấu. Khoảng cách 4.87 cm kết hợp vận tốc 28 cm/s cho xe đúng 170 ms để phanh hãm ngược động cơ, dừng đứng bánh trước khi lốp xe kịp trượt ra khỏi biên sàn.],
  ref-code: [firmware/app/robot_config.h (`\#define NOSE_TO_AXLE_CM`)]
)

#qa-card(
  4,
  [Cân bằng trọng tâm],
  [Trọng tâm của xe được bố trí như thế nào? Xe có bị bốc đầu hoặc chúc mũi khi tăng tốc/phanh gấp không?],
  [Dạ, xe sử dụng cấu hình 3 điểm tiếp địa: 2 bánh dẫn động phía trước và 1 bánh bi cầu (Caster ball) phía đuôi xe tại X = -2.0 cm. Pin LiPo 2S là linh kiện nặng nhất (khoảng 50g) được đặt lùi về phía sau trục bánh xe, đưa trọng tâm toàn xe (Center of Gravity) nằm lùi về sau trục bánh khoảng 1.2 cm. Thiết kế này giúp trọng lực luôn đè lên cả bánh dẫn động và bánh bi cầu, triệt tiêu hoàn toàn hiện tượng bốc đầu khi đề-pa và không bị chúc mũi khi kích hoạt phanh khẩn cấp.],
  ref-code: [sim/robot.py (kinematics & center of mass)]
)


== MẢNG B: PHẦN CỨNG ĐIỆN TỬ, NGUỒN, PCB & CẢM BIẾN (9 CÂU)

#qa-card(
  5,
  [Bảo vệ nguồn],
  [Tại sao dùng P-MOSFET AO3401A chống cắm ngược pin mà không dùng Diode Schottky thông thường?],
  [Dạ thưa thầy, nếu dùng Diode (kể cả loại Schottky tốt nhất như SS34), độ sụt áp tối thiểu vẫn là 0.3 - 0.45 V. Ở dòng khởi động 1.5 A của 2 motor, diode tiêu tán công suất gần 0.7 W, tỏa nhiệt rất nóng và làm lãng phí dải điện áp hữu ích của pin LiPo. Trong khi đó, P-MOSFET AO3401A có nội trở dẫn $R_"ds(on)"$ chỉ 44 mOhm, độ sụt áp tính toán chỉ là:
   $Delta V$ = I $times$ $R_"ds"$ = 1.0 A $times$ 0.044 Ohm = 44 mV.
Sụt áp chỉ 44 mV hầu như không làm nóng mạch và bảo toàn trọn vẹn mức điện áp đầu vào cho mạch hạ áp Buck MP1584.],
  ref-code: [hardware/Mircomouse.kicad_sch (Sheet 01_POWER)]
)

#qa-card(
  6,
  [Chống nhiễu sụt áp],
  [Star-Grounding (Tiếp địa hình sao) là gì và tại sao mạch của em bắt buộc phải có?],
  [Dạ, trên robot có 2 miền mass: Mass công suất (dòng lớn xung nhiễu từ động cơ và driver DRV8833) và Mass tín hiệu (vi điều khiển STM32, cảm biến ToF, IMU). Khi động cơ khởi động hoặc đảo chiều đột ngột, dòng cảm ứng lớn chạy qua đường mass chung sẽ tạo ra sụt áp $Delta V$ = I $times$ R_trace, làm nhảy điện thế đất của chip dẫn tới vi điều khiển bị sập nguồn (Brown-out Reset). Star-Grounding là kỹ thuật đi 2 đường mass riêng biệt trên bo mạch PCB 2 lớp và chỉ chụm lại đúng 1 điểm duy nhất tại cực âm của giắc cắm pin LiPo, ngăn chặn triệt để dòng nhiễu motor chạy qua mạch logic.],
  ref-code: [hardware/Mircomouse.kicad_pcb (Net Power_GND vs Logic_GND)]
)

#qa-card(
  7,
  [Giao tiếp I2C],
  [Cả 4 cảm biến VL53L0X đều có địa chỉ mặc định là 0x29, làm sao em cắm chung 1 bus I2C mà không bị xung đột?],
  [Dạ thưa thầy, nhóm sử dụng quy trình tuần tự hóa chân điều khiển nguồn phần cứng XSHUT (Power-up Sequencing):
1. Lúc khởi động, STM32 kéo cả 4 chân XSHUT (nối với PB12, PB13, PB14, PB15) xuống mức LOW để đưa cả 4 chip VL53L0X vào chế độ tắt nguồn phần cứng (Hardware Standby).
2. Vi điều khiển kích chân XSHUT của cảm biến 1 lên HIGH, chip khởi động với địa chỉ mặc định 0x29. STM32 phát lệnh ghi vào thanh ghi `I2C_SLAVE__DEVICE_ADDRESS` đổi địa chỉ nó thành 0x30.
3. Tiếp tục lặp lại: bật XSHUT cảm biến 2 -> đổi thành 0x31; bật cảm biến 3 -> đổi thành 0x32; bật cảm biến 4 -> đổi thành 0x33.
Sau quy trình này, cả 4 cảm biến có 4 địa chỉ riêng biệt (0x30, 0x31, 0x32, 0x33) và giao tiếp độc lập trên cùng 1 bus I2C1.],
  ref-code: [firmware/drivers/vl53l0x.c (vl53l0x_init_all())]
)

#qa-card(
  8,
  [Tần số & Kéo bus],
  [Tại sao nhóm chọn điện trở kéo I2C là 4.7 kOhm? Nếu chọn 10 kOhm hoặc 1 kOhm thì có vấn đề gì?],
  [Dạ, việc chọn 4.7 kOhm dựa trên tiêu chuẩn I2C Fast-mode 400 kHz:
- Tổng điện dung ký sinh của đường mạch PCB và 4 chân cảm biến là C_bus khoảng 30 - 40 pF.
- Nếu chọn trở kéo quá lớn (10 kOhm): Hằng số thời gian RC quá lớn (tau = R $times$ C), sườn lên của xung bị lài (Rise time > 300 ns), vi điều khiển không nhận diện được mức 1 ở tần số 400 kHz, gây lỗi mất bit hoặc bus hang.
- Nếu chọn trở kéo quá nhỏ (1 kOhm): Dòng chìm I_OL khi chip kéo bus xuống mức 0 vượt quá giới hạn an toàn 3 mA của chân STM32, làm mức điện áp LOW (V_OL) bị đội lên cao hơn 0.4V, vi điều khiển không nhận diện được mức 0 hợp lệ và gây hao tổn năng lượng pin.
Do đó, 4.7 kOhm là giá trị tối ưu chuẩn công nghiệp cho bus I2C 400 kHz có 4 slave song song.],
  ref-code: [hardware/Mircomouse.kicad_sch (Sheet 02_SENSORS)]
)

#qa-card(
  9,
  [Driver động cơ],
  [Driver DRV8833 có ưu điểm gì so với L298N và TB6612? Mạch có cần thêm Diode dập xung ngoài không?],
  [Dạ thưa thầy, DRV8833 vượt trội hơn hẳn:
1. So với L298N: L298N dùng transistor BJT cổ điển, sụt áp trên cầu H lên tới 1.8 - 2.5 V. Với pin 7.4V, motor chỉ nhận được khoảng 5V và driver tỏa nhiệt cực lớn. DRV8833 dùng cấu trúc N-Channel DMOS có nội trở $R_"ds"$ chỉ 360 mOhm, sụt áp dưới 0.1V, hiệu suất > 95% và hoàn toàn không cần gắn tản nhiệt nhôm.
2. So với TB6612: DRV8833 có dải điện áp thấp từ 2.7V (chống sập khi pin yếu), có bảo vệ quá dòng nội tích hợp (Overcurrent Protection 2.0A) tự ngắt khi kẹt motor, và bảo vệ quá nhiệt (Thermal Shutdown).
3. Về diode dập xung: Cấu trúc DMOS của DRV8833 đã tích hợp sẵn các Diode ký sinh nội (Body Diodes) chịu được dòng dập xung cảm ứng ngược (Back-EMF). Nhóm chỉ cần đặt 1 tụ Low-ESR 100 $mu$F song song 100 nF sát chân VM là đủ lọc sạch nhiễu xung.],
  ref-code: [hardware/Mircomouse.kicad_sch (Sheet 03_ACTUATORS)]
)

#qa-card(
  10,
  [Đo áp pin & ADC SAR],
  [Mạch đo điện áp pin dùng phân áp 100k / 33k đưa vào PA4. Trở kháng nguồn R_in khoảng 24.8 kOhm có làm sai lệch bộ chuyển đổi ADC SAR 12-bit không?],
  [Dạ thưa thầy, tỉ lệ phân áp 100k / 33k chia điện áp pin tối đa 8.4V xuống mức:
   V_PA4 = 8.4V $times$ [33 / (100 + 33)] = 2.08V, nằm gọn trong dải điện áp tham chiếu ADC 0 - 3.3V.
Về mặt trở kháng:
Trở kháng Thevenin nhìn từ chân ADC là R_th = 100k // 33k = 24.8 kOhm. Theo Reference Manual RM0383 của STM32F411, để đạt độ phân giải 12-bit với R_th > 10 kOhm, tụ lấy mẫu nội C_ADC (khoảng 4 - 6 pF) cần thời gian sạc dài hơn. Nhóm xử lý triệt để bằng 2 biện pháp:
1. Phần cứng: Gắn song song với trở 33k một tụ gốm MLCC 100 nF. Tụ này đóng vai trò bể chứa điện tích (Charge Reservoir), cung cấp dòng nạp tức thì cho C_ADC mà không bị sụt áp.
2. Phần mềm: Cấu hình thời gian lấy mẫu ADC ở mức tối đa 480 chu kỳ clock ADC (T_sample = 480 / 12 MHz = 40 $mu$s), bảo đảm điện áp nạp đạt 99.99% trước khi bộ so sánh SAR chuyển đổi, sai số tuyệt đối dưới 0.5 LSB (~ 0.8 mV).],
  ref-code: [hardware/Mircomouse.kicad_sch, firmware/drivers/adc_battery.c]
)

#qa-card(
  11,
  [Tần số PWM động cơ],
  [Tại sao nhóm chọn tần số PWM động cơ là đúng 20 kHz mà không chọn 1 kHz, 5 kHz hay 50 kHz?],
  [Dạ thưa thầy, việc chọn tần số PWM 20 kHz dựa trên 3 tiêu chí vật lý và điều khiển:
1. Triệt tiêu tiếng rít âm học (Acoustic Noise): Tần số < 20 kHz (như 1 kHz - 16 kHz) nằm trong dải thính giác người (20 Hz - 20 kHz). Cuộn dây động cơ sẽ rung cơ học phát ra tiếng rít chói tai rất khó chịu. Tần số 20 kHz vượt qua ngưỡng nghe, xe chạy êm ái hoàn toàn.
2. Giảm gợn sóng dòng điện (Current Ripple): Động cơ N20 có độ tự cảm nhỏ (L khoảng vài trăm uH). Tần số 20 kHz cho chu kỳ T = 50 $mu$s, đủ ngắn để dòng điện cuộn dây liên tục (Continuous Conduction Mode), mô-men xoắn sinh ra đều đặn, không bị giật cục ở tốc độ thấp.
3. Tổn hao đóng cắt MOSFET (Switching Loss): Nếu nâng lên > 40 - 50 kHz, tổn hao đóng cắt P_sw = f $times$ E_sw trên các transistor MOSFET của DRV8833 sẽ tăng vọt, làm chip nóng rát và điện cảm cuộn dây cản trở dòng đạt đỉnh. Do đó, 20 kHz là điểm cân bằng kỹ thuật hoàn hảo.],
  ref-code: [firmware/drivers/motor_pwm.c (TIM2 PWM 20kHz configuration)]
)

#qa-card(
  12,
  [Transistor Q2 & Quang sàn],
  [Tại sao nhóm lại dùng transistor MOSFET Q2 (chân PA8) để bật/tắt LED phát của cảm biến ITR1502 mà không nối thẳng lên nguồn 3.3V?],
  [Dạ thưa thầy, việc dùng MOSFET Q2 điều khiển LED phát mang lại 2 lợi ích công nghệ cốt lõi:
1. Tiết kiệm năng lượng: Mỗi LED phát ITR1502 cần dòng 15 - 20 mA để phát quang mạnh. Hai mắt tiêu thụ liên tục 30 - 40 mA, gây nóng LDO 3.3V và hao pin. Bằng cách điều khiển xung, firmware chỉ kích PA8 mở MOSFET trong đúng 5 $mu$s ngay trước thời điểm ADC chuyển đổi, đọc xong ngắt ngay. Tỉ lệ bật/tắt (Duty cycle) chỉ khoảng 1%, giảm 99% lượng điện tiêu thụ của cụm mắt dò line.
2. Triệt tiêu nhiễu ánh sáng môi trường (Ambient Light Rejection / Đồng bộ pha): Firmware đọc điện áp quang sàn lúc LED tắt (V_ambient), sau đó bật LED và đọc lại (V_active). Giá trị thực sự của vạch trắng được tính bằng:
   $Delta V$ = V_active - V_ambient.
Kỹ thuật này giúp robot loại bỏ hoàn toàn ảnh hưởng của đèn trần hội trường hay ánh sáng thay đổi bất ngờ trên sàn thi đấu.],
  ref-code: [hardware/Mircomouse.kicad_sch (Sheet 02_SENSORS), firmware/drivers/line_sensor.c]
)

#qa-card(
  13,
  [ToF vs Sonar],
  [Tại sao nhóm không sử dụng cảm biến siêu âm (Sonar / Ultrasonic như HC-SR04) cho dễ làm và rẻ tiền hơn, mà lại chọn mảng cảm biến Laser ToF VL53L0X?],
  [Dạ thưa thầy cô, nhóm đã phân tích rất kỹ và nhận thấy cảm biến siêu âm bộc lộ 5 tử huyệt (Deal-breakers) trên sa bàn Micromouse:
1. Góc chùm sóng (FoV) quá rộng (30$degree$ - 60$degree$): Sóng âm dội vào mép tường lân cận tạo tiếng vang giả (Ghost echo), xe không thể 'nhìn xuyên' qua khe hẹp giữa 2 vật cản. ToF VL53L0X có khẩu độ nón cực hẹp 25$degree$ (ROI thu nhỏ $plus.minus$10$degree$), định vị vật cản chính xác từng mm.
2. Tốc độ lan truyền quá chậm (343 m/s): Đo 1m mất 6 ms cộng thời gian xả rung màng áp điện (echo timeout) 25 - 30 ms/cảm biến. Bốn cảm biến siêu âm quét luân phiên mất gần 100 ms (tần số chỉ 10 Hz). Ở vận tốc 30 - 80 cm/s, xe đã lao đi 3 - 8 cm mới có 1 mẫu đo, gây trễ pha điều khiển PID dẫn tới đâm va. ToF đo bằng tốc độ ánh sáng (c = 3x10^8 m/s), tần số 50 Hz (20 ms) đọc đồng thời 4 cảm biến qua I2C Fast-mode 400 kHz, bắt kịp chu kỳ ngắt 1 kHz.
3. Vùng mù cơ học: Siêu âm có vùng mù cố định 2 - 3 cm do màng áp điện cần thời gian xả rung; dưới 3 cm hoàn toàn mù. ToF đo tuyến tính từ 3 cm đến 1.2 m.
4. Phản xạ gương ở góc xiên: Sóng âm gặp bề mặt xiên > 45$degree$ bị dội tuột ra ngoài, cảm biến báo vô cực và xe đâm vào tường. ToF dùng mảng SPAD nhạy từng photon tán xạ ngược bắt tốt ở mọi góc nghiêng.
5. Trọng lượng & Kích thước: 4 module HC-SR04 nặng tới 35g với 8 ống loa cồng kềnh, làm tăng mô-men quán tính quay $J_z$ và chiếm mất chỗ của mắt dò line. ToF là vi mạch chip siêu nhỏ nặng chưa tới 1g.],
  ref-code: [firmware/app/sensor_hub.c, hardware/Mircomouse.kicad_sch]
)


== MẢNG C: FIRMWARE BARE-METAL, NVIC, FPU & KIẾN TRÚC LAI C/C++ (11 CÂU)

#qa-card(
  14,
  [Kiến trúc lai C/C++],
  [Tại sao firmware lại kết hợp C và C++? Viết C++ trên vi điều khiển STM32 có sợ bị tràn RAM, phân mảnh Heap hoặc làm chậm CPU không?],
  [Dạ thưa thầy, nhóm áp dụng mô hình phân lớp rành mạch:
- Tầng C99 Bare-metal: Đảm nhiệm toàn bộ phần cứng thời gian thực cứng (Hard Real-Time): ngắt Timer 1 kHz tính Odometry, đọc ADC, phát xung PWM, và máy trạng thái FSM. Tầng này tối ưu mã máy ở mức từng chu kỳ xung clock.
- Tầng C++17 Embedded: Đảm nhiệm phần thuật toán tối ưu đường đi động (A\* Grid Planner).
Về nỗi lo tràn RAM và phân mảnh Heap: Nhóm áp dụng kỷ luật Zero-Dynamic-Allocation tuyệt đối:
1. Cấm hoàn toàn malloc(), free(), new, delete. Toàn bộ cấu trúc hàng đợi Dial's Bucket Queue và bản đồ ô lưới được khai báo trong vùng nhớ tĩnh duy nhất union Scratch 35 KB đặt cố định tại BSS.
2. Biên dịch với các cờ cấm triệt để: -fno-exceptions, -fno-rtti, -fno-threadsafe-statics. Không sinh bảng ảo vtable phức tạp, kích thước nhị phân cực gọn và tốc độ thực thi tương đương 100% C thuần.],
  ref-code: [firmware/navigation/a_star_grid.hpp, nav_bridge.h]
)

#qa-card(
  15,
  [Phân cấp ưu tiên NVIC],
  [Cấu hình ưu tiên ngắt NVIC (Priority Grouping) của hệ thống được tổ chức như thế nào? Làm sao chống xung đột dữ liệu (Torn Read) giữa ngắt 1 kHz và luồng chính?],
  [Dạ thưa thầy, nhóm cấu hình NVIC theo chuẩn NVIC_PRIORITYGROUP_4 (toàn bộ 4 bit là Preemption Priority, 0 bit Subpriority):
- Mức 0 (Ưu tiên tuyệt đối): Ngắt bảo vệ khẩn cấp ADC Analog Watchdog (ngắt phanh khẩn cấp khi điện áp hoặc dòng điện motor vượt ngưỡng nguy hiểm).
- Mức 1: Ngắt Timer TIM2 chu kỳ 1 kHz (tính toán Odometry, vòng lặp điều khiển vận tốc PID động cơ, và cập nhật FSM).
- Mức 2: Ngắt ngoài EXTI13 từ chân INT của IMU MPU-6050 (báo dữ liệu Gyro Z sẵn sàng ở tần số 1 kHz).
- Mức 3: Ngắt truyền thông UART nhận lệnh từ Bluetooth HC-05.
Về chống lỗi Torn Read (đọc nửa chừng bị ngắt đè):
Các biến tọa độ nhiều word (như biến x, y, $theta$ kiểu float hoặc uint64_t timestamp) chia sẻ giữa ngắt 1 kHz và vòng lặp chính đều được khai báo volatile và được bọc trong critical section sử dụng cặp macro:
```c
uint32_t primask = `__get_PRIMASK()`;
`__disable_irq()`;
/* Đọc nguyên tử dữ liệu tọa độ x, y, $theta$ */
`__set_PRIMASK(primask)`;
```
Thời gian khóa ngắt này chỉ mất đúng 4 chu kỳ CPU (~40 ns), hoàn toàn không ảnh hưởng tới tính thời gian thực của hệ thống.],
  ref-code: [firmware/app/main.c, firmware/control/odometry.c]
)

#qa-card(
  16,
  [Kỷ luật phần cứng FPU],
  [Làm sao nhóm chứng minh code C trên ARM Cortex-M4F không bị rơi vào bẫy 'Double Promotion' làm chậm CPU 20 - 50 lần?],
  [Dạ thưa thầy, vi điều khiển STM32F411 có bộ tính toán dấu phẩy động phần cứng đơn chính xác (Single-Precision FPv4-SP-D16).
Nếu lập trình viên sơ suất viết hằng số không có hậu tố 'f' (ví dụ 0.5 thay vì 0.5f) hoặc gọi hàm sqrt() thay vì sqrtf(), trình biên dịch C sẽ tự động ép kiểu sang số thực kép (Double Promotion). Khi đó, CPU buộc phải gọi các hàm thư viện phần mềm mô phỏng (`__aeabi_dmul`, `__aeabi_ddiv`), làm thời gian thực thi 1 phép toán tăng vọt từ 1 chu kỳ lên tới 40 - 80 chu kỳ, phá vỡ ngân sách thời gian của ngắt 1 kHz.
Nhóm chứng minh sự kỷ luật bằng 2 rào chắn:
1. Biên dịch bắt buộc với cờ: -Wdouble-promotion -Werror -mfloat-abi=hard -mfpu=fpv4-sp-d16. Nếu xuất hiện bất kỳ hằng số hay hàm double nào, trình biên dịch sẽ lập tức báo lỗi và dừng biên dịch.
2. Toàn bộ các phép toán lượng giác trong pure_pursuit.c đều dùng biến thể 'f': sinf, cosf, atan2f, sqrtf, fabsf.],
  ref-code: [firmware/control/pure_pursuit.c, Makefile]
)

#qa-card(
  17,
  [Chống treo bus I2C],
  [Nếu 1 cảm biến ToF bị sốc tĩnh điện kéo chân SDA xuống mức 0 vĩnh viễn (I2C Bus Lockup), hệ thống làm thế nào để tự cứu mà không bị reset robot?],
  [Dạ thưa thầy, đây là lỗi kinh điển khi giao tiếp I2C trong môi trường công nghiệp. Khi chip Slave bị nhiễu rơi vào giữa chừng byte truyền và giữ chặt chân SDA ở mức LOW, Master không thể phát điều kiện START hay STOP.
Nhóm đã cài đặt quy trình tự phục hồi Bus Recovery Routine:
1. Bọc mọi vòng lặp kiểm tra cờ phần cứng trong hàm có timeout (Deadline Timer 5 ms), cấm tuyệt đối viết while(I2C_GetFlagStatus() == RESET) vô hạn.
2. Nếu xảy ra timeout, hàm i2c_bus_recover() được kích hoạt:
   - Tạm thời vô hiệu hóa ngoại vi I2C, chuyển chân SCL sang chế độ GPIO Output Open-Drain.
   - Phát chuỗi 9 xung clock giả trên chân SCL để ép chip Slave xả hết thanh ghi dịch và nhả đường SDA về mức HIGH.
   - Phát một xung STOP condition thủ công (kéo SDA LOW rồi SCL HIGH, rồi SDA HIGH).
   - Kích hoạt cờ I2C_CR1_SWRST (Software Reset) của STM32 để reset lại trạng thái máy I2C nội bộ và khởi tạo lại bus.
Quy trình này hoàn tất trong chưa đầy 1 ms và cứu bus I2C hoạt động trở lại bình thường.],
  ref-code: [firmware/drivers/i2c_bus.c (i2c_bus_recover())]
)

#qa-card(
  18,
  [Ưu tiên ngắt vs Polling],
  [Tại sao việc đọc cảm biến I2C lại đưa vào Polling thay vì dùng Ngắt (Interrupt)?],
  [Dạ, việc đọc I2C của 4 cảm biến VL53L0X qua giao thức Polling trong vòng lặp chính (Super Loop) là quyết định có chủ đích:
1. Giao tiếp I2C ở 400 kHz truyền 1 frame đo mất khoảng vài trăm micro-giây. Nếu đưa vào Interrupt sẽ chiếm dụng CPU quá lâu, làm nghẽn ngắt Timer 1 kHz của bộ điều khiển động cơ và Odometry.
2. Chu kỳ cập nhật dữ liệu của ToF là 20 ms (50 Hz), chậm hơn nhiều so với chu kỳ 1 ms của vòng lặp động cơ. Do đó, việc Polling trong Main Loop với tần số 50 Hz là hoàn toàn đủ đáp ứng và giữ cho ngắt Timer luôn nhẹ nhàng, bảo đảm tính xác định về thời gian (Deterministic).],
  ref-code: [firmware/app/main.c (main_loop() vs TIM2_IRQHandler())]
)

#qa-card(
  19,
  [Bù sụt áp pin PWM],
  [Thuật toán bù sụt áp pin trong Timer PWM hoạt động như thế nào?],
  [Dạ, pin LiPo 2S khi đầy là 8.4V, khi cạn là 7.0V. Nếu giữ nguyên duty cycle PWM, xe sẽ chạy nhanh lúc pin đầy và chậm dần khi pin yếu, làm sai lệch quỹ đạo.
Trong hàm điều khiển động cơ, nhóm cài đặt thuật toán bù thuận điện áp (Feed-Forward Voltage Compensation):
   Duty_Cycle = (V_target / V_battery_measured) $times$ 100%
Điện áp pin thực tế V_battery_measured được đo liên tục qua PA4. Khi pin sụt từ 8.4V xuống 7.2V, hệ thống tự động tăng tỉ lệ xung PWM để điện áp hiệu dụng đặt lên cuộn dây motor luôn chính xác bằng V_target mong muốn, giúp vận tốc xe không đổi trong suốt lượt chạy.],
  ref-code: [firmware/control/motor_controller.c (motor_set_voltage())]
)

#qa-card(
  20,
  [Đọc Encoder phần cứng],
  [Timer TIM3 và TIM4 đọc Encoder theo chế độ nào? Có tốn tài nguyên xử lý của CPU không?],
  [Dạ, TIM3 và TIM4 được cấu hình ở chế độ Encoder Mode TI12 (đếm 4 sườn xung - 4x Quadrature Decoding) hoàn toàn bằng phần cứng ngoại vi của STM32:
- Tín hiệu kênh A và kênh B nối thẳng vào chân phần cứng của Timer (PA6/PA7 cho TIM3, PB6/PB7 cho TIM4).
- Bộ đếm 16-bit tự động tăng hoặc giảm dựa trên độ lệch pha 90 độ của 2 kênh mà không cần CPU can thiệp bất kỳ dòng lệnh nào.
- CPU chỉ tốn đúng 1 lệnh đọc giá trị thanh ghi TIMx->CNT ở chu kỳ 1 ms của bộ điều khiển Odometry, tải CPU tiêu tốn cho việc đọc Encoder thực tế là 0%.],
  ref-code: [firmware/drivers/encoder.c (encoder_init())]
)

#qa-card(
  21,
  [Kẹp tích phân Anti-Windup],
  [Trong bộ điều khiển PID vận tốc động cơ, nhóm xử lý hiện tượng tích phân bão hòa (Integrator Windup) khi xe bị kẹt tải hoặc pin yếu như thế nào?],
  [Dạ thưa thầy, khi động cơ bị cản hoặc ngõ ra PWM đã chạm trần 100% nhưng vận tốc vẫn chưa đạt tốc độ đặt, sai số e(t) tiếp tục cộng dồn vào khâu tích phân I làm I_term tăng vọt lên giá trị khổng lồ. Khi vật cản biến mất, xe sẽ bị vọt lố (Overshoot) mất kiểm soát và đâm va.
Nhóm áp dụng kỹ thuật Kẹp tích phân có điều kiện (Conditional Integration / Clamping):
1. Nếu ngõ ra bộ điều khiển đã bị bão hòa (|u| >= U_MAX) VÀ sai số e(t) có cùng dấu với ngõ ra u(t), thuật toán lập tức đóng băng không tích lũy thêm:
```c
if (is_saturated && ((err > 0.0f && out > 0.0f) || (err < 0.0f && out < 0.0f))) {
    // Không tích phân
} else {
    integral += err * dt;
}
```
2. Đồng thời áp dụng hàm kẹp cứng giá trị tích phân: I_term = fmaxf(-I_MAX, fminf(I_term, I_MAX)). Kỹ thuật này bảo đảm hệ thống hồi đáp tức thì mà không hề bị vọt lố.],
  ref-code: [firmware/control/pid.c (pid_update_clamped())]
)

#qa-card(
  22,
  [FSM Recovery & Kẹt xe],
  [Nếu xe đang chạy mà bị nhấc lên khỏi sàn hoặc kẹt cứng thì máy trạng thái FSM xử lý như thế nào?],
  [Dạ, FSM giám sát 2 điều kiện an toàn độc lập:
1. Phát hiện kẹt (Stall Detection): Nếu PWM xuất ra > 60% liên tục trong 200 ms nhưng Encoder đọc về vận tốc xấp xỉ 0, hệ thống xác nhận kẹt bánh -> FSM lập tức chuyển sang STATE_RECOVERY: ngắt PWM, hú còi buzzer cảnh báo và chờ can thiệp.
2. Phát hiện nhấc xe (Wheel Drop / Free Spin): Nếu cả 2 mắt dò line ITR1502 đồng thời báo mất phản xạ sàn (ADC rớt về 0) và Encoder tăng tốc đột ngột, FSM nhận diện xe bị nhấc khỏi sàn -> ngắt cầu H tức thì để chống quay trơn văng bánh.],
  ref-code: [firmware/app/app_fsm.c (check_safety_conditions())]
)

#qa-card(
  23,
  [Watchdog & Fail-Safe],
  [Nếu MCU bị treo do sốc tĩnh điện (ESD) hoặc kẹt thuật toán, xe có bị mất lái lao bừa không? Cơ chế bảo vệ phần cứng là gì?],
  [Dạ thưa thầy, nhóm bảo vệ 2 tầng phần cứng tuyệt đối:
1. Independent Watchdog (IWDG): Sử dụng nguồn dao động nội độc lập LSI 32 kHz (hoàn toàn tách biệt khỏi xung nhịp chính HSE/HCLK). Thời gian timeout được cài đặt là 50 ms. Lệnh nạp lại IWDG_ReloadCounter() chỉ được gọi duy nhất tại cuối chu trình của State Machine trong vòng lặp chính. Nếu MCU bị kẹt ở bất kỳ hàm nào quá 50 ms, IWDG sẽ cưỡng bức System Reset.
2. Chân nSLEEP của Driver DRV8833: Chân nSLEEP điều khiển từ PA5 được kéo xuống mass bằng điện trở trở kéo nội 100 kOhm. Ngay khi MCU rơi vào trạng thái Reset, chân PA5 mất mức 1 trở về trạng thái thả nổi (Hi-Z), Driver DRV8833 lập tức rơi vào trạng thái Sleep ngắt điện toàn bộ cầu H. Động cơ tự do dừng bánh, bảo đảm robot không bao giờ bị kẹt ga lao bừa.],
  ref-code: [firmware/drivers/watchdog.c, hardware/Mircomouse.kicad_sch]
)

#qa-card(
  24,
  [Cầu nối extern C],
  [Cầu nối nav_bridge.h được thiết kế thế nào để đảm bảo code C++17 gọi xuống phần cứng C và ngược lại mà không bị lỗi Name Mangling hay rủi ro tương thích?],
  [Dạ thưa thầy, nav_bridge.h tuân thủ nghiêm ngặt ranh giới tương thích nhị phân ABI (Application Binary Interface):
1. Mọi khai báo hàm dùng chung đều được bao bọc trong rào chắn:
```c
`#ifdef` `__cplusplus`
extern "C" {
`#endif`
void nav_plan_dynamic_path(const uint8_t grid[32][32], uint8_t start_x, ...);
`#ifdef` `__cplusplus`
}
`#endif`
```
2. Ranh giới dữ liệu thuần túy (POD - Plain Old Data): Dữ liệu truyền qua cầu nối chỉ là các mảng mộc (uint8_t[]), biến nguyên thủy căn chỉnh 4-byte, hoặc con trỏ buffer tĩnh. Tuyệt đối không truyền class C++, không con trỏ hàm ảo vtable, và không template qua ranh giới C.
3. Nhờ đó, file a_star_grid.cpp (C++17) và main.c (C99) liên kết nhị phân hoàn hảo qua trình liên kết arm-none-eabi-ld mà không gặp bất kỳ xung đột nào.],
  ref-code: [firmware/navigation/nav_bridge.h, nav_bridge.cpp]
)


== MẢNG D: ĐIỀU HƯỚNG, NÉ VẬT CẢN, ĐỘNG HỌC & KIỂM THỬ SIL (11 CÂU)

#qa-card(
  25,
  [Chiến lược điều hướng],
  [Tại sao nhóm không cho xe tự chạy thuật toán A\* trực tiếp trên sa bàn mà lại tính sẵn đường trên PC?],
  [Dạ, đây là chiến lược phân tầng thông minh để tối ưu độ tin cậy thi đấu:
1. Mê cung sa bàn chữ U có 17 vật cản cố định đã biết trước tọa độ. Việc tính sẵn quỹ đạo tối ưu (Golden Path) trên máy tính bằng mô phỏng Python/C cho phép nhóm khảo sát hàng nghìn đường đi và chọn ra quỹ đạo mượt nhất, bán kính cua lớn nhất giúp xe chạy tốc độ cao mà không bị trượt bánh.
2. Vi điều khiển nhúng chỉ tập trung chạy thuật toán Pure Pursuit (bám quỹ đạo) cực nhẹ (chưa tới 5 $mu$s mỗi chu kỳ).
Nhờ đó, vi điều khiển giải phóng 95% tài nguyên để phục vụ cho việc đọc cảm biến và xử lý né vật cản ngẫu nhiên.],
  ref-code: [sim/planner.py, firmware/navigation/golden_path.c]
)

#qa-card(
  26,
  [Hàng đợi Dial's trong A\*],
  [Tại sao trong giải thuật A\* C++17, nhóm lại sử dụng Hàng đợi Dial (Dial's Bucket Queue) thay vì hàng đợi ưu tiên chuẩn std::priority_queue (Binary Heap)?],
  [Dạ thưa thầy, std::priority_queue trong thư viện chuẩn C++ dùng binary heap:
- Thao tác push/pop có độ phức tạp $O(log N)$ và dựa trên vector cấp phát động hoặc cấp phát node trên Heap, tiềm ẩn nguy cơ phân mảnh RAM cực lớn trên vi điều khiển nhúng 128KB SRAM.
Nhóm chọn Thuật toán Dial (Dial's 1969 Algorithm):
- Sa bàn mê cung là đồ thị ô lưới với trọng số cạnh nguyên nhỏ (chi phí di chuyển thẳng = 10, chéo = 14).
- Dial sử dụng một mảng tĩnh gồm 64 thùng (Buckets) tổ chức theo danh sách liên kết vòng tròn tĩnh. Thao tác chèn đỉnh và lấy đỉnh có chi phí nhỏ nhất đạt độ phức tạp $O(1)$ tuyệt đối!
- Toàn bộ bộ nhớ được cấp phát tĩnh cố định trong union Scratch 35 KB, bảo đảm thời gian thực thi xác định tuyệt đối (Deterministic runtime) và không sử dụng 1 byte Heap nào.],
  ref-code: [firmware/navigation/a_star_grid.cpp (DialBucketQueue)]
)

#qa-card(
  27,
  [Triệt tiêu trôi Gyro],
  [Con quay hồi chuyển Gyroscope MPU-6050 có hiện tượng trôi gốc (Zero-rate bias drift). Nhóm triệt tiêu sai số tích lũy góc quay theta như thế nào?],
  [Dạ thưa thầy, nhóm kết hợp 3 lớp xử lý:
1. Hiệu chuẩn tĩnh lúc bật nguồn (Zero-Motion Calibration): Trong 2 giây đầu ở STATE_INIT khi robot đứng yên trên vạch xuất phát, vi điều khiển lấy mẫu 500 lần giá trị trục Z để tính giá trị trôi tĩnh trung bình (Bias_z) và lưu vào biến bù.
2. Vùng chết lọc nhiễu (Deadband Filter): Các rung động nhỏ dưới ngưỡng 0.15 $degree$/s được gạt về 0 để tránh tích phân sai số khi xe đang dừng hoặc chạy thẳng đều.
3. Bộ lọc bổ đoạn dung hợp cảm biến (Complementary Fusion): Góc hướng $theta$ được tính toán kết hợp:
   $theta$ = 0.98 $times$ ($theta$ + $omega_"gyro"$ $times$ dt) + 0.02 $times$ $theta_"odometry"$.
Gyro bắt các biến thiên góc quay tức thời cực nhanh khi vào cua mà bánh bị trượt, trong khi Odometry giữ cho góc không bị trôi dần đều theo thời gian.],
  ref-code: [firmware/control/heading_fusion.c, sim/sensors.py]
)

#qa-card(
  28,
  [Bù trượt bánh xe],
  [Khi xe tăng tốc hoặc ôm cua gấp, bánh cao su D32 bị trượt vi mô (Wheel Slip), Odometry bánh xe sẽ bị sai. Nhóm khắc phục bằng cách nào?],
  [Dạ thưa thầy, nhóm kiểm soát trượt bánh theo 3 tầng bảo vệ:
1. Khống chế hồ sơ gia tốc S-curve (vel_profile.c): Giới hạn gia tốc tiếp tuyến cực đại $a_"max"$ = 1.2 m/s^2 và gia tốc góc $alpha_"max"$ = 6.0 rad/s^2, nhỏ hơn nhiều so với ngưỡng bám ma sát của lốp cao su Pololu trên sàn gỗ (mu $times$ g = 0.8 $times$ 9.8 = 7.84 m/s^2), bảo đảm lốp luôn làm việc trong vùng ma sát tĩnh không trượt.
2. Khóa hướng bằng IMU: Khi bánh xe trượt nhẹ, chênh lệch xung Encoder không còn phản ánh đúng góc quay. Khi đó, hướng xe được cưỡng bức bám theo tích phân Gyro Z.
3. Tái định vị mốc tuyệt đối bằng Quang sàn: Mỗi khi mũi xe vượt qua vạch ngang của ô sa bàn, toạ độ dọc X của robot được reset cứng về tọa độ mốc ô lưới (Grid Snapping), xóa sạch toàn bộ sai số trượt tích lũy trước đó.],
  ref-code: [firmware/control/vel_profile.c, firmware/control/odometry.c]
)

#qa-card(
  29,
  [Xử lý vật ngẫu nhiên],
  [Vật cản ngẫu nhiên thứ 18 xuất hiện thì xe phát hiện và rẽ nhánh như thế nào?],
  [Dạ, theo luật thi, vật cản ngẫu nhiên chỉ xuất hiện tại 1 trong 4 vị trí cố định (R1, R2, R3, R4).
Quy trình xử lý của xe gồm 3 bước:
1. Xác thực đa mẫu (Voting): Khi tới gần khu vực rủi ro, cặp ToF mũi trước quét thấy vật cản. Để tránh nhiễu xung quang học, ToF phải ghi nhận khoảng cách dưới ngưỡng an toàn liên tiếp ít nhất 4 mẫu (tương đương 120 ms) thì mới xác nhận là có vật cản.
2. Chuyển nhánh tức thời (Sub-branch switching): Nhóm đã tính sẵn 4 đường tránh cho 4 vị trí tương ứng lưu trong Flash. Khi xác thực vật cản nằm ở ô nào, xe lập tức đổi con trỏ mục tiêu sang đường vòng tương ứng trong chưa đầy 1 ms mà không cần dừng xe tính toán lại.
3. Nếu đường vòng dự phòng vẫn bị chặn (tình huống cực đoan), module A\* thu nhỏ trên chip (test_a_star) mới được kích hoạt để tìm đường thoát.],
  ref-code: [firmware/navigation/tof_ray.c, firmware/tools/test_matrix.c]
)

#qa-card(
  30,
  [Kiểm thử SIL host_sim],
  [Chương trình host_sim của nhóm hoạt động ra sao? Nó kiểm chứng được những gì so với mạch thật?],
  [Dạ, host_sim.c là môi trường kiểm thử Software-in-the-Loop (SIL) được viết bằng C, liên kết trực tiếp với các module mã nguồn thật của xe: golden_path.c, pure_pursuit.c, vel_profile.c.
Chương trình mô phỏng mô hình xe vi sai thực tế và mô hình bắn tia (Ray-casting) cho 4 cảm biến ToF với 17 khối hộp tĩnh trên sa bàn.
Nhóm xây dựng file test_matrix.c chạy tự động 14 kịch bản lỗi:
- Lỗi cơ khí: Bánh xe trượt 20%, lệch lực kéo motor 10%.
- Lỗi cảm biến: Gyro bị trôi góc lệch 1.5 degree, cảm biến ToF bị mất 3 mẫu liên tiếp.
- Lỗi xuất phát: Đặt lệch xe $plus.minus$1 cm và lệch góc $plus.minus$2 degree.
Kết quả 100% các kịch bản xe đều tự nắn dòng về quỹ đạo và không va chạm bất kỳ vật cản nào.],
  ref-code: [firmware/tools/host_sim.c, firmware/tools/test_matrix.c]
)

#qa-card(
  31,
  [Nhiễu cảm biến ToF],
  [Nếu sàn thi đấu có đèn chiếu công suất lớn làm nhiễu cảm biến Laser ToF thì sao?],
  [Dạ, cảm biến VL53L0X sử dụng tia phát laser hồng ngoại điều biến tần số cao ở bước sóng 940 nm. Bên trong thấu kính thu của cảm biến đã có sẵn kính lọc quang dải hẹp (Optical Bandpass Filter), loại bỏ hầu hết quang phổ ánh sáng nhìn thấy từ đèn huỳnh quang hoặc đèn LED hội trường.
Bên cạnh đó, firmware cài đặt thuật toán kiểm tra tính hợp lệ: Nếu khoảng cách đo được nhảy đột ngột vượt quá giới hạn vật lý của gia tốc xe (Delta d > 50 cm trong 30 ms), giá trị đó lập tức bị gạt bỏ, hệ thống giữ nguyên ước lượng vị trí từ Odometry bánh xe và con quay Gyro.],
  ref-code: [firmware/app/sensor_hub.c, sim/sensors.py]
)

#qa-card(
  32,
  [Vùng quét 4 ToF & Điểm mù],
  [Mảng 4 cảm biến ToF bố trí thế nào? Có góc mù phía sau hoặc hai bên sườn không và xe xử lý ra sao?],
  [Dạ thưa thầy, 4 cảm biến ToF được bố trí theo hình cánh cung xòe quạt ở phần đầu xe:
- 2 cảm biến mũi trước (Front-Left và Front-Right): Đặt góc 0 độ hướng thẳng về phía trước, cách tâm trục đối xứng 1.8 cm để quét song song vật cản phía trước và phát hiện khe hở cửa mê cung.
- 2 cảm biến chéo góc (Side-Left và Side-Right): Đặt nghiêng góc đúng 45 độ so với trục dọc thân xe để quét thành vách bên hông và đón đầu vật cản khi xe bắt đầu ôm cua.
Về điểm mù phía sau: Robot Micromouse chỉ chuyển động tiến về phía trước theo quy hoạch quỹ đạo đơn hướng (Non-holonomic forward drive), không bao giờ lùi xe ở tốc độ cao, do đó việc không gắn cảm biến phía sau giúp tiết kiệm 100% dòng điện và giảm thiểu tối đa tải trọng cho xe.],
  ref-code: [docs/slides_export/slide_7_vung_quet_quang_hoc.png, sim/robot.py]
)

#qa-card(
  33,
  [Tiến độ thực tế],
  [Hiện tại mạch thật đã chạy thử trên sa bàn chưa? Nhóm đã làm được những gì và còn thiếu gì?],
  [Dạ thưa thầy cô, theo đúng đề cương tiến độ mốc Giữa kỳ:
- Những việc nhóm ĐÃ HOÀN THÀNH 100%:
  1. Khảo sát luật thi, tối ưu quỹ đạo vàng và thang điểm trên sa bàn chữ U.
  2. Hoàn thành thiết kế bo mạch PCB All-in-One 2 lớp trên KiCad và xuất file Gerber gửi đơn vị gia công.
  3. Thiết kế và in 3D hoàn chỉnh cụm gá động cơ N20 căn chuẩn tiêu cự 2.4 mm.
  4. Lập trình Bare-metal toàn bộ thư viện driver, FSM và thuật toán điều khiển.
  5. Kiểm chứng đạt 14/14 kịch bản mô phỏng Software-in-the-Loop trên máy tính.
- Những việc nhóm ĐANG TRIỂN KHAI CHO GIAI ĐOẠN 2:
  Hàn ráp linh kiện SMD lên mạch PCB thật ngay khi nhận mạch về, nạp code thử từng khối qua chương trình bench.ino, và mang xe lên sa bàn chữ U tự dựng để hiệu chuẩn hệ số PID thực tế.],
  ref-code: [docs/slides_export/ (PCB Gerber & 3D STL files)]
)

#qa-card(
  34,
  [Bare-metal vs RTOS/Linux],
  [Tại sao nhóm không dùng Raspberry Pi chạy ROS hoặc FreeRTOS cho hiện đại mà lại chọn Bare-metal C trên STM32?],
  [Dạ thưa thầy, đây là quyết định tối ưu hóa kỹ thuật dựa trên yêu cầu bài toán:
1. Trọng lượng và thời gian khởi động: Raspberry Pi chạy Linux/ROS tiêu thụ dòng tới 1 - 2A, cần tản nhiệt, nặng từ 50 - 80g và mất 20 - 30 giây để boot hệ điều hành. STM32 chạy Bare-metal tiêu thụ dưới 50 mA, khởi động tức thì trong 10 ms và toàn bộ xe chỉ nặng khoảng 120g.
2. Tính quyết định thời gian thực cứng (Hard Real-Time Determinism): Linux là hệ điều hành đa nhiệm không thời gian thực (Non-RTOS), có độ trễ lập lịch (Scheduling Jitter) lên tới vài phần nghìn giây. Với xe chạy 80 cm/s, trễ 5 ms tương đương xe trôi tự do 4 mm. Bare-metal C trên vi điều khiển STM32 với ngắt Timer phần cứng 1 kHz cam kết độ trễ dưới 1 micro-giây, bảo đảm an toàn tuyệt đối khi điều khiển ở tốc độ cao.
3. FreeRTOS vs Bare-metal: Robot Micromouse có luồng xử lý đồng bộ theo chu kỳ cảm biến cố định. Mô hình Bare-metal kết hợp State Machine giúp loại bỏ hoàn toàn chi phí chuyển ngữ cảnh (Context Switching Overhead) của RTOS và tiết kiệm 4 - 8 KB RAM dành cho Task Stacks.],
  ref-code: [firmware/app/main.c]
)

#qa-card(
  35,
  [Ngân sách thời gian thực 1 kHz],
  [Ngân sách thời gian thực thi (Timing Budget) của vòng lặp điều khiển 1 kHz được đo lường và phân bổ như thế nào?],
  [Dạ thưa thầy, ở tần số 1 kHz, chu kỳ của bộ định thời là đúng T = 1000 $mu$s (1 ms).
Với xung nhịp hệ thống STM32F411 chạy ở 100 MHz, mỗi chu kỳ tương ứng với 100,000 chu kỳ lệnh (Clock Cycles).
Nhóm sử dụng bộ đếm chu kỳ phần cứng DWT->CYCCNT (Data Watchpoint and Trace) đo đạc thực tế thời gian thực thi của ISR:
- Đọc Encoder và tính toán Odometry vi sai: 350 chu kỳ (~3.5 $mu$s).
- Bộ lọc bù góc Heading Fusion (IMU + Encoder): 420 chu kỳ (~4.2 $mu$s).
- Thuật toán bám đường Pure Pursuit: 850 chu kỳ (~8.5 $mu$s).
- Bộ điều khiển 2 vòng PID vận tốc động cơ & Bù sụt áp: 980 chu kỳ (~9.8 $mu$s).
- Cập nhật máy trạng thái FSM: 200 chu kỳ (~2.0 $mu$s).
Tổng thời gian thực thi của toàn bộ ngắt 1 kHz chỉ mất khoảng 2,800 chu kỳ CPU, tương đương 28 $mu$s (chưa tới 3% ngân sách thời gian 1000 $mu$s!).
Hệ thống còn thừa hơn 97% thời gian rảnh rỗi (CPU Idle Margin) để chạy Main Loop đọc cảm biến ToF, xử lý giải thuật A\* động và gửi Telemetry Bluetooth.],
  ref-code: [firmware/app/main.c (DWT profiling), control/odometry.c]
)

#v(14pt)

// ============================================================
// PHẦN 4: SỔ TAY CHUẨN BỊ TRƯỚC GIỜ BẢO VỆ
// ============================================================
= PHẦN 4: SỔ TAY TÁC CHIẾN TRƯỚC GIỜ BẢO VỆ (DAY-OF-DEFENSE CHECKLIST)

#rect(fill: rgb("f8fafc"), stroke: 1pt + rgb("0284c7"), radius: 6pt, inset: 12pt)[
  #text(weight: "bold", size: 10.5pt, fill: rgb("0369a1"))[🌐 SỔ TAY TÁC CHIẾN THUYẾT TRÌNH & PHẢN BIỆN ONLINE (10 NGUYÊN TẮC VÀNG):]
  #v(4pt)
  #enum(
    tight: true,
    spacing: 6pt,
    [*Đường truyền mạng & Mic tai nghe:* Cắm dây LAN hoặc ngồi sát Wi-Fi 5GHz; chuẩn bị sẵn 4G điện thoại dự phòng. Bắt buộc dùng tai nghe Headset có mic riêng để lọc tiếng ồn và chống vọng âm.],
    [*Chia sẻ màn hình PDF Offline:* Mở file PDF bằng Adobe Reader hoặc Edge ở chế độ Toàn màn hình (`Ctrl + L`). Tuyệt đối không share trực tiếp tab Canva online để tránh giật lag hoặc load chậm khi rớt mạng.],
    [*Con trỏ Laser ảo (Spotlight Cursor):* Dùng con trỏ Spotlight chuột để khoanh tròn số liệu kỹ thuật (2.4 mm, 20 kHz, 35 KB RAM) ngay trên màn hình share cho thầy cô dễ theo dõi.],
    [*Khoe hiện vật thật qua Webcam (Physical Prop):* Đặt sẵn cụm gá in 3D N20, miếng lót 6mm và bo mạch PCB thật trên bàn. Đến Slide 11, 12 giơ sát camera trong 5 giây — đây là điểm cộng thực chiến cực lớn khi thi online.],
    [*Kỷ luật Micro (Mute Discipline):* Chỉ người đang thuyết trình mới BẬT micro. Hai bạn còn lại LUÔN MUTE mic để tránh tạp âm gõ phím hoặc tiếng thở làm phân tán hội đồng.],
    [*Chuyển giao quyền nói mượt mà:* Kết thúc phần mình bằng khẩu lệnh dứt khoát: *"Sau đây em xin nhường mic cho bạn Hưng/Đức trình bày phần..."* để bạn tiếp theo chủ động bật mic nói ngay.],
    [*Xử lý trễ mạng khi Phản biện (Latency Buffer):* Sau khi thầy cô dứt câu hỏi, chờ đúng 1 - 2 giây để tránh nói đè do trễ đường truyền. Mở đầu bằng: *"Dạ em cảm ơn thầy/cô đã đặt câu hỏi cho nhóm ạ..."*],
    [*Mở sẵn tab mã nguồn (Live Code Proof):* Mở sẵn VS Code chứa các file `nav_bridge.h`, `a_star_grid.cpp`, `app_fsm.c` ở cửa sổ phụ; nếu thầy cô hỏi sâu thuật toán, sẵn sàng share code chứng minh trong 3 giây.],
    [*Đồng hồ đếm ngược độc lập:* Đặt điện thoại đếm ngược 15 phút ngay trước bàn phím để kiểm soát thời gian, không bị chuông báo hết giờ khi chưa sang phần kết luận.],
    [*Tác phong kỹ sư chuyên nghiệp:* Trang phục lịch sự, chỉnh góc camera ngang tầm mắt, khuôn mặt sáng rõ, ánh mắt nhìn thẳng ống kính camera khi trả lời để tạo sự tin cậy tuyệt đối.]
  )
]

#v(10pt)
#align(center)[
  #text(size: 8.5pt, fill: rgb("94a3b8"), style: "italic")[--- HẾT TÀI LIỆU KỊCH BẢN & PHẢN BIỆN BÁO CÁO GIỮA KỲ NHÓM 16 ---]
]
