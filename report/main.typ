#import "uet_template.typ": uet_report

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
  year: "Hà Nội -- 2026",
)

// ==============================================================================
// TRANG MỤC LỤC VÀ DANH MỤC TỰ ĐỘNG
// ==============================================================================

#outline(title: "MỤC LỤC", indent: auto)
#pagebreak()

#outline(title: "DANH MỤC HÌNH VẼ", target: figure.where(kind: image))
#pagebreak()

#outline(title: "DANH MỤC BẢNG BIỂU", target: figure.where(kind: table))
#pagebreak()

= DANH MỤC THUẬT NGỮ VIẾT TẮT

#align(center)[
#table(
  columns: (1fr, 2.5fr, 3fr),
  align: (center, left, left),
  stroke: 0.5pt + luma(180),
  fill: (col, row) => if row == 0 { rgb("#f0f4f8") } else { none },
  [*Từ viết tắt*], [*Thuật ngữ tiếng Anh*], [*Ý nghĩa tiếng Việt*],
  [AGV], [Automated Guided Vehicle], [Xe tự hành dẫn đường tự động],
  [MCU], [Microcontroller Unit], [Bộ vi điều khiển],
  [GPIO], [General Purpose Input/Output], [Chân vào/ra số đa dụng],
  [ToF], [Time-of-Flight], [Cảm biến đo khoảng cách theo thời gian bay của photon],
  [PWM], [Pulse Width Modulation], [Điều chế độ rộng xung],
  [ADC], [Analog-to-Digital Converter], [Bộ biến đổi tín hiệu tương tự sang số],
  [I2C], [Inter-Integrated Circuit], [Chuẩn giao tiếp nối tiếp đồng bộ 2 dây],
  [UART], [Universal Asynchronous Receiver-Transmitter], [Chuẩn truyền thông nối tiếp bất đồng bộ],
  [IMU], [Inertial Measurement Unit], [Khối đo lường quán tính],
  [DFM], [Design for Manufacturing], [Thiết kế định hướng khả năng gia công sản xuất],
  [DRC], [Design Rule Check], [Kiểm tra tuân thủ quy tắc thiết kế mạch in],
  [FSM], [Finite State Machine], [Máy trạng thái hữu hạn],
  [PID], [Proportional-Integral-Derivative], [Bộ điều khiển Tỉ lệ - Tích phân - Vi phân],
  [DFU], [Device Firmware Upgrade], [Chế độ nạp phần mềm trực tiếp qua cổng USB]
)
]

#pagebreak()

// ==============================================================================
// CHƯƠNG 1: GIỚI THIỆU CHUNG
// ==============================================================================

= CHƯƠNG 1: GIỚI THIỆU CHUNG

== 1.1. Đặt vấn đề và tính cấp thiết của đề tài

Trong bối cảnh tự động hóa công nghiệp và cuộc cách mạng công nghệ 4.0 đang phát triển mạnh mẽ, các hệ thống xe tự hành (Automated Guided Vehicles -- AGV) và robot di động (Mobile Robots) đóng vai trò xương sống trong kho vận thông minh, dây chuyền sản xuất tự động và logistics hiện đại. Việc nghiên cứu, thiết kế và chế tạo robot di động đòi hỏi sự kết hợp chặt chẽ giữa thiết kế cơ khí chính xác, kỹ thuật phần cứng mạch điện tử tin cậy, và thuật toán điều khiển nhúng thời gian thực (Real-time Embedded Control).

Học phần *Nhập môn Hệ thống nhúng (Mã lớp học phần: 2627I_ELT3240_1)* tại Trường Đại học Công nghệ -- Đại học Quốc gia Hà Nội đặt ra bài toán thực tế thông qua cuộc thi *"Robot dò đường và né vật cản trong mê cung"*. Đề tài yêu cầu các nhóm sinh viên phải tự chủ toàn bộ quy trình: từ tính toán cơ khí, thiết kế mạch in PCB 2 lớp, tích hợp hệ thống cảm biến quang và laser, đến phát triển phần mềm nhúng bare-metal trên dòng vi điều khiển 32-bit kiến trúc ARM Cortex-M4.

Môi trường thi đấu bao gồm một sa bàn hình chữ U với kích thước $180 times 120 text("cm")$, được giới hạn bởi vạch băng dính đen trên nền xốp trắng. Trên đường di chuyển, robot phải đối mặt với 8 khối xốp vật cản tĩnh kích thước $10 times 10 times 10 text("cm")$ cố định, cùng 2 khối vật cản ngẫu nhiên xuất hiện tại các vị trí bốc thăm trước vạch xuất phát và khu vực đích. Thách thức lớn nhất đặt ra cho hệ thống nhúng là:
1. *Độ tin cậy phần cứng:* Mạch điện tử phải chịu được dòng khởi động lớn của động cơ, triệt tiêu nhiễu điện từ (EMI) tác động vào vi điều khiển, và loại bỏ hoàn toàn các lỗi đoản mạch cơ khí quanh các lỗ bắt ốc.
2. *Tính thời gian thực và an toàn:* Robot phải có khả năng phản xạ tức thì (trong phạm vi micro-giây) khi đầu xe chạm vạch đen để không bị phạt lỗi, đồng thời định vị chính xác vị trí vật cản bằng cảm biến laser mà không gây đâm va.

