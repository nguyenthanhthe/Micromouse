#import "uet_template.typ": uet_report, mainmatter, backmatter, data-table

#show: uet_report.with(
  title: "THIẾT KẾ VÀ CHẾ TẠO ROBOT MICROMOUSE TỰ HÀNH GIẢI MÊ CUNG VÀ NÉ VẬT CẢN TRÊN NỀN TẢNG STM32F4",
  course: "NHẬP MÔN HỆ THỐNG NHÚNG",
  course_id: "2627I_ELT3240_1",
  instructor: "TS. Phạm Đức Quang",
  authors: (
    (name: "Nguyễn Thanh Thế", id: "24022911"),
    (name: "Phạm Quốc Hưng", id: "24022877"),
    (name: "Nguyễn Tài Đức", id: "24021737"),
  ),
  year: "Hà Nội – 2026",
)

// ==============================================================================
// PHẦN MỞ ĐẦU
// ==============================================================================

= Lời cảm ơn

Nhóm thực hiện đề tài xin gửi lời cảm ơn chân thành tới TS. Phạm Đức Quang, giảng viên học phần Nhập môn Hệ thống nhúng (lớp học phần `2627I_ELT3240_1`), người đã xây dựng bài toán robot dò đường né vật cản, ban hành bộ luật thi rõ ràng và kiên nhẫn giải đáp các thắc mắc của nhóm trong suốt quá trình thực hiện.

Nhóm cũng xin cảm ơn các thầy cô Khoa Điện tử -- Viễn thông, Trường Đại học Công nghệ -- Đại học Quốc gia Hà Nội đã trang bị cho chúng em nền tảng về vi điều khiển, mạch điện tử và kỹ thuật lập trình nhúng; cảm ơn các bạn cùng lớp đã trao đổi kinh nghiệm thiết kế mạch in và thử nghiệm cảm biến.

Do thời gian và kinh nghiệm còn hạn chế, báo cáo không tránh khỏi thiếu sót. Nhóm rất mong nhận được ý kiến đóng góp của thầy cô để hoàn thiện sản phẩm.

= Lời cam đoan

Nhóm xin cam đoan báo cáo này là kết quả làm việc độc lập của các thành viên trong nhóm dưới sự hướng dẫn của TS. Phạm Đức Quang. Toàn bộ thiết kế phần cứng (sơ đồ nguyên lý, mạch in KiCad 10), mã nguồn firmware bare-metal C và công cụ mô phỏng mô tả trong báo cáo đều được công khai tại kho mã nguồn mở của nhóm trên GitHub: #link("https://github.com/nguyenthanhthe/Micromouse"). Mọi số liệu được trích trực tiếp từ các tệp thiết kế và từ kết quả chạy thực nghiệm mô phỏng, hoàn toàn không sao chép từ bất kỳ báo cáo nào khác.

Trong quá trình thực hiện, nhóm có sử dụng công cụ trợ lý lập trình dựa trên trí tuệ nhân tạo để hỗ trợ viết mã, định tuyến mạch in và biên soạn tài liệu. Nhóm chịu trách nhiệm kiểm chứng và về toàn bộ nội dung trình bày.

Báo cáo phân biệt rõ ba mức độ kết quả: _đã thiết kế_ (mạch in, firmware biên dịch được), _đã kiểm chứng bằng mô phỏng_ (thuật toán dẫn đường) và _chưa kiểm chứng trên phần cứng thật_ (các tham số cần đo, liệt kê tại Chương 5). Các tài liệu tham khảo được trích dẫn đầy đủ ở cuối báo cáo.

#align(right)[
  #block(width: 7.5cm)[
    #set align(center)
    #set par(first-line-indent: 0pt)
    Hà Nội, tháng 10 năm 2026 \
    *Nhóm sinh viên thực hiện*
  ]
]

= Tóm tắt

Báo cáo trình bày quá trình thiết kế một robot tự hành cỡ nhỏ cho bài thi của học phần Nhập môn Hệ thống nhúng: đi hết đường chữ U trên sa bàn 180 × 120 cm, vượt 8 vật cản tĩnh và 2 vật cản bốc thăm ngẫu nhiên, không để bánh xe ra khỏi vạch băng dính đen và đưa cả thân xe qua vạch đích.

Về phần cứng, nhóm thiết kế bo mạch carrier 2 lớp kích thước 90,0 × 81,5 mm trên KiCad 10 cho kit STM32F401RCT6 (Black Pill V3.1, 84 MHz). Bo mạch tích hợp mạch cầu H DRV8833, hai động cơ N20 có encoder, bốn cảm biến khoảng cách laser VL53L0X đổi địa chỉ I2C động qua chân XSHUT, hai cảm biến dò vạch quang phản xạ SMD ITR1502SR40A đọc trực tiếp bằng ADC nội, cảm biến quán tính MPU-6050 và module Bluetooth HC-05. Bản mạch đã định tuyến xong, không còn đường nối hở và không có lỗi khoảng cách đồng, đã xuất bộ tệp Gerber để gia công.

Về phần mềm, firmware viết bằng C không dùng hệ điều hành, tổ chức thành các tầng `bsp`, `drivers`, `control`, `navigation` và `app`; chiếm 40,6 KB Flash và 3,6 KB RAM. Do hai vật cản ngẫu nhiên chỉ có 3 × 3 = 9 cách bố trí, nhóm tính sẵn 9 quỹ đạo, dùng mảng cảm biến ToF nhận diện và xác thực vị trí khối hộp có vật cản rồi bám quỹ đạo tương ứng bằng thuật toán Pure Pursuit. Ngắt Analog Watchdog của ADC phanh xe ngay khi mắt dò vạch chạm băng dính.

Mô phỏng trên máy tính với chính mã nguồn dẫn đường của firmware cho kết quả 9/9 kịch bản nhận diện đúng vật cản và về đích sau khoảng 11 đến 12 giây, tâm robot cách mặt vật cản gần nhất tối thiểu 9,4 cm. Tại thời điểm viết báo cáo, robot chưa được lắp ráp và chạy thử trên sa bàn thật; các tham số cần đo và kế hoạch thử nghiệm được nêu ở Chương 5.

*Từ khóa:* Micromouse, STM32F401, VL53L0X, ITR1502SR40A, Pure Pursuit, Analog Watchdog, robot vi sai.

= Abstract

This report describes the design of a small autonomous robot for the final contest of the Introduction to Embedded Systems course: drive a U-shaped course on a 180 × 120 cm field, pass eight fixed obstacles and two randomly drawn ones, keep every wheel inside the black boundary tape and bring the whole body across the finish line.

On the hardware side we designed a two-layer 90.0 × 81.5 mm carrier board in KiCad 10 for an STM32F401RCT6 module (Black Pill V3.1, 84 MHz). It carries a DRV8833 dual H-bridge, two N20 gear motors with quadrature encoders, four VL53L0X time-of-flight rangers re-addressed at boot through their XSHUT pins, two SMD ITR1502SR40A edge sensors read directly by the internal ADC, an MPU-6050 inertial unit and an HC-05 Bluetooth module. The board is fully routed with no unconnected nets and no copper-clearance violations, and its Gerber files have been exported.

The firmware is bare-metal C organised into `bsp`, `drivers`, `control`, `navigation` and `app` layers, using 40.6 KB of Flash and 3.6 KB of RAM. Because the two random obstacles allow only 3 × 3 = 9 arrangements, nine trajectories are computed offline; the robot identifies and validates the occupied spot from its multi-ray ToF range readings and tracks the matching trajectory with a pure-pursuit controller. An ADC analog-watchdog interrupt brakes the motors as soon as an edge sensor reaches the tape.

A host simulation that runs the firmware's own navigation code identifies the obstacles correctly and finishes in all nine arrangements within about 11 to 12 seconds, keeping the robot centre at least 9.4 cm from the nearest obstacle face. At the time of writing the robot has not yet been assembled or driven on the real field; the parameters still to be measured and the test plan are given in Chapter 5.

*Keywords:* Micromouse, STM32F401, VL53L0X, ITR1502SR40A, pure pursuit, analog watchdog, differential-drive robot.

#outline(title: [Mục lục], depth: 3, indent: auto)

#outline(title: [Danh mục hình vẽ], target: figure.where(kind: image))

#outline(title: [Danh mục bảng biểu], target: figure.where(kind: table))

= Danh mục thuật ngữ và chữ viết tắt

#data-table(
  columns: (1.1fr, 3fr, 3.4fr),
  align: (center, left, left),
  [Viết tắt], [Thuật ngữ tiếng Anh], [Ý nghĩa],
  [ADC], [Analog-to-Digital Converter], [Bộ biến đổi tương tự -- số],
  [AGV], [Automated Guided Vehicle], [Xe tự hành dẫn đường tự động],
  [AWD], [Analog Watchdog], [Bộ giám sát ngưỡng tương tự của ADC],
  [BSP], [Board Support Package], [Lớp phần mềm hỗ trợ bo mạch],
  [DFM], [Design for Manufacturing], [Thiết kế hướng tới khả năng gia công],
  [DFU], [Device Firmware Upgrade], [Chế độ nạp firmware qua cổng USB],
  [DRC], [Design Rule Check], [Kiểm tra quy tắc thiết kế mạch in],
  [FPU], [Floating-Point Unit], [Khối tính toán dấu phẩy động],
  [FSM], [Finite State Machine], [Máy trạng thái hữu hạn],
  [GPIO], [General-Purpose Input/Output], [Chân vào/ra đa dụng],
  [HAL], [Hardware Abstraction Layer], [Lớp trừu tượng phần cứng của ST],
  [I2C], [Inter-Integrated Circuit], [Bus nối tiếp đồng bộ hai dây],
  [IMU], [Inertial Measurement Unit], [Khối đo lường quán tính],
  [ISR], [Interrupt Service Routine], [Chương trình phục vụ ngắt],
  [MCU], [Microcontroller Unit], [Bộ vi điều khiển],
  [PCB], [Printed Circuit Board], [Mạch in],
  [PID], [Proportional-Integral-Derivative], [Bộ điều khiển tỉ lệ -- tích phân -- vi phân],
  [PWM], [Pulse-Width Modulation], [Điều chế độ rộng xung],
  [SPAD], [Single-Photon Avalanche Diode], [Điốt thác lũ đơn photon],
  [SWD], [Serial Wire Debug], [Giao diện nạp và gỡ lỗi hai dây],
  [ToF], [Time-of-Flight], [Đo khoảng cách theo thời gian bay của ánh sáng],
  [UART], [Universal Asynchronous Receiver-Transmitter], [Truyền thông nối tiếp không đồng bộ],
  [VCSEL], [Vertical-Cavity Surface-Emitting Laser], [Laser phát xạ mặt khoang dọc],
)

// ==============================================================================
// PHẦN NỘI DUNG CHÍNH
// ==============================================================================
#show: mainmatter

= Giới thiệu chung và đặt vấn đề

== Bối cảnh và tính cấp thiết của đề tài

Robot di động tự hành là hạt nhân của các hệ thống kho vận hiện đại: xe AGV vận chuyển hàng trong nhà máy, robot phân loại bưu kiện hay robot giao hàng trong tòa nhà đều phải giải cùng một bài toán gồm ba phần là biết mình đang ở đâu, nhận ra chướng ngại vật và đi tới đích theo một quỹ đạo an toàn. Cuộc thi Micromouse, ra đời từ cuối thập niên 1970, thu nhỏ bài toán đó vào một robot nằm gọn trong lòng bàn tay và từ lâu đã là bài tập kinh điển để rèn luyện kỹ năng thiết kế hệ thống nhúng.

Học phần Nhập môn Hệ thống nhúng tại Trường Đại học Công nghệ đặt ra một biến thể của bài toán này. Sa bàn không có tường: biên là băng dính đen dán trên sàn gạch, đường đi hình chữ U và trên đường có các khối xốp 10 × 10 × 10 cm. Điểm khác biệt quan trọng so với Micromouse truyền thống là robot không thể dựa vào vách để định vị và cảm biến khoảng cách không nhìn thấy đường biên. Robot phải tự định vị bằng encoder và con quay hồi chuyển, dùng cảm biến khoảng cách để nhận ra khối xốp và dùng cảm biến quang nhìn xuống sàn để không vượt ra ngoài vạch.

Những yêu cầu đó tạo ra ba thách thức điển hình của một hệ thống nhúng:

- _Tài nguyên hạn chế:_ toàn bộ việc đọc cảm biến, định vị, điều khiển động cơ và ra quyết định chạy trên một vi điều khiển có 256 KB Flash và 64 KB RAM, trên một bo mạch nhỏ hơn 10 × 10 cm.
- _Thời gian thực:_ vòng điều khiển tốc độ bánh xe phải chạy đều đặn hàng trăm lần mỗi giây, còn phản xạ khi chạm vạch biên phải nhanh hơn nhiều so với chu kỳ đó.
- _Độ tin cậy:_ luật thi phạt nặng mọi lỗi và xe bị khóa, không được nạp lại mã trong lượt thi chính thức, nên hệ thống phải tự hiệu chuẩn và tự xử lý tình huống bất thường.

== Mục tiêu của đề tài

*Mục tiêu chung.* Thiết kế trọn vẹn một robot Micromouse, từ mạch in đến firmware, có khả năng hoàn thành bài thi theo bộ luật chính thức của học phần với ưu tiên cao nhất là chạy sạch, không phạm lỗi.

*Mục tiêu kỹ thuật cụ thể.*

- Thiết kế bo mạch carrier 2 lớp nằm trong giới hạn kích thước 15 × 15 cm của luật thi, cắm kit STM32F401RCT6 và các module cảm biến, sẵn sàng gia công.
- Xây dựng hệ cảm biến ba tầng: bốn cảm biến ToF laser nhận diện vật cản, hai cảm biến dò vạch tương tự canh biên sân, IMU sáu trục kết hợp encoder để định vị.
- Viết firmware C không dùng hệ điều hành, có máy trạng thái bao trọn hai lượt thi, kể cả quy trình đặt lại xe sau khi bị can thiệp.
- Bám quỹ đạo bằng thuật toán Pure Pursuit ở tốc độ hành trình an toàn 25 đến 30 cm/s, vượt đủ 10 vật cản mà không chạm vạch biên.
- Kiểm chứng thuật toán dẫn đường bằng mô phỏng trước khi có phần cứng.

