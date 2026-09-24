# 🐭 DỰ ÁN ROBOT MICROMOUSE (HACKATHON UET & NHẬP MÔN HỆ THỐNG NHÚNG)
**Nhóm sinh viên Đại học Công nghệ (UET) - Đại học Quốc gia Hà Nội**

> [!NOTE]
> File này là **Cẩm nang trung tâm** lưu trữ toàn bộ link tài liệu chính thức, sơ đồ phần cứng, bảng linh kiện BOM, thuật toán và câu hỏi phản biện bảo vệ đồ án để các thành viên trong nhóm tra cứu ngay mà không cần tìm lại lịch sử chat.

---

## 📌 1. BẢN ĐỒ LIÊN KẾT TÀI LIỆU CHÍNH THỨC (OFFICIAL LINKS)

### 📚 1.1. Giáo trình & Tài liệu lý thuyết chuẩn Quốc tế
* **Trang chủ giáo trình IEEE at UCLA**: [https://projects.ieeebruins.com/micromouse/](https://projects.ieeebruins.com/micromouse/)
  * ⚡ [Power Module](https://projects.ieeebruins.com/micromouse/power-module): Mạch nguồn, tụ đệm, chống sụt áp động cơ.
  * ⚙️ [Motors and Encoders Module](https://projects.ieeebruins.com/micromouse/motors-and-encoders-module): Điều khiển cầu H & đọc xung vuông pha Encoder A/B.
  * 📡 [IR Sensors Module](https://projects.ieeebruins.com/micromouse/ir-sensors-module): Mạch cảm biến hồng ngoại thu phát vi sai khử nhiễu.
  * 💻 [Microcontroller Module](https://projects.ieeebruins.com/micromouse/microcontroller-module): Phân tích chọn chân STM32.
  * 🛠️ [STM32CubeIDE Module](https://projects.ieeebruins.com/micromouse/stm32cubeide-module): Cấu hình ngoại vi trên STM32CubeIDE.
  * 🎯 [Motor Setup and PID Module](https://projects.ieeebruins.com/micromouse/motor-setup-and-pid-module): Cân chỉnh bộ điều khiển PID bám tâm vách.
  * 🧠 [Floodfill Module](https://projects.ieeebruins.com/micromouse/floodfill-module): Giải thích thuật toán Flood Fill.
* **Blog kỹ thuật Peter Harrison (Huyền thoại Micromouse quốc tế)**: [https://micromouseonline.com/](https://micromouseonline.com/)
* **Dự án phần cứng mở UKMARSBOT (Hiệp hội Robot Anh Quốc)**: [https://ukmars.org/](https://ukmars.org/)

### 💾 1.2. Kho Mã nguồn mẫu & Phần mềm mô phỏng (Source Code & Simulator)
* **Google Drive giải thuật & Code mẫu UCLA**: [Kho Google Drive](https://drive.google.com/drive/folders/1m-HX5DWeVx7KHVTJ44n3G9iRv4eheELR?usp=sharing)
* **Phần mềm giả lập mê cung trên máy tính (GitHub)**: [Micromouse-Maze-Simulator](https://github.com/Tyler4p/Micromouse-Maze-Simulator)
* **Kênh YouTube chính thức của UCLA IEEE**: [@UCLAIEEE Channel](https://www.youtube.com/@UCLAIEEE)
* **Dự án KiCad Micromouse 2.0 (GitHub)**: [aiwachow/Micromouse-KICAD](https://github.com/aiwachow/Micromouse-KICAD)

---

## 🖼️ 2. MẪU MẠCH IN 2 LỚP TÍCH HỢP (THE MOUSE - FULL SMD)

Dự án mẫu đã được clone sẵn tại thư mục: `hardware/micromouse_kicad_reference/` (Mở file `Micromouse.kicad_pro` bằng KiCad 10).

### Mặt trước (Top View - 4K Raytracing)
![Mặt trước PCB Micromouse 2.0 (Top View 4K)](docs/micromouse_3d_front_4k.png)

### Mặt sau (Bottom View - 4K Raytracing)
![Mặt sau PCB Micromouse 2.0 (Bottom View 4K)](docs/micromouse_3d_back_4k.png)

### Cấu trúc bố trí trên bo mạch:
1. **Đầu xe**: 6 cặp mắt thu phát hồng ngoại (Góc 90° ngang sườn, 45° chéo trước, 0° thẳng trước).
2. **Thân xe**: Khay gá 2 động cơ Micro DC N20 có đĩa encoder từ tính + khoang đặt pin Li-Po 2S hạ trọng tâm.
3. **Đuôi xe**: Chip xử lý STM32 (LQFP-48) + IC cầu H TB6612FNG + Cổng nạp SWD + Cổng cắm cảm biến IMU (MPU6050) & màn hình OLED.

---

## 🔌 3. BẢN ĐỒ GÁN CHÂN VI ĐIỀU KHIỂN (STM32F103C8T6 PINOUT MATRIX)

| Tên chân STM32 | Cấu hình ngoại vi | Thiết bị kết nối | Chức năng kỹ thuật |
| :------------- | :---------------- | :--------------- | :----------------- |
| **PA0** | ADC1_IN0 | Mắt thu IR Trái 90° (Left Side) | Đo khoảng cách vách bên trái |
| **PA1** | ADC1_IN1 | Mắt thu IR Trái 45° (Left Front) | Đo khoảng cách vách chéo trái |
| **PA4** | ADC1_IN4 | Mắt thu IR Phải 45° (Right Front) | Đo khoảng cách vách chéo phải |
| **PA5** | ADC1_IN5 | Mắt thu IR Phải 90° (Right Side) | Đo khoảng cách vách bên phải |
| **PA8** | GPIO_Output | Kích phát chùm LED IR qua Transistor | Bật/tắt xung LED để đo vi sai khử nhiễu đèn phòng học |
| **PA6** | TIM3_CH1 (Encoder) | Kênh A Encoder Động cơ Trái | Bộ đếm phần cứng đọc xung vị trí bánh trái |
| **PA7** | TIM3_CH2 (Encoder) | Kênh B Encoder Động cơ Trái | Bộ đếm phần cứng đọc xung vị trí bánh trái |
| **PB6** | TIM4_CH1 (Encoder) | Kênh A Encoder Động cơ Phải | Bộ đếm phần cứng đọc xung vị trí bánh phải |
| **PB7** | TIM4_CH2 (Encoder) | Kênh B Encoder Động cơ Phải | Bộ đếm phần cứng đọc xung vị trí bánh phải |
| **PA2** | TIM2_CH3 (PWM 20kHz) | Chân PWMA trên TB6612 | Băm xung tốc độ bánh trái (chạy êm không rít) |
| **PA3** | TIM2_CH4 (PWM 20kHz) | Chân PWMB trên TB6612 | Băm xung tốc độ bánh phải (chạy êm không rít) |
| **PB0, PB1** | GPIO_Output | Chân AIN1, AIN2 trên TB6612 | Điều khiển chiều quay bánh trái (Tiến/Lùi/Phanh) |
| **PB10, PB11** | GPIO_Output | Chân BIN1, BIN2 trên TB6612 | Điều khiển chiều quay bánh phải (Tiến/Lùi/Phanh) |
| **PB12** | GPIO_Output | Chân STBY trên TB6612 | Chân kích hoạt cầu H (Mức 1 = Bật) |
| **PA9, PA10** | USART1 (TX/RX) | Cáp nạp USB-TTL / Bluetooth HC-05 | Truyền telemetry và chỉnh tham số PID từ xa |
| **PA13, PA14** | SWDIO, SWCLK | Mạch nạp ST-Link V2 | Nạp firmware và Debug từng dòng lệnh |
| **PC13** | GPIO_Output | LED trạng thái trên mạch | Nháy nhịp tim hệ thống (1Hz) báo hiệu CPU chạy bình thường |
| **PC14** | GPIO_Input (Pull-up) | Nút bấm User (Start) | Bấm nút để xe bắt đầu chạy giải mê cung |
| **NRST** | System Reset | Nút bấm Reset | Khởi động lại vi điều khiển |

---

## 🛒 4. DANH MỤC VẬT TƯ & BOM CHI TIẾT (NGÂN SÁCH SINH VIÊN)

| STT | Linh kiện | Quy cách / Gói chân | SL | Đơn giá | Mục đích sử dụng |
| :-- | :-------- | :------------------ | :-: | :-----: | :--------------- |
| 1 | **STM32F103C8T6** | LQFP-48 (7x7mm) | 1 | 35.000 đ | Vi điều khiển ARM Cortex-M3 72MHz |
| 2 | **TB6612FNG** | SSOP-24 (0.65mm) | 1 | 18.000 đ | IC cầu H kép lái 2 động cơ, dòng đỉnh 3.2A |
| 3 | **Động cơ Micro N20 6V 1000RPM** | Kèm đĩa Encoder từ tính | 2 | 70.000 đ | Động cơ giảm tốc kim loại đo tốc độ chính xác |
| 4 | **IC Hạ áp AMS1117-3.3V** | SOT-223 | 1 | 3.000 đ | Hạ áp cấp nguồn ổn định 3.3V cho MCU |
| 5 | **Diode Schottky SS34 (40V 3A)** | SMA (DO-214AC) | 1 | 2.000 đ | Chống cắm ngược cực pin LiPo |
| 6 | **Tụ nhôm điện phân 220uF 16V** | SMD D6.3mm | 2 | 4.000 đ | Đặt tại chân TB6612 triệt tiêu sụt áp động cơ |
| 7 | **Thạch anh 8.000 MHz + 2x Tụ 22pF** | SMD 5032 + 0805 | 1 bộ | 5.000 đ | Mạch dao động thạch anh ngoài |
| 8 | **Tụ gốm khử nhiễu 100nF (0.1uF)** | SMD 0805 | 6 | 3.000 đ | Đặt sát từng chân VDD của STM32 |
| 9 | **LED phát hồng ngoại 940nm (3mm)** | DIP hoặc SMD góc | 4-6 | 8.000 đ | Nguồn phát ánh sáng hồng ngoại dò vách |
| 10 | **Mắt thu Phototransistor PT204-6B** | Vỏ đen chống ánh sáng ban ngày | 4-6 | 12.000 đ | Thu ánh sáng phản xạ từ vách về ADC |
| 11 | **Transistor NPN SS8050 / MMBT3904** | SOT-23 | 1 | 1.000 đ | Kích đóng ngắt chùm LED phát |
| 12 | **Điện trở dán các loại (10k, 1k, 100R)** | SMD 0805 | 15 | 4.000 đ | Phân áp cảm biến và hạn dòng LED |
| 13 | **Nút bấm SMD + Switch gạt nguồn** | SMD 6x6mm | 2+1 | 5.000 đ | Nút Start, Reset và công tắc nguồn |
| 14 | **Pin LiPo 2S 7.4V (450mAh - 850mAh)** | Giắc cắm JST / XT30 | 1 | 65.000 đ | Nguồn cấp cho toàn bộ robot |
| **TỔNG** | | | | **~245.000 đ** | *Chi phí chia cho 3 bạn: mỗi bạn chỉ ~80.000 đ* |

---

## ⏱️ 5. LỘ TRÌNH 13 TUẦN (SEMESTER TIMELINE)

* **Tuần 2 - 4**: Cài đặt phần mềm giả lập `Micromouse-Maze-Simulator`, nghiên cứu và chạy thử thuật toán **Flood Fill** trên máy tính. Dùng bo Blue Pill test đọc ADC cảm biến IR và băm PWM động cơ. (Bạn thành viên 3 hoàn thiện bộ kit Cánh tay robot để xong trước 1 môn).
* **Tuần 5 - 7**: Tùy biến bo mạch trên KiCad (thêm logo nhóm, tinh chỉnh kích thước). Xuất file Gerber và đặt gia công tại JLCPCB (5-7 ngày hàng về).
* **Tuần 8 - 10**: Hàn linh kiện theo từng khối (Nguồn $	o$ MCU $	o$ Động cơ $	o$ Cảm biến). Viết thuật toán **PID** giữ xe chạy thẳng tắp ở tâm đường mà không cọ vách.
* **Tuần 11 - 13**: Ghép thuật toán **Flood Fill** vào STM32, luyện tập chạy sa bàn mê cung thực tế (Lượt 1 dò đường, Lượt 2 bứt tốc).
* **Tuần 14 - 15**: Hoàn tất báo cáo 4 trụ cột hệ thống nhúng, bảo vệ đồ án và tham gia cuộc thi **Hackathon Micromouse UET**.

---

## 🛡️ 6. BỘ PHAO CỨU SINH PHẢN BIỆN GIẢNG VIÊN (TOP 5 CÂU HỎI BẪY)

1. **"Mạch có sẵn, code có sẵn các em làm có gì khác?"**:
   - Nhóm em không copy nguyên bản: Đã **tự thiết kế lại bo mạch trên KiCad** dùng chip STM32F103 kinh tế thay cho bo Nucleo/F405 đắt đỏ của nước ngoài.
   - Toàn bộ **thông số PID ($K_p, K_i, K_d$) là độc bản** do nhóm tự đo đạc thực tế vì trọng lượng, ma sát và quán tính của xe là duy nhất.
   - Tự thiết kế mạch bẫy sụt áp chống Brownout Reset và thuật toán đo vi sai khử 100% nhiễu đèn tuýp.

2. **"Tại sao nguồn động cơ có tụ $220\mu F$ mà chân VDD của STM32 lại dùng tụ $100nF$?"**:
   - Tụ $220\mu F$ (Bulk Capacitor) đóng vai trò bể chứa năng lượng tức thời, phóng dòng bù điện áp khi 2 động cơ khởi động ăn dòng $>1.5A$.
   - Tụ $100nF$ (Decoupling Capacitor) khử nhiễu chuyển mạch tần số cao ở 72MHz, bắt buộc đặt sát từng chân VDD để triệt tiêu điện cảm ký sinh đường mạch ($L rac{di}{dt}$).

3. **"Tại sao không bật LED hồng ngoại liên tục mà phải băm xung?"**:
   - Kỹ thuật **đo vi sai**: Lấy giá trị khi bật LED trừ đi giá trị khi tắt LED ($ADC = ADC_{on} - ADC_{off}$) giúp loại bỏ hoàn toàn ánh sáng nhiễu từ bóng đèn huỳnh quang trong phòng học.

4. **"Timer điều khiển động cơ băm xung tần số bao nhiêu? Tại sao?"**:
   - Chọn **$20	ext{kHz}$**: Nằm ngoài dải nghe thấy của tai người ($20	ext{Hz}-20	ext{kHz}$), triệt tiêu tiếng rít khó chịu của động cơ và dòng điện tuyến tính, không băm quá cao ($>50	ext{kHz}$) để tránh nóng MOSFET trên TB6612.

5. **"Tại sao Encoder cần 2 kênh A và B lệch pha 90°? Đọc bằng cách nào?"**:
   - Tín hiệu vuông pha lệch $90^\circ$ giúp xác định cả **chiều quay** và **tốc độ**. Cấu hình Timer STM32 ở chế độ phần cứng `TIM_ENCODERMODE_TI12` tự động đếm $4	imes$ cạnh xung không tốn CPU.
