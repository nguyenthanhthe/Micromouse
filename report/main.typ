#import "uet_template.typ": uet_report, mainmatter, backmatter, data-table, long-table-figure
#import "diagrams.typ": fig_clock_tree, fig_hw_block_diagram, fig_interrupt_timeline, fig_fsm_states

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

Nhóm thực hiện đề tài xin gửi lời cảm ơn chân thành tới TS. Phạm Đức Quang, giảng viên học phần Nhập môn Hệ thống nhúng (lớp học phần `2627I_ELT3240_1`), người đã xây dựng bài toán robot dò đường né vật cản, ban hành bộ luật thi chi tiết ngày 12/10/2026 và tận tình hướng dẫn, giải đáp các thắc mắc kỹ thuật của nhóm trong suốt quá trình thiết kế, chế tạo và thử nghiệm phần cứng.

Nhóm cũng xin cảm ơn các thầy cô Khoa Điện tử -- Viễn thông, Trường Đại học Công nghệ -- Đại học Quốc gia Hà Nội đã trang bị nền tảng kiến thức về kiến trúc vi điều khiển, mạch điện tử tương tự -- số và kỹ thuật lập trình hệ thống nhúng thời gian thực; cảm ơn các bạn cùng lớp đã trao đổi kinh nghiệm gia công mạch in, hiệu chuẩn cảm biến và thử nghiệm thực địa.

Do thời gian chuẩn bị trước kỳ thi kết thúc học phần còn hạn chế, báo cáo khó tránh khỏi thiếu sót. Nhóm rất mong nhận được ý kiến nhận xét và phản biện của thầy cô để tiếp tục hoàn thiện sản phẩm.

= Lời cam đoan

Nhóm xin cam đoan báo cáo này là kết quả nghiên cứu, thiết kế và thử nghiệm độc lập của các thành viên trong nhóm dưới sự hướng dẫn của TS. Phạm Đức Quang. Toàn bộ hồ sơ thiết kế phần cứng (sơ đồ nguyên lý, mạch in KiCad 10, tệp gia công Gerber), mã nguồn firmware bare-metal lai C11/C++17, công cụ mô phỏng, trạm điều khiển Desktop Hub và nhật ký đo đạc thực tế đều được lưu trữ công khai tại kho mã nguồn của nhóm trên GitHub: #link("https://github.com/nguyenthanhthe/Micromouse"). Mọi số liệu trình bày trong báo cáo được trích xuất trực tiếp từ mã nguồn, kết quả biên dịch ELF/map, nhật ký telemetry từ phần cứng thật và kết quả chạy bộ kiểm thử tự động tại thời điểm tháng 11 năm 2026.

Trong quá trình thực hiện, nhóm có sử dụng công cụ trợ lý lập trình dựa trên trí tuệ nhân tạo để hỗ trợ rà soát lỗi, viết bộ kiểm thử đơn vị và chuẩn hóa tài liệu. Nhóm chịu hoàn toàn trách nhiệm kiểm chứng trên phần cứng thật và về toàn bộ nội dung học thuật trong báo cáo.

Báo cáo phân định minh bạch ba mức độ hoàn thiện tính tới ngày 13/11/2026:

+ _Đã thiết kế, gia công và kiểm chứng trên phần cứng thực tế:_ bo mạch carrier 2 lớp `90,0 × 81,5 mm`, kit STM32F411CEU6 chạy ở `100 MHz`, bốn cảm biến ToF `VL53L0X` (`0x30..0x33`), hiệu chuẩn hệ số `IMU_GYRO_SCALE = 1,035` và bán kính bánh xe `r = 1,71 cm`, liên kết BLE `HM-10` `9600 bps`, lưu trữ bền vững trên Flash Sector 6/7, thời gian thực ngắt điều khiển `1 kHz` đo bằng `DWT->CYCCNT` đạt `8–10 µs` và các lượt chạy tự hành *Teach-and-Repeat* hoàn thành trong `12,9–13,7 s`.
+ _Các sai khác và lỗi mạch in (PCB errata) được xử lý minh bạch trong firmware:_ chân nút `SW4 (PA15)` bị chập GND trên mạch thật nên được khóa an toàn bằng phần mềm và chuyển toàn bộ thao tác sang `SW3 (PB5)`; hai kênh động cơ và encoder trái/phải bị nối chéo trên PCB được hoán đổi trong `drv8833_set()` và `control_tick()`; góc chân cắm ToF chéo trên PCB (`±45°`) được hiệu chỉnh theo góc lắp thực tế (`±40°`); hai mắt dò vạch `ITR1502SR40A` chưa được hàn lắp trên xe V3 nên đặt `LINE_GUARD_ENABLE = 0` và thay thế tạm thời bằng hàng rào tọa độ ảo.
+ _Các bản vá mới nhất đã kiểm chứng trên máy tính và chờ diễn tập tổng thể trên sa bàn chuẩn trước ngày thi 01/12/2026:_ thuật toán né phân nhánh Ô 4 / Ô 5 (`taught_detour()`), căn chỉnh đầu đường và bù dọc `front_fix`, cơ chế bảo vệ pin LiPo 2S ba tầng và cổng kiểm thử lặp 5 lượt đo thước trên sa bàn `180 × 120 cm`.

#align(right)[
  #block(width: 7.5cm)[
    #set align(center)
    #set par(first-line-indent: 0pt)
    Hà Nội, tháng 11 năm 2026 \
    *Nhóm sinh viên thực hiện*
  ]
]

= Tóm tắt

Báo cáo trình bày quá trình thiết kế, chế tạo, lập trình firmware thời gian thực và kiểm chứng một robot tự hành cỡ nhỏ (Micromouse) phục vụ bài thi học phần Nhập môn Hệ thống nhúng theo bộ luật cập nhật ngày 12/10/2026: di chuyển hết sa bàn chữ U kích thước 180 × 120 cm, vượt qua 17 vật cản tĩnh cùng 1 vật cản ngẫu nhiên đặt tại Ô 4 hoặc Ô 5, giữ toàn bộ bánh xe trong vạch băng dính đen và đưa cả thân xe qua vạch đích.

Về phần cứng, nhóm thiết kế và gia công bo mạch carrier 2 lớp kích thước 90,0 × 81,5 mm trên KiCad 10 cho kit STM32F411CEU6 (`Black Pill V3.1`, 100 MHz, 512 KB Flash, 128 KB SRAM). Bo mạch tích hợp mạch cầu H kép `DRV8833`, hai động cơ N20 hộp số 1:30 kèm encoder vuông pha 840 xung/vòng, bốn cảm biến khoảng cách laser `VL53L0X` đổi địa chỉ I2C động (`0x30..0x33`) qua chân `XSHUT`, cảm biến quán tính 6 trục `MPU-6050`, mạch bảo vệ ngược cực P-MOSFET `AO3401A`, hạ áp 5 V / 3 A và module BLE `HM-10` ở tốc độ 9600 bps. Bo mạch cũng tích hợp sẵn mạch đọc tương tự cho hai cảm biến quang phản xạ SMD `ITR1502SR40A` qua `ADC1` và ngắt Analog Watchdog (`LINE_GUARD_ENABLE = 0` do linh kiện chưa được hàn trên xe thực tế V3).

Về phần mềm, firmware viết theo kiến trúc bare-metal phân năm tầng bằng ngôn ngữ lai `C11 (GNU)` và `C++17` không cấp phát động (`_Min_Heap_Size = 0`). Bản dựng Release (`HEAD 23c1d57`) chiếm 69 492 B Flash (26,51% vùng `ROM 256 KB`, dành Sector 6/7 để lưu tham số và đường chạy) và 54 508 B SRAM tĩnh (41,59% của 128 KB, cộng 4 100 B ngăn xếp). Hệ thống thời gian thực khai thác `TIM10` (1 kHz, ưu tiên NVIC 1) kết hợp `DWT->CYCCNT` và vùng găng `PRIMASK`, `TIM2` PWM 20 kHz (5000 mức), `TIM3/TIM4` giải mã encoder ×4, `TIM5` đo thời gian 1 µs, `IWDG` kéo dài động khi ghi Flash, ngắt `USART1` theo vòng đệm SPSC cả hai chiều và `EXTI13` tách pha trên/dưới cho I2C. Dẫn đường kết hợp ba tầng: quỹ đạo chuẩn *Golden Path* (24 vạch chia phần, 4 nhánh tránh), tìm đường động `A*` hàng đợi Dial 64 ngăn trên lưới 2 cm, và chế độ *Teach-and-Repeat* kèm né nhánh Ô 4 / Ô 5.

Đo đạc trực tiếp từ phần cứng thật qua `$L` cho thấy ngắt điều khiển 1 kHz chỉ tiêu tốn trung bình 8 µs (tối đa 10 µs, tức 0,8–1,0% tải CPU 1 ms và dưới 3% ngân sách 350 µs), tải bus I2C ổn định ở 31–32% với 210–220 mẫu ToF/giây và robot hoàn thành quỹ đạo *Teach-and-Repeat* trên sa bàn chữ U tại nhà trong 12,9–13,7 s (`xte_max = 4–29 mm`). Trên máy tính, bản dựng ARM đạt 56/56 mục tiêu không cảnh báo, mô phỏng chính thức đạt 4/4 vị trí (273,1–273,3 điểm), `host_sim` ma trận đạt 11/12, `test_a_star` đạt 19/19, `test_link` đạt 94/94, `test_path_rec` đạt 161/161 và bộ kiểm thử `desktop_hub` đạt 99/99.

*Từ khóa:* Micromouse, STM32F411CEU6, Hệ thống thời gian thực, VL53L0X, MPU-6050, Pure Pursuit, Dynamic A\*, Teach-and-Repeat.

= Abstract

#[
  #set par(spacing: 0.80em, leading: 0.70em)
  This report presents the hardware design, bare-metal firmware architecture, real-time verification, and experimental validation of an autonomous differential-drive Micromouse robot built for `ELT3240` under the updated October 12, 2026 competition rules: traversing a 180 × 120 cm U-shaped arena, clearing 17 fixed foam cubes and 1 random obstacle in Zone 4 or Zone 5, keeping all wheels inside the black boundary tape, and crossing the finish line with the full chassis.

  On the hardware side, we designed and fabricated a two-layer 90.0 × 81.5 mm carrier PCB in KiCad 10 hosting an STM32F411CEU6 (`Black Pill V3.1`, 100 MHz, 512 KB Flash, 128 KB SRAM), a `DRV8833` dual H-bridge, two 1:30 N20 motors (840 counts/rev quadrature encoders), four `VL53L0X` ToF sensors dynamically re-addressed over I2C (`0x30..0x33`) via `XSHUT`, an `MPU-6050` IMU, an `AO3401A` P-MOSFET polarity guard, a 5 V / 3 A buck converter, and an `HM-10` BLE module at 9600 bps. Signal conditioning and `ADC1` Analog Watchdog support for two SMD `ITR1502SR40A` edge sensors are integrated on the PCB and in firmware (`LINE_GUARD_ENABLE = 0` on the unpopulated v3 vehicle, backed up by a software coordinate fence).

  The bare-metal firmware adopts a five-layer hybrid `C11 (GNU)` / `C++17` architecture with strictly zero heap (`_Min_Heap_Size = 0`). The Release image (`HEAD 23c1d57`) occupies 69,492 B of Flash (26.51% of 256 KB linker ROM, reserving Flash Sectors 6 and 7 for persistent calibration and taught paths) and 54,508 B of static SRAM (41.59% of 128 KB, plus 4,100 B stack). Real-time determinism combines a `TIM10` 1 kHz control ISR (`NVIC` priority 1) with `DWT->CYCCNT` profiling and `PRIMASK` critical sections, 20 kHz `TIM2` PWM (5000 steps), hardware `TIM3/TIM4` quadrature decoding, a 1 µs `TIM5` timer, `IWDG` stretching across Flash erases, interrupt-driven `USART1` TX/RX rings, and deferred `EXTI13` top-half/bottom-half I2C without DMA. Navigation integrates a 24-checkpoint Golden Path with 4 bypasses, an on-chip 2 cm Dial-bucket Dynamic `A*` planner, and *Teach-and-Repeat* with Zone 4/5 obstacle detouring.

  Live hardware telemetry (`$L`) confirms an 8 µs average (10 µs max) 1 kHz loop (0.8–1.0% CPU load, < 3% of the 350 µs budget), 31–32% I2C1 bus load (210–220 ToF samples/s), and 12.9–13.7 s *Teach-and-Repeat* runs (`xte_max = 4–29 mm`). Host tests achieve 56/56 zero-warning ARM Release builds, 4/4 official layout simulations (273.1–273.3 pts), 11/12 `host_sim` matrix, 19/19 `test_a_star`, 94/94 `test_link`, 161/161 `test_path_rec`, and 99/99 `desktop_hub` checks, with final 5-lap arena rehearsal scheduled before December 1, 2026.

  *Keywords:* Micromouse, STM32F411CEU6, Hard Real-Time Systems, VL53L0X, MPU-6050, Pure Pursuit, Dynamic A\*, Teach-and-Repeat.
]

#outline(title: [Mục lục], depth: 2, indent: auto)

= Danh mục hình vẽ
#outline(title: none, target: figure.where(kind: image))

= Danh mục bảng biểu
#outline(title: none, target: figure.where(kind: table))

= Danh mục thuật ngữ và chữ viết tắt

#[
  #set text(size: 9.5pt)
  #data-table(
    columns: (1.0fr, 2.7fr, 3.6fr),
    align: (center, left, left),
    inset: (x: 4pt, y: 2.3pt),
    [Viết tắt], [Thuật ngữ tiếng Anh], [Ý nghĩa tiếng Việt],
    [ADC], [Analog-to-Digital Converter], [Bộ biến đổi tín hiệu tương tự sang số],
    [ART], [Adaptive Real-Time Accelerator], [Bộ tăng tốc nạp lệnh thích ứng từ Flash của STM32],
    [AWD], [Analog Watchdog], [Bộ giám sát ngưỡng tương tự phần cứng trong ADC],
    [BLE], [Bluetooth Low Energy], [Công nghệ truyền thông không dây Bluetooth năng lượng thấp],
    [BSP], [Board Support Package], [Tầng phần mềm trừu tượng trực tiếp phần cứng bo mạch],
    [CRC], [Cyclic Redundancy Check], [Mã kiểm tra dư vòng phát hiện lỗi khung truyền],
    [DFM], [Design for Manufacturing], [Thiết kế tối ưu theo khả năng gia công chế tạo],
    [DFU], [Device Firmware Upgrade], [Chế độ nạp firmware qua giao diện USB hệ thống],
    [DMA], [Direct Memory Access], [Truy cập bộ nhớ trực tiếp không qua CPU],
    [DWT], [Data Watchpoint and Trace], [Khối đếm chu kỳ và gỡ lỗi lõi ARM Cortex-M],
    [EXTI], [External Interrupt/Event Controller], [Bộ điều khiển ngắt ngoài theo sườn tín hiệu],
    [FPU], [Floating-Point Unit], [Khối tính toán dấu phẩy động phần cứng đơn chính xác],
    [FSM], [Finite State Machine], [Máy trạng thái hữu hạn],
    [GPIO], [General-Purpose Input/Output], [Chân vào/ra đa dụng],
    [HAL], [Hardware Abstraction Layer], [Lớp thư viện trừu tượng phần cứng của STMicroelectronics],
    [I2C], [Inter-Integrated Circuit], [Bus nối tiếp đồng bộ hai dây (SCL, SDA)],
    [IMU], [Inertial Measurement Unit], [Khối đo lường quán tính (con quay hồi chuyển và gia tốc kế)],
    [ISR], [Interrupt Service Routine], [Chương trình phục vụ ngắt],
    [IWDG], [Independent Watchdog], [Bộ đếm giám sát độc lập chạy bằng xung nhịp LSI],
    [LDO], [Low-Dropout Regulator], [Bộ ổn áp tuyến tính sụt áp thấp],
    [MCU], [Microcontroller Unit], [Vi điều khiển],
    [NVIC], [Nested Vectored Interrupt Controller], [Bộ điều khiển ngắt véc-tơ lồng nhau của ARM Cortex-M],
    [PCB], [Printed Circuit Board], [Mạch in],
    [PID], [Proportional-Integral-Derivative], [Bộ điều khiển tỉ lệ -- tích phân -- vi phân],
    [PLL], [Phase-Locked Loop], [Vòng khóa pha nhân tần số xung nhịp hệ thống],
    [PWM], [Pulse-Width Modulation], [Điều chế độ rộng xung],
    [SPAD], [Single-Photon Avalanche Diode], [Điốt thác lũ đơn photon trong cảm biến ToF],
    [SPSC], [Single-Producer Single-Consumer], [Hàng đợi vòng đơn luồng ghi -- đơn luồng đọc không khóa],
    [SWD], [Serial Wire Debug], [Giao diện nạp và gỡ lỗi hai dây (SWDIO, SWCLK)],
    [ToF], [Time-of-Flight], [Đo khoảng cách dựa trên thời gian bay của xung laser],
    [UART], [Universal Asynchronous Receiver-Transmitter], [Giao tiếp nối tiếp không đồng bộ],
    [VCSEL], [Vertical-Cavity Surface-Emitting Laser], [Nguồn phát laser hồng ngoại phát xạ mặt khoang dọc],
    [ZUPT], [Zero-Velocity Update], [Cập nhật độ lệch không của con quay khi xe đứng yên],
  )
]

// ==============================================================================
// PHẦN NỘI DUNG CHÍNH
// ==============================================================================
#show: mainmatter

= Giới thiệu chung và đặt vấn đề

== Bối cảnh và tính cấp thiết của đề tài

Robot di động tự hành là thành phần cốt lõi trong các hệ thống kho vận thông minh và tự động hóa công nghiệp: từ xe tự hành AGV vận chuyển vật tư trong nhà máy đến robot dịch vụ trong tòa nhà, mọi hệ thống đều phải giải quyết đồng thời ba bài toán nền tảng gồm tự định vị (*localization*), nhận thức môi trường (*perception*) và hoạch định -- bám quỹ đạo an toàn (*motion planning & control*). Cuộc thi Micromouse, khởi xướng từ cuối thập niên 1970, cô đọng trọn vẹn bài toán này trên một khung xe tự hành cỡ nhỏ và từ lâu trở thành bài tập thực hành kinh điển cho kỹ thuật thiết kế hệ thống nhúng.

Học phần Nhập môn Hệ thống nhúng (`ELT3240`) tại Trường Đại học Công nghệ -- ĐHQGHN đặt ra một biến thể thực tế giàu tính thử thách hơn theo bộ luật cập nhật ngày 12/10/2026 \[8\]. Sa bàn thi đấu không có tường bao quanh: ranh giới đường chạy được dán bằng băng dính đen trên nền sàn gạch sáng màu, tạo thành hành lang chữ U, trên đó bố trí dày đặc 17 khối xốp cản tĩnh và 1 khối cản ngẫu nhiên 10 × 10 × 10 cm. Vì không có vách tường liên tục để bám theo như mê cung truyền thống, cảm biến khoảng cách không thể nhận biết vạch biên và tín hiệu quang học mặt sàn lại không phát hiện được vật cản phía trước. Robot bắt buộc phải kết hợp đa cảm biến: tự định vị bằng bộ giải mã xung bánh xe và con quay hồi chuyển, phân tích không gian 3D phía trước bằng mảng laser ToF, đồng thời tự bảo vệ biên sân và tuân thủ chặt chẽ quy tắc kích thước khung xe tối đa 15 × 10 cm.

Những ràng buộc trên đặt ra ba bài toán kỹ thuật điển hình của một hệ thống nhúng thực thụ:

- _Tài nguyên vi điều khiển hữu hạn và lưu trữ không bay hơi:_ vi điều khiển STM32F411CEU6 sở hữu 512 KB Flash và 128 KB SRAM \[1\]. Nhóm chủ động giới hạn vùng mã lệnh ở 256 KB để dành trọn hai sector cuối (256 KB) làm bộ nhớ lưu tham số hiệu chuẩn và quỹ đạo dạy mẫu khi mất nguồn; đồng thời, bộ giải tìm đường động `A*` trên lưới 2 cm cùng bộ đệm ghi đường chiếm hơn 48 KB RAM tĩnh, đòi hỏi kỷ luật cấp phát tĩnh 100% và loại bỏ hoàn toàn cấp phát động (`heap = 0`).
- _Tính xác định thời gian thực cứng (Hard Real-Time):_ vòng lặp ước lượng trạng thái (odometry) và phản xạ bảo vệ va chạm phải thực thi ổn định ở tần số 1 kHz (200 Hz cho vòng PID tốc độ bánh xe), bất chấp các tác vụ giao tiếp bus I2C hay truyền thông không dây BLE vốn có độ trễ biến thiên lớn đang chạy ở vòng lặp nền.
- _Độ tin cậy trên thực địa:_ luật thi \[8\] phạt rất nặng lỗi ra vạch, xô lệch vật cản và chạm tay chỉnh xe, đồng thời cấm nạp lại mã nguồn trong lượt thi chính thức (Lượt 2). Hệ thống phải có cơ chế tự hiệu chuẩn không cần máy tính, bảo vệ nguồn pin LiPo 2S tránh sụt áp gây reset vi điều khiển và cơ chế tiếp tục đúng vạch chia phần theo Điều 5.