Xuất phát từ các yêu cầu thực tiễn đó, nhóm sinh viên đã lựa chọn và thực hiện đề tài: *"Thiết kế và chế tạo Robot Micromouse tự hành giải mê cung và né vật cản trên nền tảng STM32F4"*.

== 1.2. Mục tiêu nghiên cứu

=== 1.2.1. Mục tiêu chung
Thiết kế, chế tạo hoàn chỉnh phần cứng và phát triển phần mềm điều khiển cho robot Micromouse tự hành, có khả năng di chuyển chính xác trong đường đua chữ U, nhận diện bản đồ vật cản và đạt kết quả tối ưu theo bộ luật thi chính thức.

=== 1.2.2. Mục tiêu cụ thể
- *Về phần cứng:*
  - Thiết kế bo mạch chủ carrier 2 lớp kích thước nhỏ gọn ($90.0 times 81.5 text("mm")$), đáp ứng quy định kích thước xe tối đa $15 times 15 text("cm")$.
  - Tích hợp vi điều khiển STM32F401RCT6 (kit WeAct Black Pill V3.1), vi mạch cầu H điều khiển động cơ DRV8833, mạch hạ áp DC-DC xung MP1584EN hiệu suất cao.
  - Bố trí hệ thống cảm biến đa hướng gồm 4 cảm biến laser Time-of-Flight (VL53L0X), 2 cảm biến quang phản xạ hồng ngoại (TCRT5000), 1 cảm biến quán tính 6 trục (MPU-6050) và 2 encoder từ tính gắn trực tiếp trên trục động cơ N20.
  - Vượt qua 100% các tiêu chuẩn kiểm định thiết kế (DRC: 0 unconnected, 0 clearance errors) và tương thích hoàn toàn với tiêu chuẩn gia công công nghiệp JLCPCB 2-layer.
- *Về phần mềm và thuật toán:*
  - Xây dựng firmware C bare-metal hiệu năng cao trên thư viện CMSIS và STM32 HAL Driver, chu kỳ điều khiển vòng lặp kín $1 text("kHz")$.
  - Phát triển máy trạng thái hữu hạn (FSM) phân tách rõ ràng 2 giai đoạn: Lượt 1 (lái tay quét map qua Bluetooth) và Lượt 2 (tự động thi đấu với cơ chế tự học bias con quay hồi chuyển).
  - Tối ưu hóa quỹ đạo chuyển động dựa trên thuật toán Pure Pursuit kết hợp cơ chế biểu quyết ToF (Voting) cho 9 kịch bản vật cản ngẫu nhiên.
  - Thiết lập lớp bảo vệ an toàn cứng (Hard Safety Guard) qua ngắt Analog Watchdog của ADC khi chớm chạm vạch đen.

== 1.3. Phương pháp nghiên cứu và phạm vi đề tài
- *Phương pháp nghiên cứu:* Kết hợp giữa thiết kế phần cứng theo định hướng DFM (Design for Manufacturing), mô phỏng động học trên máy tính (Host-based Simulation), và kiểm nghiệm thực nghiệm trên mô hình robot vật lý.
- *Phạm vi đề tài:* Đề tài tập trung vào phạm vi robot di động cỡ nhỏ hoạt động trên mặt phẳng trong nhà, sử dụng nguồn pin LiPo 2S ($7.4 text("V") - 8.4 text("V")$), giải quyết bài toán điều hướng trong không gian giới hạn bởi vạch kẻ và vật thể hình khối chuẩn $10 text("cm")$.

== 1.4. Cấu trúc của báo cáo
Nội dung báo cáo được tổ chức thành 5 chương chính như sau:
- *Chương 1: Giới thiệu chung* -- Trình bày bối cảnh, tính cấp thiết, mục tiêu và phạm vi nghiên cứu của đề tài.
- *Chương 2: Tổng quan bài toán và cơ sở lý thuyết* -- Phân tích luật thi đấu, cơ sở động học vi sai của robot, nguyên lý hoạt động của các loại cảm biến và kiến trúc vi điều khiển STM32F4.
- *Chương 3: Thiết kế phần cứng và sơ đồ GPIO* -- Trình bày chi tiết sơ đồ khối, tính toán nguồn điện, mạch động lực, mạch cảm biến, bảng phân bổ chân GPIO Map V3 và kết quả thiết kế mạch in PCB.
- *Chương 4: Kiến trúc Firmware và thuật toán điều khiển* -- Mô tả máy trạng thái FSM, thuật toán điều khiển Pure Pursuit, cơ chế biểu quyết ToF và lớp an toàn phản xạ.
- *Chương 5: Thử nghiệm, đánh giá và kết luận* -- Đánh giá kết quả kiểm thử mô phỏng và phần cứng, tổng kết các kết quả đạt được và định hướng phát triển tiếp theo.

#pagebreak()

// ==============================================================================
// CHƯƠNG 2: TỔNG QUAN BÀI TOÁN & CƠ SỞ LÝ THUYẾT
// ==============================================================================

= CHƯƠNG 2: TỔNG QUAN BÀI TOÁN & CƠ SỞ LÝ THUYẾT

== 2.1. Phân tích bài toán và thể thức luật thi đấu

Theo văn bản quy định chính thức của bộ môn (*Hình 2.1*), bài toán đặt ra cho robot Micromouse có các đặc thù kỹ thuật rất chặt chẽ:

#figure(
  image("images/01_so_do_san_dau.png", width: 75%),
  caption: [Sơ đồ sa bàn thi đấu chữ U và các vùng quy định],
)

=== 2.1.1. Cấu trúc sa bàn và vật cản
- Kích thước sân thi đấu là $180 text("cm") times 120 text("cm")$, ghép nối từ các tấm xốp gạch kích thước $60 times 60 text("cm")$. Biên ngoài và dải phân cách giữa sân được giới hạn bằng băng dính đen bản rộng. Vùng khe giữa chữ U là khu vực cấm đi tắt.
- Vật cản là các khối xốp lập phương kích thước $10 times 10 times 10 text("cm")$. Trong đó:
  - *8 khối vật cản tĩnh:* Cố định vị trí trong suốt buổi thi đấu.
  - *2 khối vật cản ngẫu nhiên:* Chỉ xuất hiện ở Lượt 2, bốc thăm ngẫu nhiên 1 khối tại khu vực xuất phát (ô 1, 2, 3) và 1 khối tại khu vực đích (ô 4, 5, 6).

=== 2.1.2. Thể thức thi đấu hai giai đoạn
- *Giai đoạn 1 (Lượt 1 -- Quét map):* Mỗi đội có tối đa 3 phút. Sân chỉ có vật cản tĩnh. Đội thi được phép điều khiển thủ công từ xa qua Bluetooth để xe ghi nhận bản đồ. Thời gian hoàn thành sớm sẽ được cộng dồn trực tiếp sang Lượt 2.
- *Giai đoạn 2 (Lượt 2 -- Tự động tính điểm):* Thời gian thi đấu là 4 phút cộng với quỹ thời gian dư từ Lượt 1. Trước khi chạy, xe có 30 giây khóa cứng sau vạch xuất phát để trọng tài bốc thăm và đặt 2 khối ngẫu nhiên. Khi có hiệu lệnh, thành viên bấm nút trên thân xe để kích hoạt chế độ tự hành hoàn toàn.

=== 2.1.3. Phân tích công thức tính điểm và chiến lược kỹ thuật
Công thức tính điểm chính thức tại Lượt 2 được xác định như sau:

$ text("Điểm") = text("Điểm vật cản") + text("Điểm về đích") + text("Điểm tốc độ") + text("Điểm chạy sạch") - text("Điểm phạt") $

Trong đó:
- Vượt 1 vật cản tĩnh: $+10$ điểm; Vượt 1 vật cản ngẫu nhiên: $+15$ điểm.
- Về đích hoàn toàn: $+40$ điểm.
- Điểm tốc độ: $(240 - t) / 6$ điểm (với $t$ là thời gian tính bằng giây; chỉ cộng khi về đích).
- Thưởng chạy sạch: $+10$ điểm (áp dụng khi về đích mà không phạm lỗi và không phải chỉnh xe).
- Điểm phạt: Đè bánh ra ngoài vạch đen phạt $-5$ điểm/lần; xô lệch hoặc làm đổ vật cản phạt $-5$ điểm và *mất trắng điểm vượt* của vật cản đó; chạm tay chỉnh xe phạt $-10$ điểm/lần.

#figure(
  image("images/02_thang_diem_tong_quan.png", width: 80%),
  caption: [Thang điểm và tương quan chiến thuật giữa chạy sạch và tốc độ],
)

> *Nhận xét cốt lõi về mặt kỹ thuật:*  
> Điểm tốc độ tương đối "rẻ" ($6 text("giây")$ chạy chậm chỉ mất $1 text("điểm")$), trong khi điểm phạt cực kỳ đắt: chỉ cần 1 bánh xe chệch ra ngoài vạch đen, đội thi mất ngay $15 text("điểm")$ ($-5 text("điểm")$ phạt cộng với việc mất toàn bộ $10 text("điểm")$ thưởng chạy sạch), tương đương với việc phải chạy nhanh hơn tới $90 text("giây")$! Do đó, chiến lược tối ưu hàng đầu là: *"Về đích & né vật cản" >> "Không phạm lỗi" >> "Tốc độ nhanh"*. Mạch điều khiển và thuật toán phải ưu tiên tuyệt đối sự ổn định và an toàn.

== 2.2. Mô hình động học vi sai (Differential Drive Kinematics)

Robot sử dụng cơ cấu chuyển động vi sai hai bánh chủ động đồng trục độc lập và một bánh bi dẫn hướng (caster ball) ở mũi xe. Gọi:
- $r$ là bán kính bánh xe chủ động ($r = 17 text("mm")$ với bánh xe Pololu $34 text("mm")$).
- $L$ là khoảng cách giữa hai tâm tiếp xúc của hai bánh xe ($L approx 75 text("mm")$).
- $omega_L, omega_R$ lần lượt là vận tốc góc của bánh xe bên trái và bên phải.

#figure(
  table(
    columns: (1fr, 3fr),
    stroke: 0.5pt + luma(180),
    [*Đại lượng*], [*Phương trình động học*],
    [Vận tốc dài của xe ($v$)], [$v = (v_R + v_L) / 2 = (r (omega_R + omega_L)) / 2$],
    [Vận tốc góc của xe ($omega$)], [$omega = (v_R - v_L) / L = (r (omega_R - omega_L)) / L$],
    [Tọa độ vị trí ($x, y, theta$)], [$dot(x) = v cos(theta), quad dot(y) = v sin(theta), quad dot(theta) = omega$]
  ),
  caption: [Hệ phương trình động học vi sai của Robot Micromouse],
)