Tốc độ không phải là mục tiêu ưu tiên. Mục 2.1 chứng minh rằng với công thức điểm của cuộc thi, tăng tốc độ chỉ đem lại vài phần mười điểm trong khi một lỗi vạch làm mất 15 điểm.

== Phương pháp tiếp cận và phạm vi

Nhóm làm việc theo mô hình chữ V. Nhánh đi xuống gồm phân tích luật thi thành yêu cầu, thiết kế kiến trúc phần cứng và phần mềm, rồi thiết kế chi tiết từng khối mạch và từng module mã. Nhánh đi lên gồm kiểm tra từng phần: kiểm tra quy tắc thiết kế mạch in bằng DRC, biên dịch firmware không cảnh báo, chạy mô phỏng thuật toán dẫn đường trên máy tính; sau đó là tích hợp và thử nghiệm trên sa bàn thật.

Phạm vi của báo cáo dừng ở các bước đã hoàn thành tại thời điểm viết: thiết kế phần cứng đã xong và đã xuất tệp gia công, firmware đã biên dịch được, thuật toán dẫn đường đã được mô phỏng. Bước lắp ráp, hiệu chuẩn và chạy thử trên sa bàn chưa thực hiện và được trình bày dưới dạng kế hoạch ở Chương 5. Tọa độ thật của các vật cản do giảng viên công bố trong bản layout của buổi thi; trong báo cáo, nhóm dùng một bố trí giả định dựng theo hình minh họa của luật thi.

== Bố cục của báo cáo

Phần còn lại của báo cáo gồm bốn chương và phần kết luận. Chương 2 phân tích luật thi và trình bày cơ sở lý thuyết về động học, cảm biến và vi điều khiển. Chương 3 trình bày thiết kế phần cứng, bảng phân bổ chân GPIO và mạch in. Chương 4 trình bày kiến trúc firmware và các thuật toán điều khiển, dẫn đường, an toàn. Chương 5 trình bày kết quả mô phỏng, đánh giá mức độ đáp ứng mục tiêu và kế hoạch thử nghiệm. Phần kết luận tổng kết kết quả và nêu hướng phát triển.

= Tổng quan bài toán và cơ sở lý thuyết

== Phân tích bài toán và luật thi đấu

=== Sa bàn và vật cản

Sân thi đấu có kích thước 180 × 120 cm, ghép từ sáu viên gạch 60 × 60 cm của giảng đường (Hình 2.1). Biên sân và hình chữ U được dán bằng băng dính đen. Khối 60 × 60 cm ở giữa chữ U là vùng cấm đi tắt, đi vào đó bị tính như ra khỏi sân. Xe xuất phát sau vạch ở chân nhánh trái, đi lên, rẽ phải qua dải ngang phía trên rồi đi xuống nhánh phải tới vạch đích. Kích thước xe tối đa là 15 × 15 cm.

#figure(
  image("images/so_do_sa_ban_chu_u.svg", width: 95%),
  caption: [Sơ đồ sa bàn chữ U theo luật thi chính thức],
)

Vật cản là các khối xốp 10 × 10 × 10 cm, gồm hai loại:

- _Tám vật cản tĩnh_ giữ nguyên vị trí suốt buổi thi, có mặt ở cả hai lượt.
- _Hai vật cản ngẫu nhiên_ chỉ xuất hiện ở lượt 2. Sau khi xe đã đặt sau vạch xuất phát và bị khóa, đại diện nhóm bốc một thăm ở hộp A (vị trí 1, 2 hoặc 3) và một thăm ở hộp B (vị trí 4, 5 hoặc 6); trọng tài đặt hai khối vào đúng hai vị trí đó (Hình 2.2).

#figure(
  image("images/sau_vi_tri_boc_tham.svg", width: 100%),
  caption: [Sơ đồ phân bố vật cản và sáu vị trí bốc thăm của hai vật cản ngẫu nhiên],
)

Hệ quả quan trọng nhất của quy trình bốc thăm là số cách bố trí hai vật cản ngẫu nhiên hữu hạn và rất nhỏ: đúng 3 × 3 = 9 trường hợp. Toàn bộ chiến lược dẫn đường ở Chương 4 dựa trên nhận xét này.

=== Thể thức hai lượt

*Lượt 1 (quét bản đồ, tối đa 3 phút, không tính điểm).* Sân chỉ có vật cản tĩnh. Nhóm được lái xe bằng tay qua kết nối không dây để ghi nhận bản đồ. Thời gian còn dư được cộng sang lượt 2. Giữa hai lượt, nhóm được sửa mã và nạp lại firmware.

*Lượt 2 (tự hành, tính điểm).* Trong 30 giây đầu, xe đặt sau vạch xuất phát và bị khóa: không ai được chạm vào xe hay nạp mã, trong lúc đó trọng tài đặt hai vật cản ngẫu nhiên. Khi có hiệu lệnh, một thành viên bấm nút trên xe và xe tự chạy trong tối đa 4 phút cộng thời gian dư của lượt 1. Mọi lần chạm tay vào xe sau đó đều bị tính là chỉnh xe; xe được đặt lại trong bán kính 20 cm quanh vật cản gần nhất đã vượt hợp lệ.

Thể thức này dẫn tới hai yêu cầu thiết kế. Thứ nhất, mọi phép hiệu chuẩn cần xe đứng yên phải tự diễn ra trong 30 giây khóa xe mà không cần thao tác nào. Thứ hai, firmware cần một cơ chế chọn điểm đặt lại và chạy tiếp chỉ bằng hai nút bấm trên xe.

=== Công thức điểm và chiến lược

Điểm của lượt 2 được tính theo công thức

$ S = 10 n_"tĩnh" + 15 n_"nn" + 40 + (240 - t) / 6 + 10 - P, $

trong đó $n_"tĩnh"$ và $n_"nn"$ là số vật cản tĩnh và ngẫu nhiên đã vượt hợp lệ, 40 điểm là thưởng về đích, $t$ là thời gian chạy tính bằng giây, 10 điểm là thưởng chạy sạch và $P$ là tổng điểm phạt. Điểm tốc độ và điểm chạy sạch chỉ được tính khi xe về đích; điểm chạy sạch còn đòi hỏi không có lỗi nào. Bảng 2.1 quy mỗi loại lỗi ra số giây phải chạy nhanh hơn để bù lại, với tỉ giá 6 giây đổi 1 điểm của số hạng tốc độ.

#figure(
  data-table(
    columns: (2.6fr, 2.6fr, 1fr, 1.3fr),
    align: (left, left, center, center),
    [Lỗi đầu tiên trong lượt chạy], [Thành phần điểm bị mất], [Tổng], [Tương đương],
    [Một bánh ra hẳn ngoài vạch đen], [5 (phạt) + 10 (chạy sạch)], [15], [90 giây],
    [Xô lệch một vật cản tĩnh], [5 (phạt) + 10 (điểm vượt) + 10 (chạy sạch)], [25], [150 giây],
    [Xô lệch một vật cản ngẫu nhiên], [5 (phạt) + 15 (điểm vượt) + 10 (chạy sạch)], [30], [180 giây],
    [Chạm tay chỉnh xe], [10 (phạt) + 10 (chạy sạch)], [20], [120 giây],
  ),
  caption: [Cái giá của lỗi đầu tiên, quy đổi ra thời gian chạy],
)

Ngược lại, lợi ích của tốc độ rất nhỏ. Quỹ đạo dài khoảng 3 m; chạy ở 28 cm/s mất khoảng 11 giây, chạy ở 45 cm/s mất khoảng 7 giây. Chênh lệch 4 giây chỉ tương đương 0,7 điểm, trong khi rủi ro trượt bánh, lệch định vị và phanh không kịp tăng lên rõ rệt. Vì vậy nhóm thống nhất thứ tự ưu tiên xuyên suốt thiết kế:

#align(center)[_về đích và vượt đủ vật cản_ #sym.arrow.r _không phạm lỗi_ #sym.arrow.r _tốc độ_.]

Ví dụ trong chính văn bản luật thi minh họa điều này: nhóm về đích sau 70 giây và không phạm lỗi được 187 điểm, thắng nhóm về đích sau 48 giây nhưng hai lần ra vạch và xô lệch một vật cản (157 điểm).

Một điều kiện nữa chi phối việc thiết kế quỹ đạo: một vật cản chỉ được tính là đã vượt khi cả thân xe đã qua đường thẳng vuông góc với hướng chạy tại mép xa của vật cản, vật cản không bị xê dịch và xe đi hoàn toàn bên trong sân. Quỹ đạo vì vậy phải đi qua bên cạnh từng khối xốp chứ không được vòng ra ngoài sân.

== Mô hình động học vi sai

Robot có hai bánh chủ động đồng trục và một điểm tựa trượt ở mũi xe. Gọi $(x, y)$ là tọa độ điểm giữa trục bánh trong hệ tọa độ sân, $theta$ là góc hướng, $v$ là vận tốc dài và $omega$ là vận tốc góc. Mô hình động học là

$ dot(x) = v cos theta, quad dot(y) = v sin theta, quad dot(theta) = omega. $

Với $v_L$, $v_R$ là vận tốc dài của bánh trái và bánh phải, $W$ là khoảng cách giữa hai bánh:

$ v = (v_R + v_L) / 2, quad omega = (v_R - v_L) / W, $

và ngược lại, tốc độ đặt cho từng bánh khi biết $v$ và $omega$ là

$ v_L = v - (omega W) / 2, quad v_R = v + (omega W) / 2. $

Thiết kế cơ khí dùng bánh xe đường kính 32 mm (bán kính $r$ = 16 mm) và $W$ = 72 mm. Động cơ N20 định mức 6 V, tốc độ không tải 500 rpm tương ứng hộp số giảm tốc tỉ số truyền 1:30 theo thông số nhà sản xuất. Encoder từ gắn trên trục động cơ cho 7 xung mỗi vòng trên mỗi kênh; giải mã vuông pha ×4 phần cứng trên Timer STM32 cho $N$ = 7 × 4 × 30 = 840 xung mỗi vòng bánh xe. Quãng đường ứng với một xung đếm là

$ delta = (2 pi r) / N = (2 pi times 16) / 840 approx 0.120 "mm". $

Số xung trên 1 cm quãng đường di chuyển là xấp xỉ 83,6 xung/cm. Giá trị này được kiểm chứng thực tế khi hoàn thiện lắp ráp (Mục 5.3). Trong mỗi chu kỳ 1 ms, firmware đọc số xung $n_L$, $n_R$ của hai bánh và cập nhật vị trí:

$ Delta s = delta (n_L + n_R) / 2, quad x arrow.l x + Delta s cos theta, quad y arrow.l y + Delta s sin theta. $

Góc hướng $theta$ không lấy từ hiệu số xung của hai bánh mà lấy từ tích phân vận tốc góc của con quay hồi chuyển, vì sai số góc do trượt bánh làm sai lệch vị trí rất nhanh. Hiệu số xung encoder chỉ được dùng thay thế khi không tìm thấy IMU lúc khởi động.

== Nguyên lý các cảm biến

=== Cảm biến khoảng cách laser VL53L0X

VL53L0X phát xung laser hồng ngoại 940 nm từ một nguồn VCSEL và đo thời gian $Delta t$ để photon phản xạ quay về mảng điốt SPAD. Khoảng cách là

$ d = (c Delta t) / 2, $

với $c$ là vận tốc ánh sáng. Do đo thời gian chứ không đo cường độ, kết quả ít phụ thuộc vào màu sắc và độ phản xạ của bề mặt, khác với cảm biến hồng ngoại đo cường độ. Tầm đo ở chế độ mặc định khoảng 1,2 m với bề mặt sáng màu như xốp trắng [3].

Hai đặc tính của cảm biến ảnh hưởng trực tiếp đến thuật toán. Thứ nhất, trường nhìn là một hình nón có góc mở khoảng 25°, nên ở cự ly 50 cm vùng được chiếu rộng khoảng 22 cm: cảm biến cho biết có vật trong hình nón ở cự ly nào, không cho biết chính xác hướng nào. Thứ hai, mỗi phép đo cần một khoảng thời gian tích lũy photon; nhóm chọn ngân sách thời gian 20 ms cho mỗi phép đo, tương ứng tối đa khoảng 50 mẫu mỗi giây cho mỗi cảm biến.

=== Cảm biến quang phản xạ dò vạch Everlight ITR1502SR40A/TR8

ITR1502SR40A/TR8 là cảm biến quang phản xạ dạng dán bề mặt (SMD Subminiature Reflective Optical Sensor) tích hợp một diode phát hồng ngoại GaAs bước sóng đỉnh 940 nm và một phototransistor silicon NPN độ nhạy cao trong cùng một vỏ siêu nhỏ ($4,0 times 3,0 times 2,0 "mm"$) [7]. Cảm biến có khoảng cách làm việc tối ưu là 4,0 mm (dải đo hiệu quả từ 1,0 đến 6,0 mm). Với gầm xe cách sàn khoảng 2,4 đến 3,5 mm, bề mặt sàn sáng màu phản xạ mạnh tia hồng ngoại làm phototransistor dẫn bão hòa; ngược lại, dải băng dính đen hấp thụ hầu hết bức xạ hồng ngoại khiến phototransistor chuyển sang trạng thái ngắt.

Trong thiết kế phần cứng của nhóm, cực collector của phototransistor nối lên nguồn 3,3 V, cực emitter nối xuống đất qua điện trở tải 22 kΩ (mạch lặp emitter) và đưa thẳng vào kênh tương tự của ADC1 (PB0 cho mắt trái, PB1 cho mắt phải). Cách mắc này cho điện áp ra mức cao trên nền sàn trắng và điện áp ra mức thấp trên vạch băng dính đen (`LINE_TAPE_IS_LOW = 1`). Đặc biệt, cực catot của 2 LED phát hồng ngoại được điều khiển đóng cắt bởi transistor N-MOSFET AO3400A (Q2) thông qua chân PA8 (`LINE_LED_EN`). Thiết kế này cho phép vi điều khiển chủ động bật LED khi xe chạy hoặc tắt LED để tiết kiệm năng lượng và hỗ trợ thuật toán bù trừ ánh sáng môi trường động.