== Mục tiêu của đề tài

*Mục tiêu chung.* Thiết kế, gia công phần cứng hoàn chỉnh và xây dựng firmware nhúng thời gian thực cho robot Micromouse tự hành, có khả năng hoàn thành bài thi theo bộ luật chính thức ngày 12/10/2026 \[8\] với ưu tiên cao nhất là chạy sạch, không phạm lỗi.

*Mục tiêu kỹ thuật cụ thể.*

- Thiết kế và chế tạo bo mạch carrier 2 lớp đáp ứng chuẩn kích thước khung dưỡng 15 × 10 cm của luật thi \[8\] (bo mạch thực tế đạt 90,0 × 81,5 mm, phủ bì 9,3 × 8,2 cm), tích hợp kit STM32F411CEU6, khối động lực cầu H và hệ thống cảm biến đa tầng.
- Xây dựng kiến trúc bare-metal lai `C11/C++17` tách bạch hoàn toàn ngữ cảnh ngắt thời gian thực (`ADC`, `TIM10`, `USART1`, `EXTI13`) khỏi vòng lặp nền giao tiếp I2C, kèm hồ sơ đo đạc chu kỳ thực thi bằng phần cứng `DWT->CYCCNT` và bảo vệ Watchdog độc lập (`IWDG`).
- Hiện thực máy trạng thái thi đấu đầy đủ 7 trạng thái, hỗ trợ tự hiệu chuẩn tại chỗ, thu thập bản đồ và chạy lại *Teach-and-Repeat* (Lượt 1 $->$ Lượt 2), quỹ đạo chuẩn *Golden Path* kèm tìm đường động `A*` trên chip và phục hồi chính xác theo 24 vạch chia phần.
- Kiểm chứng toàn diện ở cả ba cấp độ: kiểm thử đơn vị C/C++ và Python trên máy tính, mô phỏng vòng kín `host_sim` / `sim.main` trên bản đồ 17 + 1 khối xốp, và chạy thực nghiệm trên phần cứng thật hướng tới kỳ thi ngày 01/12/2026.

Như chứng minh ở Mục 2.1.3, với cấu trúc thang điểm của cuộc thi \[8\], tăng tốc độ hành trình từ 10 cm/s lên 28 cm/s chỉ cải thiện dưới 3 điểm, trong khi một lần bánh xe vượt vạch hoặc xô lệch một khối xốp sẽ làm mất ngay từ 15 đến 30 điểm. Vì vậy, nhóm thiết lập thông số vận hành thực địa an toàn ở `CRUISE_SPEED_CMS = 10,0 cm/s` bên cạnh mức thiết kế mô phỏng 28,0 cm/s.

== Phương pháp tiếp cận, công cụ và phạm vi thực hiện

Đề tài được triển khai theo quy trình kỹ thuật chữ V (*V-Model*). Nhánh thiết kế đi xuống gồm phân tích bộ luật thi 12/10/2026 \[8\], tính toán động học và ngân sách công suất, thiết kế sơ đồ nguyên lý và bố trí mạch in 2 lớp trên KiCad 10, sau đó phân tách kiến trúc phần mềm năm tầng với ranh giới rõ ràng giữa `bsp`, `drivers`, `control`, `navigation` và `app` \[9\]. Nhánh kiểm chứng đi lên bắt đầu từ kiểm tra quy tắc mạch in DRC và biên dịch chéo ARM `-Werror`, kế tiếp là bộ kiểm thử đơn vị tự động (`test_link`, `test_path_rec`, `test_a_star`, `test_path_smooth`, `pytest`), mô phỏng vòng kín dùng trực tiếp mã nguồn C (`host_sim`) và cuối cùng là đo đạc hiệu năng thực trên robot hoàn chỉnh qua trạm mặt đất `desktop_hub` \[9\].

Phạm vi của báo cáo phản ánh đúng hiện trạng dự án tới giữa tháng 11 năm 2026: phần cứng V3 đã được chế tạo, hàn lắp, đo kiểm và chạy tự hành *Teach-and-Repeat* nhiều lượt thành công trên sa bàn chữ U thử nghiệm; các lỗi phần cứng cục bộ trên bản mạch đầu tiên (`SW4/PA15` chập GND, đảo chéo kênh động cơ/encoder, góc ToF thực tế `±40°`, thiếu hai mắt dò vạch `ITR1502`) được xử lý triệt để trong phần mềm và phân tích minh bạch; các tính năng bổ sung mới nhất (thuật toán né nhánh Ô 4 / Ô 5, bù dọc `front_fix` và bảo vệ pin LiPo 2S ba tầng) đã vượt qua kiểm thử trên máy tính và đang chờ đợt diễn tập cuối cùng trên sa bàn chuẩn trước ngày thi 01/12/2026.

== Bố cục của báo cáo

Ngoài phần mở đầu và kết luận, nội dung chính của báo cáo được trình bày theo quy chuẩn trình bày luận văn Đại học Công nghệ \[10\] và chia thành năm chương:

- *Chương 1* trình bày bối cảnh bài toán, yêu cầu kỹ thuật hệ thống nhúng, mục tiêu và phương pháp tiếp cận chữ V.
- *Chương 2* phân tích chi tiết luật thi 12/10/2026, mô hình động học vi sai đã hiệu chuẩn, nguyên lý cảm biến, đồng thời đi sâu phân tích cây xung nhịp, Flash wait-states và bản đồ bộ nhớ Flash/SRAM của STM32F411CEU6.
- *Chương 3* trình bày thiết kế phần cứng bo mạch carrier V3, khối nguồn kèm bảo vệ pin 3 tầng, khối động lực, mảng cảm biến ToF, phân bổ 25 chân GPIO và kỹ thuật bố trí chống nhiễu trên mạch 2 lớp.
- *Chương 4* đi sâu vào lõi kỹ thuật hệ thống nhúng: kiến trúc phân tầng lai C11/C++17, ma trận Timer phần cứng, bảng ngắt NVIC, đồng bộ dữ liệu đa ngữ cảnh, lý giải thiết kế không dùng DMA, máy trạng thái 7 trạng thái, vòng điều khiển PID với kỷ luật FPU và hệ thống dẫn đường ba tầng.
- *Chương 5* tổng hợp số liệu đo đạc thực tế trên phần cứng thật, kết quả kiểm thử tự động trên máy tính, phân tích trung thực các tồn tại kỹ thuật và kế hoạch hoàn thiện trước ngày thi.

= Tổng quan bài toán và cơ sở lý thuyết

== Phân tích bài toán và luật thi đấu

=== Sa bàn, vật cản và quy định vạch chia phần

Theo văn bản luật thi chính thức cập nhật ngày 12/10/2026 \[8\], sân thi đấu có kích thước tổng thể 180 × 120 cm, ghép từ sáu viên gạch vuông 60 × 60 cm có sẵn trên sàn giảng đường (Hình 2.1). Hai cạnh ngoài cùng và hình chữ U được dán viền bằng băng dính đen. Khối gạch vuông 60 × 60 cm nằm chính giữa chữ U là vùng cấm; robot đi tắt qua khu vực này hoặc chạy ra khỏi biên sân sẽ bị tính phạm quy và không được công nhận điểm vượt vật cản \[8\]. Robot xuất phát phía sau vạch xuất phát ở chân nhánh trái (`Ô 1`), đi lên qua góc trái (`Ô 2`), qua nhánh ngang trên (`Ô 3`), rẽ xuống góc phải (`Ô 4`) và đi qua nhánh phải về vạch đích (`Ô 5`). Kích thước phủ bì tối đa của robot là *15 × 10 cm* (Điều 8.1 \[8\]), được kiểm tra bằng khung dưỡng trước khi thi.

Mỗi vật cản là một khối xốp lập phương kích thước 10 × 10 × 10 cm, chia làm hai loại \[8\]:

- _Mười bảy (17) vật cản tĩnh_ được bố trí tại tọa độ cố định suốt cả hai lượt thi theo bản đồ chính thức.
- _Một (1) vật cản ngẫu nhiên_ chỉ xuất hiện ở Lượt 2. Sau khi đội thi đặt robot sau vạch xuất phát và khóa xe trong 30 giây đầu, đại diện nhóm bốc ngẫu nhiên 1 thăm trong hộp gồm *4 vị trí đánh dấu sẵn nằm ở ô góc phải (Ô 4) và ô đích (Ô 5)*; trọng tài sẽ đặt khối xốp vào đúng vị trí vừa bốc. Mỗi vị trí bốc thăm đều bảo đảm còn khe hở hợp lệ cho xe đi qua.

#figure(
  image("images/sa_ban_chinh_thuc_2026.png", width: 92%),
  caption: [Sơ đồ sa bàn chữ U chính thức theo luật thi cập nhật 12/10/2026 với 17 vật cản tĩnh, 4 vị trí bốc thăm tại Ô 4 / Ô 5 và 24 vạch chia phần],
)

Để lượng hóa chính xác việc vượt vật cản, Điều 4 của luật thi \[8\] chia mỗi ô gạch bằng các *vạch chia phần (`vạch tím`)*: các ô thẳng (`Ô 1`, `Ô 3`, `Ô 5`) chia thành 6 phần đều nhau bằng các vạch vuông góc chiều chạy, còn các ô góc (`Ô 2`, `Ô 4`) chia thành 3 phần theo tia quét từ góc trong chữ U ra vạch biên, tạo thành tổng cộng *24 vạch chia phần* dọc toàn tuyến. Một vật cản chỉ được tính điểm khi *toàn bộ thân xe* (tính từ mũi đến đuôi xe) đã vượt qua vạch tím cuối cùng của phần chứa vật cản đó và khối xốp không bị xô lệch khỏi dấu vị trí.

=== Thể thức hai lượt và quy tắc chỉnh xe

Buổi thi gồm 17 nhóm, mỗi nhóm thực hiện hai lượt thi liên tiếp \[8\]:

*Lượt 1 (quét bản đồ, tối đa 3 phút, không tính điểm).* Trên sân chỉ có 17 vật cản tĩnh. Nhóm được phép điều khiển xe từ xa bằng kết nối không dây (BLE/UART) để thu thập bản đồ thực tế; va chạm ở lượt này không bị trừ điểm. Toàn bộ thời gian chưa dùng hết của Lượt 1 được cộng dồn vào thời gian tối đa của Lượt 2. Khi chưa tới lượt thi chính thức, các nhóm được sửa mã nguồn và nạp lại firmware tự do.

*Lượt 2 (tự hành, tính điểm, tối đa 4 phút cộng thời gian dư Lượt 1).* Trong 30 giây đầu, xe đặt sau vạch xuất phát ở trạng thái *khóa xe* (tuyệt đối không chạm tay vào xe hay nạp lại mã nguồn) để đại diện nhóm bốc thăm và trọng tài đặt khối xốp ngẫu nhiên vào 1 trong 4 vị trí tại Ô 4 hoặc Ô 5. Khi có hiệu lệnh xuất phát, thành viên bấm nút khởi chạy trên xe để robot tự hành hoàn toàn.

*Quy tắc chỉnh xe (Điều 5 \[8\]).* Khi robot bị kẹt, lạc hướng hoặc chạy ra khỏi sa bàn, đội thi có quyền nhấc xe lên mà không cần xin phép, chịu phạt -10 điểm/lần, sau đó thực hiện quy trình 3 bước: (1) nhấc xe, (2) đặt lại xe *ngay phía sau `vạch chia phần (vạch tím)` mà cả thân xe vừa vượt qua gần nhất* (đuôi xe sát vạch tím, mũi xe hướng dọc theo chiều đường đua, vị trí ngang trong làn tự chọn miễn không chạm khối xốp; nếu chưa qua vạch nào thì đặt lại sau vạch xuất phát), và (3) bấm nút trên xe cho chạy tiếp. Điều 5 cho phép reset vi điều khiển khi chỉnh xe nhưng nghiêm cấm nạp lại code. Điều này dẫn tới hai yêu cầu kiến trúc trực tiếp: mọi phép hiệu chuẩn cảm biến cần đứng yên phải tự chạy lúc khởi động/trước khi xuất phát, và firmware phải hỗ trợ chọn chỉ số vạch chia phần (`0..23`) bằng nút cứng và tự khôi phục đúng góc hướng làn đường (`path_lane_heading()`).

=== Công thức điểm và chiến lược thi đấu

Tổng điểm của Lượt 2 được tính theo công thức \[8\]:

$ S = max(0, 10 n_"tĩnh" + 15 n_"nn" + 40 + (240 - t) / 6 + 10 - P), $

trong đó $n_"tĩnh" <= 17$ và $n_"nn" <= 1$ lần lượt là số vật cản tĩnh và ngẫu nhiên vượt hợp lệ (tối đa 185 điểm vật cản), +40 điểm là thưởng đưa toàn bộ thân xe qua vạch đích, $(240 - t)/6$ là điểm tốc độ (chỉ tính khi về đích thành công với $t$ tính bằng giây, tối đa 40 điểm nếu $t -> 0$), +10 điểm là thưởng chạy sạch (về đích và không phạm bất kỳ lỗi vạch, xô cản hay chỉnh xe nào) và $P$ là tổng điểm trừ. Lưu ý rằng việc *chạm hoặc đè một phần bánh lên vạch đen vẫn hợp lệ*; chỉ khi cả một bánh xe lọt hẳn ra ngoài vạch đen mới bị tính lỗi (-5 điểm). Bảng 2.1 quy đổi thiệt hại của lỗi đầu tiên trong lượt chạy sang thời gian phải chạy nhanh hơn tương ứng (theo tỉ lệ 6 giây = 1 điểm).

#figure(
  data-table(
    columns: (2.6fr, 2.7fr, 0.9fr, 1.3fr),
    align: (left, left, center, center),
    [Lỗi đầu tiên trong lượt chạy], [Thành phần điểm bị mất], [Tổng], [Tương đương],
    [Cả một bánh ra hẳn ngoài vạch đen], [5 (phạt) + 10 (thưởng chạy sạch)], [15], [90 giây],
    [Xô lệch một vật cản tĩnh], [5 (phạt) + 10 (điểm vượt) + 10 (chạy sạch)], [25], [150 giây],
    [Xô lệch vật cản ngẫu nhiên], [5 (phạt) + 15 (điểm vượt) + 10 (chạy sạch)], [30], [180 giây],
    [Chạm tay chỉnh xe (Điều 5)], [10 (phạt) + 10 (thưởng chạy sạch)], [20], [120 giây],
  ),
  caption: [Cái giá của lỗi đầu tiên trong Lượt 2 quy đổi ra thời gian chạy (luật 12/10/2026)],
)

Chính văn bản luật thi \[8\] minh họa rõ sự chênh lệch này: một đội áp dụng chiến thuật *"chậm mà chắc"* về đích sau 78 s không lỗi đạt `185 + 40 + 27 + 10 = 262 điểm` (xếp loại A+), thắng thuyết phục đội chạy nhanh 48 s nhưng bị 2 lần ra vạch và xô 1 khối tĩnh (`175 + 40 + 32 - 15 = 232 điểm`). Với chiều dài đường chuẩn ≈270 cm, chạy ở 28 cm/s mất khoảng 10–11 s (thưởng tốc độ ≈38,2 điểm), còn chạy chậm chắc chắn ở 10 cm/s mất khoảng 27 s (thưởng tốc độ ≈35,5 điểm): chênh lệch 2,7 điểm là quá nhỏ so với 15–30 điểm mất đi chỉ vì một sai sót. Vì vậy, triết lý xuyên suốt toàn bộ hệ thống là:

#align(center)[_Về đích và vượt đủ 18 vật cản_ #sym.arrow.r _Không phạm lỗi_ #sym.arrow.r _Tốc độ_.]

== Mô hình động học vi sai

Robot sử dụng cấu hình hai bánh chủ động đồng trục và một mũi trượt ma sát thấp ở phía trước. Theo mô hình động học vi sai chuẩn \[6\], gọi $(x, y)$ là tọa độ trung điểm trục bánh trong hệ tọa độ sa bàn, $theta$ là góc hướng đầu xe (tính ngược chiều kim đồng hồ từ trục $+X$; lúc xuất phát dọc nhánh trái theo chiều $+Y$, $theta_0 = pi / 2$), $v$ là vận tốc dài và $omega$ là vận tốc góc của thân xe:

$ dot(x) = v cos theta, quad dot(y) = v sin theta, quad dot(theta) = omega. $

Với $v_L$, $v_R$ là vận tốc tiếp tuyến của bánh trái và bánh phải, $W = 72","0 "mm"$ (`7,2 cm`, khai báo `WHEEL_TRACK_CM`) là khoảng cách tâm hai vệt bánh, ta có phép biến đổi thuận và nghịch:

$ v = (v_R + v_L) / 2, quad omega = (v_R - v_L) / W, $
$ v_L = v - (omega W) / 2, quad v_R = v + (omega W) / 2. $

Động cơ dẫn động là loại N20 định mức 6 V, tốc độ không tải 500 rpm ứng với hộp số giảm tốc tỉ số 1:30. Encoder từ gắn trên đuôi trục động cơ phát 7 xung/vòng mỗi kênh; khi qua bộ giải mã vuông pha ×4 bằng phần cứng trên Timer STM32, tổng số xung trên một vòng quay bánh xe là $N = 7 times 4 times 30 = 840$ xung/vòng.

Trên bản thiết kế danh định ban đầu, bán kính bánh xe được giả định theo thông số lốp 32 mm là $r = 16","0 "mm"$. Tuy nhiên, qua *thử nghiệm đo thước thực địa ngày 08/11/2026* (đẩy tay 3 lần trên quãng đường 100 cm dán vạch chuẩn, thu được trung bình 7 803 xung, tương ứng mật độ thực nghiệm `7 803 / 100 = 78,03 xung/cm` hay 9,29 vòng bánh xe), nhóm xác định bánh xe thật khi lắp lốp cao su có bán kính hiệu dụng *`r = 1,71 cm`* (`WHEEL_RADIUS_CM = 1,71f`, đường kính 34,2 mm) \[9\]. Độ dịch chuyển lý thuyết ứng với mỗi xung đếm theo bán kính hiệu chuẩn là:

$ delta = (2 pi r) / N = (2 pi times 17","1) / 840 approx 0","1279 "mm/xung" quad (approx 78","18 "xung/cm"), $

chỉ sai khác `0,19%` so với mật độ đo thực nghiệm `78,03 xung/cm` do làm tròn bán kính hiệu chuẩn tới `0,01 cm`. Trong mỗi chu kỳ ngắt 1 kHz ($Delta t = 1$ ms), hàm `odom_update_wheels()` (`firmware/control/odometry.c:51-79`) đọc số xung $n_L$, $n_R$ để tích phân vị trí theo phép tính điểm giữa (*midpoint integration*):

$ Delta s &= delta (n_L + n_R) / 2, \
  x &arrow.l x + Delta s cos(theta + (Delta theta) / 2), quad y arrow.l y + Delta s sin(theta + (Delta theta) / 2). $

Để triệt tiêu sai số trôi góc khi bánh xe trượt trên sàn gạch, thành phần gia tăng góc hướng $Delta theta$ không lấy thuần túy từ hiệu hai bánh mà kết hợp với vận tốc góc đo từ con quay hồi chuyển theo ngưỡng phát hiện trượt `SLIP_RATE_RADS = 1,5 rad/s`: nếu $|omega_"enc" - omega_"gyro"| <= 1","5$ rad/s thì trộn `85% gyro + 15% encoder`, ngược lại tin cậy `100% gyro`. Thực tế ở chu kỳ 1 kHz, chỉ riêng 1 xung chênh lệch giữa hai bánh đã tạo ra bước nhảy $omega_"enc" approx 1","78 "rad/s" > 1","5 "rad/s"$, nên nhánh tin cậy con quay hồi chuyển đóng vai trò quyết định bất cứ khi nào IMU hoạt động ổn định \[9\].

== Nguyên lý các cảm biến

=== Cảm biến khoảng cách laser VL53L0X

