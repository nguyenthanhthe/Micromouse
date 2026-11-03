# -*- coding: utf-8 -*-
import sys
import subprocess
from pathlib import Path

sys.stdout.reconfigure(encoding='utf-8')

DOCS_DIR = Path(r"D:\Project\Mircomouse\docs")
TYP_FILE = DOCS_DIR / "KICH_BAN_THUYET_TRINH_VA_HOI_DAP_GIUA_KY.typ"
MD_FILE = DOCS_DIR / "KICH_BAN_THUYET_TRINH_VA_HOI_DAP_GIUA_KY.md"
PDF_FILE = DOCS_DIR / "KICH_BAN_THUYET_TRINH_VA_HOI_DAP_GIUA_KY.pdf"

print("Building presentation script generator...")

TRACEABILITY = [
    ("Slide 5\nSa bàn & Luật thi", "sim/rules.py\nsim/arena.py", "Hàm `score_run2()`, sa bàn 180 × 120 cm, 17 vật tĩnh, kích thước xe 9.3 × 8.2 cm (luật ≤ 15 × 10 cm), phạt vạch -5đ, phạt chỉnh tay -10đ, thưởng tốc độ (240 - t) / 6."),
    ("Slide 6\nVì sao chọn linh kiện", "firmware/app/robot_config.h\nhardware/Mircomouse.kicad_sch", "7 linh kiện: STM32F411, DRV8833, 2x N20 1:30 kèm encoder, 4x VL53L0X ToF (FoV 25°), ITR1502 (chưa lắp), MPU-6050, BLE HM-10 UART 9600 baud."),
    ("Slide 7, 8\nSơ đồ khối & Nguyên lý", "hardware/Mircomouse.kicad_sch", "P-MOSFET AO3401A (R_ds = 44 mΩ), Buck MP1584EN 5V, tụ bulk Low-ESR 100 µF, trở kéo I2C 4.7k, 4 chân XSHUT PB12..PB15 đổi địa chỉ `0x30..0x33`."),
    ("Slide 9, 10\nPCB & Gá in 3D N20", "hardware/Mircomouse.kicad_pcb\nN20_Spacer_6mm.step", "PCB 2 lớp 9.3 × 8.2 cm KiCad 10, mass liền khối > 5100 mm², 100% pass DRC. Gá PETG hốc lục giác M2, miếng lót 6mm căn tiêu cự vàng 2.4mm."),
    ("Slide 12\nNguồn & Star-GND", "hardware/Mircomouse.kicad_sch (Sheet 01)", "LiPo 2S 7.4–8.4V chia 3 nhánh: Động lực DRV8833, Logic Buck 5V & LDO 3.3V, Phân áp PA4 100k/33k. Star-GND chống sập nguồn Brown-out."),
    ("Slide 13, 14\nGPIO & Giao thức", "firmware/bsp/bsp_*.c", "Bảng GPIO: ADC PB0/1 (chưa lắp) & PA4 đo pin; TIM3/4 Encoder x4; PB5 SW3 nút chạy; PC13 IMU EXTI; I2C1 400kHz cho 5 module; USART1 BLE HM-10 9600 baud."),
    ("Slide 15, 16\nMotor & PWM 20kHz", "firmware/bsp/bsp_tim.c\nfirmware/control/control_task.c", "TIM2 PWM 20 kHz (`PSC=0`, `ARR=4999`), 4 chế độ cầu H DRV8833, thuật toán bù sụt áp pin thời gian thực: CCR = 5000 × (u(k) / V_pin)."),
    ("Slide 18, 19\nKiến trúc Desktop & 5 tầng", "firmware/app/\nfirmware/navigation/nav_bridge.h", "Xbox 360 60Hz -> Desktop Hub Python -> BLE 9600 baud -> STM32F411. Kiến trúc 5 tầng C99/C++17, Flash 52.9 KB, RAM tĩnh 45.2 KB, 0 byte heap."),
    ("Slide 20, 21\nFSM & Né vật cản", "firmware/app/app_fsm.c\nfirmware/navigation/golden_path.c", "FSM 7 states: ARMED, START_DELAY, RUN, FINISHED, CALIBRATE, RECOVERY, MANUAL. Quỹ đạo vàng 272 cm, Pure pursuit 28 cm/s, ToF chéo ±40°, né vật ngẫu nhiên."),
    ("Slide 22, 23\nNVIC & Timing 20ms", "firmware/app/robot_config.h\nfirmware/control/control_task.c", "Ngắt: ADC AWD cấp 0 (chưa bật), TIM10 1 kHz cấp 1 (< 350 µs), USART1 cấp 3, EXTI13 cấp 4; Polling I2C ToF/IMU; Watchdog IWDG 200 ms, mất lệnh BLE > 500 ms tự phanh."),
    ("Slide 25\nKiểm thử SIL host_sim", "firmware/tools/host_sim.c\nfirmware/tools/test_matrix.c", "Test matrix 12/12 kịch bản lỗi (10 về đích, 2 dừng ToF); Python sim 4/4 vị trí, Monte Carlo 158/160 về đích, 143/160 sạch; test_a_star trên PC."),
    ("Slide 26, 27\nHiện trạng & Kế hoạch", "CHANGELOG.md\ndocs/FIELD_BRINGUP_AND_TUNING_GUIDE.md", "Đã xong phần cứng & mô phỏng; đang lái tay Xbox 360, chỉnh PI; sắp tới đo odometry trên sàn rồi mới quyết định mua lại ITR1502.")
]