Ngưỡng phân biệt sàn và vạch không cố định mà được vi điều khiển tự động học và cân chỉnh từ độ sáng thật của sàn trong 30 giây khóa xe trước khi xuất phát. Khi phát hiện mép vạch đen, sự sụt giảm điện áp trên chân ADC lập tức kích hoạt bộ giám sát ngưỡng Analog Watchdog (AWD) để can thiệp phanh xe khẩn cấp.

=== Cảm biến quán tính MPU-6050

MPU-6050 gồm con quay hồi chuyển ba trục và gia tốc kế ba trục, giao tiếp I2C. Robot dùng vận tốc góc quanh trục thẳng đứng $omega_z$ để tính góc hướng:

$ theta(t) = theta_0 + integral_0^t (omega_z (tau) - b) dif tau, $

trong đó $b$ là độ lệch không (bias) của con quay. Nếu không trừ $b$, góc hướng trôi đều theo thời gian ngay cả khi xe đứng yên. Vì vậy firmware ước lượng $b$ trong 30 giây khóa xe: mẫu được gom thành các cửa sổ nửa giây, cửa sổ nào có biên độ dao động vượt 2 °/s (xe bị chạm) thì bị loại, và $b$ là trung bình của các cửa sổ được giữ lại. Gia tốc kế không dùng để định vị; nó chỉ dùng để phát hiện xe bị nhấc lên, khi thân xe nghiêng quá khoảng 35°.

== Vi điều khiển STM32F401RCT6

STM32F401RCT6 dùng lõi ARM Cortex-M4 có khối dấu phẩy động đơn chính xác, chạy tối đa 84 MHz, có 256 KB Flash và 64 KB SRAM [1]. Khối FPU cho phép viết toàn bộ phép tính lượng giác của định vị và bám quỹ đạo bằng số thực mà không ảnh hưởng tới chu kỳ điều khiển. Bảng 2.2 liệt kê các ngoại vi mà thiết kế sử dụng.

#figure(
  data-table(
    columns: (1.1fr, 2.4fr, 3fr),
    [Ngoại vi], [Cấu hình], [Nhiệm vụ],
    [TIM2 (32 bit)], [4 kênh PWM, 20 kHz, 4200 mức], [Điều khiển bốn ngõ vào của DRV8833, cùng pha],
    [TIM3, TIM4], [Chế độ encoder, đếm ×4], [Đếm xung encoder trái và phải bằng phần cứng],
    [TIM5 (32 bit)], [Đếm tự do 1 MHz], [Mốc thời gian micro giây],
    [TIM10], [Ngắt 1 kHz], [Nhịp điều khiển thời gian thực],
    [ADC1], [12 bit, quét liên tục, có AWD], [Hai mắt dò vạch và điện áp pin],
    [I2C1], [400 kHz], [Bốn VL53L0X và MPU-6050],
    [USART1], [115200 bps, ngắt thu phát], [Bluetooth HC-05],
    [EXTI13], [Sườn lên], [Tín hiệu dữ liệu sẵn sàng của MPU-6050],
  ),
  caption: [Các ngoại vi của STM32F401RCT6 được sử dụng],
)

= Thiết kế phần cứng và sơ đồ kết nối ngoại vi

== Sơ đồ khối tổng thể

Phần cứng được tổ chức quanh một bo mạch carrier: kit vi điều khiển và các module cắm vào bo qua hàng rào chân 2,54 mm, linh kiện thụ động được hàn dán trực tiếp. Cách làm này cho phép thay một module hỏng ngay tại buổi thi. Hình 3.1 mô tả năm khối chức năng và các đường kết nối.

#figure(
  kind: image,
  block(width: 100%, stroke: 0.8pt + black, inset: 10pt)[
    #set text(size: 11pt)
    #set par(justify: false, first-line-indent: 0pt, leading: 0.6em)
    #let khoi(title, ..lines) = rect(width: 100%, stroke: 0.6pt + black, inset: 7pt)[
      #align(center)[*#title*]
      #v(-2pt)
      #lines.pos().join(linebreak())
    ]
    #grid(
      columns: (1fr, 1.15fr, 1fr),
      column-gutter: 9pt,
      row-gutter: 9pt,
      align: horizon,
      khoi([KHỐI NGUỒN], [Pin LiPo 2S 6,0--8,4 V], [Công tắc SW1, P-MOSFET AO3401A (Q1)], [Buck 5 V / 3 A], [LDO 3,3 V trên kit], [Phân áp đo pin #sym.arrow.r PA4]),
      grid.cell(rowspan: 2, rect(width: 100%, stroke: 1.4pt + black, inset: 9pt)[
        #align(center)[*KHỐI XỬ LÝ TRUNG TÂM* \ *STM32F401RCT6* \ (Black Pill V3.1, 84 MHz)]
        #v(2pt)
        TIM2: 4 × PWM 20 kHz \
        TIM3, TIM4: encoder ×4 \
        ADC1: IN4, IN8, IN9 + AWD \
        I2C1: 400 kHz \
        USART1: 115200 bps \
        GPIO: XSHUT, nSLEEP, nút, LED \
        USB-C (DFU), SWD
      ]),
      khoi([KHỐI ĐỘNG LỰC], [Cầu H kép DRV8833], [nSLEEP #sym.arrow.l PA5], [2 × động cơ N20], [2 × encoder từ #sym.arrow.r TIM3/TIM4]),
      khoi([GIAO TIẾP NGƯỜI DÙNG], [Nút START (PA15)], [Nút MODE (PB5)], [LED trạng thái (PB10)], [Bluetooth HC-05 (USART1)]),
      khoi([KHỐI CẢM BIẾN], [4 × VL53L0X (I2C1)], [XSHUT: PB12..PB15], [2 × ITR1502 #sym.arrow.r PB0, PB1], [LED phát IR: PA8 #sym.arrow.r Q2], [MPU-6050 (I2C1, PC13)]),
    )
  ],
  caption: [Sơ đồ khối phần cứng của robot],
)

Bảng 3.1 liệt kê các linh kiện chính theo đúng tệp mạch in hiện tại (phiên bản V3). So với bản V2, phiên bản này bỏ công tắc DIP và ba LED trạng thái, bỏ module ADC ngoài cho cảm biến dò vạch và đưa hai mắt quang phản xạ SMD ITR1502SR40A lên thẳng bo mạch.

#figure(
  data-table(
    columns: (1.25fr, 3fr, 0.6fr, 3fr),
    align: (left, left, center, left),
    [Ký hiệu], [Linh kiện], [SL], [Ghi chú],
    [U1], [Kit STM32F401RCT6 (Black Pill V3.1)], [1], [Đế cắm 2 × 20, có LDO 3,3 V và cổng USB-C],
    [J2], [Module cầu H kép DRV8833], [1], [VM 2,7 đến 10,8 V],
    [J7, J8], [Động cơ N20 có hộp số và encoder từ], [2], [Cáp 6 dây: động cơ, 3,3 V, A, B, GND],
    [J3 đến J6], [Module VL53L0X], [4], [Cấp 3,3 V; địa chỉ `0x30` đến `0x33`],
    [SENS1, SENS2], [ITR1502SR40A/TR8], [2], [Mắt quang SMD ở mũi bo, nhìn xuống sàn],
    [U2], [Module MPU-6050], [1], [Địa chỉ I2C `0x68`],
    [J10], [Module Bluetooth HC-05], [1], [USART1, 115200 bps],
    [J12], [Module buck DC-DC 5 V / 3 A], [1], [17,5 × 12 mm, hàn trực tiếp],
    [Q1], [P-MOSFET AO3401A], [1], [Chống cắm ngược cực pin ($R_(D S(o n)) approx 40 "m"Omega$, sụt áp $approx 0 "V"$)],
    [SW1], [Công tắc gạt SS12D00], [1], [Công tắc nguồn],
    [SW3, SW4], [Nút nhấn dán], [2], [MODE và START],
    [C3, C5], [Tụ tantalum 100 µF / 16 V], [2], [Tụ khối cho đường pin và DRV8833],
    [R, C, LED], [Điện trở 0603, tụ 0603/0805, LED 0805], [30], [17 điện trở, 11 tụ, 2 LED],
  ),
  caption: [Danh mục linh kiện chính trên bo mạch V3],
)

== Thiết kế chi tiết các khối mạch

=== Khối nguồn

Nguồn là pin LiPo 2S, điện áp từ 6,0 V (cạn) đến 8,4 V (đầy). Dòng điện đi qua đầu nối J11, công tắc SW1 và mạch bảo vệ chống cắm ngược cực dùng P-MOSFET AO3401A (Q1), tạo thành đường `+BATT`. Nhờ nội trở dẫn chỉ khoảng 40 mΩ, sụt áp trên MOSFET gần như bằng 0 V (thay vì làm sụt khoảng 0,45 V nếu dùng điốt Schottky), giữ nguyên trọn vẹn năng lượng cho động cơ. Từ `+BATT` có hai nhánh:

- Nhánh động lực cấp thẳng cho chân VM của DRV8833. Động cơ không lấy điện qua mạch hạ áp để mạch hạ áp không phải chịu dòng khởi động, và điện áp 8,4 V vẫn nằm trong giới hạn 10,8 V của DRV8833.
- Nhánh điều khiển đi qua module hạ áp xung 5 V / 3 A tạo đường `+5V0`, cấp vào chân 5 V của kit. Mạch ổn áp tuyến tính trên kit hạ tiếp xuống 3,3 V cho vi điều khiển, bốn cảm biến ToF, encoder, IMU và các điện trở kéo lên.

Nhóm chọn module hạ áp bản 5 V chứ không phải 3,3 V vì cấp 3,3 V thẳng vào chân 3V3 của kit sẽ đẩy điện ngược vào ngõ ra của mạch ổn áp trên kit. Bảng 3.2 tổng hợp dòng tải của từng đường nguồn.

#figure(
  data-table(
    columns: (2.6fr, 1.4fr, 1.4fr),
    align: (left, center, center),
    [Tải], [Dòng điển hình], [Dòng đỉnh],
    [Hai động cơ N20 qua DRV8833], [0,30 A], [2,4 A (khởi động, kẹt bánh)],
    [Bốn VL53L0X], [80 mA], [160 mA],
    [Hai encoder từ], [20 mA], [20 mA],
    [Kit STM32F401], [50 mA], [80 mA],
    [Tổng đường `+BATT`], [khoảng 0,5 A], [khoảng 2,7 A],
  ),
  caption: [Dòng tải ước tính của các khối],
)

Điện áp pin được đo qua cầu phân áp $R_1$ = 100 kΩ, $R_2$ = 33 kΩ nối vào PA4:

$ V_"PA4" = V_"pin" R_2 / (R_1 + R_2) = V_"pin" / 4.03. $

Khi pin đầy, $V_"PA4"$ = 8,4 / 4,03 = 2,08 V, thấp hơn 3,3 V; dòng qua cầu chỉ 63 µA. Firmware dùng điện áp đo được cho hai việc: chuẩn hóa độ rộng xung để tốc độ động cơ không đổi khi pin yếu dần, và cảnh báo khi pin xuống dưới 6,6 V (3,3 V mỗi cell). Ngưỡng 6,6 V còn bảo đảm ngõ vào mạch hạ áp cao hơn 5 V ít nhất 1,6 V để mạch Buck hoạt động ổn định.

=== Khối động lực

DRV8833 là mạch cầu H kép, mỗi cầu chịu dòng hiệu dụng 1,5 A và dòng đỉnh 2 A, điện trở dẫn tổng của hai transistor trên một nhánh khoảng 0,36 Ω [2]. Bốn ngõ vào IN1 đến IN4 nối với bốn kênh của TIM2 trên PA0 đến PA3. Dùng chung một timer cho cả bốn kênh bảo đảm hai động cơ được băm xung cùng tần số và cùng pha. Tần số 20 kHz nằm ngoài dải nghe được; với xung nhịp timer 84 MHz, chu kỳ đếm là 4200 nên độ phân giải độ rộng xung tốt hơn 0,03 %.

Chân nSLEEP nối với PA5 qua điện trở 2,2 kΩ. Module DRV8833 có sẵn điện trở kéo chân này lên đường pin; điện trở nối tiếp giới hạn dòng chạy ngược vào chân vi điều khiển. Firmware giữ nSLEEP ở mức thấp cho tới khi khởi tạo xong, nên động cơ không giật khi bật nguồn.

Firmware điều khiển theo kiểu suy giảm chậm: một ngõ vào giữ ở mức cao, ngõ còn lại mang xung PWM đảo. Trong phần tắt của chu kỳ, hai đầu cuộn dây bị nối tắt nên tốc độ gần tuyến tính với độ rộng xung. Đặt cả hai ngõ vào ở mức cao là phanh điện, được dùng cho phản xạ dừng khẩn cấp.

=== Mảng bốn cảm biến ToF và cơ chế đổi địa chỉ I2C

Bốn module VL53L0X đặt ở mũi xe, theo thứ tự tín hiệu `XSHUT_1` đến `XSHUT_4` là chéo-trái (+45°), trước-trái (+10°), trước-phải (−10°) và chéo-phải (−45°) tạo thành mảng cánh cung đối xứng nhìn bao quát toàn bộ phía trước và hai bên sườn xe. Firmware định các góc lắp này tương ứng trong mảng tham số, bảo đảm độ phân giải và trường bao quát phát hiện vật cản tối ưu cho thuật toán định vị không gian.

Mọi VL53L0X khi cấp nguồn đều có địa chỉ I2C `0x29`, nên không thể nối bốn cảm biến lên một bus nếu không đổi địa chỉ. Giải pháp là dùng chân XSHUT của từng module, nối riêng tới PB12 đến PB15 và có điện trở kéo lên 10 kΩ. Trình tự khởi động như sau:

+ Kéo cả bốn chân XSHUT xuống thấp, cả bốn cảm biến tắt.
+ Thả chân XSHUT của cảm biến thứ nhất. Cảm biến khởi động ở địa chỉ `0x29`; firmware ghi địa chỉ mới `0x30` vào thanh ghi địa chỉ của nó.
+ Lặp lại với cảm biến thứ hai, ba, bốn và các địa chỉ `0x31`, `0x32`, `0x33`. Ở mỗi bước chỉ có đúng một cảm biến trả lời tại `0x29`.
+ Nếu một cảm biến không trả lời, chân XSHUT của nó được giữ thấp để nó không chiếm địa chỉ mặc định, và firmware tiếp tục với các cảm biến còn lại.

Các chân XSHUT được điều khiển kiểu cực máng hở vì đã có điện trở kéo lên 3,3 V. Bus I2C chạy ở 400 kHz với điện trở kéo lên 4,7 kΩ trên bo, mắc song song với điện trở kéo lên có sẵn trên các module.

=== Khối cảm biến dò vạch

Hai mắt quang phản xạ SMD Everlight ITR1502SR40A (SENS1, SENS2) đặt ở hai mép mũi bo mạch, nối thẳng vào PB0 (kênh ADC1_IN8, mắt trái) và PB1 (kênh ADC1_IN9, mắt phải); LED phát hồng ngoại được cấp nguồn qua N-MOSFET AO3400A (Q2) điều khiển từ chân PA8 (`LINE_LED_EN`). So với các module dò vạch dùng mạch so sánh và biến trở cơ học bên ngoài, cách nối thẳng vào ADC có ba lợi ích: bớt một module và dây nối, ngưỡng được tính bằng phần mềm theo độ sáng thật của sàn thay vì vặn biến trở dễ rung lệch, và cho phép dùng ngắt Analog Watchdog của ADC làm phản xạ phanh tức thì.

ADC1 được cấu hình chạy liên tục: nhóm chuyển đổi thường gồm kênh đo pin, sau mỗi lần chuyển đổi thường ADC tự chèn hai kênh dò vạch thuộc nhóm chèn. Bộ giám sát ngưỡng chỉ theo dõi nhóm chèn, nên điện áp pin không bao giờ kích hoạt nhầm ngắt. Với xung nhịp ADC 21 MHz, thời gian lấy mẫu 480 chu kỳ cho kênh pin (trở kháng nguồn cao) và 84 chu kỳ cho mỗi kênh dò vạch, một vòng quét dài

$ T_"quét" = ((480 + 12) + 2 times (84 + 12)) / (21 "MHz") approx 33 "µs". $

Đây là độ trễ lớn nhất từ lúc mắt dò vạch vượt ngưỡng đến lúc ngắt được phát sinh. Ở tốc độ 28 cm/s, xe đi được chưa tới 0,01 mm trong khoảng thời gian đó.

== Bảng phân bổ chân GPIO

Bảng 3.3 liệt kê toàn bộ chân vi điều khiển được sử dụng trong phiên bản V3, gồm 25 chân tín hiệu. Ba nguyên tắc phân bổ là: mỗi nhóm chức năng dùng trọn một ngoại vi phần cứng (bốn kênh PWM trên một timer, mỗi encoder một timer), tín hiệu tương tự nằm trên các chân có kênh ADC, và không dùng các chân phục vụ việc nạp mã.

#figure(
  data-table(
    columns: (0.9fr, 1.5fr, 1.6fr, 3.4fr),
    [Chân], [Tên tín hiệu], [Ngoại vi], [Nhiệm vụ],
    [PA0], [`MOT_IN1`], [TIM2_CH1], [PWM động cơ trái, chiều 1],
    [PA1], [`MOT_IN2`], [TIM2_CH2], [PWM động cơ trái, chiều 2],
    [PA2], [`MOT_IN3`], [TIM2_CH3], [PWM động cơ phải, chiều 1],
    [PA3], [`MOT_IN4`], [TIM2_CH4], [PWM động cơ phải, chiều 2],
    [PA4], [`VBAT_SENSE`], [ADC1_IN4], [Đo điện áp pin qua cầu phân áp 100 kΩ / 33 kΩ],
    [PA5], [`MOT_EEP`], [GPIO ra], [nSLEEP của DRV8833, qua điện trở 2,2 kΩ],
    [PA6], [`ENC_L_A`], [TIM3_CH1], [Encoder trái, pha A],
    [PA7], [`ENC_L_B`], [TIM3_CH2], [Encoder trái, pha B],
    [PA8], [`LINE_LED_EN`], [GPIO ra], [Kích hoạt N-MOSFET Q2 cấp nguồn LED phát hồng ngoại ITR1502],
    [PA9], [`UART1_TX`], [USART1_TX], [Gửi dữ liệu đo về máy tính qua HC-05],
    [PA10], [`UART1_RX`], [USART1_RX], [Nhận lệnh lái tay ở lượt 1],
    [PA15], [`BTN_START`], [GPIO vào], [Nút xuất phát, tích cực mức thấp, kéo lên 10 kΩ],
    [PB0], [`LINE_SENS_L`], [ADC1_IN8], [Mắt dò vạch trái (ITR1502SR40A, mạch lặp cực phát)],
    [PB1], [`LINE_SENS_R`], [ADC1_IN9], [Mắt dò vạch phải (ITR1502SR40A, mạch lặp cực phát)],
    [PB5], [`BTN_MODE`], [GPIO vào], [Nút chọn chế độ và chọn điểm đặt lại],
    [PB6], [`ENC_R_A`], [TIM4_CH1], [Encoder phải, pha A],
    [PB7], [`ENC_R_B`], [TIM4_CH2], [Encoder phải, pha B],
    [PB8], [`I2C1_SCL`], [I2C1_SCL], [Xung nhịp I2C 400 kHz],
    [PB9], [`I2C1_SDA`], [I2C1_SDA], [Dữ liệu I2C],
    [PB10], [`LED_STATUS`], [GPIO ra], [LED báo trạng thái (cực catot, tích cực mức thấp)],
    [PB12], [`XSHUT_1`], [GPIO ra], [ToF chéo-trái (+45°), đổi địa chỉ thành `0x30`],
    [PB13], [`XSHUT_2`], [GPIO ra], [ToF trước-trái (+10°), đổi địa chỉ thành `0x31`],
    [PB14], [`XSHUT_3`], [GPIO ra], [ToF trước-phải (−10°), đổi địa chỉ thành `0x32`],
    [PB15], [`XSHUT_4`], [GPIO ra], [ToF chéo-phải (−45°), đổi địa chỉ thành `0x33`],
    [PC13], [`MPU_INT`], [EXTI13], [Ngắt dữ liệu sẵn sàng của MPU-6050],
  ),
  caption: [Phân bổ chân GPIO của STM32F401RCT6 (phiên bản V3)],
)