`VL53L0X` phát xung laser hồng ngoại 940 nm từ nguồn `VCSEL` và đo thời gian bay $Delta t$ của các photon phản xạ quay về mảng điốt đơn photon `SPAD`, suy ra khoảng cách $d = c Delta t \/ 2$ \[3\]. Nhờ đo trực tiếp thời gian bay thay vì cường độ sáng, kết quả ít chịu ảnh hưởng bởi màu sắc hoặc độ bóng của xốp trắng và nền gạch. Với ngân sách thời gian đo `TOF_TIMING_BUDGET_US = 20 000 µs` (20 ms) ở chế độ đo liên tục, mỗi cảm biến đạt tốc độ tối đa khoảng 50 Hz với trường nhìn hình nón góc mở toàn phần `25°` (`TOF_HALF_FOV_RAD = 0,218 rad`). Để loại bỏ nhiễu biên chùm tia hoặc phản xạ yếu, driver `vl53l0x.c` chỉ chấp nhận mẫu đo hợp lệ khi trạng thái phần cứng `range_status == 11`, cường độ tín hiệu phản hồi `>= 13` (tương đương ≈0,1 Mcps) và khoảng cách nằm trong `1 <= d < 2000 mm` \[9\].

=== Cảm biến quang phản xạ dò vạch Everlight ITR1502SR40A/TR8

`ITR1502SR40A/TR8` tích hợp một LED phát hồng ngoại 940 nm và một phototransistor NPN silicon trong vỏ dán bề mặt siêu nhỏ 4,0 × 3,0 × 2,0 mm, có khoảng cách làm việc tối ưu 4,0 mm (dải hiệu quả 1,0–6,0 mm) \[7\]. Trên bo mạch carrier V3, cực thu phototransistor nối `+3,3 V` và cực phát nối GND qua điện trở tải 22 kΩ (mạch lặp cực phát), đưa thẳng về `PB0` (`ADC1_IN8`) và `PB1` (`ADC1_IN9`); phía LED phát được đóng cắt chung bởi N-MOSFET `AO3400A (Q2)` qua chân `PA8`. Nhờ vậy, sàn gạch trắng phản xạ mạnh cho điện áp cao, còn băng dính đen hấp thụ hồng ngoại cho điện áp thấp (`LINE_TAPE_IS_LOW = 1`).

*Trạng thái phần cứng thực tế:* toàn bộ phần mạch in, driver `itr1502.c` và bộ giám sát ngưỡng phần cứng `ADC1 JAWDEN` đã được thiết kế và kiểm tra mã nguồn đầy đủ; tuy nhiên trên xe V3 lắp ráp thực tế, hai linh kiện `SENS1/SENS2` chưa được hàn lên mặt đáy nên cờ cấu hình hiện đặt *`LINE_GUARD_ENABLE = 0`* (`robot_config.h:84`), và robot dựa vào hàng rào tọa độ ảo phần mềm (`TAUGHT_FENCE_RUN_CM = 18,0 cm`) để giữ xe trong làn.

=== Cảm biến quán tính MPU-6050

`MPU-6050` giao tiếp qua bus `I2C1` ở địa chỉ `0x68` (`AD0 = GND`), được cấu hình dải đo con quay `±500 °/s` (`65,5 LSB/(°/s)`), gia tốc kế `±4 g` (`8192 LSB/g`), bộ lọc thông thấp số `DLPF = 42 Hz` và tần số xuất mẫu 500 Hz (`SMPLRT_DIV = 1`) kèm tín hiệu ngắt báo sẵn sàng dữ liệu trên chân `INT` (`PC13`) \[4\]. Góc hướng được tích phân từ vận tốc góc trục $Z$ đã trừ độ lệch không $b$ và nhân hệ số hiệu chuẩn tỉ lệ $K_"gyro"$:

$ theta(t) = theta_0 + integral_0^t K_"gyro" (omega_z (tau) - b) dif tau. $

Độ lệch $b$ được tự động học lúc đứng yên theo các cửa sổ 250 mẫu (0,5 s): chỉ các cửa sổ có biên độ dao động không vượt quá 131 LSB (`2 °/s`) mới được nhận, và hệ thống báo sẵn sàng sau 4 cửa sổ liên tiếp hợp lệ (`mpu6050.c`). Trong quá trình lái (`MANUAL`) hoặc chạy tự hành (`RUN`), thuật toán *ZUPT* (*Zero-Velocity Update*, `sensor_hub.c`) tiếp tục hiệu chỉnh $b$ mỗi khi cả hai encoder đứng yên liên tục quá 300 ms và tốc độ quay đo được dưới `0,035 rad/s` (`~2 °/s`). Ngoài ra, thực nghiệm xoay tay 5 vòng hai chiều ngày 08/11/2026 phát hiện chip trên bo đọc thiếu đều ≈3,6% ở cả hai chiều, từ đó hiệu chuẩn hằng số *`IMU_GYRO_SCALE = 1,035f`* giúp sai số tích lũy giảm xuống còn 0,3–0,6% sau `1800°` \[9\]. Gia tốc kế ba trục chỉ dùng để phát hiện xe bị nhấc hoặc lật nghiêng vượt ngưỡng `0,57 g` (`~35°`) duy trì 150 ms (`PICKUP_TILT_G`).

== Vi điều khiển STM32F411CEU6, Cây xung nhịp và Hệ thống bộ nhớ

=== Cây xung nhịp, Điện áp lõi và Trạng thái chờ Flash

STM32F411CEU6 sử dụng lõi ARM Cortex-M4F có đơn vị tính toán dấu phẩy động đơn chính xác (`FPv4-SP-D16`), tốc độ tối đa 100 MHz, 512 KB Flash và 128 KB SRAM \[1\]. Toàn bộ cây xung nhịp được thiết lập trong hàm `clock_init()` (`firmware/bsp/bsp_system.c:10-46`), minh họa ở Hình 2.2 và tổng hợp ở Bảng 2.2.

#figure(
  fig_clock_tree(),
  caption: [Cây xung nhịp STM32F411CEU6 thực tế trong `clock_init()`: nguồn chính HSE 25 MHz, dự phòng HSI 16 MHz, nhân tần PLL 100 MHz và phân chia các miền bus],
)

Điểm mấu chốt khi bảo vệ thiết kế hệ thống nhúng trên STM32F4 là mối quan hệ giữa điện áp lõi, số chu kỳ chờ bộ nhớ Flash (*Wait States*) và bộ nhân đôi xung nhịp Timer trên bus APB1:

+ _Điều áp lõi và độ trễ Flash:_ Để chạy ở tần số 100 MHz với nguồn $V_"DD" = 3","3 "V"$, firmware bắt buộc cấu hình bộ ổn áp nội ở mức hiệu năng cao `PWR_REGULATOR_VOLTAGE_SCALE1` trước khi bật PLL, và nạp *`FLASH_LATENCY_3`* (3 wait states) theo đặc tả bảng thời gian truy cập Flash của STMicroelectronics (`100 MHz > 90 MHz`, yêu cầu 3 WS \[12\]). Song song đó, `HAL_Init()` kích hoạt trọn bộ *ART Accelerator* (`PREFETCH_ENABLE = 1`, `INSTRUCTION_CACHE_ENABLE = 1`, `DATA_CACHE_ENABLE = 1`), giúp CPU 100 MHz nạp lệnh 32-bit hầu như không bị nghẽn chờ.
+ _Nguồn HSE 25 MHz và nhánh dự phòng HSI 16 MHz:_ Nhánh chính dùng thạch anh ngoài `HSE = 25 MHz` với `PLLM = 25`, `PLLN = 400`, `PLLP = /4` (`VCO_in = 1 MHz`, `VCO_out = 400 MHz`, `SYSCLK = 100 MHz`, `PLLQ = 8` cho nhánh `PLL48CLK` (tần số thực 50,0 MHz, không dùng vì không bật USB OTG)). Nếu thạch anh ngoài hỏng hoặc không khởi động được sau 100 ms, `clock_init()` tự động chuyển sang bộ dao động RC nội `HSI = 16 MHz` với `PLLM = 16`, vẫn giữ nguyên `SYSCLK = 100 MHz` và đánh dấu cờ `s_hse_ok = false` để gửi bản tin `# WARNING` trong `app_init()` (lưu ý bản tin phát trước khi trạm mặt đất ghép nối có thể bị `HM-10` bỏ qua, nhưng trạng thái luôn truy vấn được trực tiếp qua trường `hse=%d` của lệnh `?`; đồng thời HSI có dung sai tần số lớn hơn thạch anh, trôi `-4%` đến `+4%` trong dải `-10..85 °C` theo Table 39 \[12\], dễ làm lệch baud rate `USART1` khi nhiệt độ thay đổi).
+ _Quy tắc nhân đôi xung nhịp Timer APB1:_ Bus ngoại vi chậm `PCLK1` chia đôi từ `HCLK` (`100 / 2 = 50 MHz`, đúng giới hạn tối đa 50 MHz của APB1 \[1\]). Theo kiến trúc cây xung nhịp STM32F4, bất kỳ khi nào hệ số chia APB khác 1, xung nhịp cấp cho các khối Timer trên bus đó tự động nhân đôi (`2 × PCLK1`). Nhờ đó, toàn bộ `TIM2`, `TIM3`, `TIM4`, `TIM5` trên APB1 nhận trực tiếp xung *100 MHz*, ngang bằng với `APB2 Timer Clock = 100 MHz` của `TIM10`!

Dưới đây là mã nguồn gốc trích từ `firmware/bsp/bsp_system.c:10-46` hiện thực toàn bộ quá trình cấu hình xung nhịp nêu trên:

```c
/* firmware/bsp/bsp_system.c:10-46 */
static void clock_init(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM = 25;
    osc.PLL.PLLN = 400;
    osc.PLL.PLLP = RCC_PLLP_DIV4;
    osc.PLL.PLLQ = 8;
    s_hse_ok = (HAL_RCC_OscConfig(&osc) == HAL_OK);
    if (!s_hse_ok) {
        osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        osc.HSEState = RCC_HSE_OFF;
        osc.HSIState = RCC_HSI_ON;
        osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        osc.PLL.PLLSource = RCC_PLLSOURCE_HSI;
        osc.PLL.PLLM = 16;
        osc.PLL.PLLN = 400;
        osc.PLL.PLLP = RCC_PLLP_DIV4;
        osc.PLL.PLLQ = 8;
        (void)HAL_RCC_OscConfig(&osc);
    }

    clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK
                  | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;   /* 50 MHz, timers 100 MHz */
    clk.APB2CLKDivider = RCC_HCLK_DIV1;   /* 100 MHz */
    (void)HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_3);
}
```

#figure(
  data-table(
    columns: (1.5fr, 1.3fr, 1.3fr, 3.0fr),
    align: (left, center, center, left),
    [Miền xung nhịp], [Nguồn / Hệ số], [Tần số], [Thành phần và ngoại vi sử dụng],
    [`SYSCLK` / `HCLK`], [PLL (`/4`), AHB `/1`], [100 MHz], [Lõi Cortex-M4F, FPU, SysTick (1 kHz), `DWT->CYCCNT` (10 ns), ART Flash (3 WS)],
    [`PCLK1`], [AHB `/2`], [50 MHz], [Bus ngoại vi `I2C1` (chế độ nhanh 400 kHz)],
    [`APB1 Timer Clk`], [`2 × PCLK1`], [100 MHz], [`TIM2` (PWM 20 kHz), `TIM3/TIM4` (encoder ×4), `TIM5` (1 µs)],
    [`PCLK2` / `APB2 Timer`], [AHB `/1`], [100 MHz], [`TIM10` (ngắt điều khiển 1 kHz), `USART1` (9600 bps)],
    [`ADCCLK`], [`PCLK2 / 4`], [25 MHz], [`ADC1` (`IN4` đo pin + `IN8/IN9` quét chèn + AWD)],
    [`LSI`], [RC nội độc lập], [32 kHz], [`IWDG` (watchdog độc lập ≈200 ms / ≈32,768 s)],
  ),
  caption: [Bảng tổng hợp các miền xung nhịp và ngoại vi gắn kết trên STM32F411CEU6],
)

=== Tổ chức bộ nhớ Flash, SRAM và Lưu trữ không bay hơi

Firmware được biên dịch theo chuẩn lai *`C11` (`CMAKE_C_EXTENSIONS ON`) và `C++17`* (`-fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-threadsafe-statics`) trên trình biên dịch `arm-none-eabi-gcc 14.3.1` với `--specs=nano.specs --specs=nosys.specs -Wl,--gc-sections` và tối ưu `-O2 -g` \[9\]. Bộ liên kết thiết lập `_Min_Heap_Size = 0x0`, kết hợp hàm `_sbrk()` trả lỗi `ENOMEM` (`syscalls.c:18-23`) và tập lệnh kiểm tra hậu biên dịch `check_no_heap.cmake` bảo đảm *tuyệt đối không có bất kỳ lời gọi cấp phát động (`malloc`/`free`/`new`) nào* tồn tại trong tệp thực thi ELF. Ngăn xếp chính được cấp tối thiểu `_Min_Stack_Size = 0x1000` (4 096 B thẳng tới đỉnh `_estack = 0x20020000`).

Mặc dù chip STM32F411CEU6 có 512 KB Flash vật lý (`0x08000000..0x0807FFFF`), tệp kịch bản liên kết `STM32F411CEUx_FLASH.ld` chủ động giới hạn vùng mã lệnh *`ROM = 256 KB`* (`0x08000000..0x0803FFFF`, Sector 0..5). Hai sector 128 KB cuối cùng được tách riêng làm bộ nhớ bền vững cho ứng dụng (`bsp_system.c:181-182`): *Sector 6 (`0x08040000`)* lưu 29 tham số tinh chỉnh (`BSP_STORE_PARAMS`, magic `0x50415231` kèm tổng kiểm FNV-1a) và *Sector 7 (`0x08060000`)* lưu quỹ đạo dạy mẫu Lượt 1 kèm bảng tham chiếu ToF (`BSP_STORE_PATH`, magic `0x54415549`).

*Cảnh báo thời gian thực khi xóa/ghi Flash nội:* Flash của STM32F411 là bộ nhớ đơn ngân hàng (single-bank), không hỗ trợ đọc trong khi ghi (*no Read-While-Write*) \[1\]. Do đó, khi hàm `bsp_store_write()` xóa Sector 6 hoặc Sector 7 dung lượng 128 KB, CPU bị giữ chờ đọc lệnh và *toàn bộ ngắt (kể cả `SysTick` và `TIM10`) bị treo từ 1 đến 2 giây* (giá trị điển hình 1 s, tối đa 2 s ở chế độ x32 theo DS10314 Table 45 \[12\]; `bsp.h:21-22`). Vì vậy, lệnh `$SAVE` chỉ được phép thực thi khi xe đứng yên trong `ST_ARMED` (`app_fsm.c:1397-1406`); lệnh `$REC,STOP` và `$REC,CLEAR` chỉ hợp lệ ngoài pha chạy/chuẩn bị (`!running`, tức không phải `ST_RUN` hay `ST_START_DELAY`), đồng thời `leave_manual()` tự động lưu Sector 7 mỗi khi thoát `ST_MANUAL` (`app_fsm.c:1152, 1608, 1694`). Trước khi xóa Sector, firmware gọi hàm `iwdg_stretch()` để kéo dài ngưỡng Watchdog từ danh định ≈200 ms lên ≈32,768 s: ngay cả trong trường hợp xấu nhất khi dao động nội `LSI` chạy ở cực đại `47 kHz` (dải `17–47 kHz`, sai số `±46,9%` quanh `32 kHz` theo DS10314 Table 40 \[12\]), thời hạn watchdog vẫn đạt `~22,3 s` -- vượt trên 10 lần thời gian xóa tối đa 2 s, bảo đảm không bị reset cưỡng bức giữa lúc xóa Flash (chi tiết ở Mục 4.2.1).

Kết quả phân tích bản dựng Release sạch trên `commit 23c1d57` bằng `arm-none-eabi-size` và `mircomouse.map` được tổng hợp tại Bảng 2.3. Tổng dung lượng nhị phân `mircomouse.bin` là *69 492 B* (`26,51%` vùng `ROM 256 KB` hay `13,25%` của 512 KB vật lý), còn RAM tĩnh `.data + .bss` chiếm *54 508 B* (`41,59%` của 128 KB; tổng `RAM` báo cáo bởi trình liên kết gồm cả `._user_heap_stack` 4 100 B là `58 608 B = 44,71%`), bảo đảm còn tới *76 564 B* (≈74,8 KB) vùng nhớ trống phía trên dữ liệu tĩnh cho ngăn xếp MSP.

#figure(
  data-table(
    columns: (1.5fr, 2.15fr, 1.05fr, 2.5fr),
    align: (left, left, right, left),
    [Vùng nhớ / Biến], [Địa chỉ / Phân đoạn], [Kích thước], [Vai trò và cấu trúc bên trong],
    [Vùng mã chương trình], [`0x08000000..0x0803FFFF`], [69 492 B], [`.isr_vector` 408 B + `.text` 58 432 B + `.rodata` 10 476 B + `.ARM`/init 16 B + `.data LMA` 160 B (26,51% của 256 KB)],
    [Flash Sector 6], [`0x08040000` (128 KB)], [128 KB], [`BSP_STORE_PARAMS`: 29 tham số cấu hình + magic + FNV-1a],
    [Flash Sector 7], [`0x08060000` (128 KB)], [128 KB], [`BSP_STORE_PATH`: `path_rec_image_t` (tối đa 512 điểm + ToF)],
    [SRAM tĩnh tổng], [`0x20000000..`], [54 508 B], [`.data` 160 B + `.bss` 54 348 B (41,59% của 128 KB SRAM)],
    [`g_grid` (`nav_bridge.cpp`)], [Trong `.bss`], [36 004 B], [`occ_[875]` + `union Scratch` (`Search` 35 128 B dùng chung với `Extract` 340 B)],
    [`path_rec.c` buffers], [Trong `.bss`], [12 816 / 12 836 B], [6 mảng chính 12 816 B (`s_tmp`/`s_img` 2×4096 + `s_raw_tof`/`s_pts` 2×2048 + `s_vmax` 512 + `s_view` 16); + 12 B biến vô hướng = 12 828 B, chiếm 12 836 B trên `.map` tính cả 8 B `*fill*`],
    [`s_replan` (`app_fsm.c`)], [Trong `.bss`], [2 644 B], [Đường dẫn thay thế sau làm trơn của Dynamic `A*` / né nhánh],
    [`s_tx` / `s_rx` (`bsp_usart`)], [Trong `.bss`], [1 280 B], [Hai vòng đệm SPSC UART1 (`1024 B` TX + `256 B` RX)],
    [`s_buf[2]` (`params.c`)], [Trong `.bss`], [232 B], [Hai bản sao 29 tham số (`2 × 116 B`) cho đệm kép không khóa],
    [Ngăn xếp MSP & vùng dư], [`..0x20020000`], [76 564 B], [Gồm 4 100 B phần đặt trước `._user_heap_stack` (`_Min_Stack_Size = 4 096 B`, `_Min_Heap_Size = 0`) và 72 464 B RAM dư],
  ),
  caption: [Bản đồ phân vùng Flash, SRAM và các vùng đệm tĩnh lớn nhất của firmware (`mircomouse.elf`)],
)

= Thiết kế phần cứng và sơ đồ kết nối ngoại vi

== Sơ đồ khối tổng thể và danh mục linh kiện

Phần cứng của robot được tổ chức xung quanh một bo mạch carrier 2 lớp kích thước 90,0 × 81,5 mm (chế tạo FR4 dày 1,6 mm, hai mặt đồng 35 µm, hoàn thiện mặt trên có khuyết hốc hai bên cho bánh xe và vát góc `45°` ở mũi), nằm gọn bên trong giới hạn 15 × 10 cm của luật thi \[8\]. Kit vi điều khiển Black Pill và các module chức năng (`DRV8833`, `4 × VL53L0X`, `MPU-6050`, `HM-10`) cắm qua các hàng rào chân 2,54 mm, giúp tháo lắp thay thế nhanh khi có hỏng hóc trước giờ thi. Hình 3.1 mô tả sơ đồ khối tổng thể cùng các giao diện vật lý và ghi chú hiệu chỉnh phần cứng V3.

#figure(
  fig_hw_block_diagram(),
  caption: [Sơ đồ khối phần cứng robot Micromouse V3 (gồm các hiệu chỉnh thực tế: chéo kênh động cơ/encoder, SW4 chập GND và thiếu ITR1502)],
)

Bảng 3.1 liệt kê các linh kiện chính trên bo mạch V3 theo đúng hồ sơ KiCad 10 (`01..05_*.kicad_sch`, `Mircomouse.kicad_pcb`, `Assembly_Guide.html`). Bo mạch gồm tổng cộng 54 linh kiện trên 61 net (chỉ hai mắt quang `SENS1/SENS2` đặt mặt đáy `B.Cu`, toàn bộ linh kiện còn lại đặt mặt trên `F.Cu`); thiết kế không sử dụng còi báo (*no buzzer*).