SLIDES = [
    {
        "num": 1,
        "title": "Trang Bìa Đề Tài",
        "speaker": "Thế (Trưởng nhóm)",
        "time": "30 giây",
        "takeaway": "Khẳng định đề tài kỹ thuật cao, định vị & điều hướng tốc độ cao trong không gian hẹp, mã nguồn mở 100%.",
        "script": "Kính thưa thầy cô trong hội đồng và các bạn. Hôm nay, Nhóm 16 xin phép được báo cáo tiến độ giữa kỳ đồ án môn Nhập môn Hệ thống nhúng với đề tài: 'Thiết kế và chế tạo Robot tự hành Micromouse né vật cản'. Đề tài của chúng em giải quyết bài toán định vị chính xác và điều hướng tốc độ cao trong không gian hẹp trên nền tảng vi điều khiển STM32F411, cảm biến Laser ToF và hệ thống cơ khí in 3D tùy biến. Toàn bộ mã nguồn, phần cứng và mô phỏng được cập nhật tính đến ngày 03/11/2026 và mở hoàn toàn trên GitHub.",
        "actions": "Bật webcam rõ mặt ngang tầm mắt, kiểm tra mic headset chống ồn, share màn hình ở chế độ Fullscreen PDF (Ctrl + L). Chào hội đồng đĩnh đạc, tự tin.",
        "pitfall": "Không đọc ê a từng chữ trên slide, không nói 'nhóm em làm xe dò line'."
    },
    {
        "num": 2,
        "title": "Bảng Phân Công Khối Lượng Công Việc",
        "speaker": "Thế",
        "time": "25 giây",
        "takeaway": "Phân công chuyên môn hóa theo thế mạnh: Phần cứng / Nguồn & Động lực / Firmware & Điều khiển.",
        "script": "Để dự án đạt độ tin cậy cao nhất, nhóm phân công nhiệm vụ theo 3 mảng phối hợp khép kín: Em là Thanh Thế, trưởng nhóm, phụ trách phân tích luật thi, thiết kế phần cứng PCB All-in-One 2 lớp và cụm gá in 3D; Bạn Quốc Hưng phụ trách hệ thống nguồn, mạch driver, động học vi sai và mô phỏng sa bàn; Bạn Tài Đức đảm nhiệm kiến trúc firmware bare-metal, hệ thống ngắt và giải thuật điều khiển bám đường.",
        "actions": "Chỉ tay giới thiệu từng thành viên tương ứng với cột trách nhiệm.",
        "pitfall": "Tránh nói chung chung 'ai cũng làm tất cả'."
    },
    {
        "num": 3,
        "title": "Engineering Process",
        "speaker": "Thế",
        "time": "30 giây",
        "takeaway": "Quy trình công nghiệp khép kín: Thiết kế -> Lập trình -> Kiểm thử đa tầng.",
        "script": "Nhóm tuân thủ quy trình kỹ thuật chuẩn gồm 3 giai đoạn: Giai đoạn 1 - Thiết kế: phân tích luật, tính điểm, chọn linh kiện, vẽ sơ đồ nguyên lý và layout PCB 2 lớp trên KiCad đã hoàn thành; Giai đoạn 2 - Lập trình: viết từ tầng BSP driver ngoại vi đến FSM và điều khiển kín PI; Giai đoạn 3 - Kiểm thử đa tầng: thử từng module bằng bench.ino, kiểm thử áp lực 12 kịch bản lỗi trên host_sim và mô phỏng Python. Hiện xe thật đã lắp xong phần cứng, đang lái thử bằng tay cầm và chuẩn bị chạy tự động trên sàn.",
        "actions": "Chỉ theo 3 mũi tên quy trình trên slide từ trái sang phải, nhấn vào dòng trạng thái thực tế.",
        "pitfall": "Nhấn mạnh mạch đã lắp ráp và phần mềm đang kiểm thử thực tế trên xe."
    },
    {
        "num": 4,
        "title": "Phần 1: Thiết Kế Hardware",
        "speaker": "Thế",
        "time": "10 giây",
        "takeaway": "Chuyển tiếp mạch lạc sang Phần 1.",
        "script": "Sau đây, em xin phép đi sâu vào Phần 1: Phân tích bài toán sa bàn và Thiết kế phần cứng hệ thống.",
        "actions": "Chuyển slide dứt khoát, giọng nói tự tin.",
        "pitfall": "Không dừng lại quá lâu ở slide chuyển mục."
    },
    {
        "num": 5,
        "title": "Bài Toán Và Luật Thi",
        "speaker": "Thế",
        "time": "45 giây",
        "takeaway": "Chiến lược cốt lõi: 'An toàn và chính xác là số 1, tốc độ là số 2'.",
        "script": "Phân tích luật thi chính thức (bản 12/10), nhóm xác định điểm cốt lõi: Sa bàn chữ U 180 x 120 cm có 17 vật cản tĩnh mang lại 170 điểm, 1 vật cản ngẫu nhiên (bốc 1 trong 4 vị trí) mang lại 15 điểm, qua vạch đích 40 điểm; trong khi án phạt chạm vật hoặc đè vạch là -5 đến -10 điểm mỗi lần. Điểm tốc độ tối đa là (240 - t)/6. Đi nhanh mà va chạm 2 lần là mất sạch lợi thế. Do đó, triết lý thiết kế của nhóm là: 'Chính xác tuyệt đối và an toàn là số 1, tốc độ là số 2'. Thân xe được thiết kế siêu gọn 9.3 x 8.2 cm — nhỏ hơn nhiều so với quy định 15 x 10 cm của ban tổ chức — giúp xe dễ dàng luồn lách qua các khe hẹp chỉ 18 cm.",
        "actions": "Chỉ vào bảng điểm (+170, +15, +40, -5, -10) và kích thước xe 9.3 x 8.2 cm.",
        "pitfall": "Kích thước quy định là 15 x 10 cm theo văn bản luật mới nhất ngày 12/10 (trước đây ghi nhầm 15x15 cm)."
    },
    {
        "num": 6,
        "title": "Vì Sao Chọn Những Linh Kiện Này?",
        "speaker": "Thế",
        "time": "45 giây",
        "takeaway": "Tối ưu Tỷ số Hiệu năng / Chi phí và độ tin cậy phần cứng.",
        "script": "Từng linh kiện đều có lý do kỹ thuật rõ ràng: STM32F411 100 MHz có FPU phần cứng và Timer 32-bit phát PWM 20 kHz cực chuẩn; Driver DRV8833 dùng cầu H MOSFET nội trở chỉ 0.36 Ohm, sụt áp dưới 0.1V, không bị sụt 2V nóng rát như L298N cũ; Động cơ N20 1:30 kèm encoder 840 xung/vòng (0.12 mm/xung) điều khiển kín PI; 4 cảm biến VL53L0X đo khoảng cách bằng laser ToF 940 nm với nón hẹp 25°, không phụ thuộc màu sắc vật cản và không bị dội sóng từ vách như siêu âm; IMU MPU-6050 đo vận tốc góc gyro Z triệt tiêu trượt bánh; và BLE HM-10 UART 9600 baud ưu tiên ổn định tối đa, mất lệnh quá 500 ms xe tự dừng. Riêng 2 mắt dò line ITR1502 hiện chưa lắp do bị thất lạc; nhóm sẽ đo odometry trên sàn thật trước rồi mới quyết định có cần đặt mua lại hay không vì mô phỏng cho thấy ảnh hưởng không đáng kể.",
        "actions": "Lướt qua bảng so sánh các linh kiện, nhấn vào MCU, Driver, ToF và BLE HM-10.",
        "pitfall": "Thẳng thắn và minh bạch về tình trạng cảm biến ITR1502; nêu rõ tốc độ BLE HM-10 là 9600 baud."
    },
    {
        "num": 7,
        "title": "Sơ Đồ Khối Chức Năng",
        "speaker": "Thế",
        "time": "40 giây",
        "takeaway": "Cấu trúc 4 khối chuẩn kiến trúc nhúng, phân tách tín hiệu và công suất.",
        "script": "Hệ thống phân thành 4 khối chức năng khép kín: Khối Cảm biến & Tín hiệu vào thu thập khoảng cách ToF, góc nghiêng IMU, xung encoder và điện áp pin; Khối Xử lý trung tâm STM32F411 điều phối thuật toán FSM và định vị; Khối Chấp hành & Giao tiếp gồm driver DRV8833 kéo 2 motor N20 và BLE HM-10 gửi nhận dữ liệu với máy tính; Khối Nguồn phân tách 2 miền động lực và điều khiển qua kỹ thuật Star-Grounding.",
        "actions": "Chỉ theo luồng 4 khối từ Cảm nhận -> Xử lý -> Chấp hành và khối Nguồn bên dưới.",
        "pitfall": "Không đọc từng chân pinout nhỏ trên sơ đồ khối."
    },
    {
        "num": 8,
        "title": "Sơ Đồ Nguyên Lý - Các Cụm Phần Cứng Cốt Lõi",
        "speaker": "Thế",
        "time": "45 giây",
        "takeaway": "3 giải pháp bảo vệ phần cứng: Chống cắm ngược, dập xung motor, bus I2C.",
        "script": "Trên sơ đồ nguyên lý, nhóm giải quyết 3 bài toán phần cứng kinh điển: Thứ nhất, dùng P-MOSFET AO3401A chống cắm ngược cực pin với sụt áp chỉ 44 mV thay vì mất 0.45V như diode; Thứ hai, đặt tụ Low-ESR 100 uF song song 100 nF sát chân nguồn driver DRV8833 để dập xung ngược Back-EMF từ cuộn dây động cơ; Thứ ba, dùng trở kéo ngoài 4.7 kOhm chuẩn xác cho I2C 400 kHz, cùng 4 chân XSHUT PB12..PB15 tuần tự đổi địa chỉ 4 cảm biến ToF thành 0x30 đến 0x33.",
        "actions": "Chỉ vào 3 cụm đóng khung: Cụm Nguồn, Cụm Driver, Cụm Cảm biến ngoại vi.",
        "pitfall": "Nhấn mạnh trở kéo 4.7k và quy trình đổi địa chỉ XSHUT."
    },
    {
        "num": 9,
        "title": "Preview Mạch PCB Tích Hợp ALL in 1",
        "speaker": "Thế",
        "time": "35 giây",
        "takeaway": "Bo mạch 2 lớp 9.3 x 8.2 cm trên KiCad 10, mass liền khối >5100 mm², 100% pass DRC.",
        "script": "Toàn bộ hệ thống được tích hợp trên một bo mạch PCB 2 lớp duy nhất kích thước 9.3 x 8.2 cm thiết kế trên phần mềm KiCad. Mặt trên bố trí kit vi điều khiển cắm header, driver và các cổng cắm module; mặt dưới phủ đồng mass công suất liền khối với diện tích hơn 5100 mm². Mạch đã vượt qua 100% kiểm tra DRC với 0 lỗi kết nối và 0 lỗi khoảng cách. Thiết kế All-in-One giúp xe loại bỏ hoàn toàn tình trạng lỏng dây cắm khi rung lắc.",
        "actions": "Khoanh vào 2 mặt bo mạch trên slide; giơ bo mạch PCB thật trước camera nếu có.",
        "pitfall": "Nhấn mạnh diện tích mass liền khối giúp chống nhiễu tuyệt đối."
    },
    {
        "num": 10,
        "title": "Cơ Cấu Gá N20 In 3D & Tiêu Cự Quang Học",
        "speaker": "Thế",
        "time": "45 giây",
        "takeaway": "Thiết kế DFM in 3D: Khóa cứng trục motor và căn chuẩn tiêu cự 2.4 mm.",
        "script": "Đây là điểm sáng cơ khí của nhóm: Chúng em tự thiết kế in 3D cụm gá motor N20 bằng nhựa PETG gồm gá kẹp trên và miếng lót đáy. Gá kẹp có hốc lục giác âm giữ chặt đai ốc M2 chống tuột ren khi đảo chiều. Miếng lót dày đúng 6.0 mm nâng động cơ, hạ đáy bo mạch xuống cách sàn 3.9 mm. Nhờ đó, vị trí cảm biến quang học mặt đáy được căn đúng tiêu cự vàng 2.4 mm tới mặt sàn — khoảng cách đạt độ nhạy cực đại SNR theo datasheet của cảm biến.",
        "actions": "Giơ cụm gá in 3D N20 trước camera; chỉ vào con số tiêu cự 2.4 mm.",
        "pitfall": "Khẳng định vật liệu PETG chịu va đập và chịu nhiệt tốt hơn PLA thông thường."
    },
    {
        "num": 11,
        "title": "Phần 2: Nguyên Lý Hệ Thống",
        "speaker": "Hưng (Phần cứng / Nguồn)",
        "time": "10 giây",
        "takeaway": "Chuyển tiếp sang phần nguyên lý điện tử và phân tách nguồn.",
        "script": "Sau đây, em xin phép trình bày Phần 2: Nguyên lý phân tách nguồn và điều khiển động lực của hệ thống.",
        "actions": "Chuyển giao quyền phát biểu cho Hưng.",
        "pitfall": "Chuyển tiếp nhanh, dứt khoát."
    },
    {
        "num": 12,
        "title": "Tách Nhánh Động Lực Và Logic (Star-Grounding)",
        "speaker": "Hưng",
        "time": "50 giây",
        "takeaway": "Phân 3 nhánh độc lập và Star-Grounding triệt tiêu sụt áp Brown-out.",
        "script": "Robot dùng một viên pin LiPo 2S 7.4–8.4V duy nhất nhưng chia thành 3 nhánh hoàn toàn độc lập: Nhánh 1 cấp trực tiếp cho DRV8833 kéo động cơ mang dòng lớn; Nhánh 2 hạ áp qua mạch Buck MP1584 hiệu suất 92% xuống 5V cấp Black Pill và BLE HM-10, sau đó qua LDO nội trên kit xuống 3.3V cấp cho STM32, ToF và IMU; Nhánh 3 qua cầu phân áp 100k/33k đưa về PA4 để cảnh báo pin yếu dưới 6.6V và bù PWM. Kỹ thuật Star-Grounding quy tụ 2 miền mass về duy nhất cực âm pin, triệt tiêu hoàn toàn hiện tượng sụt mass gây reset chip khi khởi động động cơ.",
        "actions": "Chỉ theo 3 nhánh từ viên pin LiPo và điểm quy tụ Star-Grounding.",
        "pitfall": "Nêu rõ mạch hạ áp 2 tầng: Buck 5V hiệu suất cao, LDO 3.3V lọc phẳng nhiễu."
    },
    {
        "num": 13,
        "title": "Tín Hiệu Vào Của Hệ Thống (GPIO Pinout)",
        "speaker": "Hưng",
        "time": "40 giây",
        "takeaway": "Khai thác tối ưu tài nguyên ngoại vi STM32F411 Black Pill.",
        "script": "Hệ thống vận hành theo chu trình Cảm nhận - Xử lý - Hành động với bảng chân GPIO được tính toán chặt chẽ: ADC PA4 đo điện áp pin (chân PB0, PB1 dự phòng cho mắt dò line); 4 chân Timer PA6, PA7 và PB6, PB7 đọc 2 encoder chế độ 4x phần cứng; chân nút bấm PB5 (SW3 đo được 3.14V khi nhả) dùng xuất phát xe; ngắt EXTI PC13 nhận cờ dữ liệu mới từ IMU; PB8, PB9 làm bus I2C chung 400 kHz; và PA10 nhận lệnh điều khiển từ module BLE HM-10.",
        "actions": "Lướt qua 3 nhóm màu: Cảm nhận, Xử lý, Hành động trên slide.",
        "pitfall": "Chỉ nêu các chân quan trọng, không đọc toàn bộ bảng."
    },
    {
        "num": 14,
        "title": "Lựa Chọn Giao Thức Truyền Thông",
        "speaker": "Hưng",
        "time": "45 giây",
        "takeaway": "Lý do chọn I2C và UART thay vì SPI: Tiết kiệm chân và đáp ứng tối đa độ ổn định.",
        "script": "Nhóm cân nhắc kỹ giữa các chuẩn giao tiếp: Chúng em dùng I2C cho toàn bộ 5 module cảm biến (4 ToF + IMU) vì chỉ tốn đúng 2 chân PB8 và PB9, trong khi nếu dùng SPI sẽ tốn tới 8 chân do cần thêm 5 chân CS chọn chip. Tốc độ 400 kHz của I2C hoàn toàn đáp ứng chu kỳ lấy mẫu 50 Hz của ToF. Với Bluetooth, nhóm chọn UART 9600 baud nối module BLE HM-10 qua PA9, PA10: tốc độ 9600 baud là mặc định của nhà sản xuất, giúp đường truyền không dây đạt độ ổn định và tỷ lệ lỗi bit cực thấp; lệnh 30 Hz và telemetry 10 Hz chỉ chiếm dưới 30% băng thông. Dữ liệu nhận bằng ngắt không làm chậm chương trình chính.",
        "actions": "Chỉ vào bảng so sánh I2C vs UART và cột giải thích 'Vì sao không dùng SPI'.",
        "pitfall": "Nhấn mạnh 9600 baud là lựa chọn có chủ đích để ưu tiên độ ổn định liên kết BLE."
    },
    {
        "num": 15,
        "title": "Điều Hướng Motor & Động Học Vi Sai",
        "speaker": "Hưng",
        "time": "45 giây",
        "takeaway": "Mô hình động học vi sai phân tách vận tốc dài và tốc độ góc, 4 chế độ cầu H.",
        "script": "Xe chuyển động theo nguyên lý vi sai 2 bánh với vệt bánh L = 7.2 cm. Vận tốc đặt của bánh trái và bánh phải được tính toán theo công thức giải tích: v_L, v_R = v -/+ (omega * L) / 2. Vi điều khiển xuất 5 tín hiệu điều khiển: PA0..PA3 phát PWM TIM2 20 kHz, PA5 kích chân nSLEEP bật/tắt driver chống rò pin. Cầu H DRV8833 vận hành 4 chế độ: Tiến thẳng, Ôm cua vi sai, Quay tại chỗ khi đảo cực đối xứng, và Phanh khẩn cấp Active Brake bằng cách kích mức 1/1 hai van để ngắn mạch cuộn dây động cơ, dừng xe đứng bánh tức thời.",
        "actions": "Chỉ vào công thức vi sai và hàng 'Phanh khẩn cấp' (Active Brake 1/1).",
        "pitfall": "Nhắc chế độ hãm chủ động ngắn mạch cuộn dây giúp triệt tiêu quán tính trôi."
    },
    {
        "num": 16,
        "title": "Thay Đổi Xung PWM Điều Khiển Motor",
        "speaker": "Hưng",
        "time": "45 giây",
        "takeaway": "Tần số 20 kHz siêu âm không rít và thuật toán bù sụt áp pin thời gian thực.",
        "script": "Hệ thống PWM được cấu hình trên Timer 2 với clock 100 MHz, PSC = 0, ARR = 4999, sinh ra tần số băm xung đúng 20 kHz. Tần số này vượt ngưỡng nghe của tai người giúp xe chạy êm, đồng thời giảm gợn sóng dòng điện cuộn dây. Điểm đặc sắc là thuật toán bù sụt áp pin thời gian thực: Điện áp hiệu dụng tỷ lệ với Duty cycle và điện áp pin. Bộ điều khiển đo điện áp pin qua PA4 và tự động tính lại giá trị nạp thanh ghi CCR = 5000 * (u(k) / V_pin). Khi pin sụt từ 8.4V xuống 7.0V, CCR tự tăng để điện áp đặt lên motor không đổi, giữ đúng vận tốc 28 cm/s trong suốt bài thi.",
        "actions": "Chỉ vào đồ thị chu kỳ xung T = 50 us và công thức tính CCR bù áp pin.",
        "pitfall": "Khẳng định bù sụt áp pin giúp xe duy trì lực kéo ổn định cả lúc pin vơi."
    },
    {
        "num": 17,
        "title": "Phần 3: Lập Trình Firmware",
        "speaker": "Đức (Phần mềm / Điều khiển)",
        "time": "10 giây",
        "takeaway": "Chuyển tiếp sang phần kiến trúc firmware và giải thuật điều khiển.",
        "script": "Sau đây, em xin phép trình bày Phần 3: Kiến trúc Firmware thời gian thực và Giải thuật né vật cản.",
        "actions": "Chuyển giao quyền phát biểu cho Đức.",
        "pitfall": "Chuyển tiếp nhanh, dứt khoát."
    },
    {
        "num": 18,
        "title": "Kiến Trúc Hệ Thống Tổng Thể",
        "speaker": "Đức",
        "time": "50 giây",
        "takeaway": "Phân chia rõ ràng: PC giữ giao diện và trọng tài, STM32 giữ điều khiển thời gian thực cứng.",
        "script": "Kiến trúc hệ thống được phân định rõ ràng giữa máy tính và vi điều khiển: Người vận hành điều khiển qua tay cầm Xbox 360 đọc ở tần số 60 Hz; ứng dụng Desktop Hub viết bằng Python đóng vai trò trọng tài lệnh, hiển thị giao diện và gửi lệnh $RUN. Lệnh được truyền qua BLE HM-10 ở 9600 baud với chu kỳ 30 Hz (khung 8 byte có CRC-8), và xe gửi lại telemetry 10 Hz (khung 17 byte). Trên xe, STM32F411 100 MHz làm chủ hoàn toàn các tác vụ thời gian thực: FSM và định vị chạy 100 Hz ở main loop, Odometry chạy 1 kHz trong ngắt TIM10, PI động cơ chạy 200 Hz, và giải thuật A* chạy bằng bộ nhớ RAM tĩnh. Hệ thống an toàn đa tầng: bấm nút B trên tay cầm là dừng khẩn tức thì, mất lệnh BLE quá 500 ms xe tự phanh, và Watchdog IWDG 200 ms chống treo chip.",
        "actions": "Chỉ theo luồng dữ liệu 2 chiều giữa PC (Hub) và Vi điều khiển (STM32).",
        "pitfall": "Nhấn mạnh cơ chế an toàn mất kết nối 500 ms xe tự dừng."
    },
    {
        "num": 19,
        "title": "Kiến Trúc Phần Mềm 5 Tầng",
        "speaker": "Đức",
        "time": "45 giây",
        "takeaway": "5 tầng phân lớp rành mạch, kỷ luật Zero-Heap, an toàn thời gian thực.",
        "script": "Phần mềm được thiết kế 5 tầng phân cấp rõ rệt: Tầng 5 - FSM App xử lý máy trạng thái và giao thức lệnh; Tầng 4 - A* Replanner viết bằng C++17 không heap với hàng đợi Dial để tìm đường mới khi bị chặn; Tầng 3 - Navigation tính toán Golden path và Pure Pursuit; Tầng 2 - Core Real-time chạy nhịp ngắt 1 kHz tính Odometry và PI động cơ; Tầng 1 - BSP và Drivers giao tiếp trực tiếp với thanh ghi phần cứng. Firmware tuân thủ kỷ luật nhúng tuyệt đối: không sử dụng malloc hay heap, toàn bộ biến cấp phát tĩnh trong Flash 52.9 KB (10.1%) và RAM tĩnh 45.2 KB (34.5%), bảo đảm hệ thống không bao giờ bị phân mảnh bộ nhớ.",
        "actions": "Dùng con trỏ lướt từ Tầng 1 lên Tầng 5 trên slide.",
        "pitfall": "Nhấn mạnh ranh giới extern 'C' nav_bridge kết nối C và C++17."
    },
    {
        "num": 20,
        "title": "Máy Trạng Thái Điều Khiển Lượt Thi",
        "speaker": "Đức",
        "time": "50 giây",
        "takeaway": "FSM 7 trạng thái quản lý toàn diện lượt thi, kết hợp Polling và Ngắt.",
        "script": "Toàn bộ vòng đời hoạt động của robot được quản lý bởi máy trạng thái 7 state trong app_fsm.c: Tại ARMED, xe đứng yên tự hiệu chuẩn bias gyro; khi nhận lệnh xuất phát, xe vào START_DELAY chờ 1.5 giây để ổn định rồi chuyển sang RUN bám đường và né vật cản; qua đích chuyển sang FINISHED. Ở Lượt 1, xe chuyển sang MANUAL để lái tay bằng tay cầm Xbox. Nếu gặp sự cố hoặc dừng khẩn cấp, FSM lập tức chuyển về RECOVERY để ngắt động cơ an toàn. Các tác vụ được phân bổ khoa học: vòng lặp chính polling đọc lệnh Hub và đọc cảm biến ToF/IMU, trong khi ngắt TIM10 1 kHz tính odometry và ngắt USART nhận lệnh độc lập.",
        "actions": "Chỉ theo các mũi tên chuyển trạng thái ARMED -> START_DELAY -> RUN -> FINISHED/RECOVERY/MANUAL.",
        "pitfall": "Giải thích trễ 1.5s giúp xe đứng yên hoàn toàn trước khi tăng tốc."
    },
    {
        "num": 21,
        "title": "Micromouse Né Vật Cản Hiệu Quả Như Thế Nào?",
        "speaker": "Đức",
        "time": "55 giây",
        "takeaway": "Tư duy phân chia tác vụ thông minh: PC tối ưu toàn cục, MCU bám đường và phản ứng tức thời.",
        "script": "Nhóm nhận thấy bài toán không phải là dò toàn bộ mê cung chưa biết. Vị trí 17 vật cản tĩnh đã có sẵn trong luật, nên phần tính toán nặng được thực hiện trước trên PC: thuật toán chia lưới 1 cm, tối ưu đường đi bằng Floodfill/A*, làm mượt góc bo bán kính 6 cm (String-Pulling) và sinh sẵn các nhánh đường vòng cho 4 vị trí ngẫu nhiên, lưu vào bảng golden_path_data.c trong Flash. Khi xe chạy trên sa bàn, STM32 chỉ chạy Pure Pursuit cực nhẹ để bám theo đường vàng ở vận tốc 28 cm/s. Cặp ToF chéo ±40° liên tục đo vách để bù sai số dạt. Khi 2 ToF trước phát hiện 3 mẫu liên tiếp có vật cản ngẫu nhiên ở cự ly 15–25 cm, xe đổi ngay sang nhánh đường vòng tính sẵn; nếu nhánh này vẫn bị chặn thì bộ tìm đường A* trên chip mới được kích hoạt để tìm đường thoát.",
        "actions": "Chỉ vào 2 cột phân chia: TRƯỚC KHI CHẠY (trên PC) và KHI CHẠY (trên STM32).",
        "pitfall": "Nhấn mạnh ToF chéo góc ±40° đo thành tường để căn tâm đường chạy."
    },
    {
        "num": 22,
        "title": "Interrupt Và Polling",
        "speaker": "Đức",
        "time": "50 giây",
        "takeaway": "Phân cấp ưu tiên NVIC chuẩn công nghiệp: Ngắt phục vụ an toàn, Polling chống treo bus.",
        "script": "Đây là thiết kế sống còn về an toàn hệ thống nhúng: Ngắt Analog Watchdog của ADC được gán ưu tiên 0 (cao nhất) để phanh khẩn cấp ngay khi phát hiện vạch sàn (hiện trạng: chưa kích hoạt vì chưa lắp mắt ITR1502); Ngắt TIM10 có ưu tiên 1 chạy Odometry 1 kHz và PI động cơ 200 Hz để đảm bảo chu kỳ lấy mẫu cực kỳ đều đặn; Ngắt USART1 ưu tiên 3 nhận từng byte lệnh vào ring buffer không làm mất ký tự; Ngắt EXTI13 ưu tiên 4 chỉ bật cờ báo có mẫu IMU mới. Ngược lại, việc giao tiếp I2C với 4 ToF và IMU được đưa vào Polling ở vòng lặp chính, vì nếu đưa I2C vào trong ngắt, chỉ cần bus bị treo là CPU sẽ bị kẹt vĩnh viễn và mất toàn bộ khả năng phanh bảo vệ xe.",
        "actions": "Chỉ vào bảng phân cấp ưu tiên ngắt, nhấn mạnh cột 'Lý do kỹ thuật'.",
        "pitfall": "Giải thích rành mạch tại sao I2C dùng Polling thay vì Interrupt."
    },
    {
        "num": 23,
        "title": "Nhịp Thời Gian Đa Chu Kỳ (Timing Diagram)",
        "speaker": "Đức",
        "time": "45 giây",
        "takeaway": "Khung thời gian 20 ms chia 5 nhịp chuẩn xác, không chặn CPU.",
        "script": "Trên slide là biểu đồ phân bổ thời gian thực thi của CPU 100 MHz trong khung chuẩn 20 ms: Nhịp ngắt 1 kHz thực thi Odometry chỉ chiếm dưới 350 micro-giây (giám sát trực tiếp qua bộ đếm DWT); Nhịp 200 Hz tính PI động cơ và bù sụt áp pin; Nhịp 100 Hz ở main loop chạy thuật toán dẫn đường Pure Pursuit và FSM; Nhịp 10 Hz gửi telemetry về máy tính. Trong hàm ngắt tuyệt đối không chứa lệnh I2C và không gọi hàm delay. Lệnh điều khiển gửi từ máy tính với nhịp 30 Hz; nếu mất lệnh quá 500 ms, xe sẽ tự động phanh dừng an toàn.",
        "actions": "Chỉ vào các vạch thời gian 0 ms, 5 ms, 10 ms, 15 ms, 20 ms trên biểu đồ nhịp.",
        "pitfall": "Nêu rõ DWT cycle counter là công cụ đo đạc thời gian thực thi trên chip."
    },
    {
        "num": 24,
        "title": "Phần 4: Mô Phỏng Và Kiểm Thử",
        "speaker": "Thế",
        "time": "10 giây",
        "takeaway": "Chuyển tiếp sang phần kết quả thực nghiệm và lộ trình hoàn thiện.",
        "script": "Sau đây, nhóm xin báo cáo kết quả kiểm chứng hệ thống trên môi trường mô phỏng và kế hoạch thử nghiệm thực tế.",
        "actions": "Chuyển slide sang phần kết quả.",
        "pitfall": "Tự tin khẳng định mô phỏng chạy bằng mã nguồn C thật của xe."
    },
    {
        "num": 25,
        "title": "Kết Quả Kiểm Thử",
        "speaker": "Thế / Đức",
        "time": "50 giây",
        "takeaway": "host_sim đạt 12/12 kịch bản lỗi, mô phỏng Python 4/4 vị trí về đích, Monte Carlo 158/160.",
        "script": "Nhóm đã xây dựng chương trình host_sim biên dịch chính xác các file mã nguồn C của firmware trên PC với đầy đủ 17 vật cản tĩnh. Chúng em thiết lập ma trận kiểm thử đạt 12/12 kịch bản lỗi khắc nghiệt: trượt bánh 20%, lệch motor 10%, trôi bias gyro, ToF mất 3 mẫu, lệch xuất phát và gyro hỏng; trong đó 10 kịch bản về đích an toàn và 2 kịch bản dừng an toàn bằng ToF. Trên mô phỏng Python, cả 4/4 vị trí vật cản ngẫu nhiên đều về đích. Kiểm thử Monte Carlo 40 lượt mỗi vị trí đạt 158/160 lượt về đích và 143/160 lượt chạy sạch. Kể cả khi vật cản tĩnh xê dịch ±2 cm, xe vẫn giữ khoảng cách an toàn. Trên xe thật, nhóm đang tiến hành lái tay bằng tay cầm và chuẩn bị đo đạc odometry trên sàn.",
        "actions": "Chỉ vào 2 con số nổi bật: 12/12 kịch bản host_sim và 4/4 vị trí mô phỏng Python.",
        "pitfall": "Con số chuẩn của test matrix host_sim là 12/12 kịch bản (10 về đích, 2 dừng an toàn ToF)."
    },
    {
        "num": 26,
        "title": "Hiện Trạng Và Định Hướng",
        "speaker": "Thế",
        "time": "45 giây",
        "takeaway": "Minh bạch tiến độ: phần cứng và mô phỏng đã xong, đang thử nghiệm xe thật.",
        "script": "Nhìn lại hiện trạng dự án: Nhóm ĐÃ XONG việc lắp ráp hoàn thiện bo mạch, nguồn, động cơ N20, cảm biến ToF, IMU; kiểm chứng 12/12 test matrix trên PC và kết nối Desktop Hub qua BLE HM-10. Nhóm ĐANG LÀM: lái tay bằng tay cầm Xbox 360, tinh chỉnh PI tốc độ và odometry trên sàn sa bàn thật, và thử nghiệm bám đường tự động theo golden path. Việc SẮP TỚI là đo đạc odometry thực tế (chạy thẳng 1 m, quay 360 độ, kiểm tra trôi gyro), từ đó đưa ra quyết định có cần mua và lắp lại cảm biến ITR1502 hay không. Nguyên tắc của nhóm là: mọi thông số phải được đo kiểm trên xe thật trước khi chốt số liệu.",
        "actions": "Chỉ vào 3 cột: Đã xong, Đang làm, Sắp tới trên slide.",
        "pitfall": "Nêu rõ quan điểm kỹ thuật về cảm biến ITR1502 dựa trên số liệu odometry thực nghiệm."
    },
    {
        "num": 27,
        "title": "Kế Hoạch Đến Ngày Thi & Quản Trị Rủi Ro",
        "speaker": "Thế",
        "time": "45 giây",
        "takeaway": "6 bước lộ trình rõ ràng và 4 kịch bản dự phòng rủi ro thực tế.",
        "script": "Lộ trình từ nay đến ngày thi đấu chính thức gồm 6 bước cụ thể: Bước 1 - Lái tay bằng tay cầm Xbox qua Desktop Hub và BLE HM-10; Bước 2 - Chỉnh PI tốc độ và kiểm tra odometry trên sàn thật; Bước 3 - Chạy tự động theo golden path; Bước 4 - Né vật ngẫu nhiên ở cả 4 vị trí; Bước 5 - Đo odometry và quyết định lắp ITR1502; Bước 6 - Ngày thi: Lượt 1 lái tay đo vị trí vật cản, Lượt 2 xe tự chạy tính điểm. Bốn rủi ro lớn nhất (mất kết nối BLE, nhiễu đường truyền, ra vạch, vật cản bất ngờ) đều đã có kịch bản xử lý tự động trong firmware.",
        "actions": "Chỉ vào trục tiến độ 6 bước và 4 kịch bản đối phó rủi ro ở chân slide.",
        "pitfall": "Khẳng định nhóm làm chủ toàn bộ các khâu kỹ thuật và bám sát tiến độ đề ra."
    },
    {
        "num": 28,
        "title": "Thank you Very Much! (Hỏi Đáp & Phản Biện)",
        "speaker": "Cả nhóm",
        "time": "20 giây",
        "takeaway": "Lời cảm ơn trang trọng, sẵn sàng bước vào phần phản biện hỏi đáp.",
        "script": "Trên đây là toàn bộ báo cáo tiến độ giữa kỳ của Nhóm 16. Chúng em xin chân thành cảm ơn thầy cô trong hội đồng và các bạn đã chú ý lắng nghe. Rất mong nhận được những nhận xét, góp ý quý báu của thầy cô để nhóm hoàn thiện robot tốt nhất. Nhóm em xin sẵn sàng bước vào phần hỏi đáp và phản biện ạ!",
        "actions": "Cả 3 thành viên bật camera, mỉm cười tự tin, chào hội đồng.",
        "pitfall": "Giữ phong thái tự tin, chuyên nghiệp."
    }
]