Trong quá trình di chuyển rời rạc với chu kỳ trích mẫu $Delta t$, vị trí và góc hướng của robot được cập nhật liên tục qua Odometry:

$ theta_(k+1) = theta_k + omega_k Delta t $
$ x_(k+1) = x_k + v_k cos(theta_(k+1)) Delta t $
$ y_(k+1) = y_k + v_k sin(theta_(k+1)) Delta t $

== 2.3. Nguyên lý các cảm biến trên Robot

=== 2.3.1. Cảm biến khoảng cách laser Time-of-Flight (VL53L0X)
Khác với cảm biến siêu âm (dễ bị tán xạ ở cạnh khối xốp) hoặc cảm biến hồng ngoại đo cường độ (bị ảnh hưởng nghiêm trọng bởi màu sắc vật liệu), cảm biến VL53L0X sử dụng nguồn phát laser VCSEL bước sóng $940 text("nm")$ phát ra photon và đo trực tiếp thời gian bay (Time-of-Flight) của ánh sáng phản xạ trở lại mảng diode SPAD (Single Photon Avalanche Diode):

$ d = (c times Delta t) / 2 $

Trong đó $c$ là vận tốc ánh sáng và $Delta t$ là thời gian bay khứ hồi. Khoảng cách đo được hoàn toàn tuyến tính và độc lập với hệ số phản xạ của khối xốp $10 times 10 times 10 text("cm")$.

=== 2.3.2. Cảm biến dò vạch hồng ngoại TCRT5000
Module TCRT5000 bao gồm một LED phát hồng ngoại bước sóng $950 text("nm")$ và một phototransistor NPN độ nhạy cao. Trong thiết kế phần cứng của nhóm, cảm biến được đấu nối theo cấu hình *Emitter Follower (Cực phát chung)*:
- Cực Collector nối trực tiếp lên nguồn dương $+3.3 text("V")$.
- Cực Emitter nối qua điện trở kéo xuống đất và đưa thẳng vào chân ADC của vi điều khiển.
- Khi xe chạy trên *nền xốp trắng*: Ánh sáng hồng ngoại phản xạ mạnh làm phototransistor dẫn bão hòa, điện áp tại cực Emitter tăng cao ($approx 2.8 text("V") - 3.2 text("V")$).
- Khi xe chạm vào *vạch băng dính đen*: Băng dính đen hấp thụ hầu hết tia hồng ngoại, phototransistor đóng, điện áp tụt mạnh về mức thấp ($< 0.8 text("V")$).

=== 2.3.3. Cảm biến quán tính 6 trục (IMU MPU-6050)
Cảm biến MPU-6050 tích hợp con quay hồi chuyển 3 trục (Gyroscope) và gia tốc kế 3 trục (Accelerometer). Trục $Z$ của con quay hồi chuyển được sử dụng để tích phân vận tốc góc quay $omega_z$, cung cấp giá trị góc hướng (Yaw) độc lập giúp bù trừ hiện tượng trượt bánh của encoder khi xe tăng tốc hoặc ôm cua gấp.

== 2.4. Kiến trúc vi điều khiển STM32F401RCT6
Bộ vi điều khiển STM32F401RCT6 thuộc dòng vi điều khiển hiệu năng cao STM32 Dynamic Efficiency của STMicroelectronics, sở hữu các đặc tính vượt trội:
- Lõi vi xử lý 32-bit ARM Cortex-M4 tích hợp đơn vị tính toán dấu phẩy động phần cứng (FPU) và tập lệnh DSP, hoạt động ở tần số xung nhịp tối đa $84 text("MHz")$.
- Bộ nhớ Flash $256 text("KB")$, RAM $64 text("KB")$.
- Khối ngoại vi phong phú: 1 bộ ADC 12-bit tốc độ chuyển đổi lên đến $2.4 text("MSPS")$ với tính năng giám sát ngưỡng Analog Watchdog; Timer 32-bit TIM2 đa kênh PWM đồng bộ; Timer TIM3 và TIM4 tích hợp phần cứng giải mã xung quadrature encoder $times 4$.

#pagebreak()

// ==============================================================================
// CHƯƠNG 3: THIẾT KẾ PHẦN CỨNG & SƠ ĐỒ GPIO
// ==============================================================================

= CHƯƠNG 3: THIẾT KẾ PHẦN CỨNG & SƠ ĐỒ KẾT NỐI GPIO

== 3.1. Sơ đồ khối tổng thể của hệ thống phần cứng

Hệ thống phần cứng của Robot Micromouse được module hóa thành 5 khối chức năng chính, liên kết chặt chẽ xung quanh bo mạch chủ Carrier Board:

#align(center)[
#rect(width: 95%, stroke: 1pt + rgb("#002855"), inset: 1cm)[
  #text(weight: "bold", size: 14pt)[SƠ ĐỒ KHỐI PHẦN CỨNG ROBOT MICROMOUSE]\
  #v(0.5cm)
  #grid(
    columns: (1fr, 1.2fr, 1fr),
    gutter: 0.5cm,
    [
      #rect(width: 100%, stroke: 0.8pt, fill: rgb("#eef6fc"))[
        *KHỐI NGUỒN*\
        Pin LiPo 2S (7.4V)\
        Công tắc nguồn SW1\
        Buck MP1584EN (5V)\
        LDO 3.3V (Kit)\
        Đo áp pin PA4 (ADC)
      ]
      #v(0.3cm)
      #rect(width: 100%, stroke: 0.8pt, fill: rgb("#fff8e7"))[
        *GIAO DIỆN & UI*\
        Nút START (PA15)\
        Nút MODE (PB5)\
        LED Báo trạng thái (PB10)\
        Bluetooth HC-05 (USART1)
      ]
    ],
    [
      #rect(width: 100%, height: 100%, stroke: 1.5pt + rgb("#002855"), fill: rgb("#f4f9ff"))[
        #v(0.8cm)
        *KHỐI XỬ LÝ TRUNG TÂM*\
        *STM32F401RCT6*\
        *(WeAct Black Pill V3.1)*\
        \
        - CPU 84MHz Cortex-M4\
        - TIM2 4x PWM Động cơ\
        - TIM3 & TIM4 Đọc Encoder\
        - ADC1 Quét Line & Pin\
        - I2C1 4x ToF & IMU MPU6050\
        - USART1 Lái tay Bluetooth\
        - Chân DFU nạp USB-C an toàn
        #v(0.8cm)
      ]
    ],
    [
      #rect(width: 100%, stroke: 0.8pt, fill: rgb("#fbeae7"))[
        *KHỐI ĐỘNG LỰC*\
        Driver H-Bridge DRV8833\
        Chân nSLEEP (PA5)\
        2x Động cơ N20 DC\
        2x Magnetic Encoder\
        Tụ lọc nhiễu C1, C2
      ]
      #v(0.3cm)
      #rect(width: 100%, stroke: 0.8pt, fill: rgb("#eafaf1"))[
        *KHỐI CẢM BIẾN*\
        4x VL53L0X Laser ToF\
        (XSHUT PB12..PB15)\
        2x TCRT5000 Mũi xe\
        (ADC PB0, PB1)\
        1x IMU MPU-6050 (I2C)
      ]
    ]
  )
]
]

== 3.2. Thiết kế chi tiết các khối chức năng

=== 3.2.1. Khối nguồn và quản lý năng lượng
Robot sử dụng nguồn năng lượng từ khối pin Li-Po 2S dung lượng $450 - 650 text("mAh")$ với điện áp danh định $7.4 text("V")$ (khi sạc đầy đạt $8.4 text("V")$). Đường nguồn từ pin đi qua công tắc nguồn gạt MTS-102 và cầu chì tự phục hồi, sau đó cấp trực tiếp cho chân $V_("VM")$ của mạch cầu H DRV8833.

Để cấp nguồn điều khiển ổn định cho vi điều khiển và các cảm biến, mạch sử dụng module chuyển đổi nguồn xung Buck DC-DC MP1584EN có tần số đóng cắt cao ($1.5 text("MHz")$). Module này hạ điện áp pin xuống mức $+5.0 text("V")$ với dòng định mức lên đến $3 text("A")$, cấp nguồn cho chân $+5 text("V")$ của kit Black Pill và cảm biến hồng ngoại. Điện áp $+3.3 text("V")$ nuôi lõi MCU và các cảm biến ToF được tạo ra từ IC ổn áp LDO tích hợp trên kit vi điều khiển. Điện áp pin được đo liên tục qua cầu phân áp ($R_1 = 100 text(" k")Omega$, $R_2 = 33 text(" k")Omega$) nối về chân analog `PA4` (hệ số phân áp $4.03$).

=== 3.2.2. Khối mạch công suất điều khiển động cơ DRV8833
Mạch công suất sử dụng vi mạch điều khiển động cơ hai cầu H kép DRV8833 (Texas Instruments) với nội trở dẫn $R_("DS(on)")$ cực thấp ($approx 0.2 Omega$), cho phép dòng đỉnh mỗi kênh đạt $2 text("A")$ mà không bị quá nhiệt. 
- Bốn tín hiệu điều khiển chiều quay và tốc độ của hai động cơ (`MOT_IN1` đến `MOT_IN4`) được kết nối trực tiếp với 4 kênh đầu ra độc lập của *Timer 32-bit TIM2* (`PA0` đến `PA3`). Cả 4 kênh được cấu hình băm xung PWM ở tần số $20 text("kHz")$, đảm bảo động cơ hoạt động êm ái, hoàn toàn nằm ngoài dải tần số âm thanh nghe được của tai người và đồng bộ pha $100\%$.
- Chân điều khiển kích hoạt `MOT_EEP` (nối vào chân nSLEEP của DRV8833) được vi điều khiển kéo lên mức cao qua `PA5` sau khi đã hoàn tất quá trình khởi tạo hệ thống để tránh tình trạng giật động cơ khi vừa cấp nguồn.