#figure(
  data-table(
    columns: (1.2fr, 2.8fr, 0.55fr, 2.95fr),
    align: (left, left, center, left),
    [Ký hiệu], [Linh kiện], [SL], [Ghi chú thiết kế & trạng thái thực tế],
    [U1], [Kit STM32F411CEU6 (Black Pill V3.1)], [1], [Đế cắm 2 × 20, tích hợp LDO 3,3 V, thạch anh 25 MHz và USB-C],
    [J2], [Module cầu H kép DRV8833], [1], [VM 2,7--10,8 V; kênh A/B bị nối chéo L/R trên PCB, sửa bằng phần mềm],
    [J7, J8], [Động cơ N20 6 V 500 rpm + encoder từ], [2], [Hộp số 1:30, cáp 6 dây (M+, M-, 3V3, A, B, GND); 840 xung/vòng],
    [J3 -- J6], [Module laser ToF VL53L0X], [4], [Đổi địa chỉ I2C thành `0x30..0x33`; PCB bố trí `±45°`, hiệu chỉnh `±40°`],
    [SENS1, SENS2], [Mắt quang SMD ITR1502SR40A/TR8], [2], [Bố trí chân dán mặt đáy `B.Cu` (`PB0`, `PB1`), *chưa hàn lắp trên xe V3*],
    [U2], [Module IMU MPU-6050], [1], [Địa chỉ I2C `0x68` (`AD0=GND`), ngắt `INT` nối `PC13` (`EXTI13`)],
    [J10], [Module BLE HM-10], [1], [`USART1` (`PA9/PA10`), chạy ở *9600 bps* để tối ưu độ ổn định],
    [J12], [Module Buck DC-DC 5 V / 3 A], [1], [Kiểu Mini360/MP1584 (17,5 × 12 mm \[14\]), cấp `+5V0` cho Black Pill],
    [Q1, Q2], [P-MOSFET `AO3401A`, N-MOSFET `AO3400A`], [2], [`Q1`: chống ngược cực pin; `Q2`: đóng cắt LED phát IR (`PA8`) \[13\]],
    [SW1], [Công tắc nguồn SS12D00], [1], [Đóng/cắt nguồn chính từ giắc pin LiPo `J11`],
    [SW3, SW4], [Nút nhấn dán (`PB5`, `PA15`)], [2], [`SW3` hoạt động tốt; *`SW4/PA15` bị chập GND trên mạch thật*, đã khóa trong SW],
    [C3, C5], [Tụ tantalum `100 µF / 16 V`], [2], [Lọc nguồn khối trên `+BATT` tại ngõ vào và sát chân `VM` của `DRV8833`],
    [LED1, LED2], [LED nguồn xanh (`R7=470 Ω`), LED trạng thái trắng (`R17=220 Ω`)], [2], [`LED2` nối `PB10` tích cực mức thấp (đính chính từ thông số `390 Ω` cũ)],
  ),
  caption: [Danh mục linh kiện chính trên bo mạch carrier V3 (54 linh kiện tổng thể trên PCB)],
)

== Thiết kế chi tiết các khối mạch

=== Khối nguồn và cơ chế bảo vệ pin LiPo 2S ba tầng

Nguồn cung cấp là pin LiPo 2S (7,4 V danh định, dải 6,0–8,4 V, 450 mAh 20C tại giắc `J11`). Dòng điện đi qua công tắc `SW1` và mạch chống cắm ngược cực dùng P-MOSFET `AO3401A` (`Q1`, $R_"DS(on)" approx 40 "m"Omega$ \[13\]) tạo thành đường nguồn `+BATT`. So với điốt Schottky (sụt áp ≈0,45 V), sụt áp trên `Q1` gần như bằng 0 V (`VBAT_DIODE_DROP_V = 0,0f`), giữ nguyên hiệu suất cho động cơ và cầu phân áp đo pin. Từ `+BATT` tách thành hai nhánh độc lập: nhánh động lực cấp thẳng vào `VM` của `DRV8833` (giới hạn 10,8 V) nhằm cô lập dòng xung khởi động khỏi nguồn số, và nhánh điều khiển qua module Buck 5 V / 3 A (nền tảng `MP1584EN` \[14\]) cấp `+5V0` cho kit Black Pill, để bộ ổn áp LDO trên kit hạ xuống `+3V3` sạch sẽ cho vi điều khiển và các cảm biến.

Theo bảng thông số kỹ thuật động cơ N20 6 V / 500 rpm / 1:30, mỗi động cơ tiêu thụ dòng không tải 30 mA, định mức 150 mA (ở 400 rpm) và *dòng kẹt trục (stall) 300 mA* (nội trở cuộn dây $R = 20 Omega$). Do đó tổng dòng hai động cơ đạt 0,30 A ở chế độ làm việc định mức và 0,60 A khi kẹt đồng thời cả hai bánh, giúp bộ buck 3 A và cặp tụ khối `2 × 100 µF` hoàn toàn dư tải. Bảng 3.2 tổng hợp phân bổ dòng tải các khối.

#figure(
  data-table(
    columns: (2.7fr, 1.3fr, 1.4fr),
    align: (left, center, center),
    [Khối tải], [Dòng điển hình], [Dòng đỉnh / kẹt trục],
    [Hai động cơ N20 qua `DRV8833`], [0,30 A], [0,60 A (hai bánh kẹt đồng thời)],
    [Bốn cảm biến `VL53L0X`], [80 mA], [160 mA],
    [Kit STM32F411 + `MPU-6050` + `HM-10`], [75 mA], [120 mA],
    [Hai encoder từ + LED báo], [25 mA], [30 mA],
    [Tổng dòng rút từ đường `+BATT`], [≈0,48 A], [≈0,91 A],
  ),
  caption: [Ngân sách dòng tải ước tính của các khối trên đường `+BATT`],
)

Điện áp pin được đo liên tục qua cầu phân áp $R_1 = 100 "k"Omega$, $R_2 = 33 "k"Omega$ nối tới chân `PA4` (`ADC1_IN4`):

$ V_"PA4" = V_"pin" R_2 / (R_1 + R_2) = V_"pin" / "4,03". $

Ở trạng thái đầy (8,4 V), $V_"PA4" = 2","08 "V" < 3","3 "V"$, dòng tĩnh qua cầu phân áp chỉ 63 µA. Ngoài chức năng chuẩn hóa độ rộng xung PWM theo điện áp pin thực (`target_duty = volts / vbat`), firmware (bổ sung ngày 10/11/2026 trong `app_fsm.c`) triển khai *cơ chế bảo vệ pin 2S ba tầng không cần mạch BMS ngoài* (chỉ kích hoạt khi `vbat > 5,0 V` để không chặn khi thử nghiệm qua cổng USB):

+ _Tầng 1 — Kiểm tra trước khi xuất phát (`begin_run()`):_ từ chối mọi lệnh chạy (`SW3`, `$RUN`, Hub) nếu điện áp nghỉ của pin dưới `VBAT_PREFLIGHT_MIN_V = 6,6 V` (3,3 V/cell), giữ đèn báo lỗi.
+ _Tầng 2 — Cắt bảo vệ trong khi chạy (`battery_cut()` ở 100 Hz):_ dừng khẩn cấp về `ST_RECOVERY`, tắt ngay nguồn LED IR (`PA8`) và kéo thấp chân `nSLEEP` *tức thì (0 s phanh giữ)* qua `drv8833_enable(false)` nếu pin tụt xuống dưới `VBAT_BROWNOUT_CRITICAL_V = 5,6 V` (lưu ý `sensor_hub_vbat()` dùng bộ lọc EMA có hằng số thời gian ≈0,4 s để chống nhiễu xung), hoặc tụt dưới `VBAT_RUN_CUTOFF_V = 6,1 V` duy trì liên tục `>= 300 ms` (`VBAT_SAG_DEBOUNCE_MS`, cho phép bỏ qua sụt áp tức thời 100–200 ms khi vào cua gắt).
+ _Tầng 3 — Tiết giảm tải ở trạng thái phục hồi (`ST_RECOVERY`):_ đối với các nguyên nhân dừng khác đi qua `enter_recovery()` (bấm `SW3`, kẹt biên/ToF hoặc nhấc xe), firmware giữ phanh điện trong 1 s để xe dừng hẳn rồi mới tắt nguồn LED hồng ngoại (`PA8`) và đưa `DRV8833` vào trạng thái ngủ.

=== Khối động lực và cụm cơ khí N20

Mạch cầu H kép `DRV8833` \[2\] có nội trở hai nhánh tổng cộng khoảng 0,36 Ω, dòng liên tục 1,5 A/kênh (đỉnh 2 A). Bốn ngõ vào `IN1..IN4` nối tới bốn kênh của timer 32-bit `TIM2` (`PA0..PA3`), chạy ở tần số siêu âm 20 kHz (`PSC = 0`, `ARR = 4999`, tương ứng 5000 mức độ phân giải `0,02%` hay `10 ns/bước`), vượt xa ngưỡng nghe và bảo đảm hai động cơ đồng bộ tuyệt đối về pha. Chân `nSLEEP` nối `PA5` qua điện trở 2,2 kΩ hạn dòng ngược, được giữ mức thấp trong suốt quá trình khởi động hệ thống. Cụm gá động cơ N20 in 3D được bắt sát mặt trên bo mạch qua giắc encoder 6 chân (Hình 3.2).

*Xử lý lỗi đảo chéo kênh trên PCB V3:* Khi kiểm tra phần cứng thực tế, hai kênh `MOT_IN1/2` (`PA0/1`) trên PCB thực chất dẫn tới bánh *phải* và `MOT_IN3/4` (`PA2/3`) dẫn tới bánh *trái*, đồng thời cực tính `AO1/AO2` ngược chiều với `BO1/BO2`; hai kênh encoder `TIM3` (`PA6/7`) và `TIM4` (`PB6/7`) cũng đảo chéo tương ứng. Firmware xử lý sạch sẽ ngay ở lớp giao diện dưới cùng (`drv8833_set()` với `MOTOR_LEFT_SIGN = -1, MOTOR_RIGHT_SIGN = +1` và `control_tick()` với `ENC_RIGHT_SIGN = -1, ENC_LEFT_SIGN = +1`), bảo đảm mọi thuật toán ở tầng trên làm việc hoàn toàn đúng theo quy ước trục tọa độ robot (`robot_config.h:20-29`).

#figure(
  image("images/3_n20_assembly.png", width: 66%),
  caption: [Mô hình lắp ráp cụm động cơ N20, gá đỡ 3D và giắc cắm encoder 6 chân trên bo mạch],
)

=== Mảng bốn cảm biến ToF và cơ chế đổi địa chỉ I2C

Bốn module `VL53L0X` cắm đứng dọc theo vành mũi bo mạch tạo thành cung quét đa hướng phía trước và hai sườn xe (Hình 3.3). Cần lưu ý một sai khác cơ khí nhỏ: chân hàn `J3..J6` trên mạch in KiCad bố trí đối xứng theo góc `±45°` và `±10°`, trong khi đo đạc sau lắp ráp thực tế trên xe cho thấy hai cảm biến chéo hướng ra góc *`±40°`*, với tọa độ bất đối xứng tương ứng tâm trục bánh xe được khai báo chính xác trong `robot_config.h:105-107`:

- `XSHUT_1` (`PB12`, địa chỉ `0x30`, chéo-trái): $(+4","95; +3","86)$ cm, góc `+40°` (`+0,6981 rad`).
- `XSHUT_2` (`PB13`, địa chỉ `0x31`, trước-trái): $(+5","56; +1","98)$ cm, góc `+10°` (`+0,1745 rad`).
- `XSHUT_3` (`PB14`, địa chỉ `0x32`, trước-phải): $(+5","78; -0","65)$ cm, góc `-10°` (`-0,1745 rad`).
- `XSHUT_4` (`PB15`, địa chỉ `0x33`, chéo-phải): $(+5","84; -3","00)$ cm, góc `-40°` (`-0,6981 rad`).

#figure(
  image("images/cau_hinh_cam_bien_robot.png", width: 88%),
  caption: [Hình học robot (90,0 × 81,5 mm PCB), hệ tọa độ trục bánh xe, vị trí và chùm tia 4 cảm biến ToF (`±40°/±10°`), MPU-6050 và vị trí chân dán ITR1502],
)

Do mọi `VL53L0X` khi cấp nguồn đều mặc định mang địa chỉ I2C `0x29`, firmware sử dụng bốn chân `XSHUT_1..4` được cấu hình kiểu *đầu ra đẩy-kéo (`GPIO_MODE_OUTPUT_PP`)* (`bsp_system.c:74`) để tạo sườn chuyển trạng thái dứt khoát cùng điện trở kéo lên `10 kΩ`: kéo thấp toàn bộ bốn chân `XSHUT`, rồi lần lượt nâng từng chân lên mức cao để gán địa chỉ riêng `0x30`, `0x31`, `0x32`, `0x33`. Nếu một module lỗi không phản hồi trong giới hạn `IO_TIMEOUT_MS = 200 ms`, chân `XSHUT` tương ứng được giữ ở mức thấp để cô lập hoàn toàn khỏi địa chỉ chung `0x29`, giúp các cảm biến còn lại vận hành bình thường trên bus `I2C1` `400 kHz` (kéo lên `4,7 kΩ`).

=== Khối cảm biến dò vạch và bộ giám sát tương tự ADC1

Mạch cảm biến dò vạch sử dụng hai chân dán mặt đáy cho `ITR1502SR40A` nối về `PB0` (`ADC1_IN8`) và `PB1` (`ADC1_IN9`) kết hợp điều khiển nguồn phát IR bằng `PA8`. Nhờ `ADC1` chạy ở chế độ quét liên tục kèm tự động chèn nhóm kênh (*Auto-Injected*), kênh đo pin `IN4` thuộc nhóm thường (`Regular`, `SMP = 480` chu kỳ cho trở kháng nguồn cao `100 kΩ // 33 kΩ`), còn hai kênh dò vạch `IN8/IN9` thuộc nhóm chèn (`Injected`, `SMP = 84` chu kỳ). Bộ giám sát ngưỡng phần cứng `JAWDEN` chỉ kiểm tra duy nhất nhóm chèn nên điện áp pin sụt giảm không bao giờ gây kích hoạt giả ngắt vạch.

Với xung nhịp `ADCCLK = PCLK2 / 4 = 100 / 4 = 25 MHz` (`bsp_adc.c:23`), thời gian hoàn tất một vòng quét đầy đủ ba kênh là:

$ T_"quét" = ((480 + 12) + 2 times (84 + 12)) / (25 "MHz") = 684 / (25 "MHz") = 27","36 "µs". $

Trên xe V3 hiện tại, vì hai linh kiện `SENS1/SENS2` chưa được lắp nên `LINE_GUARD_ENABLE = 0`; hàm `safety_guard_arm(false, ...)` giữ bit `AWDIE = 0` để tránh báo lỗi giả trong lúc chạy, đồng thời vẫn duy trì sẵn sàng toàn bộ chuỗi phần cứng nếu gắn bổ sung cảm biến cho vòng chung kết.

== Bảng phân bổ chân GPIO

Bảng 3.3 liệt kê toàn bộ 25 chân tín hiệu được gán chức năng trên STM32F411CEU6 phiên bản V3, tuân thủ nguyên tắc mỗi nhóm ngoại vi sử dụng trọn vẹn một khối phần cứng và bảo toàn hoàn toàn các chân nạp/gỡ lỗi.

#long-table-figure(caption: [Phân bổ 25 chân GPIO của STM32F411CEU6 trên bo mạch carrier V3])[
  #data-table(
    columns: (0.85fr, 1.4fr, 1.45fr, 3.3fr),
    align: (center, left, left, left),
    [Chân], [Tên tín hiệu], [Ngoại vi], [Nhiệm vụ và ghi chú phần cứng thực tế],
    [PA0], [`MOT_IN1`], [`TIM2_CH1`], [PWM 20 kHz chiều 1 (trên PCB nối động cơ *phải*, bù chéo trong SW)],
    [PA1], [`MOT_IN2`], [`TIM2_CH2`], [PWM 20 kHz chiều 2 (trên PCB nối động cơ *phải*, bù chéo trong SW)],
    [PA2], [`MOT_IN3`], [`TIM2_CH3`], [PWM 20 kHz chiều 1 (trên PCB nối động cơ *trái*, bù chéo trong SW)],
    [PA3], [`MOT_IN4`], [`TIM2_CH4`], [PWM 20 kHz chiều 2 (trên PCB nối động cơ *trái*, bù chéo trong SW)],
    [PA4], [`VBAT_SENSE`], [`ADC1_IN4`], [Đo điện áp pin 2S qua cầu phân áp 100 kΩ / 33 kΩ (hệ số 4,03)],
    [PA5], [`MOT_EEP`], [GPIO Out PP], [Điều khiển chân `nSLEEP` của `DRV8833` qua `R3 = 2,2 kΩ`],
    [PA6], [`ENC_L_A`], [`TIM3_CH1`], [Encoder kênh A (trên PCB nối bánh phải theo quy ước `control_tick`)],
    [PA7], [`ENC_L_B`], [`TIM3_CH2`], [Encoder kênh B (lọc số `IC1F=3`, giải mã ×4)],
    [PA8], [`LINE_LED_EN`], [GPIO Out PP], [Kích hoạt N-MOSFET `Q2` (`AO3400A`) bật/tắt LED phát IR `ITR1502`],
    [PA9], [`UART1_TX`], [`USART1_TX`], [Truyền telemetry và log qua `HM-10` ở *9600 bps* (ngắt `TXEIE`)],
    [PA10], [`UART1_RX`], [`USART1_RX`], [Nhận lệnh lái và hiệu chỉnh từ `HM-10` ở *9600 bps* (ngắt `RXNE/ORE`)],
    [PA15], [`BTN_START`], [GPIO In PU], [Nút `SW4`: *bị chập GND trên mạch thật*, vô hiệu hóa trong `bsp_btn_start_down()`],
    [PB0], [`LINE_SENS_L`], [`ADC1_IN8`], [Mắt dò vạch trái `ITR1502` (mạch lặp cực phát 22 kΩ, chưa hàn trên V3)],
    [PB1], [`LINE_SENS_R`], [`ADC1_IN9`], [Mắt dò vạch phải `ITR1502` (mạch lặp cực phát 22 kΩ, chưa hàn trên V3)],
    [PB5], [`BTN_MODE`], [GPIO In PU], [Nút `SW3` (3,14–3,27 V, nhấn thấp): đổi chế độ, chọn vạch và nhấn giữ 0,5 s để chạy],
    [PB6], [`ENC_R_A`], [`TIM4_CH1`], [Encoder kênh A (trên PCB nối bánh trái theo quy ước `control_tick`)],
    [PB7], [`ENC_R_B`], [`TIM4_CH2`], [Encoder kênh B (lọc số `IC2F=3`, giải mã ×4)],
    [PB8], [`I2C1_SCL`], [`I2C1_SCL`], [Xung nhịp bus `I2C1` 400 kHz (điện trở kéo lên 4,7 kΩ, `AF4 OD`)],
    [PB9], [`I2C1_SDA`], [`I2C1_SDA`], [Đường dữ liệu `I2C1` (kéo lên 4,7 kΩ, tích hợp `bus_unstick` 9 xung)],
    [PB10], [`LED_STATUS`], [GPIO Out PP], [LED báo trạng thái (`LED2`), tích cực mức thấp qua điện trở `R17 = 220 Ω`],
    [PB12], [`XSHUT_1`], [GPIO Out PP], [ToF chéo-trái (`+40°`), gán địa chỉ I2C `0x30`],
    [PB13], [`XSHUT_2`], [GPIO Out PP], [ToF trước-trái (`+10°`), gán địa chỉ I2C `0x31`],
    [PB14], [`XSHUT_3`], [GPIO Out PP], [ToF trước-phải (`-10°`), gán địa chỉ I2C `0x32`],
    [PB15], [`XSHUT_4`], [GPIO Out PP], [ToF chéo-phải (`-40°`), gán địa chỉ I2C `0x33`],
    [PC13], [`MPU_INT`], [`EXTI13`], [Ngắt sườn lên báo sẵn sàng dữ liệu `MPU-6050` (kéo xuống nội)],
  )
]

Các chân hệ thống được giữ nguyên trạng thái chuyên dụng để phục vụ nạp và gỡ lỗi tại chỗ: `PA11/PA12` cho cổng USB-C chế độ DFU, `PA13/PA14` cho giao diện SWD (ST-Link), và `PB2 (BOOT1)` được chủ động bỏ trống điện trở kéo lên `R4` để không cản trở chip vào trình nạp hệ thống khi giữ nút `BOOT0`. Các chân `PB3`, `PB4`, `PC14`, `PC15` không sử dụng và bỏ trống trên PCB V3.