Các chân được cố ý để nguyên:

- PA11 và PA12 là đường dữ liệu USB của cổng USB-C trên kit, dùng để nạp firmware ở chế độ DFU.
- PA13 và PA14 là giao diện SWD để nạp và gỡ lỗi bằng ST-Link.
- PB2 là chân BOOT1. Vị trí điện trở kéo lên R4 trên bo được để trống, vì kéo chân này lên mức cao sẽ khiến vi điều khiển không vào được bộ nạp hệ thống khi giữ nút BOOT0.
- PB3 và PB4 được giải phóng sau khi bỏ công tắc DIP; PC14 và PC15 được đưa ra một đầu nối dự phòng. Chân PA8 được tái sử dụng để điều khiển bật/tắt nguồn LED phát hồng ngoại (`LINE_LED_EN`).

Trên STM32F4, PA15 mặc định mang chức năng JTAG nhưng chỉ cần cấu hình lại là chân vào thông thường; giao diện SWD trên PA13 và PA14 không bị ảnh hưởng.

== Bố trí linh kiện và cách ly tín hiệu trên bo mạch

Bo mạch carrier 2 lớp kích thước 90,0 × 81,5 mm được thiết kế trên KiCad 10 đóng vai trò là khung liên kết cơ khí và điện tử giữa kit vi điều khiển và toàn bộ cảm biến, cơ cấu chấp hành (Hình 3.2). Nhằm bảo đảm tính tin cậy cao nhất cho hệ thống nhúng trong môi trường thi đấu rung lắc và có dòng tải động cơ lớn, thiết kế tập trung vào ba nguyên tắc phần cứng trọng tâm:

#figure(
  grid(
    columns: (1fr, 1fr),
    column-gutter: 0.4cm,
    image("images/img_pcb_top.png", width: 100%), image("images/img_pcb_bottom.png", width: 100%),
  ),
  caption: [Mô hình 3D của bo mạch: mặt trên (trái) và mặt dưới (phải)],
)

*Phân chia phân vùng công suất và tín hiệu điều khiển (Domain Partitioning).* Bo mạch chia thành hai khu vực rõ rệt. Nửa phía sau tập trung khối động lực gồm cổng vào pin LiPo, công tắc nguồn, MOSFET bảo vệ Q1, mạch cầu H DRV8833 và hai đầu nối động cơ N20. Nửa phía trước dành trọn vẹn cho khối xử lý tín hiệu yếu gồm kit vi điều khiển STM32F401, mảng bốn cảm biến ToF, module MPU-6050 và hai mắt dò vạch quang học SMD. Việc gom khối công suất về phía đuôi giúp các đường dòng điện lớn của động cơ khép kín cục bộ, không chạy xuyên qua khu vực xử lý của vi điều khiển.

*Cách ly chống xuyên nhiễu cho tín hiệu tương tự và bus số (Noise Mitigation).* Đường tín hiệu tương tự của hai mắt dò vạch quang học (`LINE_SENS_L`, `LINE_SENS_R`) đi trực tiếp về chân `PB0` và `PB1` (ADC1) theo lộ trình ngắn nhất, được định tuyến ở mặt dưới và cách ly xa các đường băm xung PWM tần số 20 kHz của timer TIM2 ở mặt trên. Điều này triệt tiêu hiện tượng xuyên nhiễu điện dung (capacitive crosstalk) có thể gây sai lệch kết quả đọc ngưỡng Analog Watchdog. Bus số I2C1 (PB8, PB9) được thiết kế điện trở kéo lên 4,7 kΩ trên bo kết hợp điện trở kéo trên từng module để bảo đảm sườn lên của xung nhịp đạt chuẩn ở tốc độ 400 kHz.

*Tiếp địa liên tục và ổn định điện áp cục bộ (Grounding & Decoupling).* Cả hai mặt bo mạch được phủ đồng tiếp địa (GND plane) tối đa, nối thông với nhau bằng mạng lưới lỗ xuyên để tạo đường trở về có trở kháng thấp nhất cho dòng điện. Hai tụ khối tantalum 100 µF / 16 V được đặt trực tiếp tại ngõ vào pin và chân cấp nguồn VM của DRV8833 để giải trừ hiện tượng sụt áp xung tức thời khi động cơ đổi chiều quay hoặc khởi động đột ngột, bảo đảm điện áp cấp cho vi điều khiển không bị dao động gây reset ngoài ý muốn.

= Kiến trúc phần mềm nhúng và thuật toán điều khiển

== Kiến trúc phân tầng

Firmware viết bằng C11, không dùng hệ điều hành thời gian thực, xây dựng trên thư viện CMSIS và HAL của ST và được biên dịch bằng `arm-none-eabi-gcc` thông qua CMake. Mã nguồn chia thành năm tầng, tầng trên chỉ gọi xuống tầng dưới (Bảng 4.1).

#figure(
  data-table(
    columns: (1.2fr, 2.8fr, 3fr),
    [Tầng], [Module], [Chức năng & Nhiệm vụ],
    [`app`], [`app_fsm`, `control_task`, `sensor_hub`, `ui`, `robot_config.h`], [Máy trạng thái thi đấu, tác vụ thời gian thực 1 kHz, phục vụ cảm biến, giao diện nút và LED, tập trung tham số cấu hình],
    [`navigation`], [`path_library_9cases`, `tof_voting`], [Thư viện 9 quỹ đạo tính sẵn, thuật toán nhận diện và xác định vị trí vật cản ToF],
    [`control`], [`odometry`, `motor_pid`, `vel_profile`, `pure_pursuit`, `safety_guard`], [Ước lượng trạng thái (odometry), điều khiển vòng kín tốc độ (PID), tạo biên dạng tốc độ, bám quỹ đạo Pure Pursuit và phản xạ an toàn],
    [`drivers`], [`drv8833`, `vl53l0x`, `mpu6050`, `itr1502`, `hc05`], [Giao tiếp và điều khiển trực tiếp từng linh kiện ngoại vi],
    [`bsp`], [Xung nhịp, GPIO, PWM, encoder, ADC, I2C, USART, nhịp 1 kHz], [Khởi tạo xung nhịp, ngắt hệ thống, cấu hình và truy cập thanh ghi ngoại vi vi điều khiển],
  ),
  caption: [Các tầng của firmware],
)

Bản dựng hiện tại chiếm 40,6 KB Flash (15,5 % của 256 KB) và 3,6 KB RAM (5,5 % của 64 KB), biên dịch không có cảnh báo. Mọi hằng số phụ thuộc vào robot thật đều tập trung trong tệp `robot_config.h` và được đánh dấu là cần đo hoặc cần tinh chỉnh.

=== Phân chia theo thời gian

Không có hệ điều hành, tính thời gian thực được bảo đảm bằng cách chia công việc thành ba mức ưu tiên (Bảng 4.2). Giao tiếp I2C là thao tác chậm và có thể bị treo, nên được đặt hoàn toàn trong vòng lặp nền và có giới hạn thời gian chờ 5 ms. Các ngắt không bao giờ chạm vào bus I2C, vì vậy vòng điều khiển động cơ không bị ảnh hưởng dù một cảm biến ngừng trả lời.