=== 3.2.3. Khối cảm biến khoảng cách 4 ToF với cơ chế đổi địa chỉ động
Bốn cảm biến VL53L0X được bố trí hình cánh cung ở mũi xe để quét vật cản đa hướng:
- Mặc định sau khi bật nguồn, tất cả cảm biến VL53L0X đều mang địa chỉ I2C giống nhau là `0x29` (`0x52` ở dạng 8-bit).
- Để điều khiển đồng thời cả 4 cảm biến trên cùng một bus I2C duy nhất (`PB8` - SCL, `PB9` - SDA), 4 chân điều khiển phần cứng `XSHUT_1` đến `XSHUT_4` được nối độc lập về 4 chân GPIO của STM32 (`PB12`, `PB13`, `PB14`, `PB15`).
- Khi khởi động, vi điều khiển kéo đồng loạt 4 chân XSHUT xuống mức thấp để đưa cả 4 cảm biến vào trạng thái ngủ đông (Sleep). Sau đó, MCU lần lượt đánh thức từng cảm biến, ghi lệnh nạp địa chỉ I2C mới lần lượt thành `0x30`, `0x31`, `0x32`, `0x33`, rồi mới đánh thức cảm biến tiếp theo. Nhờ cơ chế này, vi điều khiển giao tiếp trơn tru với cả 4 cảm biến laser mà chỉ tốn 2 chân bus I2C.

=== 3.2.4. Khối cảm biến dò vạch mũi xe tích hợp ADC nội
Điểm cải tiến đột phá của phiên bản phần cứng V3 là loại bỏ hoàn toàn các module so sánh điện áp rời cồng kềnh, đưa trực tiếp tín hiệu tương tự của hai mắt quang TCRT5000 vào chân ADC nội của STM32:
- Mắt trái nối vào `PB0` (kênh `ADC1_IN8`).
- Mắt phải nối vào `PB1` (kênh `ADC1_IN9`).
Khối ADC1 của STM32F401 hoạt động ở độ phân giải 12-bit với tốc độ lấy mẫu đạt tới $2.4 text("MSPS")$. Việc đọc trực tiếp điện áp tương tự cho phép phần mềm nhúng thiết lập cơ chế tự động cân chỉnh ngưỡng nền trắng/đen trong 30 giây đầu tiên, đồng thời kích hoạt tính năng ngắt ngưỡng khẩn cấp (Analog Watchdog) để phản xạ phanh xe ngay trong thời gian micro-giây khi xe chớm cán vạch.

== 3.3. Bảng phân bổ chân GPIO chi tiết (Bản V3 tối ưu)

Toàn bộ các kết nối ngoại vi trên vi điều khiển STM32F401RCT6 được phân bổ khoa học, đảm bảo không xung đột tài nguyên phần cứng, đồng thời bảo vệ tuyệt đối chế độ nạp USB DFU và giải phóng hoàn toàn các chân nạp mạch SWD:

#figure(
  table(
    columns: (1.1fr, 1.3fr, 1.8fr, 2fr, 3.8fr),
    stroke: 0.5pt + luma(180),
    fill: (col, row) => if row == 0 { rgb("#f0f4f8") } else { none },
    [*Chân MCU*], [*Tên Net*], [*Chức năng*], [*Ngoại vi STM32*], [*Đặc tả kỹ thuật & Vai trò trong hệ thống*],
    [PA0], [MOT_IN1], [PWM Motor Trái chiều 1], [TIM2_CH1 (AF1)], [Băm xung PWM 20kHz, Timer 32-bit đồng bộ],
    [PA1], [MOT_IN2], [PWM Motor Trái chiều 2], [TIM2_CH2 (AF1)], [Băm xung PWM 20kHz, Timer 32-bit đồng bộ],
    [PA2], [MOT_IN3], [PWM Motor Phải chiều 1], [TIM2_CH3 (AF1)], [Băm xung PWM 20kHz, Timer 32-bit đồng bộ],
    [PA3], [MOT_IN4], [PWM Motor Phải chiều 2], [TIM2_CH4 (AF1)], [Băm xung PWM 20kHz, Timer 32-bit đồng bộ],
    [PA4], [VBAT_SENSE], [Đo điện áp pin Li-Po], [ADC1_IN4 (12-bit)], [Cầu phân áp 100k/33k (tỉ lệ 4.03), bảo vệ pin],
    [PA5], [MOT_EEP], [Kích hoạt cầu H DRV8833], [GPIO Output], [Nối nSLEEP qua trở 2.2k chống giật khi bật nguồn],
    [PA6], [ENC_L_A], [Encoder Trái pha A], [TIM3_CH1 (AF2)], [Giải mã phần cứng x4, đọc tốc độ bánh trái],
    [PA7], [ENC_L_B], [Encoder Trái pha B], [TIM3_CH2 (AF2)], [Giải mã phần cứng x4, đọc tốc độ bánh trái],
    [PA8], [NC / TP], [Chân dự phòng], [GPIO / Testpoint], [Thu hồi sau khi bỏ DIP switch, để hở an toàn],
    [PA9], [UART1_TX], [Bluetooth HC-05 TX], [USART1_TX (AF7)], [Baud 115200, truyền telemetry về máy tính],
    [PA10], [UART1_RX], [Bluetooth HC-05 RX], [USART1_RX (AF7)], [Baud 115200, nhận lệnh lái tay Lượt 1],
    [PA11, PA12], [USB_DM, DP], [Cổng nạp USB-C DFU], [USB OTG FS], [Kết nối trực tiếp cổng Type-C nạp code DFU],
    [PA13, PA14], [SWDIO, SWCLK], [Giao diện nạp SWD], [Debug Port], [Nối header nạp ST-Link gỡ lỗi phần cứng],
    [PA15], [BTN_START], [Nút bấm xuất phát], [GPIO Input (Pull-up)], [Kích hoạt chạy Lượt 2, tích hợp chống dội],
    [PB0], [LINE_SENS_L], [Cảm biến Line Trái], [ADC1_IN8 (12-bit)], [Đọc trực tiếp mắt quang TCRT5000 mép trái],
    [PB1], [LINE_SENS_R], [Cảm biến Line Phải], [ADC1_IN9 (12-bit)], [Đọc trực tiếp mắt quang TCRT5000 mép phải],
    [PB2], [NC (BOOT1)], [Chân chọn Bootloader], [BOOT1 phần cứng], [Bỏ trở R4 (DNP), để hở để vào DFU an toàn],
    [PB5], [BTN_MODE], [Nút chọn chế độ], [GPIO Input (Pull-up)], [Chuyển chế độ Quét map / Chọn Checkpoint],
    [PB6], [ENC_R_A], [Encoder Phải pha A], [TIM4_CH1 (AF2)], [Giải mã phần cứng x4, đọc tốc độ bánh phải],
    [PB7], [ENC_R_B], [Encoder Phải pha B], [TIM4_CH2 (AF2)], [Giải mã phần cứng x4, đọc tốc độ bánh phải],
    [PB8], [I2C1_SCL], [Xung đồng hồ I2C], [I2C1_SCL (AF4)], [Fast-mode 400kHz, trở kéo ngoài 4.7k],
    [PB9], [I2C1_SDA], [Dữ liệu I2C], [I2C1_SDA (AF4)], [Fast-mode 400kHz, trở kéo ngoài 4.7k],
    [PB10], [LED_STATUS], [Đèn LED báo trạng thái], [GPIO Output], [Báo trạng thái ARMED / RUN / RECOVERY],
    [PB12], [XSHUT_1], [Đổi địa chỉ ToF Trước-Trái], [GPIO Output], [Địa chỉ I2C cấu hình lại thành 0x30],
    [PB13], [XSHUT_2], [Đổi địa chỉ ToF Trước-Giữa], [GPIO Output], [Địa chỉ I2C cấu hình lại thành 0x31],
    [PB14], [XSHUT_3], [Đổi địa chỉ ToF Chéo-Phải], [GPIO Output], [Địa chỉ I2C cấu hình lại thành 0x32],
    [PB15], [XSHUT_4], [Đổi địa chỉ ToF Phải], [GPIO Output], [Địa chỉ I2C cấu hình lại thành 0x33],
    [PC13], [MPU_INT], [Ngắt dữ liệu IMU], [EXTI13 Input], [Nhận xung ngắt Data Ready từ MPU-6050]
  ),
  caption: [Bảng phân bổ chi tiết chân ngoại vi GPIO trên vi điều khiển STM32F401RCT6],
)