== Bố trí linh kiện và cách ly tín hiệu trên bo mạch

Hình 3.4 trình bày mô hình 3D hoàn thiện của bo mạch carrier 2 lớp trên KiCad 10. Để bảo đảm độ tin cậy trong điều kiện dòng khởi động và rung chấn cơ khí cao, cách bố trí linh kiện tuân theo ba nguyên tắc thiết kế phần cứng:

#figure(
  grid(
    columns: (1fr, 1fr),
    column-gutter: 0.4cm,
    image("images/img_pcb_top.png", width: 100%), image("images/img_pcb_bottom.png", width: 100%),
  ),
  caption: [Mô hình 3D bo mạch carrier V3 trên KiCad 10: mặt trên (trái) và mặt dưới (phải)],
)

- _Phân chia vùng công suất và tín hiệu yếu (Domain Partitioning):_ nửa phía sau bo tập trung giắc pin `J11`, công tắc `SW1`, `Q1`, module `DRV8833` và hai giắc động cơ N20 (`J7`, `J8`), khép kín vòng dòng lớn tại đuôi xe; nửa phía trước dành riêng cho `STM32F411`, `MPU-6050`, bốn cảm biến ToF và mặt đáy gắn chân dán cảm biến dò vạch.
- _Cách ly chống xuyên nhiễu (Noise Mitigation):_ hai đường tín hiệu tương tự `PB0/PB1` đi thẳng theo lộ trình ngắn nhất ở mặt đáy và cách ly khỏi bốn đường PWM 20 kHz ở mặt trên; đường nguồn và đất cho hai mắt quang đi tách biệt để giảm nhiễu chuyển mạch cầu H.
- _Mặt phẳng tiếp địa liên tục và tụ khối cục bộ:_ cả hai lớp `F.Cu` và `B.Cu` được phủ đồng GND tối đa, khâu bằng mạng via dày đặc nhằm giảm trở kháng vòng hồi tiếp. Cặp tụ tantalum `100 µF / 16 V` (`C3`, `C5`) đặt ngay tại đầu vào pin và chân `VM` của `DRV8833` để dập xung sụt áp khi đảo chiều động cơ đột ngột.

= Kiến trúc phần mềm nhúng, Hệ thống thời gian thực và Thuật toán điều khiển

== Kiến trúc phân tầng và mô hình thực thi lai

Firmware không sử dụng hệ điều hành thời gian thực (bare-metal) và áp dụng kiến trúc năm tầng chặt chẽ: tầng trên chỉ gọi giao diện công khai của tầng dưới (`app` $->$ `navigation`/`control` $->$ `drivers` $->$ `bsp`, Bảng 4.1). Điểm đặc trưng của hệ thống là sử dụng mô hình *biên dịch lai `C11 (GNU)` và `C++17`*: toàn bộ ngoại vi, điều khiển vòng kín và máy trạng thái viết bằng C11 tối giản để kiểm soát tường minh thanh ghi; riêng bộ hoạch định `A*` (`a_star_grid.hpp/cpp`) được viết bằng `C++17` không ngoại lệ (`-fno-exceptions`), không RTTI (`-fno-rtti`), không hàm ảo và đóng gói qua cầu nối `extern "C"` trong `nav_bridge.cpp` nhằm tận dụng kiểm tra kiểu tĩnh `static_assert` và đóng gói dữ liệu không tốn chi phí thực thi \[9\].

#figure(
  data-table(
    columns: (1.15fr, 2.75fr, 3.2fr),
    align: (left, left, left),
    [Tầng], [Các module thực tế], [Chức năng và trách nhiệm kiến trúc],
    [`app`], [`main`, `app_fsm`, `control_task`, `sensor_hub`, `binlink`, `link`, `ui`, `robot_config.h`], [Máy trạng thái 7 trạng thái, nhịp ngắt 1 kHz / vòng tốc độ 200 Hz, điều phối cảm biến, giao thức BLE kép (`binlink` + ASCII `$`), giao diện `SW3/LED`, cấu hình tập trung],
    [`navigation`], [`golden_path`, `golden_path_data`, `tof_ray`, `a_star_grid.cpp`, `nav_bridge.cpp`, `path_rec`, `path_smooth`], [Quỹ đạo chuẩn 17 khối tĩnh + 4 nhánh tránh, mô hình nón tia ToF & hiệu chỉnh tường, tìm đường động `A*` Dial-bucket, ghi/làm mượt *Teach-and-Repeat*],
    [`control`], [`odometry`, `motor_pid`, `params`, `vel_profile`, `pure_pursuit`, `safety_guard`], [Ước lượng vị trí bù trượt, PID vòng kín có chống bão hòa, 29 tham số đệm kép, biên dạng tốc độ hình thang, bám quỹ đạo XTE và máy trạng thái an toàn 9 trạng thái],
    [`drivers`], [`drv8833`, `vl53l0x`, `mpu6050`, `itr1502`, `hm10`], [Trình điều khiển thiết bị ngoại vi, đổi địa chỉ ToF, hiệu chuẩn bias con quay, khởi tạo tên BLE],
    [`bsp`], [`bsp_system`, `bsp_pwm`, `bsp_encoder`, `bsp_adc`, `bsp_i2c`, `bsp_usart`, `syscalls`], [Cấu hình xung nhịp 100 MHz, Flash Sector 6/7, Watchdog, Timer, ngắt NVIC, khôi phục kẹt bus I2C, vô hiệu hóa heap],
  ),
  caption: [Cấu trúc năm tầng và phân công nhiệm vụ các module trong firmware],
)

== Hệ thống Timer, Ngắt NVIC và Phân hoạch Polling / Interrupt / Zero-DMA

=== Ma trận Timer phần cứng và bộ đếm thời gian

STM32F411CEU6 cung cấp `SysTick`, tám Timer đa dụng/nâng cao (`TIM1..TIM5`, `TIM9..TIM11`) và hai bộ giám sát (`IWDG`, `WWDG`) \[1\]. Bảng 4.2 tổng hợp đầy đủ cấu hình phần cứng thực tế của từng bộ định thời trong firmware (tất cả `TIM2..TIM5` trên APB1 và `TIM10` trên APB2 đều nhận xung 100 MHz).

#figure(
  data-table(
    columns: (1.05fr, 0.9fr, 1.45fr, 1.25fr, 2.55fr),
    align: (left, center, left, left, left),
    [Bộ định thời], [Bus / Xung], [Thông số thanh ghi], [Chu kỳ / Độ phân giải], [Vai trò và kỹ thuật sử dụng],
    [`SysTick`], [Lõi 100 MHz], [`LOAD = 99 999`], [1 kHz (1 ms)], [Cấp nhịp `HAL_GetTick()` phục vụ timeout HAL ở vòng lặp nền (ưu tiên 15, tách rời khỏi vòng điều khiển)],
    [`TIM2` (32-bit)], [APB1 100 MHz], [`PSC = 0`, `ARR = 4999`, `OCxPE`, `ARPE`], [20 kHz (50 µs), 0,02% (10 ns/bước)], [Bốn kênh PWM đồng pha cho `DRV8833`; `PULLDOWN` khi reset để thả trôi động cơ],
    [`TIM3`, `TIM4` (16-bit)], [APB1 100 MHz], [`PSC = 0`, `ARR = 0xFFFF`, `SMS = 3`, `IC1F/2F = 3`], [Giải mã ×4 (840 xung/vòng), lọc nhiễu số], [Đếm xung phần cứng 0% tải CPU; đọc delta 1 kHz bằng phép trừ bù hai 16-bit chống tràn],
    [`TIM5` (32-bit)], [APB1 100 MHz], [`PSC = 99`, `ARR = 0xFFFFFFFF`], [1 µs/tick, tràn sau 71,58 phút], [Cấp dấu thời gian `bsp_micros()` an toàn cho cả ISR lẫn vòng lặp chính để tính $Delta t$ thực],
    [`TIM10` (16-bit)], [APB2 100 MHz], [`PSC = 99`, `ARR = 999`, `DIER = UIE`], [1 kHz (1 ms), ưu tiên 1], [Nhịp điều khiển thời gian thực cứng (`control_tick`): odometry 1 kHz + PID 200 Hz],
    [`IWDG`], [LSI 32 kHz], [`PR = /64`, `RLR = 99` (thường); `/256, 4095` (Flash)], [≈200 ms (chạy); ≈32,768 s (Flash)], [Khôi phục hệ thống khi treo; hàm `iwdg_stretch()` đồng bộ `PVU|RVU` trước khi xóa Sector 6/7],
    [`DWT->CYCCNT`], [Lõi 100 MHz], [`DEMCR.TRCENA`, `CTRL.CYCCNTENA`], [10 ns/chu kỳ], [Đo trực tiếp thời gian thực thi `control_tick()` \[11\] so với ngân sách 350 µs],
    [`TIM1, 9, 11`, `WWDG`], [--], [Không kích hoạt], [--], [Để trống dự phòng; chỉ đọc cờ `WWDGRSTF` lúc khởi động kiểm tra nguyên nhân reset],
  ),
  caption: [Ma trận cấu hình và phân công toàn bộ Timer trên STM32F411CEU6],
)

Bốn chi tiết thiết kế trong Bảng 4.2 mang tính sống còn đối với độ ổn định của hệ thống nhúng trên xe thật:

+ _Tách bạch `TIM10` (ưu tiên 1) khỏi `SysTick` (ưu tiên 15):_ Dù đều có nhịp 1 ms, việc tách bộ định thời điều khiển lên `TIM10` bảo đảm quá trình đo xung encoder và xuất lệnh tốc độ không bao giờ bị trễ bởi các ngắt giao tiếp BLE (`USART1`) hay hàm chờ của thư viện HAL, đồng thời giữ `SysTick` ở mức ưu tiên thấp nhất để tránh đảo ngược ưu tiên.
+ _Chống xung gai PWM bằng thanh ghi nạp trước (`OCxPE` và `ARPE`):_ Trong `bsp_pwm_init()`, cả bốn kênh `TIM2` đều bật cờ `OCxPE` và `ARPE`. Giá trị độ rộng xung mới do vòng lặp 200 Hz tính ra chỉ được chuyển vào thanh ghi so sánh tích cực tại đúng thời điểm tràn đầu chu kỳ 50 µs kế tiếp, loại bỏ hoàn toàn xung hẹp giả hay nguy cơ dẫn trùng giữa kỳ băm xung.

```c
/* firmware/bsp/bsp_pwm.c:16-25 & firmware/drivers/drv8833.c:33-39 */
/* ... trong void bsp_pwm_init(void): ... */
    TIM2->PSC = 0;
    TIM2->ARR = BSP_PWM_MAX - 1U;    /* 100 MHz / 5000 = 20 kHz */
    /* PWM mode 1 with preload on all four channels. */
    TIM2->CCMR1 = (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE | (6U << TIM_CCMR1_OC2M_Pos) | TIM_CCMR1_OC2PE;
    TIM2->CCMR2 = (6U << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE | (6U << TIM_CCMR2_OC4M_Pos) | TIM_CCMR2_OC4PE;
    TIM2->CCR1 = TIM2->CCR2 = TIM2->CCR3 = TIM2->CCR4 = 0;
    TIM2->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E | TIM_CCER_CC4E;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

void drv8833_set(float left, float right)
{
    uint16_t in1, in2, in3, in4;
    channel(right * (float)MOTOR_LEFT_SIGN, &in1, &in2);   /* channels crossed, see robot_config.h */
    channel(left * (float)MOTOR_RIGHT_SIGN, &in3, &in4);
    bsp_pwm_set(in1, in2, in3, in4);
}
```

+ _Giải mã encoder vuông pha chống tràn 16-bit (`bsp_encoder.c:40-54`):_ `TIM3` và `TIM4` chạy tự do ở chế độ `SMS = 3` (đếm cả hai sườn của hai pha A/B) với bộ lọc nhiễu số đầu vào `IC1F = IC2F = 3` chống gai chuyển mạch động cơ. Thay vì xóa thanh ghi `CNT = 0` mỗi lần đọc (dễ làm mất 1 xung xảy ra đúng giữa hai lệnh đọc và ghi), firmware giữ `CNT` đếm liên tục và tính hiệu không dấu 16-bit rồi ép về số có dấu `(int16_t)(uint16_t)(now - s_last_left)`. Theo quy tắc số học modulo $2^{16}$, phép trừ này cho kết quả chính xác tuyệt đối ngay cả khi `CNT` quay vòng qua ngưỡng `0xFFFF -> 0x0000` (hoặc đếm lùi qua `0x0000 -> 0xFFFF`), miễn là độ dịch chuyển trong 1 ms nhỏ hơn 32 768 xung (trong thực tế tốc độ cực đại cũng chỉ đạt ≈7 xung/ms).

```c
/* firmware/bsp/bsp_encoder.c:40-54 */
int16_t bsp_encoder_left_delta(void)
{
    uint16_t now = (uint16_t)TIM3->CNT;
    int16_t d = (int16_t)(uint16_t)(now - s_last_left);
    s_last_left = now;
    return d;
}

int16_t bsp_encoder_right_delta(void)
{
    uint16_t now = (uint16_t)TIM4->CNT;
    int16_t d = (int16_t)(uint16_t)(now - s_last_right);
    s_last_right = now;
    return d;
}
```

+ _Đồng bộ thanh ghi `IWDG` khi kéo dài thời gian giám sát (`iwdg_stretch()`):_ Trên phần cứng thật khi chạy lệnh `$SAVE` lần đầu, xe đã bị reset đột ngột giữa lúc xóa Flash Sector 6 dù đã gọi hàm kéo dài watchdog. Nguyên nhân nằm ở đặc tính đồng bộ hai miền xung nhịp (`PCLK1` sang `LSI 32 kHz`) của thanh ghi `IWDG`: nếu nạp lệnh làm mới `IWDG->KR = 0xAAAAU` ngay sau khi ghi `PR = /256` và `RLR = 4095` mà không chờ cờ bận `IWDG_SR_PVU | IWDG_SR_RVU` về 0, bộ đếm sẽ nạp lại giá trị `RLR = 99` cũ với bộ chia `/256`, tạo thời gian chờ chỉ `100 / 125 Hz = 0,8 s` -- ngắn hơn thời gian xóa một sector 128 KB (`~1–2 s`)! Việc bổ sung vòng chờ có chặn 100 ms kiểm tra `PVU | RVU` trước khi nạp `0xAAAAU` đã khắc phục triệt để lỗi này (`bsp_system.c:186-199`).

```c
/* firmware/bsp/bsp_system.c:186-199 */
static void iwdg_stretch(void)
{
    uint32_t t0 = HAL_GetTick();

    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U && HAL_GetTick() - t0 < 50U) {}
    IWDG->KR = 0x5555U;
    IWDG->PR = IWDG_PR_PR_2 | IWDG_PR_PR_1;   /* /256 -> 125 Hz */
    IWDG->RLR = 4095U;
    /* A reload before RLR has synchronised loads the old 99: at /256 that is
     * 0.8 s, shorter than a slow sector erase, and the car reset mid-write. */
    t0 = HAL_GetTick();
    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U && HAL_GetTick() - t0 < 100U) {}
    IWDG->KR = 0xAAAAU;
}
```

=== Kiến trúc Ngắt NVIC, Đồng bộ hóa và Cơ chế phòng vệ lỗi

Hệ thống cấu hình phân nhóm ưu tiên `NVIC_PRIORITYGROUP_4` trong `HAL_Init()` (4 bit ưu tiên chiếm quyền `0..15`, 0 bit phụ) \[11\], cho phép các ngắt có mức ưu tiên nhỏ hơn ngắt ngay lập tức (*preempt*) ngắt có mức lớn hơn. Bảng 4.3 liệt kê toàn bộ các vector ngắt đang hoạt động và cơ chế xử lý lỗi lõi Cortex-M4.

#figure(
  data-table(
    columns: (1.95fr, 0.95fr, 1.35fr, 2.95fr),
    align: (left, center, left, left),
    [Vector ngắt], [Ưu tiên], [Tác nhân kích hoạt], [Tác vụ trong ISR & cơ chế bảo vệ đồng bộ],
    [`NMI`, `HardFault`], [Cố định âm (`-2`, `-1`)], [Lỗi không che / leo thang lỗi lõi], [Gọi `fault_stop()`: lập tức đặt `TIM2->CCR1..4 = 0`, kéo `nSLEEP` (`PA5`) LOW tắt cầu H, nháy `PB10` chờ `IWDG` reset (tránh để xe lao tự do)],
    [`MemManage`, `BusFault`, `UsageFault`], [Khả trình `0–15` (mặc định `0`)], [Lỗi bảo vệ bộ nhớ / bus / lệnh], [Trỏ cùng `fault_stop()` nếu được bật; do `SCB->SHCSR` chưa bật nên thực tế leo thang (*escalate*) về `HardFault_Handler` \[11\]],
    [`ADC_IRQn`], [0], [`ADC1` AWD nhóm chèn (27,36 µs)], [One-shot: tắt `AWDIE` chống bão ngắt, gọi `safety_guard_line_irq()` phanh điện ngay lập tức và bật `s_line_latch` (khi `LINE_GUARD_ENABLE = 0`, `safety_guard_arm(false, ...)` giữ `ADC1->CR1.AWDIE = 0` trong khi NVIC và quét 1 kHz vẫn bật)],
    [`TIM1_UP_TIM10_IRQn`], [1], [`TIM10` tràn 1 kHz], [Xóa `UIF`, đo `DWT->CYCCNT`, cập nhật odometry & guard 1 kHz; mỗi 5 ms chạy PID 200 Hz và ghi `drv8833_set()` trong vùng găng `bsp_irq_save()`],
    [`USART1_IRQn`], [3], [`RXNE|ORE` và `TXE` (9600 bps)], [Đọc `DR` (xóa luôn `ORE`) đẩy vào vòng đệm RX 256 B; đẩy byte từ vòng đệm TX 1024 B ra `DR` hoặc tắt `TXEIE` khi rỗng],
    [`EXTI15_10_IRQn`], [4], [Sườn lên `PC13` (`MPU_INT`)], [Mô hình Top-Half: xóa cờ `PR13` và bật duy nhất cờ `volatile bool s_imu_int = true` (`< 1 µs`), tuyệt đối không chạm bus I2C trong ISR],
    [`SysTick_IRQn`], [15], [Bộ đếm lõi 1 kHz], [Gọi `HAL_IncTick()` tăng biến `uwTick`; đặt ưu tiên thấp nhất để không chen ngang vòng điều khiển],
  ),
  caption: [Bảng phân cấp ngắt NVIC (`NVIC_PRIORITYGROUP_4`) và trình phục vụ lỗi hệ thống],
)

Hình 4.1 trực quan hóa kim tự tháp ưu tiên NVIC cùng biểu đồ thời gian thực thi giữa các ngắt và vòng lặp nền trong một chu kỳ điều khiển 1 ms. Hai tình huống tranh chấp điển hình trong thiết kế hệ thống nhúng được xử lý dứt điểm nhờ phân tầng này:

#figure(
  fig_interrupt_timeline(),
  caption: [(a) Kim tự tháp phân cấp ưu tiên NVIC và (b) Dòng thời gian chiếm quyền giữa `ADC_IRQn`, `TIM10`, `EXTI13`, `USART1` và vòng lặp nền (cùng sự kiện treo CPU 1–2 s khi ghi Flash)],
)

+ _Chống khóa chết (Deadlock) I2C bằng mô hình Top-Half / Bottom-Half:_ Toàn bộ hàm `HAL_I2C_Mem_Read/Write` trong `bsp_i2c.c` dựa vào `HAL_GetTick()` để đếm giới hạn timeout 5 ms. Vì `SysTick_IRQn` có mức ưu tiên 15 (thấp nhất), nếu một giao dịch I2C blocking được gọi từ bên trong `EXTI15_10_IRQHandler` (ưu tiên 4) hoặc `TIM10` (ưu tiên 1) và gặp sự cố treo bus, `SysTick` sẽ bị chính ngắt đó chặn không thể tăng `uwTick`, làm `HAL_GetTick() - t0` đứng yên và *treo chết CPU vĩnh viễn*! Vì vậy, `EXTI13` chỉ đóng vai trò nửa trên (*Top-Half*) đánh dấu cờ `s_imu_int = true`, còn nửa dưới (*Bottom-Half*) đọc 14 byte từ `MPU-6050` luôn thực thi an toàn trong vòng lặp nền `sensor_hub_poll()`.
+ _Bảo vệ ghi PWM bằng vùng găng `PRIMASK` trong `control_tick()`:_ Khi `LINE_GUARD_ENABLE = 1`, ngắt `ADC_IRQn` (ưu tiên 0) có thể chen ngang vào giữa hàm `control_tick()` (ưu tiên 1). Nếu `control_tick()` vừa kiểm tra xong `!safety_guard_brake_pending()` nhưng bị `ADC_IRQn` ngắt trước khi kịp ghi `TIM2->CCR1..4`, ngắt ADC sẽ phanh xe rồi trả điều khiển về đúng câu lệnh `drv8833_set()` tiếp theo -- vô tình ghi đè xung PWM cũ lên lệnh phanh khẩn cấp! Do đó `control_task.c:205-211` bắt buộc bao bọc khối kiểm tra và xuất PWM bằng cặp hàm lồng nhau `bsp_irq_save()` / `bsp_irq_restore()` (`PRIMASK`). Lưu ý rằng phải dùng `__disable_irq()` (`PRIMASK`) thay cho `BASEPRI` vì trên ARM Cortex-M4 \[11\], thanh ghi `BASEPRI` không thể che được ngắt mức ưu tiên cao nhất `0` (`ADC_IRQn`).