#figure(
  data-table(
    columns: (1.7fr, 1.1fr, 3.6fr),
    [Ngữ cảnh], [Chu kỳ], [Công việc],
    [Ngắt ADC, ưu tiên 0], [Theo sự kiện], [Mắt dò vạch vượt ngưỡng: phanh động cơ ngay],
    [Ngắt TIM10, ưu tiên 1], [1 ms], [Đọc encoder, cập nhật vị trí, xác nhận sự kiện vạch, chạy máy trạng thái an toàn],
    [Trong ngắt TIM10], [5 ms], [Ước lượng tốc độ bánh xe, vòng điều khiển tốc độ, xuất PWM],
    [Vòng lặp nền], [Liên tục], [Đọc IMU khoảng 500 lần mỗi giây, hỏi lần lượt bốn cảm biến ToF, đo pin],
    [Vòng lặp nền], [10 ms], [Máy trạng thái, nhận diện vật cản ToF, Pure Pursuit, biên dạng tốc độ],
  ),
  caption: [Phân chia công việc theo ngữ cảnh thực thi],
)

Nếu dao động thạch anh 25 MHz không khởi động được, firmware tự chuyển sang dao động nội 16 MHz và vẫn chạy ở 84 MHz, đồng thời báo cảnh báo qua Bluetooth.

=== Máy trạng thái thi đấu

Máy trạng thái có sáu trạng thái (Hình 4.1 và Bảng 4.3). Xe luôn khởi động vào trạng thái `ARMED`, là trạng thái dành cho 30 giây khóa xe: không cần thao tác nào, xe tự học độ lệch của con quay và độ sáng của sàn.

#figure(
  kind: image,
  block(width: 100%, stroke: 0.6pt + black, inset: 12pt)[
    #set text(size: 11pt)
    #set par(justify: false, first-line-indent: 0pt, leading: 0.6em)
    #let st(name) = box(stroke: 0.8pt + black, inset: (x: 8pt, y: 6pt), radius: 3pt)[*#name*]
    #let ar(label) = [#text(size: 9pt)[#label] \ #sym.arrow.r.long]
    #let note(body) = text(size: 9pt)[#body]
    #grid(
      columns: (auto, 1fr, auto, 1fr, auto, 1fr, auto),
      row-gutter: 14pt,
      align: center + horizon,
      st[ARMED], ar[START], st[START_DELAY], ar[sau 0,3 s], st[RUN], ar[hết đường], st[FINISHED],
      note[#sym.arrow.b MODE], [], note[#sym.arrow.t START], [], note[#sym.arrow.b dừng xe], [], note[#sym.arrow.b MODE],
      st[MANUAL], [], grid.cell(colspan: 3, st[RECOVERY]), [], st[ARMED],
    )
    #v(4pt)
    #note[Dừng xe: bấm nút bất kỳ, xe bị nhấc lên, hoặc bị chặn sau ba lần thử. Trong RECOVERY, nút MODE chọn điểm đặt lại. Từ MANUAL, nút MODE đưa xe về ARMED.]
  ],
  caption: [Sơ đồ chuyển trạng thái của firmware],
)

#figure(
  data-table(
    columns: (1.3fr, 3.6fr, 1.7fr),
    [Trạng thái], [Hoạt động], [LED],
    [`ARMED`], [Động cơ thả trôi. Học độ lệch con quay và độ sáng sàn. START: bắt đầu lượt 2; MODE: sang lái tay], [Nháy chậm, sáng hẳn khi đã sẵn sàng],
    [`START_DELAY`], [Chờ ngón tay rời nút và thêm 0,3 s để xe hết rung, rồi đặt lại vị trí], [Nháy rất nhanh],
    [`RUN`], [Lượt 2: nhận diện vật cản ToF, bám quỹ đạo, phản xạ an toàn], [Nháy nhanh],
    [`RECOVERY`], [Động cơ thả trôi. MODE: chọn điểm đặt lại kế tiếp; START: chạy tiếp], [Nháy N lần: điểm thứ N],
    [`FINISHED`], [Phanh 1 giây rồi thả trôi; gửi thời gian chạy và số sự kiện an toàn], [Sáng hẳn],
    [`MANUAL`], [Lượt 1: lái tay qua Bluetooth, gửi vị trí xe và tọa độ mặt vật cản], [Chớp ngắn mỗi giây],
  ),
  caption: [Các trạng thái của firmware],
)

Trạng thái `RECOVERY` hiện thực quy tắc chỉnh xe của luật thi. Thư viện quỹ đạo lưu chín điểm đặt lại: vạch xuất phát và một điểm ngay sau mỗi vật cản tĩnh. Khi xe bị dừng, firmware chọn sẵn điểm gần nhất đã đi qua; người thi đặt xe tại đó theo hướng đường chạy, bấm MODE nếu muốn đổi điểm rồi bấm START. Vị trí và góc hướng của xe được đặt lại theo điểm đã chọn, kết quả nhận diện vật cản trước đó được bảo lưu.

Ở trạng thái `MANUAL`, xe nhận các lệnh một ký tự `F`, `B`, `L`, `R`, `S` (tiến, lùi, trái, phải, dừng), `1` đến `9` (mức tốc độ) và `X` (kết thúc, báo thời gian). Xe tự dừng nếu quá 1 giây không nhận được lệnh, phòng trường hợp mất kết nối. Trong lúc chạy, xe gửi mười lần mỗi giây vị trí của mình và gửi tọa độ điểm mà mỗi tia ToF chạm tới trong phạm vi 60 cm. Từ dữ liệu này nhóm xác định tọa độ tám vật cản tĩnh để tính lại quỹ đạo trước lượt 2.

=== Vòng điều khiển tốc độ bánh xe

Mỗi bánh xe có một vòng điều khiển riêng chạy ở 200 Hz (chu kỳ 5 ms). Ở tốc độ hành trình 28 cm/s, mỗi bánh phát khoảng 2,34 xung encoder mỗi mili giây (tương đương 2340 Hz), nếu ước lượng tốc độ ở 1 kHz thì sai số lượng tử hóa rất lớn; gom tích lũy trong 5 ms cho khoảng 12 xung và kết hợp bộ lọc thông thấp IIR bậc một ($alpha = 0","5$) để tín hiệu vận tốc mượt mà. Luật điều khiển gồm thành phần truyền thẳng (feed-forward) và thành phần PI:

$ V = K_v dot.op v^* + K_s dot.op "sign"(v^*) + K_p dot.op e + integral_(0)^(t) K_i dot.op e dif t, quad e = v^* - v, $

trong đó $V$ là điện áp cần đặt lên động cơ, $v^*$ là tốc độ đặt và $v$ là tốc độ đo. Thành phần truyền thẳng $K_v v^*$ cung cấp phần lớn điện áp cần thiết, $K_s$ bù ma sát tĩnh, khâu PI chỉ phải sửa sai số còn lại. Độ rộng xung là $V \/ V_"pin"$ với $V_"pin"$ đo được, nên đáp ứng không đổi khi pin yếu dần. Điện áp đặt lên động cơ bị giới hạn ở 6 V, còn cách giới hạn thành phần tích phân được cải thiện so với cách kẹp cứng, như trình bày ở Mục 4.1.4. Vòng điều khiển không dùng khâu vi phân vì tín hiệu tốc độ từ encoder có nhiễu lượng tử lớn. Từ thông số datasheet động cơ N20 6 V 500 rpm (dòng không tải 30 mA, dòng kẹt 300 mA cho nội trở $R = 20 Omega$, tốc độ cực đại không tải 83,8 cm/s), các hệ số khởi đầu được tính toán lý thuyết là $K_v$ = 0,0645 V·s/cm (bù sức phản điện động), $K_s$ = 0,60 V (bù ma sát tĩnh), $K_p$ = 0,045 V·s/cm và $K_i$ = 0,50 V/cm; chúng sẽ được tinh chỉnh thực nghiệm trên sàn thi đấu thật qua giao thức telemetry Bluetooth.

=== Cơ chế chống bão hòa và triệt tiêu tích phân khi đảo chiều

Vòng điều khiển tốc độ của xe có một rủi ro phần cứng đặc thù: bánh xe kẹt vào tường.

*Rủi ro P0-1.* Khi xe ép tường, sai số tốc độ $e = v^* - v$ giữ nguyên dấu và có độ lớn, nên khâu tích phân tiếp tục tích lũy cho tới giới hạn cứng $±6$ V của bộ khuếch đại công suất. Chỉ sau khoảng 0,4 s thành phần tích phân đã đạt $6,0$ V. Ngay sau đó lớp phản xạ an toàn yêu cầu xe lùi và đặt tốc độ đặt $v^* = -7$ cm/s, nhưng điện áp thực sự đặt lên động cơ lúc ấy là

$ V = K_v dot.op (-1","05) + K_p dot.op (-0","32) + 6","0 = +4","63 "V", $

tức là xe vẫn chạy *tiến* ở 63 % công suất trong 1,7 s thay vì lùi. Yêu cầu lùi của lớp an toàn bị vô hiệu hoá, xe tiếp tục ép tường, và vì thành phần tích phân vẫn giữ giá trị lớn nên những lần lùi sau đó cũng không còn tác dụng. Đây là một trong hai lỗi mức P0 đã được phát hiện khi rà soát mã nguồn.

*Hai bản vá độc lập.* Bản vá thứ nhất xoá thành phần tích phân khi dấu của tốc độ đặt đổi, vì giá trị đang lưu thuộc về chiều chạy cũ và không được phép chống lại lệnh mới. Bản vá thứ nhất bổ sung cơ chế back-calculation: thay vì kẹp thành phần tích phân trong toàn bộ hạn mức điện áp của cơ cấu chấp hành, hệ thống kẹp nó trong phần đầu còn trống sau khi đã trừ thành phần truyền thẳng và khâu P:

$ i_"max" = max(0, V_"lim" - abs(V_"ff" + K_p dot.op e)), quad V_"ff" = K_v dot.op v^* + K_s dot.op "sign"(v^*), $

nhờ đó thành phần tích phân không bao giờ đẩy được ngõ ra vượt quá giới hạn điện áp, và khi ngõ ra đã bão hòa mà sai số vẫn cùng dấu thì hệ thống ngừng tích thêm.

```c
/* Đảo chiều: thành phần tích phân đang lưu thuộc chiều cũ, không được
 * chống lại lệnh mới (sau khi kẹt tường, lớp an toàn yêu cầu lùi ngay). */
if (pid->last_target != 0.0f && ((pid->last_target > 0.0f) != (target > 0.0f))) {
    pid->integral = 0.0f;
}
pid->last_target = target;

/* Chống bão hòa bằng back-calculation: phần tích phân chỉ được chiếm phần
 * đầu còn trống sau feed-forward và khâu P, không phải toàn bộ hạn mức
 * cơ cấu chấp hành. */
float base = ff + kp * err;
float head = limit - fabsf(base);
float i_max = (head > 0.0f) ? head : 0.0f;

float volts = base + pid->integral;
if (volts > limit) {
    volts = limit;
} else if (volts < -limit) {
    volts = -limit;
}

float i_next = pid->integral + ki * err * dt;
if (i_next > i_max) {
    i_next = i_max;
} else if (i_next < -i_max) {
    i_next = -i_max;
}
/* Không tích thêm khi sai số càng đẩy ngõ ra vào vùng bão hòa. */
if (!((volts >= limit && err > 0.0f) || (volts <= -limit && err < 0.0f))) {
    pid->integral = i_next;
}
```

Bản vá thứ hai chặn giá trị NaN và vô hạn ngay từ đầu hàm. NaN là trường hợp nguy hiểm nhất vì mọi phép so sánh với NaN đều cho kết quả sai, nên nó lọt qua tất cả điều kiện kẹp giá trị bên dưới và cuối cùng ghi vào thanh ghi PWM một số không xác định.

```c
/* NaN/Inf không bao giờ được phép tới thanh ghi PWM: mọi phép so sánh với
 * NaN đều sai, nên nó sẽ lọt thẳng qua các điều kiện kẹp bên dưới. */
if (!(target == target) || !(measured == measured) || !(vbat == vbat) || !(dt == dt) ||
    target > 1.0e6f || target < -1.0e6f || measured > 1.0e6f || measured < -1.0e6f) {
    pid->integral = 0.0f;
    pid->last_duty = 0.0f;
    return 0.0f;
}
```

Với hai bản vá này, kịch bản xe kẹt tường được xử lý đúng: thành phần tích phân bị xoá ngay khi lớp an toàn đảo chiều lệnh, và ngõ ra luôn nằm trong hạn mức điện áp thực.

=== Đồng bộ hóa tham số không khóa bằng kỹ thuật đệm kép

Rà soát mã nguồn phát hiện một lớp lỗi khác, không xuất hiện khi xe chạy một mình nhưng rất dễ xảy ra khi nhóm dùng kênh Bluetooth để hiệu chỉnh tham số ngay trong lúc thi: ngắt điều khiển 1 kHz đọc năm trường hệ số $K_v$, $K_s$, $K_p$, $K_i$ và hệ số giới hạn tốc độ dốc riêng lẻ, trong khi lệnh `$SET` từ UART chạy ở vòng lặp nền có thể chen vào giữa một bước điều khiển. Kết quả là một bước điều khiển dùng $K_i$ mới nhưng $K_p$ cũ, nên đáp ứng của xe không còn tái lập được giữa hai lượt chạy có cùng bộ tham số.

Cách sửa là kỹ thuật đệm kép không khóa (lock-free double buffering). Firmware giữ hai bộ tham số `s_buf[2]` cùng một cờ byte nguyên tử `s_active` cho biết bộ nào đang được công bố. Người ghi, tức là vòng lặp nền, sao chép bộ đang công bố sang bộ còn lại, sửa đúng một trường trong bộ đó, rồi công bố bằng *một* lệnh ghi byte duy nhất. Trên Cortex-M4, lệnh ghi một byte là nguyên tử và không thể bị ngắt chen vào giữa chừng, nên người đọc luôn thấy đúng một trong hai bộ, không bao giờ thấy trạng thái nửa vời. Người đọc ở ngắt 1 kHz chỉ việc đọc cờ byte rồi đọc nguyên cụm tham số; vì người ghi không bao giờ chạm vào bộ đang được đọc nên không cần khoá, không cần vùng ghi hạn chế, và không có đoạn nào trong ngắt bị chặn.