print("Data arrays defined.")

QA_ITEMS = [
    {
        "num": 1,
        "category": "Cơ khí & Quang học",
        "q": "Tại sao nhóm lại thiết kế miếng lót dày đúng 6.0 mm mà không phải kích thước khác? Con số 2.4 mm có ý nghĩa gì?",
        "a": """Dạ thưa thầy, chiều dày miếng lót 6.0 mm được tính toán ngược từ đặc tính quang học của cảm biến dò line Everlight ITR1502:
1. Bán kính bánh xe Pololu là R = 16.0 mm (tiếp địa tại Z = 0). Tâm trục motor N20 được nâng lên cao độ Z = 16.0 mm.
2. Khi dùng miếng lót 6.0 mm đặt trên mặt bo mạch PCB dày 1.6 mm, cao độ mặt đáy của PCB được cố định chính xác ở mức Z = 3.9 mm.
3. Cảm biến ITR1502 hàn ở mặt đáy có chiều cao cơ học 1.5 mm. Khoảng cách từ thấu kính quang học xuống mặt sàn thi đấu sẽ đạt đúng:
   d = 3.9 - 1.5 = 2.4 mm.
Theo datasheet nhà sản xuất, dải làm việc tối ưu của ITR1502 là 1.5 - 3.5 mm và đạt độ nhạy cực đại (Peak Sensitivity / Tỷ số SNR lớn nhất) chính xác tại 2.4 mm. Miếng lót 6.0 mm giúp cố định mắt đọc ở đúng điểm làm việc hoàn hảo nhất, triệt tiêu nguy cơ đọc sai do ánh sáng môi trường. Hiện tại 2 mắt ITR1502 bị thất lạc chưa hàn lên bo, nhưng toàn bộ cơ cấu cơ khí và tiêu cự 2.4 mm đã được chuẩn hóa sẵn sàng trên xe.""",
        "ref": "hardware/3dmodels/N20_Spacer_6mm.step, Mircomouse.kicad_pcb"
    },
    {
        "num": 2,
        "category": "Cơ khí chính xác",
        "q": "Gá in 3D của nhóm dùng công nghệ gì, vật liệu gì? Có sợ bị gãy hoặc rung rơ khi xe phanh khẩn cấp không?",
        "a": """Dạ thưa thầy, gá N20 được in bằng công nghệ FDM độ phân giải 0.12 mm với vật liệu nhựa PETG (hoặc in SLA nhựa Tough Resin). Nhóm chọn PETG vì có độ bền va đập và chịu nhiệt độ cao hơn PLA, không bị biến dạng nhiệt khi vỏ hộp số motor nóng lên lúc chạy lâu. Thiết kế gá có 2 điểm chốt kỹ thuật:
1. Biên dạng lòng trong ôm khít 100% vỏ hộp số N20 (10 x 12 mm), có gờ khóa chống vặn xoắn trục khi đảo chiều motor.
2. Hai tai bắt ốc M2 được vát hốc lục giác âm giữ chết đai ốc M2 bên trong, chống tuột ren tuyệt đối khi xe rung lắc ở tần số cao.""",
        "ref": "N20_Gearbox_Bracket.stl"
    },
    {
        "num": 3,
        "category": "Động học cơ cấu",
        "q": "Khoảng cách từ tâm trục bánh xe tới mắt dò line là 4.87 cm có tác dụng gì về mặt động học?",
        "a": """Dạ, khoảng cách từ trục bánh tới mắt dò Delta X = 4.87 cm đóng vai trò là 'khoảng nhìn trước hình học' (Geometric Lookahead). Nếu đặt mắt đọc quá xa mũi (> 8 cm), khi xe quay vòng sẽ sinh ra sai số quét góc (Abbe error) làm xe nhận diện nhầm mép vạch lúc ôm cua. Ngược lại, nếu đặt mắt đọc quá gần bánh (< 2 cm), khi bánh chớm chạm vạch thì quán tính xe đã lao ra khỏi sàn thi đấu. Khoảng cách 4.87 cm kết hợp vận tốc 28 cm/s cho xe đúng 170 ms để phanh hãm ngược động cơ, dừng đứng bánh trước khi lốp xe kịp trượt ra khỏi biên sàn. Hiện tại cơ chế này tạm ngắt do chưa lắp ITR1502, xe bám vách an toàn bằng ToF và Odometry.""",
        "ref": "firmware/app/robot_config.h (#define NOSE_TO_AXLE_CM)"
    },
    {
        "num": 4,
        "category": "Cân bằng trọng tâm",
        "q": "Trọng tâm của xe được bố trí như thế nào? Xe có bị bốc đầu hoặc chúc mũi khi tăng tốc/phanh gấp không?",
        "a": """Dạ, xe sử dụng cấu hình 3 điểm tiếp địa: 2 bánh dẫn động phía trước và 1 bánh bi cầu (Caster ball) phía đuôi xe tại X = -2.0 cm. Pin LiPo 2S là linh kiện nặng nhất (khoảng 50g) được đặt lùi về phía sau trục bánh xe, đưa trọng tâm toàn xe (Center of Gravity) nằm lùi về sau trục bánh khoảng 1.2 cm. Thiết kế này giúp trọng lực luôn đè lên cả bánh dẫn động và bánh bi cầu, triệt tiêu hoàn toàn hiện tượng bốc đầu khi đề-pa và không bị chúc mũi khi kích hoạt phanh khẩn cấp.""",
        "ref": "sim/robot.py (kinematics & center of mass)"
    },
    {
        "num": 5,
        "category": "Bảo vệ nguồn",
        "q": "Tại sao dùng P-MOSFET AO3401A chống cắm ngược pin mà không dùng Diode Schottky thông thường?",
        "a": """Dạ thưa thầy, nếu dùng Diode (kể cả loại Schottky tốt nhất như SS34), độ sụt áp tối thiểu vẫn là 0.3 - 0.45 V. Ở dòng khởi động 1.5 A của 2 motor, diode tiêu tán công suất gần 0.7 W, tỏa nhiệt rất nóng và làm lãng phí dải điện áp hữu ích của pin LiPo. Trong khi đó, P-MOSFET AO3401A có nội trở dẫn R_ds(on) chỉ 44 mOhm, độ sụt áp tính toán chỉ là:
   Delta V = I x R_ds = 1.0 A x 0.044 Ohm = 44 mV.
Sụt áp chỉ 44 mV hầu như không làm nóng mạch và bảo toàn trọn vẹn mức điện áp đầu vào cho mạch hạ áp Buck MP1584.""",
        "ref": "hardware/Mircomouse.kicad_sch (Sheet 01_POWER)"
    },
    {
        "num": 6,
        "category": "Chống nhiễu sụt áp",
        "q": "Star-Grounding (Tiếp địa hình sao) là gì và tại sao mạch của em bắt buộc phải có?",
        "a": """Dạ, trên robot có 2 miền mass: Mass công suất (dòng lớn xung nhiễu từ động cơ và driver DRV8833) và Mass tín hiệu (vi điều khiển STM32, cảm biến ToF, IMU). Khi động cơ khởi động hoặc đảo chiều đột ngột, dòng cảm ứng lớn chạy qua đường mass chung sẽ tạo ra sụt áp Delta V = I x R_trace, làm nhảy điện thế đất của chip dẫn tới vi điều khiển bị sập nguồn (Brown-out Reset). Star-Grounding là kỹ thuật đi 2 đường mass riêng biệt trên bo mạch PCB 2 lớp và chỉ chụm lại đúng 1 điểm duy nhất tại cực âm của giắc cắm pin LiPo, ngăn chặn triệt để dòng nhiễu motor chạy qua mạch logic.""",
        "ref": "hardware/Mircomouse.kicad_pcb (Net Power_GND vs Logic_GND)"
    },
    {
        "num": 7,
        "category": "Giao tiếp I2C",
        "q": "Cả 4 cảm biến VL53L0X đều có địa chỉ mặc định là 0x29, làm sao em cắm chung 1 bus I2C mà không bị xung đột?",
        "a": """Dạ thưa thầy, nhóm sử dụng quy trình tuần tự hóa chân điều khiển nguồn phần cứng XSHUT (Power-up Sequencing):
1. Lúc khởi động, STM32 kéo cả 4 chân XSHUT (nối với PB12, PB13, PB14, PB15) xuống mức LOW để đưa cả 4 chip VL53L0X vào chế độ tắt nguồn phần cứng (Hardware Standby).
2. Vi điều khiển kích chân XSHUT của cảm biến 1 lên HIGH, chip khởi động với địa chỉ mặc định 0x29. STM32 phát lệnh ghi vào thanh ghi I2C_SLAVE__DEVICE_ADDRESS đổi địa chỉ nó thành 0x30.
3. Tiếp tục lặp lại: bật XSHUT cảm biến 2 -> đổi thành 0x31; bật cảm biến 3 -> đổi thành 0x32; bật cảm biến 4 -> đổi thành 0x33.
Sau quy trình này, cả 4 cảm biến có 4 địa chỉ riêng biệt (0x30, 0x31, 0x32, 0x33) và giao tiếp độc lập trên cùng 1 bus I2C1.""",
        "ref": "firmware/drivers/vl53l0x.c (vl53l0x_init_all())"
    },
    {
        "num": 8,
        "category": "Tần số & Kéo Bus",
        "q": "Tại sao nhóm chọn điện trở kéo I2C là 4.7 kOhm? Nếu chọn 10 kOhm hoặc 1 kOhm thì có vấn đề gì?",
        "a": """Dạ, việc chọn 4.7 kOhm dựa trên tiêu chuẩn I2C Fast-mode 400 kHz:
- Tổng điện dung ký sinh của đường mạch PCB và 5 chân cảm biến là C_bus khoảng 30 - 40 pF.
- Nếu chọn trở kéo quá lớn (10 kOhm): Hằng số thời gian RC quá lớn (tau = R x C), sườn lên của xung bị lài (Rise time > 300 ns), vi điều khiển không nhận diện được mức 1 ở tần số 400 kHz, gây lỗi mất bit hoặc bus hang.
- Nếu chọn trở kéo quá nhỏ (1 kOhm): Dòng chìm I_OL khi chip kéo bus xuống mức 0 vượt quá giới hạn an toàn 3 mA của chân STM32, làm mức điện áp LOW (V_OL) bị đội lên cao hơn 0.4V, vi điều khiển không nhận diện được mức 0 hợp lệ và gây hao tổn năng lượng pin.
Do đó, 4.7 kOhm là giá trị tối ưu chuẩn công nghiệp cho bus I2C 400 kHz có 5 slave song song.""",
        "ref": "hardware/Mircomouse.kicad_sch (Sheet 02_SENSORS)"
    },
    {
        "num": 9,
        "category": "Driver động cơ",
        "q": "Driver DRV8833 có ưu điểm gì so với L298N và TB6612? Mạch có cần thêm Diode dập xung ngoài không?",
        "a": """Dạ thưa thầy, DRV8833 vượt trội hơn hẳn:
1. So với L298N: L298N dùng transistor BJT cổ điển, sụt áp trên cầu H lên tới 1.8 - 2.5 V. Với pin 7.4V, motor chỉ nhận được khoảng 5V và driver tỏa nhiệt cực lớn. DRV8833 dùng cấu trúc N-Channel DMOS có nội trở R_ds chỉ 360 mOhm, sụt áp dưới 0.1V, hiệu suất > 95% và hoàn toàn không cần gắn tản nhiệt nhôm.
2. So với TB6612: DRV8833 có dải điện áp thấp từ 2.7V (chống sập khi pin yếu), có bảo vệ quá dòng nội tích hợp (Overcurrent Protection 2.0A) tự ngắt khi kẹt motor, và bảo vệ quá nhiệt (Thermal Shutdown).
3. Về diode dập xung: Cấu trúc DMOS của DRV8833 đã tích hợp sẵn các Diode ký sinh nội (Body Diodes) chịu được dòng dập xung cảm ứng ngược (Back-EMF). Nhóm chỉ cần đặt 1 tụ Low-ESR 100 uF song song 100 nF sát chân VM là đủ lọc sạch nhiễu xung.""",
        "ref": "hardware/Mircomouse.kicad_sch (Sheet 03_ACTUATORS)"
    },
    {
        "num": 10,
        "category": "Đo áp pin & ADC SAR",
        "q": "Mạch đo điện áp pin dùng phân áp 100k / 33k đưa vào PA4. Trở kháng nguồn R_in khoảng 24.8 kOhm có làm sai lệch bộ chuyển đổi ADC SAR 12-bit không?",
        "a": """Dạ thưa thầy, tỉ lệ phân áp 100k / 33k chia điện áp pin tối đa 8.4V xuống mức:
   V_PA4 = 8.4V x [33 / (100 + 33)] = 2.08V, nằm gọn trong dải điện áp tham chiếu ADC 0 - 3.3V.
Về mặt trở kháng: Trở kháng Thevenin nhìn từ chân ADC là R_th = 100k // 33k = 24.8 kOhm. Theo Reference Manual RM0383 của STM32F411, để đạt độ phân giải 12-bit với R_th > 10 kOhm, tụ lấy mẫu nội C_ADC (khoảng 4 - 6 pF) cần thời gian sạc dài hơn. Nhóm xử lý triệt để bằng 2 biện pháp:
1. Phần cứng: Gắn song song với trở 33k một tụ gốm MLCC 100 nF. Tụ này đóng vai trò bể chứa điện tích (Charge Reservoir), cung cấp dòng nạp tức thì cho C_ADC mà không bị sụt áp.
2. Phần mềm: Cấu hình thời gian lấy mẫu ADC ở mức tối đa 480 chu kỳ clock ADC (T_sample = 480 / 12 MHz = 40 us), bảo đảm điện áp nạp đạt 99.99% trước khi bộ so sánh SAR chuyển đổi, sai số tuyệt đối dưới 0.5 LSB (~ 0.8 mV).""",
        "ref": "hardware/Mircomouse.kicad_sch, firmware/bsp/bsp_adc.c"
    },
    {
        "num": 11,
        "category": "Tần số PWM động cơ",
        "q": "Tại sao nhóm chọn tần số PWM động cơ là đúng 20 kHz mà không chọn 1 kHz, 5 kHz hay 50 kHz?",
        "a": """Dạ thưa thầy, việc chọn tần số PWM 20 kHz dựa trên 3 tiêu chí vật lý và điều khiển:
1. Triệt tiêu tiếng rít âm học (Acoustic Noise): Tần số < 20 kHz (như 1 kHz - 16 kHz) nằm trong dải thính giác người (20 Hz - 20 kHz). Cuộn dây động cơ sẽ rung cơ học phát ra tiếng rít chói tai rất khó chịu. Tần số 20 kHz vượt qua ngưỡng nghe, xe chạy êm ái hoàn toàn.
2. Giảm gợn sóng dòng điện (Current Ripple): Động cơ N20 có độ tự cảm nhỏ (L khoảng vài trăm uH). Tần số 20 kHz cho chu kỳ T = 50 us, đủ ngắn để dòng điện cuộn dây liên tục (Continuous Conduction Mode), mô-men xoắn sinh ra đều đặn, không bị giật cục ở tốc độ thấp.
3. Tổn hao đóng cắt MOSFET (Switching Loss): Nếu nâng lên > 40 - 50 kHz, tổn hao đóng cắt P_sw = f x E_sw trên các transistor MOSFET của DRV8833 sẽ tăng vọt, làm chip nóng rát và điện cảm cuộn dây cản trở dòng đạt đỉnh. Do đó, 20 kHz là điểm cân bằng kỹ thuật hoàn hảo.""",
        "ref": "firmware/bsp/bsp_tim.c (TIM2 PWM 20kHz configuration)"
    },
    {
        "num": 12,
        "category": "Transistor Q2 & Quang sàn",
        "q": "Tại sao nhóm lại dùng transistor MOSFET Q2 (chân PA8) để bật/tắt LED phát của cảm biến ITR1502 mà không nối thẳng lên nguồn 3.3V?",
        "a": """Dạ thưa thầy, việc dùng MOSFET Q2 điều khiển LED phát mang lại 2 lợi ích công nghệ cốt lõi:
1. Tiết kiệm năng lượng: Mỗi LED phát ITR1502 cần dòng 15 - 20 mA để phát quang mạnh. Hai mắt tiêu thụ liên tục 30 - 40 mA, gây nóng LDO 3.3V và hao pin. Bằng cách điều khiển xung, firmware chỉ kích PA8 mở MOSFET trong đúng 5 us ngay trước thời điểm ADC chuyển đổi, đọc xong ngắt ngay. Tỉ lệ bật/tắt (Duty cycle) chỉ khoảng 1%, giảm 99% lượng điện tiêu thụ của cụm mắt dò line.
2. Triệt tiêu nhiễu ánh sáng môi trường (Ambient Light Rejection / Đồng bộ pha): Firmware đọc điện áp quang sàn lúc LED tắt (V_ambient), sau đó bật LED và đọc lại (V_active). Giá trị thực sự của vạch trắng được tính bằng Delta V = V_active - V_ambient. Kỹ thuật này giúp robot loại bỏ hoàn toàn ảnh hưởng của đèn trần hội trường hay ánh sáng thay đổi bất ngờ trên sàn thi đấu.""",
        "ref": "hardware/Mircomouse.kicad_sch (Sheet 02_SENSORS)"
    },
    {
        "num": 13,
        "category": "ToF vs Sonar",
        "q": "Tại sao nhóm không sử dụng cảm biến siêu âm (Sonar / Ultrasonic như HC-SR04) cho dễ làm và rẻ tiền hơn, mà lại chọn mảng cảm biến Laser ToF VL53L0X?",
        "a": """Dạ thưa thầy cô, nhóm đã phân tích rất kỹ và nhận thấy cảm biến siêu âm bộc lộ 5 tử huyệt trên sa bàn Micromouse:
1. Góc chùm sóng (FoV) quá rộng (30° - 60°): Sóng âm dội vào mép tường lân cận tạo tiếng vang giả (Ghost echo), xe không thể 'nhìn xuyên' qua khe hẹp giữa 2 vật cản. ToF VL53L0X có khẩu độ nón hẹp 25° (mũi trước hướng góc ±10°, hông hướng góc ±40°), định vị vật cản chính xác từng mm.
2. Tốc độ lan truyền quá chậm (343 m/s): Đo 1m mất 6 ms cộng thời gian xả rung màng áp điện 25 - 30 ms/cảm biến. Bốn cảm biến siêu âm quét luân phiên mất gần 100 ms (tần số chỉ 10 Hz). Ở vận tốc 28 cm/s, xe đã lao đi gần 3 cm mới có 1 mẫu đo, gây trễ pha điều khiển PID. ToF đo bằng tốc độ ánh sáng (c = 3x10^8 m/s), tần số 50 Hz (20 ms) đọc đồng thời 4 cảm biến qua I2C Fast-mode 400 kHz.
3. Vùng mù cơ học: Siêu âm có vùng mù cố định 2 - 3 cm; dưới 3 cm hoàn toàn mù. ToF đo tuyến tính từ 3 cm đến 1.2 m.
4. Phản xạ gương ở góc xiên: Sóng âm gặp bề mặt xiên > 45° bị dội tuột ra ngoài, cảm biến báo vô cực và xe đâm vào tường. ToF dùng mảng SPAD nhạy từng photon tán xạ ngược bắt tốt ở mọi góc nghiêng.
5. Kích thước & Trọng lượng: 4 module HC-SR04 nặng tới 35g cồng kềnh, làm tăng mô-men quán tính quay J_z. ToF là vi mạch chip siêu nhỏ nặng chưa tới 1g.""",
        "ref": "firmware/app/sensor_hub.c, hardware/Mircomouse.kicad_sch"
    },
    {
        "num": 14,
        "category": "Giao tiếp Bluetooth",
        "q": "Tại sao nhóm chọn tốc độ BLE HM-10 là 9600 baud mà không dùng 115200 baud?",
        "a": """Dạ thưa thầy, việc chọn 9600 baud cho module BLE HM-10 là một quyết định kỹ thuật có chủ đích:
1. HM-10 xuất xưởng có firmware mặc định chạy ở 9600 baud. Giữ nguyên 9600 baud giúp loại bỏ rủi ro cấu hình AT command bị lệch baud rate hoặc mất cấu hình khi bật tắt nguồn.
2. BLE HM-10 là kênh điều khiển thời gian thực chính của xe (nhận lệnh lái tay Lượt 1, nút dừng khẩn cấp E-Stop từ Desktop Hub, gửi telemetry 10 Hz). Ở 9600 baud, tín hiệu xung vuông có sườn dốc chuẩn, tỷ lệ lỗi bit (Bit Error Rate - BER) thấp nhất và khả năng kháng nhiễu sóng cao nhất trong môi trường hội trường thi đấu đông người.
3. Tính toán băng thông thực tế:
   - Chiều nhận: Lệnh từ Hub tần số 30 Hz, mỗi khung 8 byte -> Lưu lượng = 240 byte/s.
   - Chiều phát: Telemetry gửi về Hub tần số 10 Hz, mỗi khung 17 byte -> Lưu lượng = 170 byte/s.
   - Tổng lưu lượng cả 2 chiều là 410 byte/s. Ở 9600 baud (tương đương 960 byte/s với khung 8N1), hệ thống chỉ chiếm khoảng 42% dung lượng đường truyền, hoàn toàn không bị nghẽn mà độ trễ nhận lệnh qua ngắt USART vẫn dưới 3 ms.""",
        "ref": "firmware/bsp/bsp_system.c, CHANGELOG.md"
    },
    {
        "num": 15,
        "category": "Kiến trúc lai C/C++",
        "q": "Tại sao firmware lại kết hợp C và C++? Viết C++ trên vi điều khiển STM32 có sợ bị tràn RAM, phân mảnh Heap hoặc làm chậm CPU không?",
        "a": """Dạ thưa thầy, nhóm áp dụng mô hình phân lớp rành mạch:
- Tầng C99 Bare-metal: Đảm nhiệm toàn bộ phần cứng thời gian thực cứng (Hard Real-Time): ngắt Timer 1 kHz tính Odometry, đọc ADC, phát xung PWM, và máy trạng thái FSM. Tầng này tối ưu mã máy ở mức từng chu kỳ xung clock.
- Tầng C++17 Embedded: Đảm nhiệm phần thuật toán tối ưu đường đi động (A* Grid Planner).
Về nỗi lo tràn RAM và phân mảnh Heap: Nhóm áp dụng kỷ luật Zero-Dynamic-Allocation tuyệt đối:
1. Cấm hoàn toàn malloc(), free(), new, delete. Toàn bộ cấu trúc hàng đợi Dial's Bucket Queue và bản đồ ô lưới được khai báo trong vùng nhớ tĩnh duy nhất union Scratch 35 KB đặt cố định tại BSS.
2. Biên dịch với các cờ cấm triệt để: -fno-exceptions, -fno-rtti, -fno-threadsafe-statics. Không sinh bảng ảo vtable phức tạp, kích thước nhị phân cực gọn (Flash 52.9 KB, RAM tĩnh 45.2 KB) và tốc độ thực thi tương đương 100% C thuần.""",
        "ref": "firmware/navigation/a_star_grid.hpp, nav_bridge.h"
    },
    {
        "num": 16,
        "category": "Phân cấp ưu tiên NVIC",
        "q": "Cấu hình ưu tiên ngắt NVIC (Priority Grouping) của hệ thống được tổ chức như thế nào? Làm sao chống xung đột dữ liệu (Torn Read) giữa ngắt 1 kHz và luồng chính?",
        "a": """Dạ thưa thầy, nhóm cấu hình NVIC theo chuẩn NVIC_PRIORITYGROUP_4 (toàn bộ 4 bit là Preemption Priority, 0 bit Subpriority):
- Mức 0 (Ưu tiên tuyệt đối): Ngắt bảo vệ khẩn cấp ADC Analog Watchdog (phanh khẩn cấp khi phát hiện đè vạch sàn; hiện tại chưa bật chờ lắp ITR1502).
- Mức 1: Ngắt Timer TIM10 chu kỳ 1 kHz (tính toán Odometry, nhịp 200 Hz PID động cơ, và cập nhật Safety Guard; thực thi < 350 µs).
- Mức 3: Ngắt truyền thông USART1 nhận lệnh từ BLE HM-10 ở 9600 baud.
- Mức 4: Ngắt ngoài EXTI13 từ chân INT của IMU MPU-6050 (chỉ bật cờ Data Ready).
Về chống lỗi Torn Read (đọc nửa chừng bị ngắt đè):
Các biến tọa độ nhiều word (như biến x, y, theta kiểu float hoặc uint64_t timestamp) chia sẻ giữa ngắt 1 kHz và vòng lặp chính đều được khai báo volatile và được bọc trong critical section sử dụng cặp macro:
   uint32_t primask = __get_PRIMASK();
   __disable_irq();
   /* Đọc nguyên tử dữ liệu tọa độ x, y, theta */
   __set_PRIMASK(primask);
Thời gian khóa ngắt này chỉ mất đúng 4 chu kỳ CPU (~40 ns), hoàn toàn không ảnh hưởng tới tính thời gian thực của hệ thống.""",
        "ref": "firmware/bsp/bsp_system.c, firmware/control/odometry.c"
    },
    {
        "num": 17,
        "category": "Kỷ luật phần cứng FPU",
        "q": "Làm sao nhóm chứng minh code C trên ARM Cortex-M4F không bị rơi vào bẫy 'Double Promotion' làm chậm CPU 20 - 50 lần?",
        "a": """Dạ thưa thầy, vi điều khiển STM32F411 có bộ tính toán dấu phẩy động phần cứng đơn chính xác (Single-Precision FPv4-SP-D16).
Nếu lập trình viên sơ suất viết hằng số không có hậu tố 'f' (ví dụ 0.5 thay vì 0.5f) hoặc gọi hàm sqrt() thay vì sqrtf(), trình biên dịch C sẽ tự động ép kiểu sang số thực kép (Double Promotion). Khi đó, CPU buộc phải gọi các hàm thư viện phần mềm mô phỏng (__aeabi_dmul, __aeabi_ddiv), làm thời gian thực thi 1 phép toán tăng vọt từ 1 chu kỳ lên tới 40 - 80 chu kỳ, phá vỡ ngân sách thời gian của ngắt 1 kHz.
Nhóm chứng minh sự kỷ luật bằng 2 rào chắn:
1. Biên dịch bắt buộc với cờ: -Wdouble-promotion -Werror -mfloat-abi=hard -mfpu=fpv4-sp-d16. Nếu xuất hiện bất kỳ hằng số hay hàm double nào, trình biên dịch sẽ lập tức báo lỗi và dừng biên dịch.
2. Toàn bộ các phép toán lượng giác trong pure_pursuit.c đều dùng biến thể 'f': sinf, cosf, atan2f, sqrtf, fabsf.""",
        "ref": "firmware/control/pure_pursuit.c, CMakeLists.txt"
    },
    {
        "num": 18,
        "category": "Chống treo bus I2C",
        "q": "Nếu 1 cảm biến ToF bị sốc tĩnh điện kéo chân SDA xuống mức 0 vĩnh viễn (I2C Bus Lockup), hệ thống làm thế nào để tự cứu mà không bị reset robot?",
        "a": """Dạ thưa thầy, đây là lỗi kinh điển khi giao tiếp I2C. Khi chip Slave bị nhiễu rơi vào giữa chừng byte truyền và giữ chặt chân SDA ở mức LOW, Master không thể phát điều kiện START hay STOP.
Nhóm đã cài đặt quy trình tự phục hồi Bus Recovery Routine:
1. Bọc mọi vòng lặp kiểm tra cờ phần cứng trong hàm có timeout (Deadline Timer 5 ms), cấm tuyệt đối viết while(I2C_GetFlagStatus() == RESET) vô hạn.
2. Nếu xảy ra lỗi hoặc timeout, hàm bsp_i2c_recover() được kích hoạt:
   - Tạm thời vô hiệu hóa ngoại vi I2C, chuyển chân SCL sang chế độ GPIO Output Open-Drain.
   - Phát chuỗi 9 xung clock giả trên chân SCL để ép chip Slave xả hết thanh ghi dịch và nhả đường SDA về mức HIGH.
   - Phát một xung STOP condition thủ công (kéo SDA LOW rồi SCL HIGH, rồi SDA HIGH).
   - Kích hoạt cờ Software Reset của STM32 để reset lại trạng thái máy I2C nội bộ và khởi tạo lại bus.
Hơn nữa, trong sensor_hub.c, ToF tự lùi lại 50 ms khi I2C lỗi thật để tránh nghẽn luồng xử lý.""",
        "ref": "firmware/bsp/bsp_i2c.c (bsp_i2c_recover()), sensor_hub.c"
    },
    {
        "num": 19,
        "category": "Ưu tiên ngắt vs Polling",
        "q": "Tại sao việc đọc cảm biến I2C lại đưa vào Polling thay vì dùng Ngắt (Interrupt)?",
        "a": """Dạ, việc đọc I2C của 4 cảm biến VL53L0X và IMU qua giao thức Polling trong vòng lặp chính (Super Loop) là quyết định có chủ đích:
1. Giao tiếp I2C ở 400 kHz truyền dữ liệu chặn CPU đến khi hoàn tất. Nếu đưa vào Interrupt sẽ chiếm dụng CPU quá lâu, làm nghẽn ngắt Timer TIM10 1 kHz của bộ điều khiển động cơ và Odometry. Nguy hiểm hơn, nếu bus I2C bị treo trong hàm ngắt, toàn bộ chip sẽ bị kẹt và mất luôn cả khả năng phanh bảo vệ xe.
2. Chu kỳ cập nhật dữ liệu của ToF là 20 ms (50 Hz), chậm hơn nhiều so với chu kỳ 1 ms của vòng lặp động cơ. Do đó, việc Polling trong Main Loop với tần số 50 Hz là hoàn toàn đủ đáp ứng và giữ cho ngắt Timer luôn nhẹ nhàng, bảo đảm tính xác định về thời gian (Deterministic).""",
        "ref": "firmware/app/app_fsm.c (app_loop() vs TIM10_IRQHandler())"
    },
    {
        "num": 20,
        "category": "Bù sụt áp pin PWM",
        "q": "Thuật toán bù sụt áp pin trong Timer PWM hoạt động như thế nào?",
        "a": """Dạ, pin LiPo 2S khi đầy là 8.4V, khi cạn là 7.0V. Nếu giữ nguyên duty cycle PWM, xe sẽ chạy nhanh lúc pin đầy và chậm dần khi pin yếu, làm sai lệch mô hình động học và kéo dài thời gian hoàn thành bài thi.
Trong hàm điều khiển động cơ, nhóm cài đặt thuật toán bù thuận điện áp (Feed-Forward Voltage Compensation):
   CCR = 5000 x (u(k) / V_pin_measured)
Điện áp pin thực tế V_pin_measured được đo liên tục qua PA4. Khi pin sụt từ 8.4V xuống 7.0V, hệ thống tự động tăng giá trị nạp thanh ghi CCR của TIM2 để điện áp hiệu dụng đặt lên cuộn dây motor luôn chính xác bằng mức u(k) mong muốn, giúp vận tốc xe luôn duy trì chuẩn xác 28 cm/s trong suốt lượt chạy.""",
        "ref": "firmware/control/control_task.c, firmware/bsp/bsp_tim.c"
    },
    {
        "num": 21,
        "category": "Đọc Encoder phần cứng",
        "q": "Timer TIM3 và TIM4 đọc Encoder theo chế độ nào? Có tốn tài nguyên xử lý của CPU không?",
        "a": """Dạ, TIM3 và TIM4 được cấu hình ở chế độ Encoder Mode phần cứng (đếm 4 sườn xung - 4x Quadrature Decoding) hoàn toàn bằng ngoại vi của STM32:
- Tín hiệu kênh A và kênh B nối thẳng vào chân phần cứng của Timer (PA6/PA7 cho TIM3, PB6/PB7 cho TIM4).
- Bộ đếm tự động tăng hoặc giảm dựa trên độ lệch pha 90 độ của 2 kênh mà không cần CPU can thiệp bất kỳ dòng lệnh nào. Với động cơ N20 1:30 có đĩa encoder 7 xung/kênh, qua giải mã 4x ta có 7 x 4 x 30 = 840 xung/vòng bánh, tương ứng độ phân giải 0.12 mm/xung.
- CPU chỉ tốn đúng 1 lệnh đọc thanh ghi TIMx->CNT ở chu kỳ 1 ms của bộ điều khiển Odometry, tải CPU tiêu tốn cho việc đọc Encoder thực tế là 0%.""",
        "ref": "firmware/bsp/bsp_encoder.c (bsp_encoder_init())"
    },
    {
        "num": 22,
        "category": "Kẹp tích phân Anti-Windup",
        "q": "Trong bộ điều khiển PID vận tốc động cơ, nhóm xử lý hiện tượng tích phân bão hòa (Integrator Windup) khi xe bị cản hoặc pin yếu như thế nào?",
        "a": """Dạ thưa thầy, khi động cơ bị cản hoặc ngõ ra PWM đã chạm trần 100% nhưng vận tốc vẫn chưa đạt tốc độ đặt, sai số tiếp tục cộng dồn vào khâu tích phân I làm I_term tăng vọt lên giá trị khổng lồ. Khi vật cản biến mất, xe sẽ bị vọt lố (Overshoot) mất kiểm soát và đâm va.
Nhóm áp dụng kỹ thuật Kẹp tích phân có điều kiện (Conditional Integration / Clamping):
1. Nếu ngõ ra bộ điều khiển đã bị bão hòa (|u| >= U_MAX) VÀ sai số e(t) có cùng dấu với ngõ ra u(t), thuật toán lập tức đóng băng không tích lũy thêm.
2. Đồng thời áp dụng hàm kẹp cứng giá trị tích phân: I_term = fmaxf(-I_MAX, fminf(I_term, I_MAX)). Kỹ thuật này bảo đảm hệ thống hồi đáp tức thì mà không hề bị vọt lố.""",
        "ref": "firmware/control/motor_pid.c (motor_pid_compute())"
    },
    {
        "num": 23,
        "category": "FSM Recovery & Kẹt xe",
        "q": "Nếu xe đang chạy mà bị nhấc lên khỏi sàn hoặc kẹt cứng thì máy trạng thái FSM xử lý như thế nào?",
        "a": """Dạ, FSM giám sát các điều kiện an toàn độc lập:
1. Phát hiện kẹt (Stall Detection): Nếu PWM xuất ra lớn liên tục nhưng Encoder đọc về vận tốc xấp xỉ 0 (tracker stalled), FSM lập tức chuyển sang STATE_RECOVERY: ngắt PWM, dừng động cơ và chờ can thiệp. Trong phiên bản firmware mới nhất, bug sai cờ stall ở lần chạy thứ hai đã được khắc phục hoàn toàn.
2. Dừng khẩn cấp từ Desktop Hub: Người vận hành có thể bấm nút B trên tay cầm Xbox 360 để E-Stop tức thì qua BLE HM-10.
3. Thoát khỏi RECOVERY: Bấm nút A trên tay cầm để nhả dừng khẩn, hoặc giữ nút SW3 trên xe 1.5 giây để đưa xe về ARMED sẵn sàng chạy tiếp.""",
        "ref": "firmware/app/app_fsm.c, CHANGELOG.md"
    },
    {
        "num": 24,
        "category": "Watchdog & Fail-safe",
        "q": "Nếu MCU bị treo do sốc tĩnh điện (ESD) hoặc kẹt thuật toán, xe có bị mất lái lao bừa không? Cơ chế bảo vệ phần cứng là gì?",
        "a": """Dạ thưa thầy, nhóm bảo vệ 2 tầng phần cứng tuyệt đối:
1. Independent Watchdog (IWDG): Sử dụng nguồn dao động nội độc lập LSI 32 kHz (hoàn toàn tách biệt khỏi xung nhịp chính HSE/HCLK). Thời gian timeout được cài đặt là ~200 ms. Lệnh nạp lại IWDG chỉ được gọi trong vòng lặp chính. Nếu MCU bị kẹt ở bất kỳ hàm nào quá 200 ms, IWDG sẽ cưỡng bức System Reset.
2. Chân nSLEEP của Driver DRV8833: Chân nSLEEP điều khiển từ PA5 được kéo xuống mass bằng điện trở kéo nội. Ngay khi MCU rơi vào trạng thái Reset, chân PA5 mất mức 1 trở về trạng thái thả nổi (Hi-Z), Driver DRV8833 lập tức rơi vào trạng thái Sleep ngắt điện toàn bộ cầu H. Động cơ tự do dừng bánh, bảo đảm robot không bao giờ bị kẹt ga lao bừa.
3. Bảo vệ mất kết nối: Nếu mất lệnh điều khiển từ Desktop Hub quá 500 ms, xe cũng tự động phanh dừng an toàn.""",
        "ref": "firmware/bsp/bsp_system.c, hardware/Mircomouse.kicad_sch"
    },
    {
        "num": 25,
        "category": "Cầu nối extern C",
        "q": "Cầu nối nav_bridge.h được thiết kế thế nào để đảm bảo code C++17 gọi xuống phần cứng C và ngược lại mà không bị lỗi Name Mangling hay rủi ro tương thích?",
        "a": """Dạ thưa thầy, nav_bridge.h tuân thủ nghiêm ngặt ranh giới tương thích nhị phân ABI (Application Binary Interface):
1. Mọi khai báo hàm dùng chung đều được bao bọc trong rào chắn extern 'C'.
2. Ranh giới dữ liệu thuần túy (POD - Plain Old Data): Dữ liệu truyền qua cầu nối chỉ là các mảng mộc (uint8_t[]), biến nguyên thủy căn chỉnh 4-byte, hoặc con trỏ buffer tĩnh. Tuyệt đối không truyền class C++, không con trỏ hàm ảo vtable, và không template qua ranh giới C.
3. Nhờ đó, file a_star_grid.cpp (C++17) và app_fsm.c (C99) liên kết nhị phân hoàn hảo qua trình liên kết arm-none-eabi-ld mà không gặp bất kỳ xung đột nào.""",
        "ref": "firmware/navigation/nav_bridge.h, nav_bridge.cpp"
    },
    {
        "num": 26,
        "category": "Chiến lược điều hướng",
        "q": "Tại sao nhóm không cho xe tự chạy thuật toán A* trực tiếp trên sa bàn mà lại tính sẵn đường trên PC?",
        "a": """Dạ, đây là chiến lược phân tầng thông minh để tối ưu độ tin cậy thi đấu:
1. Mê cung sa bàn chữ U có 17 vật cản cố định đã biết trước tọa độ trong luật thi. Việc tính sẵn quỹ đạo tối ưu (Golden Path dài 272 cm) trên máy tính bằng mô phỏng Python/C cho phép nhóm khảo sát hàng nghìn đường đi và chọn ra quỹ đạo mượt nhất, bán kính cua bo tròn 6 cm giúp xe chạy tốc độ 28 cm/s mà không bị trượt bánh.
2. Vi điều khiển nhúng chỉ tập trung chạy thuật toán Pure Pursuit (bám quỹ đạo) cực nhẹ (chưa tới 10 us mỗi chu kỳ).
Nhờ đó, vi điều khiển giải phóng 95% tài nguyên để phục vụ cho việc đọc cảm biến và phản ứng tức thời với 1 vật cản ngẫu nhiên.""",
        "ref": "sim/planner.py, firmware/navigation/golden_path.c"
    },
    {
        "num": 27,
        "category": "Hàng đợi Dial trong A*",
        "q": "Tại sao trong giải thuật A* C++17, nhóm lại sử dụng Hàng đợi Dial (Dial's Bucket Queue) thay vì hàng đợi ưu tiên chuẩn std::priority_queue (Binary Heap)?",
        "a": """Dạ thưa thầy, std::priority_queue trong thư viện chuẩn C++ dùng binary heap:
- Thao tác push/pop có độ phức tạp O(log N) và dựa trên vector cấp phát động hoặc cấp phát node trên Heap, tiềm ẩn nguy cơ phân mảnh RAM cực lớn trên vi điều khiển nhúng 128KB SRAM.
Nhóm chọn Thuật toán Dial (Dial's 1969 Algorithm):
- Sa bàn mê cung là đồ thị ô lưới với trọng số cạnh nguyên nhỏ (chi phí di chuyển thẳng = 10, chéo = 14).
- Dial sử dụng một mảng tĩnh gồm 64 thùng (Buckets) tổ chức theo danh sách liên kết vòng tròn tĩnh. Thao tác chèn đỉnh và lấy đỉnh có chi phí nhỏ nhất đạt độ phức tạp O(1) tuyệt đối!
- Toàn bộ bộ nhớ được cấp phát tĩnh cố định trong union Scratch 35 KB, bảo đảm thời gian thực thi xác định tuyệt đối (Deterministic runtime) và không sử dụng 1 byte Heap nào.""",
        "ref": "firmware/navigation/a_star_grid.cpp (DialBucketQueue)"
    },
    {
        "num": 28,
        "category": "Triệt tiêu trôi Gyro",
        "q": "Con quay hồi chuyển Gyroscope MPU-6050 có hiện tượng trôi gốc (Zero-rate bias drift). Nhóm triệt tiêu sai số tích lũy góc quay theta như thế nào?",
        "a": """Dạ thưa thầy, nhóm kết hợp 3 lớp xử lý:
1. Hiệu chuẩn tĩnh lúc bật nguồn (Zero-Motion Calibration): Trong 1.5 - 2 giây đầu ở STATE_ARMED khi robot đứng yên trên vạch xuất phát, vi điều khiển lấy mẫu liên tục giá trị trục Z để tính giá trị trôi tĩnh trung bình (Bias_z) và lưu vào biến bù.
2. Vùng chết lọc nhiễu (Deadband Filter): Các rung động nhỏ dưới ngưỡng 0.15 deg/s được gạt về 0 để tránh tích phân sai số khi xe đang dừng hoặc chạy thẳng đều.
3. Bộ lọc bổ đoạn dung hợp cảm biến (Complementary Fusion): Góc hướng theta được tính toán kết hợp giữa tích phân Gyro Z (bắt nhanh chuyển động góc khi vào cua) và chênh lệch xung Odometry (giữ mốc không bị trôi dần đều theo thời gian).""",
        "ref": "firmware/control/odometry.c, sim/sensors.py"
    },
    {
        "num": 29,
        "category": "Bù trượt bánh xe",
        "q": "Khi xe tăng tốc hoặc ôm cua gấp, bánh cao su D32 bị trượt vi mô (Wheel Slip), Odometry bánh xe sẽ bị sai. Nhóm khắc phục bằng cách nào?",
        "a": """Dạ thưa thầy, nhóm kiểm soát trượt bánh theo 3 tầng bảo vệ:
1. Khống chế hồ sơ gia tốc S-curve (vel_profile.c): Giới hạn gia tốc tiếp tuyến cực đại a_max = 1.2 m/s^2 và gia tốc góc alpha_max = 6.0 rad/s^2, nhỏ hơn nhiều so với ngưỡng bám ma sát của lốp cao su Pololu trên sàn gỗ, bảo đảm lốp luôn làm việc trong vùng ma sát tĩnh không trượt. Vận tốc xe được giới hạn ở 28 cm/s (chỉ 33% công suất động cơ).
2. Khóa hướng bằng IMU: Khi bánh xe trượt nhẹ, chênh lệch xung Encoder không còn phản ánh đúng góc quay. Khi đó, hướng xe được cưỡng bức bám theo tích phân Gyro Z.
3. Cặp ToF chéo ±40°: Liên tục đo khoảng cách tới 2 vách chữ U để bù lại độ dạt tâm của xe trong hành lang.""",
        "ref": "firmware/control/vel_profile.c, firmware/control/odometry.c"
    },
    {
        "num": 30,
        "category": "Xử lý vật ngẫu nhiên",
        "q": "Vật cản ngẫu nhiên xuất hiện thì xe phát hiện và rẽ nhánh như thế nào?",
        "a": """Dạ, theo luật thi, vật cản ngẫu nhiên chỉ xuất hiện tại 1 trong 4 vị trí cố định.
Quy trình xử lý của xe gồm 3 bước:
1. Xác thực đa mẫu (Voting): Khi tới gần khu vực rủi ro, cặp ToF mũi trước quét thấy vật cản. Để tránh nhiễu xung quang học, ToF phải ghi nhận khoảng cách 15–25 cm liên tiếp ít nhất 3 mẫu thì mới xác nhận là có vật cản.
2. Chuyển nhánh tức thời: Nhóm đã tính sẵn 4 đường vòng tránh cho 4 vị trí tương ứng lưu trong Flash. Khi xác thực vật cản nằm ở ô nào, xe lập tức đổi con trỏ mục tiêu sang đường vòng tương ứng trong chưa đầy 1 ms mà không cần dừng xe tính toán lại.
3. Nếu đường vòng dự phòng vẫn bị chặn (tình huống cực đoan), module A* thu nhỏ trên chip (lưới 100 x 70 ô) mới được kích hoạt trong main loop để tìm đường thoát.""",
        "ref": "firmware/navigation/tof_ray.c, firmware/navigation/golden_path.c"
    },
    {
        "num": 31,
        "category": "Kiểm thử SIL host_sim",
        "q": "Chương trình host_sim của nhóm hoạt động ra sao? Nó kiểm chứng được những gì so với mạch thật?",
        "a": """Dạ, host_sim.c là môi trường kiểm thử Software-in-the-Loop (SIL) được viết bằng C, liên kết trực tiếp với các module mã nguồn thật của xe: golden_path.c, pure_pursuit.c, vel_profile.c.
Chương trình mô phỏng mô hình xe vi sai thực tế và mô hình bắn tia (Ray-casting) cho 4 cảm biến ToF với 17 khối hộp tĩnh trên sa bàn.
Nhóm xây dựng file test_matrix.c chạy tự động đạt 12/12 kịch bản lỗi:
- Lỗi cơ khí: Bánh xe trượt 20%, lệch lực kéo motor 10%.
- Lỗi cảm biến: Gyro bị trôi góc lệch 1.5 degree, cảm biến ToF bị mất 3 mẫu liên tiếp, gyro hỏng.
- Lỗi xuất phát: Đặt lệch xe ±1 cm và lệch góc ±2 degree.
Kết quả: 10 kịch bản về đích an toàn và 2 kịch bản dừng an toàn bằng ToF.""",
        "ref": "firmware/tools/host_sim.c, firmware/tools/test_matrix.c"
    },
    {
        "num": 32,
        "category": "Vùng quét 4 ToF & Điểm mù",
        "q": "Mảng 4 cảm biến ToF bố trí thế nào? Có góc mù phía sau hoặc hai bên sườn không và xe xử lý ra sao?",
        "a": """Dạ thưa thầy, 4 cảm biến ToF được bố trí theo hình cánh cung xòe quạt ở phần đầu xe:
- 2 cảm biến mũi trước: Đặt góc lệch ±10° so với trục dọc thân xe để quét song song vật cản phía trước từ cự ly 25 cm và phát hiện khe hở giữa các vật cản.
- 2 cảm biến chéo góc: Đặt nghiêng góc ±40° so với trục dọc thân xe để quét thành vách bên hông sa bàn chữ U, liên tục đo cự ly tới 2 vách để căn tâm xe giữa làn chạy.
Về điểm mù phía sau: Robot Micromouse chỉ chuyển động tiến về phía trước theo quy hoạch quỹ đạo đơn hướng (Non-holonomic forward drive), không bao giờ lùi xe ở tốc độ cao, do đó việc không gắn cảm biến phía sau giúp tiết kiệm dòng điện và giảm thiểu tối đa tải trọng cho xe.""",
        "ref": "firmware/app/sensor_hub.c, sim/sensors.py"
    },
    {
        "num": 33,
        "category": "Tiến độ thực tế & ITR1502",
        "q": "Hiện tại mạch thật đã chạy thử trên sa bàn chưa? Nhóm đã làm được những gì và giải quyết vấn đề cảm biến ITR1502 ra sao?",
        "a": """Dạ thưa thầy cô, nhóm xin báo cáo trung thực và minh bạch tiến độ thực tế:
- Những việc nhóm ĐÃ HOÀN THÀNH:
  1. Hoàn thành lắp ráp bo mạch PCB 2 lớp, hệ thống nguồn, 2 động cơ N20 kèm encoder và Black Pill STM32F411.
  2. Bốn cảm biến ToF VL53L0X và IMU MPU-6050 đọc ổn định trên xe.
  3. Hoàn thành 100% firmware, kiểm thử đạt 12/12 kịch bản host_sim và 4/4 vị trí mô phỏng Python.
  4. Desktop Hub kết nối thông suốt với xe qua BLE HM-10 ở 9600 baud.
- Về cảm biến ITR1502: Do 2 mắt cảm biến bị thất lạc trong quá trình thi công nên hiện chưa hàn lên xe (LINE_GUARD_ENABLE = 0). Đặt hàng lại mất 1 tuần. Nhóm đã chạy mô phỏng 100 lượt: kết quả cho thấy khi odometry chuẩn, việc có hay không có ITR1502 chênh lệch điểm từ 0 đến tối đa 8 điểm. Do đó, kế hoạch kỹ thuật của nhóm là: đo odometry thực nghiệm trên xe trước (chạy thẳng 1m, quay 360 độ). Nếu sai số nhỏ, xe hoàn toàn đủ điều kiện chạy an toàn bằng ToF và Odometry mà không cần mua lại; nếu sai số lớn mới tiến hành mua bổ sung.
- Nhóm hiện đang tiến hành lái tay bằng tay cầm Xbox 360 qua Desktop Hub để tinh chỉnh PI trên sàn.""",
        "ref": "CHANGELOG.md, docs/FIELD_BRINGUP_AND_TUNING_GUIDE.md"
    },
    {
        "num": 34,
        "category": "Bare-metal vs RTOS/Linux",
        "q": "Tại sao nhóm không dùng Raspberry Pi chạy ROS hoặc FreeRTOS cho hiện đại mà lại chọn Bare-metal C trên STM32?",
        "a": """Dạ thưa thầy, đây là quyết định tối ưu hóa kỹ thuật dựa trên yêu cầu bài toán:
1. Trọng lượng và thời gian khởi động: Raspberry Pi chạy Linux/ROS tiêu thụ dòng tới 1 - 2A, cần tản nhiệt, nặng từ 50 - 80g và mất 20 - 30 giây để boot hệ điều hành. STM32 chạy Bare-metal tiêu thụ dưới 50 mA, khởi động tức thì trong 10 ms và toàn bộ xe chỉ nặng khoảng 120g.
2. Tính quyết định thời gian thực cứng (Hard Real-Time Determinism): Linux là hệ điều hành đa nhiệm không thời gian thực (Non-RTOS), có độ trễ lập lịch (Scheduling Jitter) lên tới vài phần nghìn giây. Với xe chạy tốc độ cao, trễ 5 ms làm xe trôi tự do mất kiểm soát. Bare-metal C trên vi điều khiển STM32 với ngắt Timer phần cứng 1 kHz cam kết độ trễ dưới 1 micro-giây, bảo đảm an toàn tuyệt đối.
3. FreeRTOS vs Bare-metal: Robot Micromouse có luồng xử lý đồng bộ theo chu kỳ cảm biến cố định. Mô hình Bare-metal kết hợp State Machine giúp loại bỏ hoàn toàn chi phí chuyển ngữ cảnh (Context Switching Overhead) của RTOS và tiết kiệm 4 - 8 KB RAM dành cho Task Stacks.""",
        "ref": "firmware/app/app_fsm.c, firmware/bsp/bsp_system.c"
    },
    {
        "num": 35,
        "category": "Ngân sách thời gian thực 1 kHz",
        "q": "Ngân sách thời gian thực thi (Timing Budget) của vòng lặp điều khiển 1 kHz được đo lường và phân bổ như thế nào?",
        "a": """Dạ thưa thầy, ở tần số 1 kHz, chu kỳ của bộ định thời TIM10 là đúng T = 1000 us (1 ms).
Với xung nhịp hệ thống STM32F411 chạy ở 100 MHz, mỗi chu kỳ tương ứng với 100,000 chu kỳ lệnh (Clock Cycles).
Nhóm sử dụng bộ đếm chu kỳ phần cứng DWT->CYCCNT (Data Watchpoint and Trace) đo đạc thực tế thời gian thực thi của ISR:
- Đọc Encoder và tính toán Odometry vi sai: ~3.5 us.
- Vòng lặp điều khiển PI tốc độ động cơ (nhịp 200 Hz): ~9.8 us.
- Cập nhật Safety Guard: ~2.0 us.
Tổng thời gian thực thi của toàn bộ ngắt TIM10 chỉ mất dưới 350 micro-giây (chưa tới 35% ngân sách thời gian 1000 us!).
Hệ thống còn thừa hơn 65% thời gian rảnh rỗi (CPU Idle Margin) để chạy Main Loop đọc cảm biến ToF, xử lý giải thuật A* động và gửi Telemetry Bluetooth.""",
        "ref": "firmware/control/control_task.c (DWT profiling), control/odometry.c"
    },
    {
        "num": 36,
        "category": "Giao thức Desktop Hub",
        "q": "Desktop Hub giao tiếp với xe như thế nào? Có cơ chế bảo mật và chống mất gói tin không?",
        "a": """Dạ thưa thầy, Desktop Hub giao tiếp qua module BLE HM-10 ở 9600 baud với giao thức nhị phân định dạng chặt chẽ:
1. Chiều điều khiển (Hub -> Xe, 30 Hz): Khung nhị phân cố định 8 byte: Byte mở đầu 0xAA, mã lệnh, 2 byte vận tốc đặt v_target, 2 byte tốc độ góc omega_target, cờ E-Stop, và 1 byte mã kiểm tra dư thừa tuần hoàn CRC-8. Nếu CRC-8 không khớp, xe lập tức hủy gói tin, chống việc nhận nhầm dữ liệu rác do nhiễu sóng.
2. Chiều Telemetry (Xe -> Hub, 10 Hz): Khung 17 byte chứa tọa độ (x, y), hướng theta, vận tốc thực tế, khoảng cách 4 ToF và điện áp pin.
3. Fail-safe mất tín hiệu: Firmware cài đặt bộ đếm thời gian heartbeat. Nếu xe không nhận được gói tin hợp lệ từ Hub trong quá 500 ms, xe sẽ tự động phanh dừng động cơ và chuyển sang RECOVERY để phòng tránh tai nạn.""",
        "ref": "firmware/app/binlink.c, docs/TELEMETRY_PROTOCOL.md"
    }
]