```c
/* firmware/bsp/bsp_adc.c:66-74 & firmware/app/control_task.c:203-234 */
void ADC_IRQHandler(void)
{
    if ((ADC1->SR & ADC_SR_AWD) && (ADC1->CR1 & ADC_CR1_AWDIE)) {
        /* One shot: the 1 kHz tick confirms the event and re-arms. */
        ADC1->CR1 &= ~ADC_CR1_AWDIE;
        ADC1->SR = ~ADC_SR_AWD;
        bsp_adc_watchdog_callback();
    }
}

/* ... bên trong static void control_tick(void): ... */
    /* The ADC tape ISR can brake at any instant: decide and write the PWM
     * with it masked, so a brake can never be overwritten by stale duty. */
    uint32_t pm = bsp_irq_save();
    if (safety_guard_brake_pending()) {
        drv8833_brake();
    } else {
        drv8833_set(duty_l, duty_r);
    }
    bsp_irq_restore(pm);
}

/* TIM10 interrupt, 1 kHz. */
void bsp_control_tick_callback(void)
{
    uint32_t t0 = bsp_cycles();
    control_tick();
    uint32_t dt = bsp_cycles() - t0;

    s_last_cyc = dt;
    s_win_sum += dt;
    s_win_n++;
    if (dt > s_win_max) {
        s_win_max = dt;
    }
    if (dt > s_budget_cyc) {
        s_over_budget++;
    }
    if (bsp_control_tick_overrun()) {
        s_overruns++;
    }
    s_ticks++;
}
```

=== Vòng lặp nền hợp tác (Superloop), Chống treo bus và Lý giải Kiến trúc Không DMA

Vòng lặp nền `app_loop()` (`app_fsm.c:1991-2045`) điều phối các tác vụ không khẩn cấp theo cơ chế lát thời gian không chặn (*non-blocking time-slicing*):

- _Thực thi mỗi vòng lặp:_ nuôi watchdog `bsp_iwdg_feed()`, kiểm tra timeout test động cơ `motor_test_tick()` và gọi `sensor_hub_poll()`. Trong `sensor_hub_poll()`, `imu_service()` đọc `MPU-6050` ngay khi có cờ `s_imu_int` hoặc quá hạn dự phòng `IMU_FALLBACK_US = 4000 µs` (chuyển sang dự phòng encoder nếu mất IMU quá 100 ms); `tof_service()` giãn cách tối thiểu `1000 µs/lần`, quay vòng (*round-robin*) hỏi *tối đa 1 trong 4 cảm biến ToF* mỗi khi đến hạn 18 ms, và chỉ lùi 50 ms khi số đếm lỗi `bsp_i2c_error_count()` tăng thật sự (phân biệt rõ giữa *"chưa xong phép đo"* và *"lỗi bus I2C"*).
- _Tác vụ định kỳ theo mili giây:_ `ui_update()` cập nhật LED và lọc nút `SW3/PB5` (10 ms debounce, 500 ms nhấn giữ) với cơ chế chạy bù giới hạn tối đa `50 ms/lượt` phòng trường hợp bus I2C vừa gặp timeout; `service_link()` đọc tối đa 64 byte/lượt từ vòng đệm RX để không làm trễ các tác vụ khác; `binlink_service()` kiểm tra failsafe 1200 ms và xuất gói telemetry nhị phân 20 B ở 10 Hz; `rec_dump_service()` truyền từng dòng đường mẫu mỗi 50 ms (≈500 B/s, nằm gọn dưới băng thông 960 B/s của 9600 bps); hàm `loop_stats()` xuất gói `$L` mỗi 1000 ms; và máy trạng thái + bám quỹ đạo chạy chính xác ở `STEP_MS = 10 ms` (100 Hz).

Mọi vòng lặp chờ ngoại vi trong toàn bộ firmware đều có ngưỡng chặn cứng (*bounded timeouts*): giao dịch `I2C1` chặn ở `I2C_TIMEOUT_MS = 5 ms` (nếu gặp lỗi ngoài NACK lập tức gọi `bus_unstick()` phát tối đa 9 xung clock trên `SCL` và tạo điều kiện `STOP` để giải phóng slave kẹt đường `SDA`, sau đó reset ngoại vi I2C), khởi tạo `VL53L0X` chặn 200 ms, đồng bộ `IWDG` chặn `50/100 ms` và xóa/ghi Flash của HAL chặn 50 s. Dưới đây là đoạn mã phục hồi kẹt bus I2C và trình phục vụ ngắt truyền nhận UART hai chiều:

```c
/* firmware/bsp/bsp_i2c.c:30-50 */
static void bus_unstick(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    g.Mode = GPIO_MODE_OUTPUT_OD;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8 | GPIO_PIN_9, GPIO_PIN_SET);
    HAL_GPIO_Init(GPIOB, &g);

    for (int i = 0; i < 9 && HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_9) == GPIO_PIN_RESET; i++) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_RESET);
        short_delay();
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET);
        short_delay();
    }
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_RESET);   /* STOP: SDA rises while SCL high */
    short_delay();
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_SET);
    short_delay();
}
```

```c
/* firmware/bsp/bsp_usart.c:65-85 */
void USART1_IRQHandler(void)
{
    uint32_t sr = USART1->SR;

    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        uint8_t c = (uint8_t)USART1->DR;   /* reading DR also clears ORE */
        uint16_t next = (uint16_t)((s_rx_head + 1U) & (RX_SIZE - 1U));
        if (next != s_rx_tail) {
            s_rx[s_rx_head] = c;
            s_rx_head = next;
        }
    }
    if ((sr & USART_SR_TXE) && (USART1->CR1 & USART_CR1_TXEIE)) {
        if (s_tx_head != s_tx_tail) {
            USART1->DR = s_tx[s_tx_tail];
            s_tx_tail = (uint16_t)((s_tx_tail + 1U) & (TX_SIZE - 1U));
        } else {
            USART1->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}
```

*Lý giải kỹ thuật cho việc không sử dụng DMA (Zero-DMA Architecture):* Trong `stm32f4xx_hal_conf.h`, chỉ định nghĩa module HAL DMA được giữ lại từ bộ khung Cube, còn toàn bộ mã nguồn ứng dụng chủ đích *không sử dụng bất kỳ kênh DMA nào*. Bảng 4.4 tổng hợp sự phân công giữa Polling, Interrupt và lý do kỹ thuật từ bỏ DMA đối với từng ngoại vi để bảo đảm tính đơn giản, xác định và dễ sửa lỗi trên thực địa.

#figure(
  data-table(
    columns: (1.15fr, 1.4fr, 1.35fr, 3.3fr),
    align: (left, left, left, left),
    [Ngoại vi / Tín hiệu], [Cơ chế thực thi], [Giới hạn / Chu kỳ], [Lý do kỹ thuật và đánh đổi Zero-DMA],
    [`ADC1` (3 kênh)], [Quét phần cứng liên tục + `ADC_IRQn` (Prio 0)], [Vòng quét 27,36 µs], [Chỉ có 3 kênh vô hướng (`DR`, `JDR1`, `JDR2`); `JAWDEN` so ngưỡng ngay trong silicon, không cần truyền DMA vào RAM],
    [`USART1` (BLE)], [*Ngắt cả TX (`TXEIE`) & RX (`RXNE|ORE`)*], [9600 bps (≈1 B/ms); vòng 1024 / 256 B], [Tốc độ 9600 bps chỉ sinh tối đa ≈960 ngắt/s (< 0,1% CPU); SPSC ring buffer xử lý lệnh ASCII dài biến thiên và gói 8 B / 20 B gọn hơn DMA IDLE-line],
    [`I2C1` (`IMU` + `ToF`)], [Main-loop blocking ngắn + `EXTI13` cờ], [Timeout 5 ms; tải bus ≈31–32%], [Gói đọc chỉ 12–14 B; chạy ở vòng lặp chính giúp khôi phục ngay đường `SDA` kẹt bằng `bus_unstick()`, tránh máy trạng thái lỗi phức tạp của HAL I2C DMA],
    [`TIM3 / TIM4`], [Bộ đếm phần cứng + đọc vòng 1 kHz], [0% tải CPU lúc đếm], [Phần cứng tự đếm xung vuông pha; không cần ngắt ngoài trên mỗi xung encoder],
    [`SW3` & `VBAT`], [Thăm dò định kỳ (`ui_update` / `vbat_service`)], [1 ms (10 ms lọc) / 20 ms (50 Hz)], [Chặn triệt để bão ngắt dội phím cơ học trên chân EXTI; điện áp pin lọc EMA chậm không cần ngắt],
  ),
  caption: [Bảng phân hoạch Polling, Interrupt, Timeout và lý giải kiến trúc Zero-DMA],
)

== Máy trạng thái thi đấu 7 trạng thái và liên kết điều khiển

Để bao phủ trọn vẹn quy trình khởi động, tự hiệu chuẩn tại chỗ không cần máy tính, hai lượt thi đấu và quy trình chỉnh xe Điều 5, firmware vận hành theo máy trạng thái gồm *7 trạng thái* (`app_fsm.c:47`): `ST_ARMED`, `ST_CALIBRATE`, `ST_START_DELAY`, `ST_RUN`, `ST_RECOVERY`, `ST_FINISHED` và `ST_MANUAL`. Hình 4.2 minh họa đồ thị chuyển trạng thái đầy đủ và Bảng 4.5 mô tả chức năng cùng tín hiệu LED trạng thái `PB10`.

#figure(
  fig_fsm_states(),
  caption: [Sơ đồ chuyển 7 trạng thái của firmware (kèm 4 pha con hiệu chuẩn tại chỗ `ST_CALIBRATE` và thao tác trên nút duy nhất `SW3/PB5`)],
)

*Thích nghi với lỗi phần cứng `SW4/PA15` và giao thức kép BLE:* Do chân nút `SW4 (PA15)` bị chập GND trên mạch thật, hàm `bsp_btn_start_down()` trả về `false` vĩnh viễn và toàn bộ điều khiển vật lý được quy tụ về duy nhất nút *`SW3 (PB5)`* (`UI_DEBOUNCE_MS = 10 ms`, `UI_LONG_PRESS_MS = 500 ms`): nhấn giữ 0,5 s ở `ST_ARMED` hoặc `ST_RECOVERY` để xuất phát/chạy tiếp; ở `ST_ARMED`, nhấn ngắn đổi sang `ST_MANUAL` khi bật `LINK_BENCH_MODE = 1` (cấu hình mặc định phục vụ bàn chạy và Lượt 1) hoặc xoay vòng chọn chỉ số vạch chia phần `0..23` khi đặt `LINK_BENCH_MODE = 0` (`app_fsm.c:762-770`, hỗ trợ giữ đúng mốc Điều 5 ngay cả sau khi reset MCU); trong `ST_MANUAL`, cả *nhấn ngắn lẫn nhấn giữ 0,5 s* đều gọi `leave_manual()` để tự động làm mượt, lưu đường dạy mẫu vào Sector 7 và trở về `ST_ARMED` (`app_fsm.c:1152-1153`); ở `ST_RECOVERY`, nhấn ngắn tịnh tiến vạch chia phần `0..23`; và nhấn ở `ST_RUN` để dừng khẩn cấp. Khi bật `HUB_START_ENABLE = 1`, người điều khiển cũng có thể kích hoạt `RUN/ARM/MANUAL/RESUME/CAL_GYRO` qua khung nhị phân `CMD_MODE` kèm token chống lặp của giao thức `binlink` (khung lái 8 B kèm `CRC-8` đa thức `0x07` ở tối đa 30 Hz, telemetry 20 B ở 10 Hz, failsafe 1200 ms chỉ phanh khi ở `ST_MANUAL`). Song song đó, giao thức văn bản `$...*CS` (XOR checksum) vẫn hoạt động bình thường; riêng lệnh `$SET` hỗ trợ đánh số `#<chỉ_số>` giúp giữ độ dài dưới 20 byte trên đường truyền BLE, tránh lỗi module BLE clone tự chèn chuỗi `"TX="` khi chia gói!

#figure(
  data-table(
    columns: (1.35fr, 3.85fr, 1.55fr),
    align: (left, left, left),
    [Trạng thái], [Hoạt động và chuyển tiếp chính], [Kiểu nháy `LED2`],
    [`ST_ARMED`], [Động cơ thả trôi. Tự động học bias con quay (`4 × 0,5 s`) và ngưỡng sàn (nếu bật). Giữ `SW3` (0,5 s) sang `ST_START_DELAY`; nhấn ngắn sang `ST_MANUAL` (`LINK_BENCH_MODE = 1`) hoặc chọn vạch `0..23` (`LINK_BENCH_MODE = 0`)], [Nháy chậm khi chờ; sáng hẳn khi sẵn sàng],
    [`ST_CALIBRATE`], [Hiệu chuẩn tại chỗ không cần máy tính gồm 4 pha con: chờ nhả nút (`CAL_WAIT_RELEASE`), đứng yên 2 s (`CAL_GYRO`), quét sàn 2 s (`CAL_LINE`, luôn chạy đủ 2 s), chốt 1 s (`CAL_DONE`, chỉ bật LED) rồi về `ST_ARMED`], [Nháy theo từng pha con],
    [`ST_START_DELAY`], [Chờ nhả nút `SW3` và giữ yên 1,5 s (`START_DELAY_MS = 1500 ms`) dập rung; ở nửa sau tính `# START check` theo 2 trung bình riêng (`0,1` chéo $->$ `lat`; `2,3` trước $->$ `fwd`), đặt lại odometry và vào `ST_RUN`], [Nháy đếm ngược (`400/100 ms`)],
    [`ST_RUN`], [Tự hành bám *Golden Path* / *Taught Path* / *A\**, thực thi bảo vệ pin 3 tầng và phản xạ ToF; xong đích sang `ST_FINISHED`; bấm `SW3` hoặc kẹt vào `ST_RECOVERY`], [Nháy nhanh theo nhịp chạy],
    [`ST_RECOVERY`], [Phanh giữ rồi tắt LED IR và ngủ `DRV8833` sau 1 s (riêng `battery_cut()` ngắt `nSLEEP` tức thì 0 s). Nhấn ngắn `SW3` chọn vạch chia phần Điều 5 (`0..23`); giữ `SW3` (0,5 s) để chạy tiếp], [Chớp lỗi 10 Hz (`50/50 ms`) + nháy chỉ số vạch],
    [`ST_FINISHED`], [Phanh 1 s rồi thả trôi; gửi chuỗi `# FINISH` kèm thời gian, `xte_max`, `tof_fix`, `fwd_fix`. Nhấn `SW3` hoặc lệnh Hub để quay lại `ST_ARMED`], [Sáng hẳn liên tục],
    [`ST_MANUAL`], [Lượt 1: lái tay từ `binlink` (75/90 cm/s) hoặc ASCII `W/A/S/D`, failsafe 1200 ms; ghi `path_rec` (giới hạn 15 cm/s) và lưu Sector 7 khi thoát bằng `BACK`/`Y`/`SW3` (nhấn ngắn hoặc giữ)], [Chớp ngắn mỗi giây],
  ),
  caption: [Mô tả bảy trạng thái hoạt động và chỉ thị LED của firmware],
)

== Vòng điều khiển tốc độ, Chống bão hòa, Đồng bộ tham số và Kỷ luật FPU

=== Bộ điều khiển tốc độ bánh xe 200 Hz và lượng tử hóa encoder

Mỗi bánh xe có một bộ điều khiển vòng kín độc lập chạy mỗi 5 ms (`SPEED_LOOP_DIV = 5`, 200 Hz) bên trong ngắt 1 kHz. Ở tốc độ hành trình thực địa an toàn `CRUISE_SPEED_CMS = 10,0 cm/s` với bánh xe `r = 1,71 cm` (≈78,18 xung/cm lý thuyết), mỗi mili giây chỉ phát sinh trung bình *0,78 xung* -- nếu tính tốc độ ngay ở 1 kHz, sai số lượng tử hóa 0 hoặc 1 xung sẽ lên tới hơn 100%! Việc tích lũy xung trong cửa sổ 5 ms (đạt ≈3,9 xung ở 10 cm/s và ≈11 xung ở 28 cm/s), đo khoảng thời gian thực $Delta t$ qua bộ đếm micro giây `TIM5` (kẹp trong 0,5..50 ms phòng jitter) và làm mượt qua bộ lọc thông thấp IIR bậc một ($alpha = 0","5$) là bắt buộc để khâu tỉ lệ không gây rung trục động cơ. Luật điều khiển gồm khâu truyền thẳng bù ma sát và phản điện động kết hợp PI:

$ V = K_v dot.op v^* + K_s dot.op "sign"(v^*) + K_p dot.op e + integral_0^t K_i dot.op e dif t, quad e = v^* - v. $

Từ thông số động cơ N20 6 V / 500 rpm (30 mA không tải, 300 mA kẹt trục ứng với $R = 20 Omega$, tốc độ cực đại 83,8 cm/s), bộ tham số khởi đầu (`robot_config.h:40-46`) gồm: $K_v = 0","0645$ V·s/cm, $K_s = 0","60$ V, $K_p = 0","045$ V·s/cm, $K_i = 0","50$ V/cm và $K_d = 0$ (chỉ dùng $K_d$ đo trên tín hiệu đo nếu cần giảm chấn khi nâng tốc độ). Độ rộng xung được chuẩn hóa theo điện áp pin đo được `target_duty = volts / vbat` (kẹp `vbat >= 3,0 V`, trần điện áp động cơ `PID_MAX_VOLTS = 6,0 V`), đồng thời bị khống chế bởi bộ giới hạn độ dốc `MOTOR_SLEW_RATE_DUTY_MAX = 0,20` duty mỗi 5 ms (`motor_pid.c:98-103`) nhằm ngăn xung dòng cảm ứng đột ngột trên cầu H `DRV8833`.

=== Phòng vệ bão hòa tích phân và tính hợp lệ số học

Khi xe tì vào khối xốp và đứng yên, sai số $e = v^* - 0 > 0$ tích tụ liên tục làm khâu tích phân $I_k$ đạt trần $+6","0$ V chỉ sau khoảng 0,4 s. Khi lớp an toàn ra lệnh lùi khẩn cấp ở tốc độ $v^* = -7","0$ cm/s (khi bánh chưa kịp quay, $e = -7","0$), nếu không có cơ chế xả tích phân, điện áp tức thời đặt lên động cơ là:

$ V &= K_v (-7) + K_s (-1) + K_p (-7) + 6","0 \
    &= -0","45 - 0","60 - 0","32 + 6","0 = +4","63 "V", $

tương đương động cơ tiếp tục bị đẩy *tiến tới* với ≈63% điện áp pin danh định 7,4 V (≈77% trần điện áp động cơ 6,0 V) suốt 1,7 s thay vì lùi lại! Để triệt tiêu rủi ro này, `motor_pid_step()` (`motor_pid.c:16-105`) thực thi ba cơ chế bảo vệ số học:

+ _Xóa tích phân khi đổi chiều và vùng chết:_ lập tức gán `pid->integral = 0.0f` khi tốc độ đặt đổi dấu so với chu kỳ trước theo điều kiện `pid->last_target != 0.0f && ((pid->last_target > 0.0f) != (target > 0.0f))` (`motor_pid.c:39`) hoặc rơi vào vùng chết $|v^*| < 0","5$ cm/s.
+ _Giới hạn trần tích phân động (Headroom Anti-Windup):_ khâu tích phân chỉ được phép chiếm phần điện áp còn dư sau khi trừ thành phần truyền thẳng và khâu P/D: $i_"max" = max(0, V_"lim" - |V_"ff" + K_p e - D|)$, đồng thời ngừng tích phân nếu đầu ra đã bão hòa cùng chiều với sai số.
+ _Chặn giá trị `NaN` và vượt biên:_ kiểm tra `!(x == x)` (`NaN`) cho cả bốn đối số (`target`, `measured`, `vbat`, `dt`) và kiểm tra vượt biên $|x| > 10^6$ cho `target` và `measured` (`motor_pid.c:20-21`) ngay đầu hàm trước khi kẹp `dt`/`vbat` và trước mọi phép so sánh `clamp`, ngăn chặn tuyệt đối giá trị bất định ghi xuống các thanh ghi *`TIM2->CCR1..4`*.