== 3.4. Thiết kế mạch in PCB và tuân thủ tiêu chuẩn gia công DFM

Bo mạch chủ Carrier Board được thiết kế hoàn chỉnh trên phần mềm KiCad 10:
- *Quy cách mạch in:* Mạch 2 lớp (Top & Bottom Copper), độ dày phíp chuẩn $1.6 text("mm")$, độ dày đồng $1 text("oz") (35 mu text("m"))$, kích thước phủ bì $90.0 times 81.5 text("mm")$.
- *Xử lý an toàn cơ khí quanh lỗ ốc (Mechanical Keepout):* Bốn lỗ bắt ốc động cơ H1, H2, H3, H4 sử dụng ốc kim loại M2 với lỗ khoan không mạ $2.2 text("mm")$. Để tránh trường hợp đầu ốc kim loại đè lên đường đồng gây đoản mạch hoặc cắt đứt dây, một vùng cấm đồng (Keepout zone) bán kính $2.6 text("mm")$ ($phi = 5.2 text("mm")$) đã được thiết lập. Đường dây đồng và via gần nhất cách mép lỗ khoan an toàn tối thiểu $1.45 text("mm")$ (Claude Opus và KiCad DRC đã thẩm định độc lập).
- *Mặt phẳng tiếp địa và chống nhiễu (GND Planes & Stitching):* Cả hai lớp F.Cu và B.Cu đều được đổ đồng GND toàn phần. Lớp dưới B.Cu là một mặt phẳng liền khối diện tích hơn $5.100 text("mm")^2$ đóng vai trò làm đường hồi tiếp kháng trở thấp cho các xung PWM dòng lớn của động cơ. Hệ thống bố trí hơn 100 via stitching đường kính $0.6 text("mm") / 0.3 text("mm")$ liên kết hai lớp đồng.
- *Kết quả kiểm định DRC và xuất file Gerber:* Mạch đã vượt qua 100% các tiêu chuẩn kiểm tra quy tắc thiết kế (DRC): *0 unconnected items, 0 copper clearance violations*. Trọn bộ file gia công Gerber 9 lớp chuẩn RS-274X và 2 file khoan tách biệt PTH/NPTH đã được xuất và đóng gói hoàn tất tại `gerber/Mircomouse_JLCPCB_gerber.zip`.

#figure(
  grid(
    columns: (1fr, 1fr),
    gutter: 0.5cm,
    image("images/img_pcb_top.png", width: 90%),
    image("images/img_pcb_bottom.png", width: 90%),
  ),
  caption: [Hình ảnh 3D mạch in PCB hoàn thiện (Mặt trước F.Cu và Mặt sau B.Cu)],
)