print("QA items defined.")

import re

def sanitize_typst(text):
    if not text:
        return ""
    text = text.replace("$", "\\$")
    text = text.replace("#", "\\#")
    text = text.replace("__", "\\_\\_")
    text = text.replace("A*", "A\\*")
    text = text.replace(" * ", " \\* ")
    text = text.replace("-/+", "∓")
    text = text.replace("+/-", "±")
    return text

def build_typst():
    lines = []
    lines.append("""#set page(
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
      align(left)[#text(size: 8pt, fill: rgb("94a3b8"), font: "Be Vietnam Pro")[Đại học Công nghệ - ĐHQGHN | Môn Nhập môn Hệ thống nhúng (03/11/2026)]],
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
        #text(weight: "bold", size: 11pt, fill: rgb("0f172a"))[#title] \\
        #text(size: 8.5pt, fill: rgb("64748b"), style: "italic")[Key Takeaway: #takeaway]
      ],
      rect(fill: rgb("f1f5f9"), stroke: 0.8pt + rgb("cbd5e1"), radius: 4pt, inset: (x: 6pt, y: 3pt))[
        #text(size: 8pt, weight: "bold", fill: rgb("334155"))[👤 #speaker | ⏱ #time]
      ]
    )
    #v(4pt)
    #line(length: 100%, stroke: 0.5pt + rgb("f1f5f9"))
    #v(2pt)
    #text(weight: "bold", size: 9pt, fill: rgb("0369a1"))[🎙 Lời thoại thuyết trình (Verbatim):] \\
    #block(fill: rgb("f8fafc"), inset: (x: 8pt, y: 6pt), radius: 4pt, stroke: (left: 2.5pt + rgb("0284c7")))[
      #text(size: 9.2pt, style: "italic", fill: rgb("1e293b"))[#script]
    ]
    #grid(
      columns: (1fr, if pitfall != none { 1fr } else { 0fr }),
      gutter: 8pt,
      [
        #text(weight: "bold", size: 8.5pt, fill: rgb("15803d"))[👉 Thao tác & Chỉ hình:] \\
        #text(size: 8.5pt, fill: rgb("334155"))[#actions]
      ],
      if pitfall != none [
        #text(weight: "bold", size: 8.5pt, fill: rgb("b91c1c"))[⚠️ Lưu ý / Tránh nói:] \\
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
        #text(size: 8pt, weight: "bold", fill: rgb("ea580c"))[#upper(category)] \\
        #text(weight: "bold", size: 10pt, fill: rgb("9a3412"))[#q]
      ]
    )
    #v(4pt)
    #block(fill: white, inset: 8pt, radius: 4pt, stroke: 0.8pt + rgb("ffedd5"))[
      #text(weight: "bold", size: 8.5pt, fill: rgb("15803d"))[💡 Trả lời chuẩn kỹ thuật:] \\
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
  #text(size: 11pt, weight: "bold", fill: rgb("0284c7"))[ĐẠI HỌC CÔNG NGHỆ – ĐẠI HỌC QUỐC GIA HÀ NỘI] \\
  #text(size: 9.5pt, fill: rgb("64748b"))[KHOA ĐIỆN TỬ VIỄN THÔNG — BỘ MÔN HỆ THỐNG NHÚNG]
  #v(8pt)
  #line(length: 60%, stroke: 1.5pt + rgb("0284c7"))
  #v(14pt)
  #text(size: 20pt, weight: "bold", fill: rgb("0f172a"))[KỊCH BẢN THUYẾT TRÌNH & BỘ CÂU HỎI PHẢN BIỆN BÁO CÁO GIỮA KỲ] \\
  #v(6pt)
  #text(size: 13pt, weight: "medium", fill: rgb("0369a1"))[Đề tài: Thiết kế và Chế tạo Robot Tự hành Micromouse Né Vật Cản]
  #v(6pt)
  #text(size: 9.5pt, fill: rgb("64748b"))[Đồng bộ 100% Slide Canva (30 trang) · Cập nhật 03/11/2026 · Mã nguồn mở trên GitHub (`nguyenthanhthe/Micromouse`)]
  #v(12pt)
  #rect(fill: rgb("f8fafc"), stroke: 1pt + rgb("cbd5e1"), radius: 6pt, inset: (x: 14pt, y: 8pt))[
    #grid(
      columns: (auto, auto, auto),
      gutter: 20pt,
      [#text(weight: "bold")[Nhóm thực hiện:] Nhóm 16],
      [#text(weight: "bold")[GVHD:] TS. Phạm Đức Quang],
      [#text(weight: "bold")[Hình thức:] Online / Trực tiếp | #text(weight: "bold")[Thời lượng:] 15 Phút + 10 Phút Q&A]
    )
  ]
]

#v(10pt)

// ============================================================
// PHẦN 1: BẢNG TRUY NGUYÊN MÃ NGUỒN THỰC TẾ
// ============================================================
= PHẦN 1: BẢNG TRUY NGUYÊN MÃ NGUỒN THỰC TẾ (TRACEABILITY MATRIX)

Toàn bộ thông số, thuật toán và giải pháp trình bày trong 28 slide báo cáo đều được *trích xuất 100% từ mã nguồn thực tế* của dự án tại thư mục `firmware/` và `sim/`. Bảng dưới đây giúp nhóm bảo vệ tính trung thực và chiều sâu thực chiến trước hội đồng:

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
""")

    for s_name, mod, det in TRACEABILITY:
        s_typ = s_name.replace("\n", " \\ ")
        mod_typ = " \\ ".join([f"`{m.strip()}`" for m in mod.split("\n")])
        det_typ = sanitize_typst(det)
        lines.append(f"  [{s_typ}], [{mod_typ}], [{det_typ}],")

    lines.append("""
)

#v(8pt)

// ============================================================
// PHẦN 2: KỊCH BẢN THUYẾT TRÌNH CHI TIẾT (28 SLIDES)
// ============================================================
= PHẦN 2: KỊCH BẢN THUYẾT TRÌNH CHI TIẾT TỪNG SLIDE (28 SLIDES)
""")

    for s in SLIDES:
        title = sanitize_typst(s['title'])
        takeaway = sanitize_typst(s['takeaway'])
        script = sanitize_typst(s['script'])
        actions = sanitize_typst(s['actions'])
        pitfall = sanitize_typst(s['pitfall']) if s.get('pitfall') else None

        pitfall_clause = f", pitfall: [{pitfall}]" if pitfall else ""
        lines.append(f"""
#slide-card(
  {s['num']},
  [{title}],
  [{s['speaker']}],
  [{s['time']}],
  [{takeaway}],
  [{script}],
  [{actions}]{pitfall_clause}
)
""")

    lines.append("""
#v(10pt)

// ============================================================
// PHẦN 3: BỘ 36 CÂU HỎI PHẢN BIỆN CHUYÊN SÂU
// ============================================================
= PHẦN 3: BỘ 36 CÂU HỎI PHẢN BIỆN CHUYÊN SÂU (DEFENSE HANDBOOK)
""")

    current_cat = None
    for q in QA_ITEMS:
        if q['category'] != current_cat:
            current_cat = q['category']
            lines.append(f"\n== {sanitize_typst(current_cat.upper())}\n")

        q_text = sanitize_typst(q['q'])
        a_text = sanitize_typst(q['a'])
        ref_text = sanitize_typst(q['ref']) if q.get('ref') else ""
        ref_clause = f", ref-code: [{ref_text}]" if ref_text else ""
        lines.append(f"""
#qa-card(
  {q['num']},
  [{sanitize_typst(q['category'])}],
  [{q_text}],
  [{a_text}]{ref_clause}
)
""")

    lines.append("""
#v(10pt)

// ============================================================
// PHẦN 4: SỔ TAY TÁC CHIẾN THUYẾT TRÌNH & PHẢN BIỆN
// ============================================================
= PHẦN 4: SỔ TAY TÁC CHIẾN THUYẾT TRÌNH & PHẢN BIỆN ONLINE

== 10 NGUYÊN TẮC VÀNG TÁC CHIẾN THUYẾT TRÌNH & PHẢN BIỆN ONLINE

1. *Đường truyền mạng & Mic tai nghe:* Cắm dây LAN hoặc ngồi sát Wi-Fi 5GHz; chuẩn bị sẵn 4G điện thoại dự phòng. Bắt buộc dùng tai nghe Headset có mic riêng để lọc tiếng ồn và chống vọng âm.
2. *Chia sẻ màn hình PDF Offline:* Mở file PDF bằng Adobe Reader hoặc Edge ở chế độ Toàn màn hình (`Ctrl + L`). Tuyệt đối không share trực tiếp tab Canva online để tránh giật lag hoặc load chậm khi rớt mạng.
3. *Con trỏ Laser ảo (Spotlight Cursor):* Dùng con trỏ Spotlight chuột để khoanh tròn số liệu kỹ thuật (2.4 mm, 20 kHz, 9600 baud, 35 KB RAM) ngay trên màn hình share cho thầy cô dễ theo dõi.
4. *Khoe hiện vật thật qua Webcam (Physical Prop):* Đặt sẵn cụm gá in 3D N20, miếng lót 6mm và bo mạch PCB thật trên bàn. Đến Slide 9, 10 giơ sát camera trong 5 giây — đây là điểm cộng thực chiến cực lớn khi thi online.
5. *Kỷ luật Micro (Mute Discipline):* Chỉ người đang thuyết trình mới BẬT micro. Hai bạn còn lại LUÔN MUTE mic để tránh tạp âm gõ phím hoặc tiếng thở làm phân tán hội đồng.
6. *Chuyển giao quyền nói mượt mà:* Kết thúc phần mình bằng khẩu lệnh dứt khoát: _"Sau đây em xin nhường mic cho bạn Hưng/Đức trình bày phần..."_ để bạn tiếp theo chủ động bật mic nói ngay.
7. *Xử lý trễ mạng khi Phản biện (Latency Buffer):* Sau khi thầy cô dứt câu hỏi, chờ đúng 1 - 2 giây để tránh nói đè do trễ đường truyền. Mở đầu bằng: _"Dạ em cảm ơn thầy/cô đã đặt câu hỏi cho nhóm ạ..."_
8. *Mở sẵn tab mã nguồn (Live Code Proof):* Mở sẵn VS Code chứa các file `app_fsm.c`, `nav_bridge.h`, `control_task.c` ở cửa sổ phụ; nếu thầy cô hỏi sâu thuật toán, sẵn sàng share code chứng minh trong 3 giây.
9. *Đồng hồ đếm ngược độc lập:* Đặt điện thoại đếm ngược 15 phút ngay trước bàn phím để kiểm soát thời gian, không bị chuông báo hết giờ khi chưa sang phần kết luận.
10. *Tác phong kỹ sư chuyên nghiệp:* Trang phục lịch sự, chỉnh góc camera ngang tầm mắt, khuôn mặt sáng rõ, ánh mắt nhìn thẳng ống kính camera khi trả lời để tạo sự tin cậy tuyệt đối.
""")
    return "\n".join(lines)