=== Đồng bộ hóa 29 tham số không khóa bằng đệm kép

Module `params.c` quản lý *29 tham số* có thể tinh chỉnh trực tuyến từ máy tính qua lệnh `$SET` (`KV`, `KS`, `KP`, `KI`, `KD`, `SLEW`, `CRUISE`, `ACCEL`, `DECEL`, `LA_MIN`, `LA_MAX`, `LA_KV`, `OMEGA_MAX`, `ALAT`, `XTEK`, `MAN_V`, `MAN_W`, `REC_V`, `CORRIDOR`, `DIAG_HALT`, `FENCE`, `FENCE_RUN`, `DET_SIDE`, `DET_MAX`, `EARLY_MIN`, `EARLY_MAX`, `FIX_GAIN`, `FIX_MAX`, `GYRO_K`). Để ngắt 1 kHz / 200 Hz và vòng lặp nền không bao giờ đọc phải trạng thái dở dang (*torn read* -- ví dụ ghép `KP` mới với `KI` cũ), cấu trúc `s_buf[2]` (`2 × 116 B = 232 B`) dùng chỉ số nguyên tử `volatile uint8_t s_active`: tiến trình nền luôn chép toàn bộ bản đang chạy sang `s_buf[s_active ^ 1]`, sửa trường cần thiết rồi công bố bằng một lệnh ghi byte nguyên tử (`STRB` trên ARM Cortex-M4), trong khi ngắt điều khiển chỉ đọc một lần qua `params_snapshot(&ps)` mà không cần tắt ngắt hay dùng mutex.

=== Kỷ luật phần cứng FPU

Bộ xử lý Cortex-M4F trang bị khối `FPv4-SP-D16` chỉ hỗ trợ phần cứng cho kiểu *đơn chính xác (`float` 32-bit)* \[11\]; mọi phép toán `double` 64-bit đều phải mô phỏng bằng thư viện mềm. Theo tài liệu kỹ thuật ARM Cortex-M4 TRM \[11\], phép cộng/trừ/nhân `float` thực thi trong 1 chu kỳ, còn phép chia (`VDIV.F32`) và căn bậc hai (`VSQRT.F32`) phần cứng cần 14 chu kỳ -- vẫn nhanh hơn khoảng 10 lần so với ước lượng lời gọi mềm `double` (Bảng 4.6). Ở tần số 100 MHz, ngân sách thời gian thực `LOOP_BUDGET_US = 350 µs` tương ứng *35 000 chu kỳ* xung nhịp; chỉ một phép tính trong ngắt vô tình để sót hằng số không có hậu tố `f` sẽ kéo cả biểu thức lên kiểu `double` và tiêu tốn hàng nghìn chu kỳ vô ích. Do đó toàn bộ mã nguồn dùng hậu tố `f`, chỉ gọi các hàm `sqrtf`, `fabsf`, `sinf`, `cosf`, `atan2f`, `lroundf` và biên dịch bắt buộc với `-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Wdouble-promotion -Werror` \[9\].

#figure(
  data-table(
    columns: (1.35fr, 1.85fr, 2.0fr, 2.0fr),
    align: (left, left, left, center),
    [Phép toán], [Lệnh phần cứng `float`], [Hàm mềm khi thăng cấp `double`], [Chu kỳ (FPU ARM TRM / ước lượng soft-float)],
    [Nhân], [`VMUL.F32`], [`__aeabi_dmul`], [1 so với ≈85],
    [Cộng và trừ], [`VADD.F32`, `VSUB.F32`], [`__aeabi_dadd`, `__aeabi_dsub`], [1 so với ≈85],
    [Chia], [`VDIV.F32`], [`__aeabi_ddiv`], [14 so với ≈140],
    [Căn bậc hai], [`VSQRT.F32`], [`__aeabi_dsqrt`], [14 so với ≈140],
  ),
  caption: [So sánh số chu kỳ phần cứng (`FPv4-SP-D16` theo ARM TRM) và ước lượng thư viện mềm `double`],
)

== Chiến lược dẫn đường ba tầng và Lớp phản xạ an toàn

=== Hệ thống dẫn đường lai: Golden Path, Dynamic A\* và Teach-and-Repeat

Khác với thiết kế sơ khai tính sẵn 9 quỹ đạo cho bộ luật cũ, hệ thống dẫn đường hiện tại theo bộ luật 12/10/2026 (17 khối tĩnh + 1 khối ngẫu nhiên ở Ô 4 / Ô 5) được xây dựng thành *ba tầng bổ trợ lẫn nhau* (Hình 4.3):

+ _Tầng 1 — Quỹ đạo chuẩn Golden Path và 4 nhánh tránh (`golden_path_data.c`):_ Trên bản đồ 17 khối tĩnh, công cụ PC `gen_golden_path.py` sinh sẵn tuyến chuẩn `g_golden_path` gồm 136 điểm cách đều 20 mm (tổng dài ≈268,6 cm, bán kính lượn 8,5 cm, đi kèm bảng vị trí 24 vạch chia phần `ckpt_s_mm[]` và gốc xuất phát `{195, -70} mm`). Đồng thời sinh sẵn *4 nhánh tránh* (136, 163, 136, 145 điểm) ứng với 4 vị trí ứng viên `g_candidate_spots[]`. Khi chạy, nếu một trong hai cảm biến ToF trước phát hiện 3 mẫu liên tiếp trong khoảng `150..250 mm` không trùng với khối tĩnh nào (`tof_ray_hits_static()`) và rơi đúng vào một trong 4 vị trí ứng viên, robot lập tức chuyển mượt sang nhánh tránh tương ứng khi đang lăn bánh mà không cần dừng xe. *Lưu ý đồng bộ bản đồ:* tệp C `golden_path_data.c` (`g_candidate_spots[]`, `bp0..3`) và `test_matrix.c:123` hiện vẫn giữ 4 tọa độ ứng viên trước commit `65e58d9` (`(155, 105)`, `(135, 65)`, `(165, 55)`, `(125, 35)` cm), trong khi tệp mô phỏng Python `sim/layouts/official_2026-10-12.json` đã chuyển 4 vị trí chưa đo (`random_candidates_measured: false`) sang Ô 4 / Ô 5 (`(140, 115)`, `(155, 105)`, `(125, 20)`, `(135, 15)` cm). Trên lưới mới này, đoạn cuối của `g_golden_path` (`x = 128,5 cm`) đi qua vùng `(125, 20)` cm (trong khi `sim.main` đọc trực tiếp từ JSON nên vẫn đạt 4/4); cần chạy lại `gen_golden_path.py` theo tọa độ đo thực tế tại sân trước khi sử dụng chế độ Golden Path ở vòng thi chính thức.

#figure(
  image("images/chien_luoc_dan_duong_2026.png", width: 90%),
  caption: [Chiến lược dẫn đường ba tầng trên sa bàn chính thức 2026: *Golden Path*, `4` nhánh tránh theo `g_candidate_spots[]` so với `?1..4` trên JSON `12/10`, vùng *Dynamic A\** và đường vòng `taught_detour()`],
)

+ _Tầng 2 — Tìm đường động trên chip Dynamic A\* (`a_star_grid.cpp`, `nav_bridge.cpp`):_ Nếu trong Lượt 2 xuất hiện vật cản bất ngờ chặn đường (cảnh báo từ `safety_guard`) không giải thích được bằng nhánh tránh sẵn, ngay trong vòng lặp nền (sau khi phanh an toàn), `nav_grid_plan_cm()` chạy thuật toán *A\* trên lưới `100 × 70` ô `2 cm`* (mô phỏng toàn bộ sân `180 × 120 cm` và vành ngoài 10 cm, nới biên/khối xốp thêm `NAV_INFLATE_CM = 4,0 cm` và khóa kín khối giữa chữ U \[15\]). Để bảo đảm cấp phát tĩnh trong 36 004 B, hàng đợi mở dùng *cấu trúc Dial 64 ngăn* (*Dial bucket queue*: chi phí đi thẳng 10, đi chéo 14, heuristic *octile*) kết hợp lọc đường ngắm (*line-of-sight string-pulling*) và làm trơn cung tròn bán kính 8,0 cm (`path_smooth.c`), cho phép tìm lại đường tối đa 3 lần mỗi lượt. Ngoài ra, trên các đoạn đi thẳng giữa hai khối/vách, hàm `tof_wall_realign_step()` tận dụng cặp ToF chéo `±40°` (chiếu vuông góc qua `sin 40° = 0,6428`, cửa sổ `25..65 mm`, hệ số `1,5 /s`) để kéo dần độ trôi odometry về tâm hành lang.
+ _Tầng 3 — Dạy mẫu và Chạy lại (Teach-and-Repeat, `path_rec.c` + `taught_detour()`):_ Nhằm tối đa khả năng thích nghi với sai số đặt khối thực tế tại giảng đường mà không phụ thuộc hoàn toàn vào tọa độ lý thuyết, robot cho phép người điều khiển lái mẫu trong Lượt 1 (giới hạn tốc độ ghi 15 cm/s, lấy mẫu mỗi 20 mm, tối đa 512 điểm cùng số đo của 4 cảm biến ToF nén trong `uint8` đơn vị 2 mm). Ngay khi rời `ST_MANUAL`, vi điều khiển tự động làm mượt 2 lượt trung bình trượt `±4` điểm và lưu bền vững vào Flash Sector 7. Ở Lượt 2, hệ thống áp dụng ba kỹ thuật tăng cường độ chính xác: (i) *Start Check* ở nửa sau pha trễ 1,5 s so riêng hai giá trị trung bình cặp ToF chéo `(0, 1) -> lat` (lệch ngang) và cặp ToF trước `(2, 3) -> fwd` (lệch dọc) với điểm đầu lúc dạy (`path_rec.c:413-442`, kẹp trong `TAUGHT_FIX_MAX_CM = 4,0 cm`); (ii) *ToF Fix & Front Fix* hiệu chỉnh liên tục độ lệch ngang (`0,03 / mẫu`) và dọc trục đường; và (iii) *thuật toán né nhánh định hướng `taught_detour()` (`app_fsm.c:268-368`)* dành riêng cho đúng 1 vật cản ngẫu nhiên ở Ô 5 (`rem < 55 cm` $->$ dịch 12 cm sang nửa ngoài bên trái thân xe hướng `+X` rồi đâm thẳng qua vạch đích; lưu ý để tránh chạm khối tĩnh số 17 tại `(145, 15)` cm chiếm vùng `x = 140..150 cm`, đường dạy mẫu Lượt 1 đoạn cuối Ô 5 cần bám phía `x <= 124 cm`) hoặc Ô 4 (`else if s >= 200 cm`, phủ cửa sổ đầu nhánh phải `s ∈ [200; 213,6] cm` $->$ ép hướng né `side = +1` sang trái vào làn ngoài rộng 25 cm, tuyệt đối không rẽ phải vào vùng cấm chữ U; ngoài ra `app_fsm.c:279` luôn kẹp `det_max >= 1,0f` kể cả khi `$SET,DET_MAX=0`), kèm hàng rào ảo 18 cm bảo vệ biên sân thay thế khi chưa gắn cảm biến dò vạch.

=== Bám quỹ đạo Pure Pursuit và biên dạng tốc độ

Cứ mỗi 10 ms (100 Hz), `pure_pursuit_update()` (`pure_pursuit.c:13-88`) chiếu vị trí xe trong cửa sổ cục bộ `[-12, +25] cm` dọc theo quỹ đạo đang chọn, tính tầm nhìn thích ứng theo vận tốc $L_d = "clamp"(7","5 + 0","18 v, 7","5, 12","0)$ cm và tính độ cong bám đường có thành phần phản hồi sai lệch ngang $e_"ngang"$ (*cross-track feedback*, `PP_XTE_GAIN = 0,60`) \[5\]:

$ kappa = (2 (y_l - 0","60 e_"ngang")) / (x_l^2 + y_l^2), quad omega = v kappa. $

Độ cong lệnh bị giới hạn theo ngưỡng gia tốc hướng tâm tối đa `A_LAT_MAX_CMS2 = 350 cm/s²` ($kappa_"max" = a_"lat,max" \/ v^2$), và nếu sai lệch góc hướng vượt quá `1,05 rad` (`~60°`), xe chủ động xoay tại chỗ với `2,0 rad/s` trước khi tăng tốc tiến tới. Tốc độ đặt tuân theo biên dạng hình thang nhìn trước 45 cm (`vel_profile.c`): giới hạn nhỏ nhất giữa tốc độ hành trình (10,0 cm/s thực địa hoặc 28,0 cm/s thiết kế), tốc độ tối đa cho phép qua đoạn cong phía trước với gia tốc hãm `80 cm/s²`, và vận tốc dừng mượt ở cuối đường (`MIN_SPEED_CMS = 6,0 cm/s`), kèm gia tốc tăng tốc `60 cm/s²`.

=== Lớp phản xạ an toàn 9 trạng thái

Module `safety_guard.c` điều phối 9 trạng thái bảo vệ (`SG_CLEAR`, `SG_LINE_PENDING`, `SG_LINE_BRAKE`, `SG_LINE_BACKOFF`, `SG_LINE_PIVOT`, `SG_LINE_GAVE_UP`, `SG_TOF_HALT`, `SG_TOF_BACKOFF`, `SG_TOF_GAVE_UP`):

- _Phản xạ vạch biên (khi `LINE_GUARD_ENABLE = 1`):_ ngắt `ADC_IRQn` (ưu tiên 0) hoàn tất vòng quét `ADC1` (`27,36 µs`) và ghi thanh ghi phanh `TIM2->CCR1..4 = 5000` trong `< 28 µs` (do bật nạp trước `OCxPE` trên bốn kênh `bsp_pwm.c:19-20`, điện áp chân vật lý `PA0..PA3` chốt đồng bộ tại sự kiện tràn `TIM2` kế tiếp sau tối đa `50 µs`, tức tổng độ trễ phanh phần cứng từ `27,36 µs` đến dưới `78 µs`); sau khi xác nhận `LINE_CONFIRM_SAMPLES = 3` mẫu liên tiếp ở 1 kHz, thực thi chuỗi giữ phanh 80 ms $->$ lùi 150 ms ở 7,0 cm/s $->$ xoay vào sân 120 ms ở 6,0 cm/s (tối đa 3 lần trước khi vào `ST_RECOVERY`). Vô hiệu hóa ở 25 cm đầu và 32 cm cuối đường chuẩn để đi qua vạch xuất phát và vạch đích.
- _Phanh và tránh va chạm ToF:_ kích hoạt dừng khi 2 mẫu liên tiếp dưới *40 mm* ở hai tia trước (`±10°`), dưới *28 mm* ở hai tia chéo (`±40°`, giảm xuống 15 mm khi chạy *Teach-and-Repeat* với *ngưỡng nhả bằng 15 mm*, tức độ trễ/hysteresis bằng `0 mm` theo `safety_guard.c:248`), hoặc dưới *110 mm* đối với vật cản lạ không khớp khối tĩnh trên bản đồ (`TOF_UNKNOWN_HALT_MM`). Nếu bị chặn quá 1500 ms, xe lùi thử tối đa 3 lần (hoặc chuyển giao quyền kích hoạt *Dynamic A\** / `taught_detour()`) trước khi vào `ST_RECOVERY`.
- _Phát hiện nhấc xe, dừng nút bấm và bảo vệ pin:_ cắt toàn bộ PWM nếu góc nghiêng gia tốc kế vượt `~35°` quá 150 ms, khi nhấn `SW3` trong lúc chạy, hoặc khi kích hoạt 1 trong 3 ngưỡng bảo vệ pin `6,6 V` / `6,1 V` (`300 ms`) / `5,6 V`.

= Thực nghiệm trên phần cứng, Kiểm thử mô phỏng và Đánh giá

== Kết quả thử nghiệm và đo đạc trên phần cứng thực tế

Từ đầu tháng 11 năm 2026, robot hoàn chỉnh V3 đã được nạp firmware, nối không dây qua module BLE `HM-10` (`UET-Team16`, `9600 bps`) với trạm mặt đất `desktop_hub` và thực nghiệm liên tục trên sa bàn chữ U tại nhà. Nhật ký lưu trữ (`desktop_hub/logs/hub_20261104.log`, `hub_20261109.log`) cho phép xác minh định lượng hiệu năng thời gian thực của hệ thống nhúng ngay trên chip thật.

*Trích xuất nhật ký telemetry đo trực tiếp từ STM32F411CEU6:*

```text
# Đo chu kỳ ngắt 1 kHz (DWT->CYCCNT) và tải bus I2C qua bản tin $L (04 & 09/11/2026):
# Định dạng: $L,t_ms,max_us,avg_us,over_budget,overruns,
#            bus_pm,tof_hz,i2c_err,vbat_mv,tx_drop,tlm_hz
2026-11-04 19:00:42 INFO: xe: $L,54587,10,8,0,0,312,218,0,7702,0,0*5B
2026-11-04 20:06:48 INFO: xe: $L,1263816,10,8,0,0,315,220,0,7527,0,0*50
2026-11-09 17:20:26 INFO: xe: $L,363750,10,8,0,0,322,210,0,7456,0,0*6D

# Kết quả các lượt tự hành Teach-and-Repeat về đích thành công (04/11/2026):
2026-11-04 20:53:43 INFO: xe: # FINISH t=13.6s line_events=0 tof_events=1 xte_max=20mm end=222,1246mm tof_fix=11mm n=36
2026-11-04 21:16:34 INFO: xe: # FINISH t=13.7s line_events=0 tof_events=1 xte_max=29mm end=233,1209mm tof_fix=39mm n=53
```

Bảng 5.1 tổng hợp toàn bộ các hạng mục đã được chứng minh trực tiếp trên phần cứng thật cho tới ngày 13/11/2026, đồng thời Bảng 5.2 phân định rõ các sai khác PCB V3 đã xử lý và những bản vá mới đang chờ kiểm chứng trên sa bàn chuẩn.

#figure(
  data-table(
    columns: (1.7fr, 2.35fr, 3.15fr),
    align: (left, left, left),
    [Hạng mục kiểm chứng], [Giá trị đo thực tế trên xe], [Ý nghĩa kỹ thuật & đánh giá],
    [Ngắt điều khiển 1 kHz (`DWT`)], [`avg = 8 µs`, `max = 9–10 µs`, \ `over_budget = 0`, `overruns = 0`], [Chỉ chiếm *0,8–1,0%* tải CPU chu kỳ 1 ms (≈99% CPU rảnh), tương ứng *2,29–2,86%* (`< 3%`) ngân sách 350 µs (dư ≈97%)],
    [Bus `I2C1` (400 kHz) & `4× ToF`], [`bus_pm = 312–322‰`, \ `tof_hz = 210–220 Hz`, `i2c_err = 0`], [Tải bus ổn định ở ≈31–32%, mỗi cảm biến đạt 52–55 mẫu/s không lỗi I2C],
    [Hiệu chuẩn bánh xe (08/11)], [Đẩy thước 3 lần 100 cm: TB 7 803 xung (9,29 vòng)], [Xác định bán kính thực *`r = 1,71 cm`* (sửa sai số thiếu 7% của 1,60 cm cũ)],
    [Hiệu chuẩn IMU (08–09/11)], [Tĩnh 60 s trôi `+0,10°` (0,0017 °/s); 5 vòng 2 chiều $->$ `GYRO_K = 1,035`], [Đạt chuẩn trôi tĩnh (`<= 0,1 °/s`); sai số tỉ lệ góc giảm từ `-4,1%/-3,2%` xuống `+0,3%/+0,6%`],
    [Lưu Flash Sector 6/7 & `IWDG`], [Đọc lại đúng tham số & đường mẫu sau `# boot: reset=POWER-ON`], [Sửa triệt để lỗi reset giữa chừng nhờ `iwdg_stretch()` chờ cờ đồng bộ `PVU|RVU`],
    [Chạy tự hành *Teach-and-Repeat* (10 cm/s)], [Hoàn thành sạch 12,9 s (`xte = 4 mm`, 0 dừng); 13,6–13,7 s (`tof_fix = 11–39 mm`); chuỗi 3 lượt 16,3 s sau tắt nguồn (08/11)], [Chứng minh vòng kín encoder/IMU/PID/Pure Pursuit hoạt động ổn định qua nhiều chu kỳ nguồn],
  ),
  caption: [Tổng hợp số liệu đo đạc trực tiếp trên phần cứng thật (nhật ký 04--09/11/2026)],
)