```c
static params_t s_buf[2];
static volatile uint8_t s_active;   /* 0 hoặc 1: bộ nào đang được công bố */

/* Sao chép bộ đang công bố sang bộ còn lại, sửa một trường ở bộ đó rồi
 * công bố bằng một lệnh ghi byte. ISR chỉ đọc bộ đang công bố nên không
 * bao giờ thấy giá trị nửa vời và không phải chờ. */
bool params_set(const char *name, float value)
{
    uint8_t inact = (uint8_t)(s_active ^ 1U);
    s_buf[inact] = s_buf[s_active];
    *((float *)((char *)&s_buf[inact] + k_defs[i].offset)) = value;
    s_active = inact;                /* công bố */
    return true;
}

/* Bản chụp nhất quán cho ngắt: đọc cờ một byte rồi đọc nguyên cụm. */
void params_snapshot(params_t *out)
{
    uint8_t i = s_active;            /* tải byte nguyên tử */
    *out = s_buf[i];                 /* người ghi chỉ ghi vào bộ kia */
}
```

Chi phí của cách sửa này là một byte cờ trạng thái cộng hai bộ tham số trong RAM, và một lệnh ghi byte cho mỗi lần hiệu chỉnh. Đổi lại, ngắt 1 kHz đọc tham số theo kiểu chỉ đọc, không khoá, nên ngân sách thời gian của ngắt ở Mục 4.1.1 được giữ nguyên.

=== Kỷ luật phần cứng FPU

Vi điều khiển STM32F401RCT6 dùng lõi ARM Cortex-M4F, có đơn vị xử lý số thực phần cứng FPv4-SP-D16 gồm mười sáu thanh ghi đơn chính xác. Lõi này *không* có đơn vị xử lý số thực kép, nên mọi phép toán trên kiểu `double` phải được mô phỏng bằng phần mềm.

*Bẫy thăng cấp ngầm (double promotion).* Trong C, hằng số thực mặc định có kiểu `double`. Khi một giá trị `double` trộn vào biểu thức có kiểu `float`, quy tắc chuyển kiểu của C nâng cả biểu thức lên `double`, tính toán xong mới ép ngược lại `float`. Trên một vi điều khiển chỉ có FPU đơn chính xác, phép tính đơn chính xác một chu kỳ bị thay bằng một lời gọi hàm mềm gọi `__aeabi_dmul`, `__aeabi_dadd`, `__aeabi_ddiv` hay `__aeabi_dsqrt`. Bảng 4.4 so sánh chi phí của hai lớp lệnh.

#figure(
  kind: table,
  block(breakable: false)[
    #data-table(
      columns: (1.5fr, 1.9fr, 2.2fr, 1.5fr),
      align: left,
      [Phép tính], [Lệnh phần cứng], [Hàm mềm khi bị thăng cấp], [Chu kỳ tương đương],
      [Nhân], [`VMUL.F32`], [`__aeabi_dmul`], [1 so với khoảng 85],
      [Cộng và trừ], [`VADD.F32`, `VSUB.F32`], [`__aeabi_dadd`, `__aeabi_dsub`], [1 so với khoảng 85],
      [Chia], [`VDIV.F32`], [`__aeabi_ddiv`], [1 so với khoảng 140],
      [Căn bậc hai], [`VSQRT.F32`], [`__aeabi_dsqrt`], [1 so với khoảng 140],
    )
  ],
  caption: [Chi phí tính toán khi có và không có thăng cấp ngầm lên kiểu số thực kép],
)

Quy mô của sự chênh lệch này không nhỏ so với ngân sách thời gian của ngắt điều khiển. Ngân sách 350 µs ở tần số 84 MHz tương đương khoảng 29 400 chu kỳ clock, nên chỉ một trăm phép nhân bị thăng cấp cũng tiêu khoảng 8 500 chu kỳ, tức là gần 30 % ngân sách; vài trăm phép là vượt ngân sách hoàn toàn. Một biểu thức tưởng chừng đơn giản như `sqrtf` cũng đủ để phá ngân sách nếu một hằng số trong biểu thức bị khai báo kiểu `double`, vì khi đó cả biểu thức trở thành kép và lời gọi căn bậc hai cũng trở thành lời gọi phần mềm.

Vì vậy toàn bộ mã nguồn tuân thủ bốn quy tắc: mọi hằng số thực đều mang hậu tố `f`; chỉ dùng các hàm toán học đơn chính xác `sqrtf`, `fabsf`, `sinf`, `cosf`, `atan2f`, `lroundf`; mọi phép chia đều kiểm tra mẫu số trước; và bản dựng bắt buộc dùng ba cờ biên dịch sau:

```make
-mfpu=fpv4-sp-d16 -mfloat-abi=hard -Wdouble-promotion
```

Cờ `-mfpu=fpv4-sp-d16` khai báo cho trình biên dịch biết đích có FPU đơn chính xác, `-mfloat-abi=hard` bắt buộc truyền tham số và trả kết quả số thực trong thanh ghi FPU thay vì qua thanh ghi tổng quát, còn `-Wdouble-promotion` biến mọi lần thăng cấp ngầm thành cảnh báo biên dịch. Bản dựng kiểm chứng của nhóm dùng thêm `-Wall -Wextra -Wshadow -Werror`, nên một lần thăng cấp ngầm còn sót lại sẽ làm hỏng bản dựng chứ không lọt qua âm thầm. Kết quả kiểm chứng được nêu ở Mục 5.3.

== Thuật toán dẫn đường và né vật cản

=== Thư viện chín quỹ đạo tính sẵn

Vì chỉ có chín cách bố trí hai vật cản ngẫu nhiên, nhóm không tìm đường trên vi điều khiển mà tính sẵn chín quỹ đạo trên máy tính bằng công cụ `gen_path_library.py`, rồi biên dịch chúng thành bảng hằng số trong Flash. Công cụ thực hiện các bước sau cho mỗi quỹ đạo:

+ Dựng lưới chiếm chỗ của sân với ô 2 cm. Biên sân, vùng cấm và mọi khối xốp được nới rộng thêm 9 cm, gồm 7 cm bán kính bao của xe và 2 cm dự phòng. Nếu tâm xe nằm ngoài vùng nới rộng thì thân xe không thể chạm vật cản.
+ Tính trường khoảng cách từ đích bằng thuật toán loang (Dijkstra trên lưới tám hướng), rồi đi ngược từ điểm xuất phát theo chiều giảm của trường.
+ Rút gọn đường gấp khúc bằng phép kéo căng theo đường ngắm, làm trơn bằng trung bình trượt và lấy mẫu lại thành các điểm cách đều 2 cm.
+ Tính giới hạn tốc độ tại mỗi điểm từ độ cong $kappa$ của quỹ đạo: $v_"max" = sqrt(a_"ngang" \/ |kappa|)$ với $a_"ngang"$ = 60 cm/s².
+ Kiểm tra lại khoảng cách từ quỹ đạo tới mọi mặt khối xốp và mọi đường băng dính; nếu nhỏ hơn 7 cm, công cụ báo lỗi và không ghi tệp.

Xe chỉ phân biệt được các vị trí bốc thăm khi đã tới gần, nên chín quỹ đạo không được tách nhau sớm. Công cụ vì vậy dựng quỹ đạo theo ba chặng: cả chín quỹ đạo đi chung một tuyến, tính với riêng vật cản tĩnh, cho tới điểm cách vị trí bốc thăm gần nhất của hộp A 35 cm; ba quỹ đạo ứng với cùng một vị trí của hộp A tiếp tục đi chung tới điểm cách hộp B 35 cm; sau đó mới tách riêng (Hình 4.2). Với mỗi quỹ đạo, công cụ ghi lại quãng đường tại đó nó bắt đầu khác các quỹ đạo còn lại, gọi là điểm tách.

#figure(
  image("images/quy_dao_9_kich_ban.png", width: 100%),
  caption: [Chín quỹ đạo tính sẵn trên bố trí vật cản giả định; mỗi cặp số là vị trí của vật cản ở hộp A và hộp B],
)

Với bố trí giả định, chín quỹ đạo dài từ 298 đến 326 cm, mỗi quỹ đạo gồm 150 đến 164 điểm, toàn bộ thư viện chiếm khoảng 8 KB Flash. Điểm tách của hộp A nằm ở quãng đường 164 cm, của hộp B ở 202 đến 226 cm. Giữa hai lượt thi, nhóm chỉ cần sửa tọa độ trong tệp bố trí, chạy lại công cụ, biên dịch và nạp lại.

=== Bám quỹ đạo bằng Pure Pursuit

Mỗi 10 ms, bộ bám quỹ đạo tìm hình chiếu của xe lên quỹ đạo, rồi chọn điểm mục tiêu nằm trước hình chiếu một quãng $L_d$ dọc theo quỹ đạo. Gọi $(x_l, y_l)$ là tọa độ điểm mục tiêu trong hệ tọa độ gắn với xe ($x_l$ hướng tới, $y_l$ sang trái). Cung tròn tiếp xúc với hướng xe và đi qua điểm mục tiêu có độ cong

$ kappa = (2 y_l) / (x_l^2 + y_l^2) $

và vận tốc góc cần đặt là $omega = v kappa$ [5]. Firmware dùng $L_d$ = 10 cm, ngắn hơn giá trị 12 cm của bản kế hoạch ban đầu, vì tốc độ hành trình thấp và quỹ đạo có những đoạn lách sát vật cản. Hình chiếu chỉ được tìm trong một cửa sổ quanh vị trí trước đó nên xe không nhảy nhầm sang đoạn quỹ đạo khác. Khi tới cuối quỹ đạo, điểm mục tiêu được kéo dài theo tiếp tuyến cuối để xe đi thẳng qua vạch đích. Nếu hướng xe lệch quá 60° so với hướng tới điểm mục tiêu, chẳng hạn sau khi đặt lại xe, xe quay tại chỗ trước khi tiến.

Tốc độ đặt tuân theo biên dạng hình thang. Tại mỗi thời điểm, tốc độ cho phép là giá trị nhỏ nhất của ba giới hạn: tốc độ hành trình 28 cm/s; tốc độ còn kịp giảm xuống giới hạn theo độ cong của mọi điểm trong 45 cm phía trước với gia tốc hãm 80 cm/s²; và tốc độ còn kịp dừng ở cuối quỹ đạo. Tốc độ đặt tiến về giá trị đó với gia tốc tăng tốc 60 cm/s². Vận tốc góc bị giới hạn ở 3 rad/s; khi chạm giới hạn này, vận tốc dài được giảm theo để giữ đúng độ cong.

=== Thuật toán nhận diện và xác định vị trí vật cản ngẫu nhiên bằng mảng cảm biến ToF

Mỗi mẫu đo của cảm biến ToF được mô hình hóa thành một hình nón phát xạ 25° xuất phát từ tọa độ và hướng thực tế của cảm biến trên khung quy chiếu sân đấu. Đối với từng vị trí bốc thăm ứng viên nằm trong bán kính quan sát hiệu dụng 80 cm, thuật toán kiểm tra tính hợp lý của giả thuyết hình học theo hai loại bằng chứng:

- _Mẫu đo xác thực (Positive Evidence):_ Vị trí ứng viên nằm trong búp sóng hình nón và khoảng cách đo được từ cảm biến $d_"ToF"$ trùng khớp với khoảng cách hình học tính toán tới bề mặt trước của khối xốp, với dung sai cho phép $|d_"ToF" - d_"dự kiến"| \le 8$ cm.
- _Mẫu đo loại trừ (Negative Evidence):_ Vị trí ứng viên nằm ngay trục chính của chùm tia trong cự ly khả kiến ($< 70$ cm), nhưng cảm biến đo được vật thể ở xa hơn ít nhất 15 cm hoặc vượt ngưỡng phát hiện (out-of-range). Hiện tượng này chứng minh chùm tia quang học đã truyền xuyên qua vùng không gian lẽ ra bị khối xốp che khuất, đồng nghĩa vị trí ứng viên này đang trống.

Do sa bàn không có tường bao quanh, cảm biến có thể nhìn xuyên qua các vùng cấm để bắt tới các vật thể ở phân vùng khác. Thuật toán vì vậy áp dụng bộ lọc không gian để loại bỏ ba nguồn gây nhiễu phán đoán: mẫu đo trùng với bề mặt của các vật cản tĩnh đã định vị trước, mẫu đo thuộc về hộp vật cản đã được chốt kết luận, và mẫu đo đồng thời giao cắt với vị trí ứng viên của cả hai hộp A và B (tránh gán nhầm tín hiệu của hộp B cho hộp A khi chúng nằm trên cùng cự ly ngắm).

Thuật toán chốt khẳng định vị trí của một hộp khi một vị trí ứng viên đạt tối thiểu 6 mẫu đo xác thực và điểm tin cậy vượt trội so với vị trí xếp sau ($S_1 \ge 2 S_2 + 2$); hoặc khi hai vị trí ứng viên đã tích lũy tối thiểu 12 mẫu đo loại trừ khẳng định khoảng trống, khi đó vị trí còn lại được suy diễn là nơi đặt vật cản. Ngay khi có kết luận, thuật toán lập tức trỏ sang quỹ đạo tương ứng trong thư viện. Do các quỹ đạo trong cùng phân nhóm hoàn toàn đồng nhất trước điểm rẽ, việc chuyển tiếp diễn ra liên tục mà không gây gián đoạn động học.

Nếu xe di chuyển đến cách điểm rẽ 12 cm mà chưa đủ độ tin cậy để chốt kết luận, xe chủ động hãm tốc và dừng chờ tối đa 2,5 giây để tiếp tục đo mẫu tĩnh, sau đó quyết định theo vị trí có điểm đánh giá cực đại ($2 times N_"xác thực" - N_"loại trừ"$). Lớp phản xạ an toàn thời gian thực ở tầng dưới là chốt chặn bảo vệ cuối cùng nếu việc lựa chọn gặp sai sót trên thực địa.

=== Lớp phản xạ an toàn

Lớp an toàn nằm bên dưới bộ bám quỹ đạo và có quyền chiếm điều khiển động cơ. Nó xử lý hai tình huống.

*Chạm vạch biên.* Khi một mắt dò vạch vượt ngưỡng, ngắt Analog Watchdog có mức ưu tiên cao nhất được phát sinh và chương trình phục vụ ngắt phanh động cơ ngay, trước mọi xử lý khác:

```c
/* Ngắt ưu tiên cao nhất: dừng bánh xe trước, quyết định sau. */
void safety_guard_line_irq(void)
{
    if (!s_line_armed) {
        return;
    }
    drv8833_brake();
    if (s_state == SG_CLEAR || s_state == SG_TOF_HALT) {
        s_confirm = s_clear = 0;
        enter(SG_LINE_PENDING);
    }
}
```

Ngắt chỉ phát một lần; nhịp 1 kHz sau đó kiểm tra lại. Nếu ba mẫu liên tiếp vẫn là vạch, sự kiện được xác nhận và xe thực hiện chuỗi hành vi: giữ phanh 120 ms, lùi 350 ms ở 10 cm/s với bánh phía chạm vạch chạy chậm hơn để mũi xe quay vào trong, rồi xoay tại chỗ 160 ms theo chiều rời xa vạch. Nếu cả hai mắt cùng chạm vạch thì xe chỉ lùi thẳng. Nếu ba mẫu liên tiếp không còn là vạch, đó là nhiễu và phanh được nhả sau 3 ms. Sau chuỗi hành vi, bộ bám quỹ đạo nhận lại quyền điều khiển và tăng tốc từ trạng thái đứng yên.

Lớp bảo vệ vạch được tắt trong 25 cm đầu và 32 cm cuối của quỹ đạo, là lúc mũi xe cắt qua vạch xuất phát và vạch đích một cách hợp lệ. Nếu không, xe sẽ tự phanh ngay trên vạch đích.

*Vật cản quá gần.* Nếu một cảm biến ToF phía trước đo được khoảng cách dưới 8 cm (dưới 4 cm với cảm biến bên phải, vì xe thường xuyên đi sát bên cạnh vật cản) trong hai mẫu liên tiếp, xe dừng. Khi đường thoáng trở lại, xe đi tiếp. Nếu bị chặn quá 1,5 giây, xe lùi lại rồi thử lại, tối đa ba lần; sau đó xe chuyển sang trạng thái `RECOVERY` và chờ người thi. Dừng lại và chịu 10 điểm phạt chỉnh xe vẫn tốt hơn húc đổ một vật cản ngẫu nhiên và mất 30 điểm.

*Xe bị nhấc lên.* Nếu gia tốc kế cho thấy thân xe nghiêng quá khoảng 35° trong 150 ms, hoặc có nút nào được bấm trong lúc chạy, xe ngắt động cơ và vào trạng thái `RECOVERY`.

= Thử nghiệm mô phỏng, đánh giá và kế hoạch triển khai

== Mô phỏng thuật toán dẫn đường trên máy tính

=== Công cụ mô phỏng

Vì phần cứng chưa lắp ráp, nhóm kiểm chứng thuật toán dẫn đường bằng chương trình `host_sim.c` chạy trên máy tính. Điểm quan trọng là chương trình này không viết lại thuật toán: nó biên dịch chính các tệp mã nguồn của firmware (`path_library_9cases`, `tof_voting`, `pure_pursuit`, `vel_profile`) cùng tệp tham số `robot_config.h`, và chỉ thay phần cứng bằng mô hình:

- _Mô hình xe:_ động học vi sai, vận tốc dài và vận tốc góc bám theo giá trị đặt qua một khâu trễ bậc một 50 ms, bước tính 10 ms.
- _Mô hình ToF:_ mỗi cảm biến cho một mẫu sau mỗi 30 ms. Mỗi mẫu là khoảng cách gần nhất tới các khối xốp trên chín tia trải đều trong hình nón 25°, tầm tối đa 120 cm.
- _Mô hình sân:_ bố trí giả định gồm tám vật cản tĩnh và sáu vị trí bốc thăm dựng theo hình minh họa của luật thi.

Mô phỏng chạy lần lượt chín kịch bản. Một kịch bản đạt khi xe tới cuối quỹ đạo, kết luận đúng vị trí của cả hai vật cản ngẫu nhiên và tâm xe luôn cách mặt mọi khối xốp ít nhất 5,5 cm.

=== Kết quả

Bảng 5.1 trình bày kết quả của chín kịch bản. Cả chín đều đạt.

#figure(
  data-table(
    columns: (0.9fr, 1fr, 1.25fr, 1.25fr, 1fr, 1.2fr, 1.4fr),
    align: center,
    [Hộp A, B], [Thời gian (s)], [Kết luận A tại (cm)], [Kết luận B tại (cm)], [Dừng chờ (s)], [Lệch ngang lớn nhất (cm)], [Khoảng cách nhỏ nhất tới vật cản (cm)],
    [1, 4], [11,6], [128], [48], [0], [0,6], [9,7],
    [1, 5], [12,0], [128], [212], [0], [1,5], [9,7],
    [1, 6], [11,7], [128], [207], [0], [0,6], [9,6],
    [2, 4], [10,9], [124], [48], [0], [0,6], [9,4],
    [2, 5], [11,0], [124], [168], [0], [1,5], [9,5],
    [2, 6], [10,9], [124], [151], [0], [0,6], [9,8],
    [3, 4], [11,0], [150], [48], [0], [0,6], [9,4],
    [3, 5], [11,0], [150], [168], [0], [1,5], [9,5],
    [3, 6], [10,9], [150], [151], [0], [0,6], [9,8],
  ),
  caption: [Kết quả mô phỏng chín kịch bản bố trí vật cản ngẫu nhiên],
)

Một số nhận xét từ bảng kết quả:

- Thời gian chạy từ 10,9 đến 12,0 giây, trung bình khoảng 11,2 giây. Điểm tốc độ tương ứng là (240 − 12) / 6 = 38 điểm ở kịch bản chậm nhất.
- Vị trí của hộp A luôn được kết luận ở quãng đường 124 đến 150 cm, trước điểm tách 164 cm ít nhất 14 cm. Vị trí của hộp B được kết luận trước điểm tách tương ứng từ 14 đến 178 cm. Không kịch bản nào phải dừng chờ.
- Ở ba kịch bản có vật cản tại vị trí 4, hộp B có kết luận rất sớm, khi xe mới đi được 48 cm trên nhánh trái: cảm biến bên phải nhìn xuyên qua vùng cấm và thấy khối xốp ở cự ly dưới 80 cm.
- Sai lệch ngang lớn nhất so với quỹ đạo là 1,5 cm. Tâm xe cách mặt khối xốp gần nhất tối thiểu 9,4 cm; với nửa bề rộng thân xe khoảng 5 cm, khe hở giữa thân xe và vật cản còn hơn 4 cm.

Quá trình mô phỏng cũng đã phát hiện và giúp sửa hai lỗi thiết kế trước khi có phần cứng. Lỗi thứ nhất: khi chín quỹ đạo được tính độc lập, chúng tách nhau quá sớm, xe phải dừng chờ ở nơi chưa nhìn thấy hộp A và chọn sai. Cách sửa là dựng quỹ đạo theo ba chặng như Mục 4.2.1. Lỗi thứ hai là hiện tượng quy nhầm tia đo giữa hai hộp, đã nêu ở Mục 4.2.3.

=== Giới hạn của mô phỏng

Kết quả trên chứng tỏ logic dẫn đường đúng trong điều kiện lý tưởng, không chứng tỏ robot thật sẽ chạy được như vậy. Mô phỏng bỏ qua các yếu tố sau:

- Sai số định vị: mô phỏng dùng đúng vị trí thật của xe. Trên xe thật, vị trí tích lũy sai số do trượt bánh, sai số đường kính bánh và trôi con quay; sai số này ảnh hưởng cả việc bám quỹ đạo lẫn việc quy tia ToF về đúng vị trí bốc thăm.
- Nhiễu cảm biến: ToF thật có nhiễu, có điểm mù ở cự ly rất gần và phản hồi yếu ở mép hình nón.
- Động lực học: quán tính, ma sát, sụt áp pin và vòng tốc độ bánh xe được thay bằng một khâu trễ.
- Toàn bộ tầng driver và ngoại vi, lớp phản xạ an toàn và máy trạng thái không tham gia mô phỏng.
- Bố trí vật cản là giả định. Bố trí thật có thể chật hơn; khi đó công cụ sinh quỹ đạo sẽ báo lỗi nếu khoảng cách không còn bảo đảm.

== Đánh giá mức độ đáp ứng mục tiêu

Bảng 5.2 đối chiếu kết quả với các mục tiêu nêu ở Chương 1.

#figure(
  data-table(
    columns: (2.2fr, 3.2fr, 1.3fr),
    [Mục tiêu], [Kết quả tại thời điểm báo cáo], [Mức độ],
    [Bo mạch 2 lớp trong giới hạn 15 × 15 cm, sẵn sàng gia công], [90,0 × 81,5 mm; không còn chân chưa nối, không lỗi khoảng cách đồng; đã xuất Gerber. Đường nguồn pin và động cơ còn hẹp], [Đạt, có lưu ý],
    [Hệ cảm biến ba tầng], [Bốn ToF, hai mắt dò vạch qua ADC nội, IMU và encoder đều có trên bo và có driver], [Đạt về thiết kế],
    [Firmware có máy trạng thái cho hai lượt thi], [Sáu trạng thái, gồm lái tay và đặt lại xe; biên dịch không cảnh báo; 40,6 KB Flash, 3,6 KB RAM; đã rà soát an toàn thời gian thực và vá mười lỗi phần mềm], [Đạt, chưa chạy trên chip],
    [Bám quỹ đạo ở 25 đến 30 cm/s, vượt đủ 10 vật cản, không chạm vạch], [Mô phỏng: 9/9 kịch bản về đích, lệch ngang tối đa 1,5 cm, cách vật cản tối thiểu 9,4 cm], [Đạt trong mô phỏng],
    [Kiểm chứng thuật toán trước khi có phần cứng], [Mô phỏng dùng chính mã nguồn firmware; phát hiện và sửa hai lỗi thiết kế], [Đạt],
    [Chạy thử trên sa bàn thật], [Chưa thực hiện], [Chưa đạt],
  ),
  caption: [Đối chiếu kết quả với mục tiêu đề ra],
)

Về tính thời gian thực, các con số thiết kế cho thấy còn nhiều dự trữ. Ngắt 1 kHz chỉ gồm vài phép tính số thực và hai phép lượng giác. Vòng lặp nền cần khoảng 0,3 ms cho mỗi lần đọc IMU và mỗi lần hỏi một cảm biến ToF. Độ trễ phản xạ vạch bị chặn trên bởi một vòng quét ADC, khoảng 33 µs. Các con số này sẽ được đo lại bằng máy hiện sóng trên phần cứng thật.

Về điểm số, nếu robot thật lặp lại được kết quả mô phỏng thì một lượt chạy sạch trong 12 giây được 8 × 10 + 2 × 15 + 40 + 38 + 10 = 198 điểm, so với mức tối đa lý thuyết 200 điểm. Đây là cận trên. Mỗi sự cố trên thực địa sẽ trừ điểm theo Bảng 2.1; chiến lược của nhóm là chấp nhận chạy chậm hơn để tránh các sự cố đó.

== Kiểm chứng an toàn thời gian thực

Ngoài việc kiểm chứng thuật toán dẫn đường trên máy tính, nhóm rà soát toàn bộ mã nguồn firmware theo năm nhóm tiêu chí an toàn thời gian thực: kỷ luật FPU phần cứng, ngân sách thời gian xác định và tính an toàn của ngắt, vòng lặp có giới hạn kèm thời gian chờ phần cứng, tranh chấp truy cập trạng thái chia sẻ giữa ngắt và luồng chính, và độ bền số học kèm nguyên tắc không cấp phát động. Mỗi phát hiện được ghi nhận thành một mã lỗi, vá bằng thay đổi nhỏ nhất có thể tại đúng hàm gây lỗi, rồi kiểm chứng lại bằng ba bước: biên dịch lại với `-Werror` và `-Wdouble-promotion`, chạy bộ kiểm thử đơn vị trên máy tính, và chạy lại mô phỏng điều hướng. Bảng 5.3 tổng hợp mười phát hiện đã vá.