def build_markdown():
    lines = []
    lines.append("""# KỊCH BẢN THUYẾT TRÌNH & BỘ CÂU HỎI PHẢN BIỆN BÁO CÁO GIỮA KỲ
## Đề tài: Thiết kế và Chế tạo Robot Tự hành Micromouse Né Vật Cản
**Nhóm thực hiện:** Nhóm 16  
**GVHD:** TS. Phạm Đức Quang  
**Hình thức:** Báo cáo Trực tuyến (Online qua MS Teams / Zoom) hoặc Trực tiếp  
**Thời lượng:** 15 Phút thuyết trình + 10 Phút Q&A phản biện  
**Cập nhật:** 03/11/2026 · Đồng bộ 100% Slide Canva (30 trang) · Mã nguồn mở trên GitHub (`nguyenthanhthe/Micromouse`)  

---

## PHẦN 1: BẢNG TRUY NGUYÊN MÃ NGUỒN THỰC TẾ (TRACEABILITY MATRIX)

Toàn bộ thông số, thuật toán và giải pháp trình bày trong 28 slide báo cáo đều được **trích xuất 100% từ mã nguồn thực tế** của dự án tại thư mục `firmware/` và `sim/`:

| Slide báo cáo | Mô-đun mã nguồn (`firmware/`, `sim/`) | Hàm & Cấu trúc kỹ thuật đối chiếu |
| :--- | :--- | :--- |
""")

    for s_name, mod, det in TRACEABILITY:
        s_md = s_name.replace("\n", "<br>")
        mod_md = "<br>".join([f"`{m.strip()}`" for m in mod.split("\n")])
        lines.append(f"| **{s_md}** | {mod_md} | {det} |")

    lines.append("""
---

## PHẦN 2: KỊCH BẢN THUYẾT TRÌNH 28 SLIDE (CHI TIẾT ONLINE & TRỰC TIẾP)
""")

    for s in SLIDES:
        lines.append(f"""### SLIDE {s['num']}: {s['title']}
* **Người trình bày:** {s['speaker']} | **Thời lượng:** {s['time']}
* **Key Takeaway:** *{s['takeaway']}*
* **🎙 Lời thoại thuyết trình (Verbatim):**
  > "{s['script']}"
* **👉 Thao tác & Chỉ hình (Online):** {s['actions']}
* **⚠️ Lưu ý / Tránh nói:** {s['pitfall']}

---
""")

    lines.append("""## PHẦN 3: BỘ 36 CÂU HỎI PHẢN BIỆN CHUYÊN SÂU (DEFENSE HANDBOOK)
""")

    current_cat = None
    for q in QA_ITEMS:
        if q['category'] != current_cat:
            current_cat = q['category']
            lines.append(f"\n### MẢNG: {current_cat.upper()}\n")

        lines.append(f"""#### CÂU {q['num']} [{q['category'].upper()}]: {q['q']}
* **💡 Trả lời chuẩn kỹ thuật:**
{q['a']}
* **📁 Minh chứng mã nguồn:** `{q['ref']}`

---
""")

    lines.append("""## PHẦN 4: SỔ TAY TÁC CHIẾN THUYẾT TRÌNH & PHẢN BIỆN ONLINE (10 NGUYÊN TẮC VÀNG)

1. **Đường truyền mạng & Mic tai nghe:** Cắm dây LAN hoặc ngồi sát Wi-Fi 5GHz; chuẩn bị sẵn 4G điện thoại dự phòng. Bắt buộc dùng tai nghe Headset có mic riêng để lọc tiếng ồn và chống vọng âm.
2. **Chia sẻ màn hình PDF Offline:** Mở file PDF bằng Adobe Reader hoặc Edge ở chế độ Toàn màn hình (`Ctrl + L`). Tuyệt đối không share trực tiếp tab Canva online để tránh giật lag hoặc load chậm khi rớt mạng.
3. **Con trỏ Laser ảo (Spotlight Cursor):** Dùng con trỏ Spotlight chuột để khoanh tròn số liệu kỹ thuật (2.4 mm, 20 kHz, 9600 baud, 35 KB RAM) ngay trên màn hình share cho thầy cô dễ theo dõi.
4. **Khoe hiện vật thật qua Webcam (Physical Prop):** Đặt sẵn cụm gá in 3D N20, miếng lót 6mm và bo mạch PCB thật trên bàn. Đến Slide 9, 10 giơ sát camera trong 5 giây — đây là điểm cộng thực chiến cực lớn khi thi online.
5. **Kỷ luật Micro (Mute Discipline):** Chỉ người đang thuyết trình mới BẬT micro. Hai bạn còn lại LUÔN MUTE mic để tránh tạp âm gõ phím hoặc tiếng thở làm phân tán hội đồng.
6. **Chuyển giao quyền nói mượt mà:** Kết thúc phần mình bằng khẩu lệnh dứt khoát: *"Sau đây em xin nhường mic cho bạn Hưng/Đức trình bày phần..."* để bạn tiếp theo chủ động bật mic nói ngay.
7. **Xử lý trễ mạng khi Phản biện (Latency Buffer):** Sau khi thầy cô dứt câu hỏi, chờ đúng 1 - 2 giây để tránh nói đè do trễ đường truyền. Mở đầu bằng: *"Dạ em cảm ơn thầy/cô đã đặt câu hỏi cho nhóm ạ..."*
8. **Mở sẵn tab mã nguồn (Live Code Proof):** Mở sẵn VS Code chứa các file `app_fsm.c`, `nav_bridge.h`, `control_task.c` ở cửa sổ phụ; nếu thầy cô hỏi sâu thuật toán, sẵn sàng share code chứng minh trong 3 giây.
9. **Đồng hồ đếm ngược độc lập:** Đặt điện thoại đếm ngược 15 phút ngay trước bàn phím để kiểm soát thời gian, không bị chuông báo hết giờ khi chưa sang phần kết luận.
10. **Tác phong kỹ sư chuyên nghiệp:** Trang phục lịch sự, chỉnh góc camera ngang tầm mắt, khuôn mặt sáng rõ, ánh mắt nhìn thẳng ống kính camera khi trả lời để tạo sự tin cậy tuyệt đối.
""")
    return "\n".join(lines)


# Write Typst
typ_text = build_typst()
with open(TYP_FILE, "w", encoding="utf-8") as f:
    f.write(typ_text)
print("Written Typst file.")

# Write Markdown
md_text = build_markdown()
with open(MD_FILE, "w", encoding="utf-8") as f:
    f.write(md_text)
print("Written Markdown file.")