#pagebreak()

// ==============================================================================
// CHƯƠNG 4: SƠ LƯỢC KIẾN TRÚC FIRMWARE VÀ THUẬT TOÁN ĐIỀU KHIỂN
// ==============================================================================

= CHƯƠNG 4: KIẾN TRÚC PHẦN MỀM VÀ THUẬT TOÁN ĐIỀU KHIỂN

== 4.1. Kiến trúc phân tầng của phần mềm nhúng
Phần mềm nhúng của robot được xây dựng theo kiến trúc phân tầng độc lập:
1. *Tầng phần cứng ngoại vi (BSP - Board Support Package):* Khởi tạo và quản lý trực tiếp các thanh ghi timer PWM, bộ đếm encoder, giao tiếp DMA/ngắt của ADC, bus I2C và ngắt nhận UART.
2. *Tầng điều khiển thiết bị (Drivers):* Các hàm điều khiển cấp cao cho IC cầu H DRV8833, thư viện nạp địa chỉ động ToF VL53L0X, đọc dữ liệu góc IMU MPU-6050 và bộ thu nhận lệnh Bluetooth HC-05.
3. *Tầng điều khiển chuyển động (Control):* Thuật toán bám đường Pure Pursuit kết hợp bộ điều khiển PID vận tốc vòng kín $1 text("kHz")$ cho từng bánh xe.
4. *Tầng ứng dụng và máy trạng thái (App & FSM):* Quản lý các chế độ hoạt động của xe (`ARMED`, `RUN`, `RECOVERY`, `MANUAL`).

== 4.2. Cơ chế biểu quyết ToF và 9 kịch bản quỹ đạo tính sẵn
Do bài toán bốc thăm chỉ chọn 1 trong 3 vị trí tại khu vực xuất phát (ô 1, 2, 3) và 1 trong 3 vị trí tại khu vực đích (ô 4, 5, 6), tổng số cấu hình vật cản ngẫu nhiên trong toàn bộ bài thi là một tập hữu hạn gồm đúng $3 times 3 = 9$ trường hợp.
- Thay vì sử dụng thuật toán tìm đường trực tuyến nặng nề trên vi điều khiển, hệ thống tính toán trước 9 quỹ đạo mượt mà tối ưu (Offline Precomputed Trajectories) và nạp sẵn vào bộ nhớ Flash.
- Khi robot tiến gần đến từng hộp chứa vật cản, 4 cảm biến laser ToF thực hiện quét liên tục và áp dụng cơ chế biểu quyết đa số (Majority Voting) để xác định vị trí khối xốp, từ đó kích hoạt nhánh quỹ đạo tương ứng một cách tức thì và mượt mà.

#pagebreak()

// ==============================================================================
// CHƯƠNG 5: KẾT LUẬN VÀ HƯỚNG PHÁT TRIỂN
// ==============================================================================

= CHƯƠNG 5: KẾT LUẬN VÀ HƯỚNG PHÁT TRIỂN

== 5.1. Các kết quả đã đạt được của đề tài
Đề tài đã hoàn thành xuất sắc các mục tiêu nghiên cứu và thiết kế đề ra:
1. Thiết kế và hoàn thiện $100\%$ hệ thống phần cứng bo mạch chủ Micromouse 2 lớp chuẩn công nghiệp, vượt qua toàn bộ các bài kiểm tra DRC khắt khe và sẵn sàng gia công tại nhà máy JLCPCB.
2. Tích hợp giải pháp cảm biến toàn diện: 4 cảm biến khoảng cách laser ToF, 2 cảm biến quang dò vạch analog và 1 cảm biến quán tính 6 trục.
3. Phát triển thành công bộ phần mềm nhúng bare-metal C hiệu năng cao, kiểm thử thành công qua mô phỏng trên host với cả 9 kịch bản vật cản đạt độ an toàn tuyệt đối.

== 5.2. Hướng phát triển tiếp theo
- Gia công chế tạo mạch in thực tế, hàn cắm linh kiện và tiến hành đo đạc thực nghiệm các tham số vật lý của động cơ (số xung encoder, hệ số PID).
- Triển khai chạy thử nghiệm trên sa bàn thực tế, tinh chỉnh độ nhạy ngưỡng quang TCRT5000 và hoàn thiện bài thi đấu chính thức tại môn học.

#pagebreak()

// ==============================================================================
// TÀI LIỆU THAM KHẢO
// ==============================================================================

= TÀI LIỆU THAM KHẢO

1. STMicroelectronics, *STM32F401xC/xE Reference Manual (RM0368)*, Document reference DocID024738 Rev 8, 2021.
2. Texas Instruments, *DRV8833 Dual H-Bridge Motor Driver Datasheet*, SLVSAC2E, Revised 2015.
3. STMicroelectronics, *VL53L0X Time-of-Flight Ranging Sensor User Manual (UM2056)*, DocID029104 Rev 2, 2016.
4. Trường Đại học Công nghệ -- ĐHQGHN, *Quy định và Thể thức thi đấu Robot dò đường né vật cản*, Bộ môn Hệ thống nhúng, Ban hành tháng 10/2024.
5. Lê Duy Quang, *Mẫu luận văn tốt nghiệp Trường Đại học Công nghệ (uet-graduation-latex)*, GitHub repository: `github.com/leduyquang753/uet-graduation-latex`.