#figure(
  kind: table,
  block[
    #show table: set text(size: 10pt)
    #data-table(
      columns: (0.95fr, 2.3fr, 2.55fr, 2.65fr, 2.7fr),
      align: left,
      [Mã lỗi], [Module], [Bản chất kỹ thuật], [Kịch bản sự cố trên xe], [Kết quả sau bản vá],
      [P0-1], [`control/motor_pid.c`], [Tích phân không được xoá khi đổi chiều, chỉ kẹp cứng ở mức ±6 V], [Xe ép tường 0,4 s nên tích phân đạt +6 V; lớp an toàn yêu cầu lùi nhưng ngõ ra vẫn là +4,63 V, xe chạy tiến 63 % công suất vào tường suốt 1,7 s], [Xoá tích phân khi dấu tốc độ đặt đổi (`last_target`), kẹp tích phân theo phần đầu còn trống bằng back-calculation],
      [P0-2], [`control/motor_pid.c`], [Không chặn NaN và Inf; NaN lọt qua mọi điều kiện kẹp vì mọi phép so sánh với NaN đều sai], [Một phép chia ở cảm biến sinh ra NaN, giá trị ghi vào thanh ghi PWM không xác định, xe có thể chạy hết công suất], [Chặn NaN và Inf ngay đầu hàm, xoá tích phân và trả công suất bằng không],
      [P1-1], [`control/safety_guard.c`], [Nhánh phản xạ vạch không giới hạn số lần thử], [Vạch dính ở đầu mũi: chuỗi BRAKE, BACKOFF, PIVOT lặp vô hạn, xe mất trọn lượt thi], [Thêm trạng thái `SG_LINE_GAVE_UP` sau ba lần thử và chuyển xe về trạng thái `RECOVERY`],
      [P1-2], [`control/safety_guard.c`, `bsp/bsp_adc.c`], [Ngắt ADC watchdog chỉ bắn một lần, chỉ được nạp lại ở trạng thái `SG_CLEAR`], [Xe chạm vạch đúng lúc đang phản xạ: không có ngắt phanh trong suốt khoảng 350 ms của BRAKE, BACKOFF và PIVOT], [Nạp lại watchdog ở mọi trạng thái ngay mỗi nhịp 1 kHz],
      [P1-3], [`control/params.c`], [Ngắt đọc năm trường hệ số riêng lẻ, lệnh `$SET` từ UART có thể chen vào giữa một bước điều khiển], [Một bước điều khiển dùng `K_i` mới với `K_p` cũ, nên đáp ứng của xe không tái lập được giữa hai lượt chạy cùng bộ tham số], [Đệm kép không khóa `s_buf[2]` với cờ byte nguyên tử `s_active`, đọc qua `params_snapshot()`],
      [P1-4], [`app/control_task.c`], [Tốc độ được chia cho `SPEED_LOOP_DT` cố định 5 ms trong khi bộ chia lại đếm số lần gọi ISR], [Một nhịp bị trễ làm tốc độ bị báo dương 20 %, bộ điều khiển hạ công suất, xe cắt góc lệch khỏi đường], [Đo khoảng cách thời gian thật bằng `bsp_micros()` và kẹp chu kỳ trong khoảng 0,5 đến 50 ms],
      [P1-5], [`app/app_fsm.c`], [Bộ bám quỹ đạo chạy ở vòng lặp nền 10 Hz mà không có bộ hẹn giờ an toàn], [Vòng lặp nền bị nghẽn bởi truyền I2C hoặc lệnh UART: bánh xe giữ tốc độ đặt cũ và đâm tường], [Bộ hẹn giờ an toàn 200 ms trong `step_run()`: ngắt động cơ và chuyển xe về trạng thái `RECOVERY`],
      [P2-1], [`control/vel_profile.c`], [Vòng quét theo bước dịch chuyển không chặn điều kiện bước không dương], [Bảng quỹ đạo có `step_mm` bằng không làm vòng lặp không bao giờ kết thúc, treo ngắt 1 kHz], [Chặn bước dịch chuyển tối thiểu 0,1 cm và kiểm tra tham số đầu vào],
      [P2-2], [`control/odometry.c`], [Hàm `wrap_pi()` quấn góc bằng vòng lặp không giới hạn bên trong ngắt 1 kHz], [Góc hướng rơi vào vùng lỗi góc, vòng lặp quấn góc không dừng, treo ngắt điều khiển], [Giới hạn bốn vòng quấn và từ chối giá trị NaN hoặc vô hạn],
      [P2-3], [`drivers/vl53l0x.c`], [Hàm `mclks_to_us()` nhân trong kiểu 32 bit không dấu nên tràn số], [Chu kỳ đo của cảm biến bị sai, ngân sách thời gian 20 ms cho mỗi cảm biến bị ảo, lớp an toàn vật cản trở nên mù], [Phép nhân 64 bit, kẹp kết quả ở `0xFFFFFFFF` và kiểm tra tham số rỗng],
    )
  ],
  caption: [Mười phát hiện kiểm thử an toàn thời gian thực và kết quả sau khi vá],
)

Ngoài mười phát hiện trên, nhóm còn vá hai lỗi mức P3 trong tầng giao tiếp: hàm định dạng số thực của giao thức telemetry trước đây có thể ghi tràn số nguyên khi nhận giá trị NaN hoặc giá trị vượt quá 20 000, nay đã chặn NaN và kẹp giá trị; vòng rút dữ liệu khỏi bộ đệm UART trong vòng lặp nền cũng được giới hạn ở 64 byte mỗi lượt để không chiếm mất thời gian của bộ bám quỹ đạo.

=== Số liệu kiểm chứng

Kết quả kiểm chứng cụ thể sau khi áp dụng toàn bộ bản vá như sau:

- *Độ lệch tâm quỹ đạo:* lượt chạy mô phỏng trên đường chuẩn cho sai số bám quỹ đạo tối đa XTE = 1,4 cm; biên độ lớn nhất trên chín kịch bản của Bảng 5.1 là 1,5 cm. Như vậy các bản vá không làm thay đổi hành vi bám quỹ đạo mà chỉ sửa đúng lớp phản xạ an toàn và tầng điều khiển, đúng như thiết kế.
- *Kiểm thử đơn vị:* bộ kiểm thử của tầng giao tiếp, gồm định dạng số, máy phân tích lệnh và bảng tham số, chạy 79 phép kiểm tra và đạt 79/79, không phép nào hỏng.
- *Cảnh báo thăng cấp ngầm:* bản dựng kiểm chứng chạy với `-Wall -Wextra -Wshadow -Wdouble-promotion -Werror` hoàn tất mà không phát sinh cảnh báo nào, tức là không còn vị trí nào trong mã nguồn bị thăng cấp ngầm lên kiểu số thực kép.
- *Cấp phát động:* kiểm tra ký hiệu trong tệp liên kết của bản dựng không thấy `malloc`, `calloc`, `realloc` hay `free`, nên toàn bộ firmware cấp phát bộ nhớ tĩnh.
- *Ngân sách ngắt:* firmware tự đếm số nhịp vượt ngân sách 350 µs và số lần ngắt bị tràn, đồng thời đo độ dài tối đa, độ dài trung bình và số nhịp đã chạy của ngắt 1 kHz, rồi gửi các số này lên telemetry để theo dõi khi chạy thật.

== Kế hoạch chế tạo, hiệu chuẩn và thử nghiệm

Công việc còn lại được chia thành năm bước.

*Bước 1: lắp ráp.* Hàn linh kiện dán theo thứ tự từ thấp tới cao, hàn các đế cắm, kiểm tra thông mạch và đo các đường nguồn khi chưa cắm kit và các module. Cắm kit, nạp firmware qua USB-C ở chế độ DFU hoặc qua ST-Link.

*Bước 2: kiểm tra từng ngoại vi.* Gửi lệnh `?` qua Bluetooth để xem dòng trạng thái: cảm biến nào được tìm thấy, số đo thô của bốn ToF và hai mắt dò vạch, điện áp pin, số lỗi I2C. Lưu ý module HC-05 phải được đặt sẵn tốc độ 115200 bps bằng lệnh AT, vì tốc độ xuất xưởng thường là 9600 bps.

*Bước 3: đo và hiệu chuẩn.* Bảng 5.4 liệt kê các tham số hiện đang là giả định.

#figure(
  data-table(
    columns: (2.2fr, 1.6fr, 3fr),
    [Tham số], [Giá trị hiện tại], [Cách xác định],
    [Chiều quay động cơ, chiều đếm encoder, dấu con quay], [Giả định], [Lái tay tiến và quay trái, quan sát dấu của các số đo],
    [Số xung mỗi vòng bánh xe], [840 (hộp số 1:30)], [Đẩy xe đi thẳng 1 m, đọc tổng số xung (kỳ vọng ~8356 xung)],
    [Khoảng cách hai bánh hiệu dụng], [72 mm], [Quay tại chỗ 10 vòng, so với góc của con quay],
    [Cực tính và ngưỡng mắt dò vạch], [Vạch đen cho điện áp thấp], [Đọc số đo thô trên sàn và trên băng dính thật],
    [Vị trí và góc lắp bốn ToF], [+30°, 0°, −30°, −90°], [Đo trên xe; kiểm tra với một khối xốp ở vị trí biết trước],
    [Hệ số vòng tốc độ], [Giá trị khởi đầu], [Ghi đáp ứng bước qua Bluetooth, chỉnh $K_v$, $K_s$ trước rồi tới $K_p$, $K_i$],
    [Tọa độ tám vật cản tĩnh và sáu vị trí bốc thăm], [Bố trí giả định], [Bản layout của giảng viên và số liệu lượt 1; chạy lại công cụ sinh quỹ đạo],
  ),
  caption: [Các tham số phải đo trên robot thật],
)

*Bước 4: thử nghiệm trên sa bàn.* Dán băng dính và đặt hộp theo đúng kích thước sân. Thử theo thứ tự tăng dần độ khó: chạy thẳng và quay để đánh giá sai số định vị; chạy quỹ đạo khi chưa có vật cản; cố ý cho xe trôi vào vạch để kiểm tra phản xạ phanh; đặt vật cản và chạy đủ chín kịch bản, mỗi kịch bản nhiều lần; tập quy trình đặt lại xe.

*Bước 5: tinh chỉnh thông số thi đấu.* Chỉ sau khi chín kịch bản chạy sạch ổn định mới xem xét tăng tốc độ hành trình. Chuẩn bị quy trình cho buổi thi: lái tay lượt 1, cập nhật tọa độ, sinh lại quỹ đạo, chạy lại mô phỏng, nạp firmware trước lượt 2.

Rủi ro lớn nhất là sai số định vị tích lũy, vì cả bám quỹ đạo lẫn thuật toán nhận diện vật cản ToF đều dựa vào vị trí ước lượng. Nếu thử nghiệm cho thấy sai số vượt quá vài centimet ở cuối đường chạy, nhóm sẽ bổ sung việc hiệu chỉnh vị trí theo các mốc đã biết: thời điểm mắt dò vạch cắt qua vạch xuất phát và khoảng cách ToF tới các vật cản tĩnh đã có tọa độ.

// ==============================================================================
// KẾT LUẬN VÀ TÀI LIỆU THAM KHẢO
// ==============================================================================
#show: backmatter

= Kết luận và hướng phát triển

== Kết luận

Đề tài đã hoàn thành phần thiết kế của một robot Micromouse cho bài thi của học phần, từ mạch in đến firmware:

- Bo mạch carrier 2 lớp 90,0 × 81,5 mm cho kit STM32F401RCT6 đã định tuyến xong, không còn chân chưa nối, không có lỗi khoảng cách đồng và đã xuất bộ tệp gia công. Phiên bản V3 đưa cảm biến dò vạch lên thẳng ADC nội và bảo toàn các chân nạp mã.
- Firmware C không dùng hệ điều hành gồm năm tầng đã biên dịch được, chiếm 15,5 % Flash và 5,5 % RAM. Firmware bao trọn thể thức thi: tự hiệu chuẩn trong 30 giây khóa xe, lái tay và thu thập bản đồ ở lượt 1, tự hành ở lượt 2 và đặt lại xe sau khi bị can thiệp.
- Chiến lược dẫn đường khai thác đặc điểm của luật thi: chín quỹ đạo tính sẵn, thuật toán nhận diện và xác định vị trí vật cản ngẫu nhiên bằng mảng cảm biến ToF và một lớp phản xạ an toàn dựa trên ngắt Analog Watchdog.
- Mô phỏng với chính mã nguồn của firmware cho kết quả 9/9 kịch bản nhận diện đúng và về đích trong 11 đến 12 giây, cách vật cản tối thiểu 9,4 cm.

Phần chưa hoàn thành là lắp ráp và thử nghiệm trên sa bàn thật. Các kết quả về hành vi của robot trong báo cáo đều là kết quả mô phỏng trên một bố trí vật cản giả định. Bản mạch hiện tại còn một hạn chế đã biết là đường nguồn pin và đường ra động cơ hẹp.

Bài học lớn nhất nhóm rút ra là giá trị của việc đọc kỹ luật trước khi thiết kế và của việc kiểm chứng sớm. Phân tích công thức điểm đã đổi mục tiêu từ chạy nhanh sang chạy sạch; nhận xét rằng chỉ có chín kịch bản đã thay bài toán tìm đường trực tuyến bằng một bảng tra; mô phỏng đã bắt được hai lỗi thiết kế mà nếu để tới buổi thi mới lộ ra thì không còn cơ hội sửa.

== Hướng phát triển

- Hoàn thành năm bước của kế hoạch ở Mục 5.4 và bổ sung vào báo cáo số liệu đo trên robot thật.
- Bổ sung hiệu chỉnh vị trí theo mốc (vạch xuất phát, vật cản tĩnh) để hạn chế sai số tích lũy.
- Đưa nhiễu cảm biến và sai số định vị vào mô phỏng, chạy lặp nhiều lần để ước lượng xác suất chạy sạch thay vì một kết quả đơn lẻ.
- Trong lần gia công lại, mở rộng đường nguồn pin và đường ra động cơ, bổ sung điểm đo cho các tín hiệu quan trọng.
- Về lâu dài, thử nghiệm lập bản đồ và tìm đường ngay trên vi điều khiển để robot không phụ thuộc vào bản đồ tính trước, và nghiên cứu các phương pháp học tăng cường cho việc chọn quỹ đạo.

= Tài liệu tham khảo

#set par(first-line-indent: 0pt, hanging-indent: 1cm, justify: true)

[1] STMicroelectronics, "STM32F401xB/C and STM32F401xD/E advanced Arm-based 32-bit MCUs," Reference Manual RM0368.

[2] Texas Instruments, "DRV8833 Dual H-Bridge Motor Driver," Datasheet SLVSAR1.

[3] STMicroelectronics, "VL53L0X World's smallest Time-of-Flight ranging and gesture detection sensor," Datasheet DS11555; "VL53L0X API user manual," UM2039.

[4] InvenSense, "MPU-6000 and MPU-6050 Product Specification," PS-MPU-6000A; "MPU-6000 and MPU-6050 Register Map and Descriptions," RM-MPU-6000A.

[5] R. C. Coulter, "Implementation of the Pure Pursuit Path Tracking Algorithm," Technical Report CMU-RI-TR-92-01, Robotics Institute, Carnegie Mellon University, 1992.

[6] R. Siegwart, I. R. Nourbakhsh, and D. Scaramuzza, _Introduction to Autonomous Mobile Robots_, 2nd ed. Cambridge, MA: MIT Press, 2011.

[7] Everlight Electronics Co., Ltd., "ITR1502SR40A/TR8 Subminiature Reflective Optical Sensor," Datasheet DSE-0020845.

[8] Bộ môn phụ trách học phần Nhập môn Hệ thống nhúng, Trường Đại học Công nghệ -- ĐHQGHN, "Luật thi xe dò mê cung," văn bản luật thi chính thức của học phần.

[9] Nhóm 16, "Mã nguồn mở Firmware và Thiết kế Phần cứng Micromouse STM32F401," Kho lưu trữ GitHub: `https://github.com/nguyenthanhthe/Micromouse`.

[10] Lê Duy Quang, "uet-graduation-latex: Mẫu khóa luận tốt nghiệp Trường Đại học Công nghệ," kho mã nguồn GitHub `leduyquang753/uet-graduation-latex`.