#figure(
  data-table(
    columns: (1.7fr, 1.9fr, 3.6fr),
    align: (left, left, left),
    [Thành phần / Tính năng], [Trạng thái hiện tại (13/11/2026)], [Chi tiết kỹ thuật và kế hoạch xử lý],
    [Nút `SW4 (PA15)`], [Chập GND trên bo V3], [Khóa bằng phần mềm (`bsp_btn_start_down() -> false`), dồn chức năng về `SW3/PB5` (500 ms giữ để chạy)],
    [Kênh động cơ & encoder], [Đảo chéo L/R trên mạch in], [Đã hoán đổi và chuẩn hóa dấu tại `drv8833_set()` và `control_tick()`],
    [Mắt dò vạch `ITR1502`], [Chưa hàn linh kiện lên bo V3], [Tắt bằng `LINE_GUARD_ENABLE = 0`; sử dụng hàng rào ảo `TAUGHT_FENCE_RUN_CM = 18 cm` tạm thời],
    [Góc ToF chéo (`J3`, `J6`)], [PCB `±45°`, hiệu chuẩn `±40°`], [Firmware dùng `±0,6981 rad` (`±40°`) và `sin 40° = 0,6428` khớp lắp ráp thực tế],
    [Bản vá 08–10/11/2026 (`23c1d57`)], [Biên dịch & host test đạt; *chưa nạp lên xe*], [Gồm `# START check`, `front_fix`, `taught_detour()` Ô 4/Ô 5 và bảo vệ pin 2S 3 tầng; chờ nạp & thử trước 01/12],
  ),
  caption: [Minh bạch các sai khác phần cứng V3 và trạng thái bản vá mới nhất (`23c1d57`)],
)

== Kết quả kiểm thử tự động, mô phỏng đa kịch bản và an toàn thời gian thực

Ngày 13/11/2026, nhóm chạy lại toàn bộ chuỗi biên dịch sạch, bộ mô phỏng và các bài kiểm thử đơn vị C/C++/Python trực tiếp trên mã nguồn hiện hành (`commit 23c1d57`). Bảng 5.3 báo cáo trung thực đầy đủ cả các mục đạt chuẩn lẫn ba hạng mục lệch hoặc thất bại đã xác định rõ nguyên nhân kỹ thuật.

#figure(
  data-table(
    columns: (2.2fr, 1.15fr, 3.85fr),
    align: (left, center, left),
    [Bộ kiểm thử / Công cụ], [Kết quả (13/11)], [Chi tiết số liệu và giải thích kỹ thuật],
    [Clean ARM Release (`arm-none-eabi-gcc 14.3.1`)], [*PASS (56/56)*], [Biên dịch sạch toàn bộ `HEAD 23c1d57` không cảnh báo với `-Werror -Wdouble-promotion`; `check_no_heap` = 0; Flash 69 492 B, static SRAM 54 508 B (khớp bản `mircomouse.bin` trên đĩa)],
    [`python -m sim.main --quick` (`v = 28 cm/s`)], [*PASS (4/4)*], [Mô phỏng bản đồ chính thức 17 + 1 khối: về đích 10,1–11,5 s, điểm *273,1–273,3*, khe hở tối thiểu 3,4–3,9 cm],
    [`host_sim` (đơn tĩnh, `CRUISE = 10 cm/s`)], [*PASS*], [Chạy chính mã nguồn C firmware: hoàn thành sau 26,8 s, `s = 269 cm`, `xte_max = 1,1 cm`, tâm-tới-khối 7,7 cm],
    [`host_sim matrix` (12 kịch bản)], [11/12 (FAIL 1)], [11 kịch bản đạt (91,7%); duy nhất *`TC_HW_03` (`Gyro Drift +0,2 °/s`) vượt ngưỡng* (`MaxXTE = 3,8 cm > 3,0 cm`) vì ở tốc độ chậm 10 cm/s xe chạy mất 26,9 s (gấp 2,7× so với 9,9 s ở 28 cm/s), tích phân trôi góc kéo dài gây sai lệch lớn hơn nếu không có ZUPT/ToF fix],
    [`test_a_star` (`C++17`)], [*PASS (19/19)*], [Kiểm tra Dial-bucket `A*`, khóa vùng cấm giữa chữ U và replan quanh vật cản ngẫu nhiên],
    [`test_link`], [*PASS (94/94)*], [Xác minh bộ phân tích khung `$` checksum, trích xuất trường và định dạng số],
    [`test_path_smooth`], [*PASS*], [`test_path_smooth: ALL PASS` — xác minh thuật toán làm mượt cung tròn 8,0 cm],
    [`test_path_rec`], [*PASS (161/161)*], [Kiểm tra ghi mẫu 20 mm, làm mượt `±4`, `tof_fix`, `front_fix`, `# START check` và `taught_detour()`],
    [`pytest desktop_hub/tests`], [*PASS (99/99)*], [Kiểm tra toàn bộ động cơ BLE, `ModeChannel` token chống lặp, `/api/map`, E-STOP và bảng 29 tham số],
    [`check_firmware.py`], [FAIL (8/9)], [Khớp 8/9; báo lệch có chủ đích *`cruise_speed_cms` (`FW = 10,0` vs `SIM = 28,0`)* do firmware đặt tốc độ an toàn thực địa],
    [`test_binlink`], [27/28 (FAIL 1)], [Lỗi 1 kiểm thử ở `test_binlink.c:151`: `BINLINK_SESSION_MS` giữ nguyên 1000 ms, nhưng việc nâng `BINLINK_FAILSAFE_MS` từ 500 ms lên 1200 ms đã dời mốc hết phiên từ `t + 1800` (trước mốc `t + 2000` ở dòng 147, vốn qua nhờ tràn ngược `uint32_t`) sang `t + 2500 ms` (chênh `500 ms <= 1000 ms`)],
  ),
  caption: [Kết quả chạy toàn bộ kiểm thử tự động và mô phỏng thực hiện ngày 13/11/2026],
)

Song song với kiểm thử chức năng, nhóm tiến hành rà soát toàn diện độ an toàn thời gian thực của mã nguồn và xử lý triệt để các rủi ro trọng yếu như tổng hợp ở Bảng 5.4.

#[
  #show table: set text(size: 9.5pt)
  #figure(
    data-table(
      columns: (0.8fr, 1.9fr, 2.3fr, 2.4fr, 2.7fr),
      align: left,
      [Mã], [Module], [Bản chất kỹ thuật], [Rủi ro phần cứng], [Cơ chế phòng vệ trong mã nguồn],
      [P0-1], [`motor_pid.c`], [Bão hòa tích phân khi đổi chiều], [Kẹt làm tích phân đạt $+6$ V; khi lùi vẫn tiến 63% điện áp pin trong 1,7 s], [Xóa tích phân khi đổi dấu `last_target`; giới hạn trần động theo phần dư điện áp],
      [P0-2], [`motor_pid.c`], [Thiếu kiểm tra `NaN` / `Inf`], [Giá trị bất định lọt qua `clamp` ghi ra các thanh ghi `CCR` của `TIM2`], [Kiểm tra `!(x==x)` cả 4 đối số và `|x| > 10^6` cho `target`, `measured`; ép ngõ ra và tích phân về 0],
      [P0-3], [`control_task.c`], [Tranh chấp lồng ngắt Prio 0 và Prio 1], [`ADC_IRQn` phanh gấp bị `drv8833_set()` ở Prio 1 ghi đè xung PWM cũ], [Bảo vệ khối kiểm tra `brake_pending()` và ghi PWM bằng vùng găng `bsp_irq_save()`],
      [P1-1], [`bsp_system.c`], [Reset IWDG khi xóa Sector Flash], [`0xAAAA` nạp trước khi đồng bộ `PVU|RVU` giữ hạn 0,8 s < 1–2 s xóa Flash], [Chờ cờ `PVU|RVU` trong `iwdg_stretch()` tối đa 100 ms trước khi nạp lại bộ đếm],
      [P1-2], [`safety_guard.c`], [Vòng lặp né vạch / ToF vô hạn], [Kẹt tại chỗ lặp vô hạn `BRAKE-BACKOFF-PIVOT`], [Giới hạn tối đa 3 lần thử; chuyển sang `SG_LINE_GAVE_UP` / `SG_TOF_GAVE_UP` và `ST_RECOVERY`],
      [P1-3], [`safety_guard.c` / `bsp_adc.c`], [Ngắt AWD one-shot mất tác dụng sau lần 1], [Chạm vạch thứ hai trong pha lùi không kích hoạt phanh khẩn cấp], [Nạp lại `AWDIE` ở mỗi chu kỳ 1 kHz khi `s_line_armed = true`],
      [P1-4], [`params.c`], [Tranh chấp cập nhật 29 tham số], [Lệnh `$SET` UART chen ngang ISR gây đọc dở dang (`torn read`)], [Đệm kép không khóa `s_buf[2]` công bố bằng ghi byte `s_active` nguyên tử (`STRB`)],
      [P1-5], [`control_task.c`], [Giả định $Delta t$ cố định trong PID], [Jitter ngắt làm sai lệch ước lượng vận tốc và khâu tích phân], [Đo thời gian thực giữa hai vòng 200 Hz bằng `TIM5` (`0,5 <= dt <= 50 ms`)],
      [P2-1], [`vel_profile.c`], [Vòng lặp quét tầm nhìn bước `<= 0`], [Bảng quỹ đạo lỗi làm treo vô hạn bên trong vòng lặp nền], [Kẹp bước dịch chuyển tối thiểu `>= 0,1 cm`],
      [P2-2], [`odometry.c` / `vl53l0x.c`], [Lặp `wrap_pi()` vô hạn hoặc tràn `uint32`], [Góc `NaN` treo `TIM10` 1 kHz hoặc tràn số trong `mclks_to_us()`], [Chặn tối đa 4 vòng lặp trong `wrap_pi()`; dùng phép nhân `uint64_t` kẹp `0xFFFFFFFF`],
    ),
    caption: [Các phát hiện kiểm thử an toàn thời gian thực và giải pháp phòng vệ đã áp dụng],
  )
]

== Đánh giá mức độ đáp ứng mục tiêu và Kế hoạch hoàn thiện trước ngày thi

Bảng 5.5 đối chiếu các mục tiêu đề ra ở Chương 1 với hiện trạng đạt được tính tới ngày 13/11/2026.

#figure(
  data-table(
    columns: (2.0fr, 3.5fr, 1.3fr),
    align: (left, left, center),
    [Mục tiêu Chương 1], [Kết quả đạt được tại thời điểm tháng 11/2026], [Mức độ],
    [Bo mạch 2 lớp gọn trong giới hạn 15 × 10 cm], [Đã chế tạo 90,0 × 81,5 mm (phủ bì 9,3 × 8,2 cm); phát hiện và bù bằng SW lỗi `SW4` chập GND & đảo kênh L/R], [Đạt, có errata PCB],
    [Hệ cảm biến đa tầng (ToF, IMU, Encoder, Line)], [4× ToF, `MPU-6050` (`1,035f`) và encoder (`r = 1,71 cm`) chạy ổn định trên xe; `ITR1502` chưa hàn trên V3], [Đạt phần cốt lõi],
    [Kiến trúc thời gian thực cứng & an toàn], [Đo thực tế trên chip `$L`: `avg = 8 µs`, `max = 10 µs`; bảo vệ Flash `iwdg_stretch()`, bảo vệ pin 3 tầng đã viết & build sạch], [Đạt xuất sắc],
    [Hệ thống dẫn đường & bám quỹ đạo], [Hoàn thành thực địa *Teach-and-Repeat* 12,9–13,7 s; `A*` (19/19), `sim.main` (4/4 = 273,2 đ), `host_sim` (11/12)], [Đạt tốt],
    [Diễn tập sa bàn chuẩn 12/10 trước 01/12/2026], [Cần nạp bản `23c1d57`, đồng bộ `golden_path` và diễn tập lặp 5 lượt đủ 17 + 1 vật cản (Ô 4 / Ô 5)], [Đang triển khai],
  ),
  caption: [Đối chiếu mục tiêu đề ra với kết quả thực tế tại thời điểm tháng 11/2026],
)

*Kế hoạch nước rút trước ngày thi chính thức (01/12/2026):*

+ _Nạp firmware `23c1d57` và kiểm tra ngưỡng bảo vệ pin:_ nạp mã nguồn mới nhất qua ST-Link, kiểm thử thực tế cắt pin LiPo ở 6,6 V / 6,1 V trên bàn và xác nhận `# START check` cùng `front_fix`.
+ _Diễn tập 5 lượt liên tiếp trên sa bàn chuẩn 180 × 120 cm:_ đặt đủ 17 khối tĩnh và thử luân phiên 1 khối ngẫu nhiên tại Ô 4 và Ô 5 (đo lại tọa độ `?1..4` để chạy `gen_golden_path.py` và bảo đảm Lượt 1 bám `x <= 124 cm` ở cuối Ô 5); đo sai số điểm cuối bằng thước sau 5 lượt chạy *Teach-and-Repeat* để bảo đảm độ lặp lại ổn định.
+ _Diễn tập quy trình Điều 5 và nâng tốc độ có kiểm soát:_ thực hành thao tác nhấc xe, bấm `SW3` chọn đúng vạch chia phần vừa qua và đặt lại xe; chỉ nâng `CRUISE_SPEED_CMS` từ 10,0 cm/s lên 15–20 cm/s nếu đạt chuỗi 5/5 lượt chạy sạch không lỗi.

// ==============================================================================
// KẾT LUẬN VÀ TÀI LIỆU THAM KHẢO
// ==============================================================================
#show: backmatter

= Kết luận và hướng phát triển

== Kết luận

Đề tài đã thiết kế, chế tạo và đưa vào vận hành thực tế thành công robot Micromouse trên nền tảng STM32F411CEU6 đáp ứng bộ luật thi đấu ngày 12/10/2026 \[8\]:

- Về *phần cứng*, bo mạch carrier 2 lớp 90,0 × 81,5 mm đã được gia công, lắp ráp và kiểm chứng nguồn, cầu H `DRV8833`, hai động cơ N20 (`r = 1,71 cm`), `MPU-6050` (`GYRO_K = 1,035`), bốn `VL53L0X` (`0x30..0x33`) và BLE `HM-10` (9600 bps). Các khuyết tật trên bản mạch V3 (`SW4` chập GND, đảo chéo kênh động cơ/encoder, góc ToF thực tế `±40°` và chưa gắn `ITR1502`) đều được phân tích nguyên nhân và xử lý triệt để trong phần mềm.
- Về *hệ thống nhúng thời gian thực*, firmware bare-metal lai `C11/C++17` không dùng heap (69 492 B Flash, 54 508 B static RAM) tách bạch rõ ràng ngắt `ADC_IRQn (0)`, `TIM10 1 kHz (1)`, `USART1 TX/RX (3)`, `EXTI13 Top-Half (4)` và `SysTick (15)` mà không cần DMA. Đo đạc thực tế trên vi điều khiển khẳng định ngắt 1 kHz chỉ mất trung bình 8 µs (`0,8–1,0%` tải CPU 1 ms, `< 3%` ngân sách 350 µs), bus I2C ổn định ở ≈31–32%, và hàm `iwdg_stretch()` bảo vệ an toàn quá trình lưu Sector 6/7.
- Về *dẫn đường và kiểm chứng*, hệ thống kết hợp bộ ba *Golden Path* (24 vạch, 4 nhánh), `Dynamic A*` Dial-bucket trên lưới 2 cm và *Teach-and-Repeat* kèm né nhánh Ô 4 / Ô 5. Robot đã hoàn thành nhiều lượt tự hành thực tế trên sân nhà trong 12,9–13,7 s, đồng thời đạt 56/56 ARM Release build, 4/4 mô phỏng chính thức (273,1–273,3 điểm), 19/19 `test_a_star`, 94/94 `test_link`, 161/161 `test_path_rec` và 99/99 `desktop_hub` tests.

== Hướng phát triển

- Hoàn tất nạp bản firmware `23c1d57`, đồng bộ `gen_golden_path.py` với tọa độ `?1..4` thực địa và vượt qua cổng kiểm thử 5 lượt lặp lại trên sa bàn chuẩn 180 × 120 cm trước ngày thi 01/12/2026.
- Ở phiên bản phần cứng kế tiếp (`V4`), hàn bổ sung cặp cảm biến quang `ITR1502SR40A` mặt đáy để kích hoạt trở lại ngắt phanh tức thì `ADC AWD` (`LINE_GUARD_ENABLE = 1`), sửa lỗi chập GND của `SW4 (PA15)`, đổi đúng chiều chân động cơ/encoder, chỉnh góc footprint ToF về `±40°` và mở rộng bề rộng đường đồng `+BATT`/`VM`.
- Đồng bộ lại bài kiểm thử `test_binlink` theo thông số `BINLINK_FAILSAFE_MS = 1200 ms`, tích hợp ZUPT sâu hơn vào mô phỏng `host_sim` để xử lý dứt điểm bài kiểm tra `TC_HW_03` ở tốc độ chậm, và nghiên cứu tăng dần tốc độ hành trình sau khi đạt ổn định tuyệt đối.

= Tài liệu tham khảo

#set par(first-line-indent: 0pt, hanging-indent: 1cm, justify: true, leading: 0.56em, spacing: 0.48em)

\[1\] STMicroelectronics, "STM32F411xB/C and STM32F411xD/E advanced Arm-based 32-bit MCUs," Reference Manual RM0383.

\[2\] Texas Instruments, "DRV8833 Dual H-Bridge Motor Driver," Datasheet SLVSAR1.

\[3\] STMicroelectronics, "VL53L0X World's smallest Time-of-Flight ranging and gesture detection sensor," Datasheet DS11555; "VL53L0X API user manual," UM2039.

\[4\] InvenSense, "MPU-6000 and MPU-6050 Product Specification," PS-MPU-6000A; "MPU-6000 and MPU-6050 Register Map and Descriptions," RM-MPU-6000A.

\[5\] R. C. Coulter, "Implementation of the Pure Pursuit Path Tracking Algorithm," Technical Report CMU-RI-TR-92-01, Robotics Institute, Carnegie Mellon University, 1992.

\[6\] R. Siegwart, I. R. Nourbakhsh, and D. Scaramuzza, _Introduction to Autonomous Mobile Robots_, 2nd ed. Cambridge, MA: MIT Press, 2011.

\[7\] Everlight Electronics Co., Ltd., "ITR1502SR40A/TR8 Subminiature Reflective Optical Sensor," Datasheet DSE-0020845.

\[8\] Bộ môn phụ trách học phần Nhập môn Hệ thống nhúng, Trường Đại học Công nghệ -- ĐHQGHN, "Luật thi xe dò mê cung (cập nhật 12/10/2026)," văn bản luật thi chính thức của học phần ELT3240.

\[9\] Nhóm 16, "Mã nguồn mở Firmware, Công cụ Mô phỏng và Thiết kế Phần cứng Micromouse STM32F411," kho lưu trữ GitHub: \ #link("https://github.com/nguyenthanhthe/Micromouse").

\[10\] Lê Duy Quang, "uet-graduation-latex: Mẫu khóa luận tốt nghiệp Trường Đại học Công nghệ," kho mã nguồn GitHub: \ #link("https://github.com/leduyquang753/uet-graduation-latex").

\[11\] Arm Limited, "Arm Cortex-M4 Processor Technical Reference Manual," ARM DDI 0439E (đặc tả chu kỳ khối FPv4-SP-D16, khối DWT và bộ điều khiển ngắt NVIC/SCB).

\[12\] STMicroelectronics, "STM32F411xC/STM32F411xE Arm Cortex-M4 32b MCU+FPU Datasheet," DS10314 Rev 8 (bảng Flash Wait States Table 15, dung sai HSI/LSI Table 39–40 và thời gian xóa Flash Table 45).

\[13\] Alpha & Omega Semiconductor, "AO3401A 30V P-Channel MOSFET" và "AO3400A 30V N-Channel MOSFET," Datasheets.

\[14\] Monolithic Power Systems (MPS), "MP1584EN 3A, 1.5MHz, 28V Step-Down Converter," Datasheet; Jinan Huamao Technology, "HM-10 Bluetooth 4.0 BLE Module Datasheet."

\[15\] P. E. Hart, N. J. Nilsson, and B. Raphael, "A Formal Basis for the Heuristic Determination of Minimum Cost Paths," _IEEE Transactions on Systems Science and Cybernetics_, vol. 4, no. 2, pp. 100--107, 1968; R. B. Dial, "Algorithm 360: Shortest-path forest with topological ordering," _Communications of the ACM_, vol. 12, no. 11, pp. 632--633, 1969.
