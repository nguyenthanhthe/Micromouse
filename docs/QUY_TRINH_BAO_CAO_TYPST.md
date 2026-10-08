# QUY TRÌNH BIÊN SOẠN BÁO CÁO HỌC THUẬT BẰNG TYPST (CHUẨN UET - VNU)

Tài liệu này quy định toàn bộ quy trình, tiêu chuẩn kỹ thuật, định dạng typography và câu lệnh hướng dẫn **Claude Code (hoặc AI Agent)** tự động đọc tài liệu kỹ thuật của dự án, biên soạn file mã nguồn Typst (`report/main.typ`) và biên dịch ra file PDF báo cáo bài tập lớn môn học **Nhập môn Hệ thống nhúng** chuẩn phom dáng Đại học Công nghệ – ĐHQGHN (UET).

---

## 1. THÔNG TIN METADATA BẮT BUỘC CỦA ĐỀ TÀI

Mọi thông tin trên trang bìa, đầu trang (header) và trang bìa lót phải tuân thủ chính xác 100% các dữ liệu định danh sau:

*   **Cơ quan chủ quản:** ĐẠI HỌC QUỐC GIA HÀ NỘI — TRƯỜNG ĐẠI HỌC CÔNG NGHỆ (VNU-UET)
*   **Khoa:** KHOA ĐIỆN TỬ — VIỄN THÔNG (FET)
*   **Môn học:** NHẬP MÔN HỆ THỐNG NHÚNG
*   **Mã lớp học phần:** `2627I_ELT3240_1`
*   **Tên đề tài:** **THIẾT KẾ VÀ CHẾ TẠO ROBOT MICROMOUSE TỰ HÀNH GIẢI MÊ CUNG VÀ NÉ VẬT CẢN TRÊN NỀN TẢNG STM32F4**
*   **Giảng viên hướng dẫn:** TS. Phạm Đức Quang
*   **Sinh viên thực hiện (Nhóm đề tài):**
    1.  **Nguyễn Thanh Thế** — MSSV: `24022911`
    2.  **Phạm Quốc Hưng** — MSSV: `24022877`
    3.  **Nguyễn Tài Đức** — MSSV: `24021737`
*   **Địa điểm & Thời gian hoàn thành:** Hà Nội — 2026

---

## 2. QUY CHUẨN TYPOGRAPHY & ĐỊNH DẠNG TRANG IN CHUẨN UET

Quy chuẩn hình thức được xây dựng dựa trên mẫu đồ án tốt nghiệp chuẩn của UET (`https://github.com/leduyquang753/uet-graduation-latex`), tài liệu `docs/DATN-Hao.pdf` và `docs/Báo cáo đề tài Ball Balancer.pdf`. 

Khi viết mã Typst trong `report/uet_template.typ` và `report/main.typ`, **Claude bắt buộc phải thiết lập chính xác các thông số sau:**

### 2.1. Cấu hình Font chữ & Màu sắc
*   **Font chữ:** `Times New Roman` (font chữ chuẩn học thuật, bắt buộc hỗ trợ trọn vẹn Unicode tiếng Việt).
*   **Kiểu chữ nội dung (Body text):** **Chữ thường (Regular)**, không dùng in nghiêng hay in đậm cho cả đoạn văn bản thông thường.
*   **Màu chữ:** **Màu đen tuyền (`#000000` hoặc `black`)** cho toàn bộ phần văn bản nội dung. Tuyệt đối không dùng màu xám hay các màu chữ nhạt cho phần thân bài.
*   **Cỡ chữ thân bài (Font size):** **`14pt`** (theo đúng yêu cầu chuẩn báo cáo đại học).
*   **Giãn dòng (Line spacing / Leading):** Đặt `leading: 0.95em` (tương đương giãn dòng 1.35 – 1.4 lần, khoảng cách dòng thoáng, dễ đọc khi in ấn).
*   **Định dạng đoạn văn:**
    *   Căn đều hai bên lề: `justify: true`.
    *   Thụt đầu dòng mỗi đoạn văn: `first-line-indent: 1cm`.

### 2.2. Kích thước trang & Căn lề chuẩn (Margins)
Khổ giấy tiêu chuẩn: **A4** ($210 times 297 \text{ mm}$).
*   **Lề trái (Left margin):** `3.0 cm` (dành khoảng cách đóng gáy xoắn/bìa cứng).
*   **Lề phải (Right margin):** `2.0 cm`.
*   **Lề trên (Top margin):** `2.5 cm`.
*   **Lề dưới (Bottom margin):** `2.5 cm`.

### 2.3. Quy chuẩn Tiêu đề các cấp (Headings)
*   **Tiêu đề cấp 1 (Chương):** 
    *   Font `Times New Roman`, cỡ chữ `17pt`, **In hoa**, **In đậm**, màu đen (`#000000`).
    *   Căn giữa trang (`align(center)`).
    *   Tự động ngắt trang sang trang mới ở mỗi đầu chương (`pagebreak(weak: true)`).
*   **Tiêu đề cấp 2 (Mục lớn - vd: 1.1, 2.1):** 
    *   Cỡ chữ `15pt`, **In đậm**, căn trái, màu đen (`#000000`).
*   **Tiêu đề cấp 3 (Mục con - vd: 1.1.1, 2.1.1):** 
    *   Cỡ chữ `14pt`, **In đậm**, căn trái, màu đen (`#000000`).
*   **Chú thích Hình vẽ & Bảng biểu (Caption):**
    *   Cỡ chữ `12pt`, *In nghiêng (Italic)*, căn giữa bên dưới hình ảnh hoặc bên trên bảng biểu.

### 2.4. Khung viền trang bìa nghệ thuật (UET Double Border)
Trang bìa ngoài cùng bắt buộc phải có khung viền đôi nghệ thuật chuẩn mẫu LaTeX UET:
*   Viền ngoài: Nét đậm `2.5pt`, màu xanh sẫm truyền thống UET (`#002855`).
*   Viền trong: Nét thanh `0.8pt`, cách viền ngoài `4pt`.
*   Khoảng cách nội dung bên trong khung lùi vào tối thiểu `1.2cm`.
*   Trang bìa không đánh số trang. Đánh số trang bắt đầu từ trang nội dung theo định dạng số Ả Rập (1, 2, 3...) đặt ở giữa chân trang (Footer).

---

## 3. DANH SÁCH FILE MARKDOWN BẮT BUỘC CLAUDE PHẢI ĐỌC TRƯỚC KHI VIẾT

Để bài báo cáo đạt chiều sâu kỹ thuật tối đa, tuyệt đối chính xác về số liệu và phản ánh chân thực công việc thiết kế phần cứng lẫn phần mềm của nhóm, **Claude bắt buộc phải đọc (bằng lệnh xem file) các tài liệu markdown sau đây trong thư mục `docs/` trước khi viết từng chương tương ứng:**

| STT | Tên file Markdown trong `docs/` | Nội dung kỹ thuật cốt lõi cần trích xuất | Chương áp dụng trong báo cáo |
| :--- | :--- | :--- | :--- |
| **1** | [`docs/LUAT_THI_NHUNG_CHINH_THUC.md`](file:///d:/Project/Mircomouse/docs/LUAT_THI_NHUNG_CHINH_THUC.md) | Kích thước sa bàn chữ U ($180 \times 120\text{ cm}$), vật cản lập phương $10 \times 10 \times 10\text{ cm}$ (8 tĩnh + 2 ngẫu nhiên bốc thăm tại ô 1-2-3 và 4-5-6), thể thức 2 lượt chạy, công thức điểm, quy tắc trừ điểm đè vạch đen (-5đ), phạt xô đổ hộp (-5đ và mất điểm hộp), chiến thuật an toàn. | **Chương 2** (§2.1) |
| **2** | [`docs/GPIO_MAP.md`](file:///d:/Project/Mircomouse/docs/GPIO_MAP.md) | Bảng cấu hình 18 chân GPIO V3 hoàn chỉnh: TIM2 CH1-CH4 (PWM 20kHz motor), TIM3 & TIM4 Quadrature Encoder, ADC1 IN8 & IN9 (dò line PB0/PB1), I2C1 (PB8/PB9) cho 4 ToF + IMU MPU-6050, 4 chân XSHUT (PB12..PB15), USART1 Bluetooth, nút nhấn PA15/PB5, LED PB10. | **Chương 3** (§3.3) |
| **3** | [`docs/PCB_ROUTING_PLAN_V3.md`](file:///d:/Project/Mircomouse/docs/PCB_ROUTING_PLAN_V3.md) & [`docs/implementation_plan_pcb_v3.md`](file:///d:/Project/Mircomouse/docs/implementation_plan_pcb_v3.md) | Kiến trúc PCB 2 lớp FR4 ($1.6\text{ mm}$, $1\text{ oz}$ đồng), quy chuẩn độ rộng đường mạch (Signal $0.3\text{ mm}$, Power $0.8\text{ mm}$, Battery $1.2\text{ mm}$), vùng cách ly đồng (Clearance $\ge 0.2\text{ mm}$), 4 lỗ ốc H1-H4 keepout radius $2.6\text{ mm}$ (clearance thực tế $> 1.45\text{ mm}$), kết quả kiểm tra DRC 100% Pass và DFM JLCPCB. | **Chương 3** (§3.4) |
| **4** | [`docs/POWER.md`](file:///d:/Project/Mircomouse/docs/POWER.md) | Khối nguồn pin Li-Po 2S ($7.4\text{V} - 8.4\text{V}$), công tắc gạt MTS-102, cầu chì tự phục hồi, mạch hạ áp xung DC-DC MP1584EN ($1.5\text{ MHz}$, $5\text{V}/3\text{A}$), IC LDO 3.3V nội trên Black Pill, mạch cầu phân áp đo dung lượng pin ($R_1 = 100\text{ k}\Omega$, $R_2 = 33\text{ k}\Omega$, hệ số chia $4.03$). | **Chương 3** (§3.2.1) |
| **5** | [`docs/LINE_SENSOR_INTEGRATION.md`](file:///d:/Project/Mircomouse/docs/LINE_SENSOR_INTEGRATION.md) | Cặp cảm biến quang phản xạ TCRT5000 ở mũi xe, mạch cực phát chung (Emitter Follower) chống nhiễu, nối trực tiếp chân analog ADC1 IN8 (`PB0`) và IN9 (`PB1`), ADC 12-bit tốc độ lấy mẫu $2.4\text{ MSPS}$, cơ chế ngắt Analog Watchdog (AWD) phản xạ phanh khẩn cấp cấp độ micro-giây khi chạm vạch đen. | **Chương 2** (§2.3.2) & **Chương 3** (§3.2.4) |
| **6** | [`docs/TOF_SENSOR_ARRAY_SPECIFICATION.md`](file:///d:/Project/Mircomouse/docs/TOF_SENSOR_ARRAY_SPECIFICATION.md) | Mảng 4 cảm biến laser Time-of-Flight VL53L0X bố trí góc quét cánh cung ($+30^\circ, 0^\circ, -30^\circ, -90^\circ$), giải pháp phần cứng giải quyết xung đột địa chỉ I2C mặc định `0x29` bằng 4 chân `XSHUT_1..4` điều khiển độc lập qua GPIO (`PB12..PB15`), nạp địa chỉ động thành `0x30..0x33`. | **Chương 2** (§2.3.1) & **Chương 3** (§3.2.3) |
| **7** | [`docs/SIMULATOR_AND_PATH_PLANNING_STRATEGY.md`](file:///d:/Project/Mircomouse/docs/SIMULATOR_AND_PATH_PLANNING_STRATEGY.md) & [`docs/PATH_PLANNING_PLAN.md`](file:///d:/Project/Mircomouse/docs/PATH_PLANNING_PLAN.md) | Mô hình động học vi sai (Differential Drive Kinematics), thuật toán bám quỹ đạo Pure Pursuit với khoảng cách nhìn trước (Lookahead distance $L_d = 12\text{ cm}$), bộ sinh quỹ đạo Cubic Bézier Spline, thuật toán biểu quyết ma trận 9 kịch bản bố trí vật cản ngẫu nhiên, khoảng cách an toàn tâm robot đến mặt hộp $\ge 9.4\text{ cm}$. | **Chương 2** (§2.2) & **Chương 4** (§4.2) |
| **8** | [`docs/BOM.md`](file:///d:/Project/Mircomouse/docs/BOM.md) | Bảng thống kê chi tiết linh kiện (Bill of Materials): Vi điều khiển STM32F401RCT6 Black Pill, Driver DRV8833, 2 động cơ DC N20 kèm đĩa mã hóa từ Encoder 1400 xung/vòng, 4 cảm biến VL53L0X, 2 mắt quang TCRT5000, IMU MPU-6050, Bluetooth HC-05. | **Chương 3** (§3.1) |
| **9** | [`firmware/app/robot_config.h`](file:///d:/Project/Mircomouse/firmware/app/robot_config.h) & [`firmware/app/main.c`](file:///d:/Project/Mircomouse/firmware/app/main.c) | Kiến trúc phần mềm bare-metal: Máy trạng thái hữu hạn FSM (ARMED, RUN2_AUTO, RUN1_MANUAL, BRAKE, RECOVERY), ngắt Systick 1ms, vòng lặp điều khiển vận tốc PID động cơ 100Hz, luồng đọc cảm biến khoảng cách ToF 20Hz, bộ lọc bù IMU Kalman/Complementary. | **Chương 4** (§4.1) |
| **10** | [`firmware/tools/host_sim.c`](file:///d:/Project/Mircomouse/firmware/tools/host_sim.c) | Bộ công cụ mô phỏng động học trên máy tính (Host Simulation Test Harness), kết quả chạy thử nghiệm 9/9 kịch bản vật cản đều cán đích thành công trong thời gian xấp xỉ 11 giây mà không va chạm hộp xốp hay đè vạch biên. | **Chương 5** (§5.1) |

---

## 4. BỐ CỤC CHI TIẾT CỦA BÁO CÁO TOÀN DIỆN

Báo cáo hoàn chỉnh gồm tối thiểu 20 – 30 trang, chia thành các phần và chương mục sau:

### PHẦN MỞ ĐẦU (Trang đầu đến trang danh mục)
1.  **Trang Bìa chính:** Khung viền đôi nghệ thuật UET, Quốc hiệu, Tên trường, Báo cáo bài tập lớn, Tên đề tài, Giảng viên, Nhóm sinh viên, Năm 2026.
2.  **Lời cảm ơn & Lời cam đoan:** Bày tỏ lòng cảm ơn tới Giảng viên hướng dẫn TS. Phạm Đức Quang và Bộ môn Hệ thống nhúng.
3.  **Tóm tắt đề tài (Abstract):** Tóm tắt giải pháp thiết kế phần cứng robot trên nền tảng STM32F401, mảng cảm biến kết hợp và thuật toán tự hành thích ứng (bằng cả Tiếng Việt và Tiếng Anh).
4.  **Mục lục tự động (Table of Contents):** Tự sinh từ các heading của Typst (`#outline(title: "MỤC LỤC", indent: auto)`).
5.  **Danh mục Hình vẽ (List of Figures):** Tự sinh danh sách hình ảnh (`#outline(title: "DANH MỤC HÌNH VẼ", target: figure.where(kind: image))`).
6.  **Danh mục Bảng biểu (List of Tables):** Tự sinh danh sách bảng số liệu (`#outline(title: "DANH MỤC BẢNG BIỂU", target: figure.where(kind: table))`).
7.  **Danh mục Thuật ngữ & Ký hiệu viết tắt (Glossary):** Bảng giải nghĩa các từ viết tắt chuyên ngành (AGV, MCU, GPIO, ToF, PWM, ADC, I2C, UART, IMU, DFM, DRC, PID, FSM, DFU...).

---

### PHẦN NỘI DUNG CHÍNH (Từ Chương 1 đến Chương 6)

#### CHƯƠNG 1: GIỚI THIỆU CHUNG & ĐẶT VẤN ĐỀ
*   **1.1. Bối cảnh đề tài và tính cấp thiết:** Sự phát triển của các phương tiện tự hành AGV trong công nghiệp logistics; Cuộc thi học thuật Micromouse; Thách thức về kích thước nhỏ gọn, xử lý thời gian thực, độ chính xác cao và bài toán tài nguyên hạn chế trên vi điều khiển nhúng.
*   **1.2. Mục tiêu nghiên cứu của đề tài:**
    *   *Mục tiêu chung:* Chế tạo hoàn thiện một robot Micromouse nhỏ gọn, tự chủ hoàn toàn từ phần cứng PCB đến thuật toán điều khiển nhúng.
    *   *Mục tiêu kỹ thuật cụ thể:* Tự thiết kế bo mạch 2 lớp tích hợp trọn vẹn, chạy chip STM32F401RCT6 ($84\text{ MHz}$); Hệ thống cảm biến đo đạc đa tầng (4 ToF laser + 2 dò line analog + IMU 6 trục); Thuật toán bám quỹ đạo Pure Pursuit đạt vận tốc trung bình $> 0.4\text{ m/s}$, vượt $100\%$ vật cản mà không chạm vạch biên.
*   **1.3. Phương pháp tiếp cận và Phạm vi đề tài:** Quy trình thiết kế theo chuẩn V-model; Giới hạn phạm vi theo điều kiện sa bàn và thể thức thi đấu chính thức.
*   **1.4. Bố cục cấu trúc của báo cáo:** Giới thiệu ngắn gọn nội dung của 5 chương tiếp theo.

#### CHƯƠNG 2: TỔNG QUAN BÀI TOÁN & CƠ SỞ LÝ THUYẾT
*   **2.1. Phân tích bài toán và thể thức luật thi đấu chính thức:**
    *   *Cấu trúc sa bàn:* Kích thước sân $180 \times 120\text{ cm}$, đường biên băng dính đen, 8 khối tĩnh + 2 khối ngẫu nhiên $10\text{ cm}$.
    *   *Thể thức thi đấu hai lượt:* Lượt 1 quét map/manual Bluetooth (3 phút, dồn thời gian dư sang lượt 2); Lượt 2 tự hành tính điểm (30s khóa cứng + 4 phút chạy tự động).
    *   *Phân tích công thức tính điểm & Chiến lược kỹ thuật cốt lõi:* Chứng minh bằng toán học vì sao điểm phạt đè vạch (-5đ) và mất thưởng chạy sạch (-10đ) đắt gấp nhiều lần điểm tốc độ $\Rightarrow$ Chiến lược kỹ thuật tối thượng: *"Về đích an toàn & né vật cản" $\gg$ "Không đè vạch" $\gg$ "Tốc độ"*.
*   **2.2. Mô hình động học vi sai (Differential Drive Kinematics):**
    *   Hệ phương trình vi phân mô tả chuyển động xe vi sai trong hệ tọa độ phẳng 2D: $\dot{x} = v \cos\theta$, $\dot{y} = v \sin\theta$, $\dot{\theta} = \omega$.
    *   Mối quan hệ giữa vận tốc dài $v$, vận tốc góc $\omega$ và vận tốc của hai bánh xe trái/phải ($v_L, v_R$): $v = \frac{v_R + v_L}{2}$, $\omega = \frac{v_R - v_L}{W}$ (với $W = 86\text{ mm}$ là khoảng cách trục hai bánh xe).
    *   Tính toán odometry từ số xung bộ mã hóa từ Encoder ($1400\text{ xung/vòng}$, đường kính bánh $34\text{ mm}$).
*   **2.3. Nguyên lý và đặc tính các cảm biến trên robot:**
    *   *Cảm biến khoảng cách laser ToF VL53L0X:* Nguyên lý thời gian bay của chùm photon $940\text{ nm}$, độ chính xác trong dải $30 - 1000\text{ mm}$, ưu điểm không phụ thuộc màu sắc vật cản so với cảm biến hồng ngoại cường độ phản xạ thông thường.
    *   *Cảm biến dò vạch phản xạ quang TCRT5000:* Nguyên lý quang phản xạ, đường cong đáp ứng khi di chuyển qua ranh giới giữa nền trắng (hệ số phản xạ cao) và băng dính đen (hệ số phản xạ thấp).
    *   *Cảm biến quán tính 6 trục IMU MPU-6050:* Con quay hồi chuyển Gyroscope 3 trục đo tốc độ góc $\omega_z$, gia tốc kế 3 trục đo gia tốc trọng trường, bộ lọc bù phối hợp (Complementary Filter) để khử trôi góc lái (Yaw Drift).
*   **2.4. Kiến trúc vi điều khiển STM32F401RCT6:**
    *   Lõi ARM Cortex-M4 có khối tính toán dấu phẩy động FPU đơn độ chính xác cao.
    *   Xung nhịp $84\text{ MHz}$, bộ nhớ $256\text{ KB}$ Flash và $64\text{ KB}$ SRAM.
    *   Hệ thống Timer nâng cao (TIM2 32-bit cho PWM, TIM3 & TIM4 cho Encoder Mode $\times 4$).

#### CHƯƠNG 3: THIẾT KẾ PHẦN CỨNG & SƠ ĐỒ KẾT NỐI NGOẠI VI GPIO
*   **3.1. Sơ đồ khối tổng thể của hệ thống phần cứng:**
    *   Sơ đồ liên kết giữa Khối nguồn $\rightarrow$ Khối xử lý trung tâm STM32 $\rightarrow$ Khối cảm biến (ToF, Line, IMU) $\rightarrow$ Khối công suất động lực DRV8833 $\rightarrow$ Khối truyền thông Bluetooth HC-05 & Giao diện người dùng (Nút bấm, LED).
*   **3.2. Thiết kế chi tiết các khối mạch chức năng:**
    *   *Khối nguồn:* Pin LiPo 2S, mạch bảo vệ quá dòng, module nguồn xung Buck MP1584EN ($5\text{V}/3\text{A}$), mạch chia điện áp đo pin ($R_1 = 100\text{ k}\Omega, R_2 = 33\text{ k}\Omega$) bảo vệ pin không bị xả cạn dưới $3.3\text{V/cell}$.
    *   *Khối động lực:* Mạch cầu H kép DRV8833, điện áp dẫn thấp $R_{\text{DS(on)}} \approx 0.2\Omega$, dòng đỉnh $2\text{A}$, kết nối PWM tần số $20\text{ kHz}$ từ Timer TIM2, chân kích hoạt nSLEEP qua `PA5`.
    *   *Khối mảng 4 ToF & Cơ chế đổi địa chỉ I2C động:* Bố trí hình cánh cung, 4 chân điều khiển `XSHUT_1..4` kéo thấp để đưa cảm biến vào chế độ ngủ, sau đó đánh thức tuần tự và ghi địa chỉ mới `0x30..0x33` qua bus I2C duy nhất (`PB8`/`PB9`).
    *   *Khối cảm biến dò vạch analog:* Mạch cực phát chung TCRT5000 nối thẳng vào ADC1 IN8 (`PB0`) và IN9 (`PB1`), loại bỏ mạch so sánh rời Op-Amp, cho phép đo tương tự 12-bit để tự cân chỉnh nền và kích hoạt ngắt Analog Watchdog.
*   **3.3. Bảng phân bổ chân GPIO chi tiết (Bản V3 tối ưu 18 chân):**
    *   Trình bày bảng Markdown/Typst chi tiết gồm: Chân Pin MCU, Tên tín hiệu, Chức năng ngoại vi, Chế độ cấu hình, và Mô tả nhiệm vụ kỹ thuật.
    *   Khẳng định bảo vệ 100% chân nạp USB DFU (`PA11`/`PA12`), chân nạp SWD (`PA13`/`PA14`), chân cấu hình Boot0.
*   **3.4. Thiết kế mạch in PCB và tuân thủ tiêu chuẩn gia công DFM:**
    *   Thiết kế 2 lớp trên KiCad 10, phân vùng số/tương tự/công suất hợp lý, phủ đồng Ground Pour cả 2 mặt.
    *   Quy chuẩn độ rộng nét mạch: Tín hiệu $0.3\text{ mm}$, Nguồn cấp $0.8\text{ mm}$, Mạch động lực pin $1.2\text{ mm}$.
    *   Vùng cách ly an toàn xung quanh 4 lỗ ốc gá động cơ H1-H4 (Keepout radius $2.6\text{ mm}$, khoảng cách đồng thực tế an toàn $> 1.45\text{ mm}$).
    *   Kết quả kiểm tra quy tắc thiết kế (DRC): $0$ lỗi hở mạch, $0$ lỗi chạm chập khoảng cách đồng. Trọn bộ file Gerber chuẩn RS-274X và file khoan sẵn sàng gia công tại JLCPCB.

#### CHƯƠNG 4: KIẾN TRÚC PHẦN MỀM NHÚNG & THUẬT TOÁN ĐIỀU KHIỂN
*   **4.1. Kiến trúc phân tầng phần mềm nhúng bare-metal:**
    *   *Tầng HAL/LL:* Khởi tạo ngoại vi cấu hình phần cứng không phụ thuộc RTOS để tối ưu độ trễ và tiết kiệm bộ nhớ.
    *   *Tầng dịch vụ điều khiển (Services):* Máy trạng thái hữu hạn FSM gồm 5 trạng thái chính: `STATE_ARMED` (30s khóa cứng hiệu chuẩn), `STATE_RUN2_AUTO` (chạy tự hành bám đường), `STATE_RUN1_MANUAL` (quét map thủ công qua Bluetooth), `STATE_BRAKE_LINE` (phản xạ phanh khẩn cấp khi gặp vạch), `STATE_RECOVERY` (phục hồi khi bị can thiệp).
    *   *Bộ điều khiển vòng kín vận tốc động cơ:* Bộ điều khiển PID kép chu kỳ $10\text{ ms}$ ($100\text{ Hz}$) dựa trên phản hồi xung Encoder từ TIM3/TIM4.
*   **4.2. Thuật toán điều khiển chuyển động và Né vật cản thích ứng:**
    *   *Thuật toán bám đường Pure Pursuit:* Nguyên lý tính toán bán kính cong $R = \frac{L_d^2}{2 \Delta y}$ để bám điểm mục tiêu phía trước quỹ đạo.
    *   *Bộ thư viện 9 quỹ đạo Bézier mẫu:* Tính toán sẵn 9 lộ trình trơn tru cho 9 tổ hợp vị trí xuất hiện của 2 khối hộp ngẫu nhiên.
    *   *Thuật toán biểu quyết ma trận cảm biến ToF (ToF Voting Matrix):* Khi robot tiếp cận các nút giao quyết định, 4 cảm biến laser quét khoảng cách liên tục ở chu kỳ $50\text{ ms}$; thuật toán đối chiếu dữ liệu với bảng xác suất để nhận diện chính xác vị trí hộp xốp và kích hoạt quỹ đạo tối ưu tương ứng.
    *   *Hệ thống an toàn phản xạ nhanh (Line Analog Watchdog):* Ngắt phần cứng AWD ngắt cầu H chỉ trong $< 5\ \mu\text{s}$ khi mức điện áp vượt ngưỡng vạch đen, sau đó kích hoạt chuỗi hành vi lùi xe và đánh lái quay vào trong sân.

#### CHƯƠNG 5: THỬ NGHIỆM MÔ PHỎNG, ĐÁNH GIÁ KẾT QUẢ & KẾ HOẠCH TRIỂN KHAI
*   **5.1. Thử nghiệm trên mô phỏng máy tính (Host Simulation Harness):**
    *   Mô tả công cụ mô phỏng động học viết bằng ngôn ngữ C (`firmware/tools/host_sim.c`) tích hợp chính xác mô hình sa bàn thi đấu.
    *   Kết quả kiểm thử trên toàn bộ 9 kịch bản bố trí vật cản: $9/9$ kịch bản đều hoàn thành đường chạy, thời gian trung bình đạt $\approx 11\text{ giây}$, khoảng cách tối thiểu giữa robot và mép hộp xốp đạt $9.4\text{ cm}$ (đạt hệ số an toàn cao).
*   **5.2. Đánh giá tính khả thi và Mức độ đáp ứng yêu cầu kỹ thuật:**
    *   Đối chiếu với bảng mục tiêu kỹ thuật đề ra tại Chương 1: Tối ưu chi phí, khả năng gia công sản xuất, tính đáp ứng thời gian thực và độ an toàn điểm số.
*   **5.3. Kế hoạch chế tạo phần cứng, hiệu chuẩn và thử nghiệm thực địa:**
    *   Quy trình 5 bước: Hàn lắp ráp linh kiện PCB $\rightarrow$ Nạp và kiểm thử từng ngoại vi phần cứng độc lập $\rightarrow$ Hiệu chuẩn hệ số PID bánh xe và góc đặt cảm biến $\rightarrow$ Chạy thử nghiệm sa bàn thực tế $\rightarrow$ Tinh chỉnh thông số thi đấu.

#### KẾT LUẬN & HƯỚNG PHÁT TRIỂN
*   **Kết luận:** Đề tài đã hoàn thành xuất sắc mục tiêu thiết kế toàn diện một robot Micromouse tự hành từ bản vẽ mạch in đến kiến trúc phần mềm nhúng điều khiển thông minh.
*   **Hướng phát triển tiếp theo:** Nâng cấp thuật toán SLAM thời gian thực; Ứng dụng cảm biến LiDAR thu nhỏ; Tích hợp thuật toán học tăng cường (Reinforcement Learning) trên vi điều khiển có hỗ trợ gia tốc mạng nơ-ron Edge AI.

#### TÀI LIỆU THAM KHẢO
*   Liệt kê đầy đủ các tài liệu tham khảo theo chuẩn trích dẫn IEEE (Datasheet STM32F401, VL53L0X, DRV8833, Giáo trình Hệ thống nhúng UET, các công trình nghiên cứu về Pure Pursuit và Micromouse quốc tế).

---

## 5. HƯỚNG DẪN CÂU LỆNH BIÊN DỊCH VÀ XÁC MINH FILE PDF BẰNG TYPST

Thư mục làm việc của báo cáo đặt tại `d:/Project/Mircomouse/report`.

### 5.1. Lệnh biên dịch chính thức ra PDF
Mở terminal PowerShell tại thư mục gốc dự án (`d:\Project\Mircomouse`) và thực thi lệnh:

```powershell
typst compile report/main.typ report/Bao_Cao_Nhung_Micromouse.pdf
```

> **Lưu ý quan trọng về Sandbox Typst:**  
> Mọi file hình ảnh chèn vào báo cáo phải nằm trong thư mục con `report/images/` để tránh lỗi sandbox escaping. Nếu chèn hình ngoài thư mục `report/`, phải thêm cờ `--root .`:
> ```powershell
> typst compile --root . report/main.typ report/Bao_Cao_Nhung_Micromouse.pdf
> ```

### 5.2. Lệnh theo dõi tự động cập nhật (Live-reload) khi soạn thảo
Khi đang viết mã và muốn xem ngay kết quả PDF mỗi lần nhấn Lưu (`Ctrl + S`):

```powershell
typst watch report/main.typ report/Bao_Cao_Nhung_Micromouse.pdf
```

### 5.3. Lệnh kiểm tra số trang và xuất ảnh xem trước (Preview) bằng Python
Để đảm bảo chất lượng đồ họa và bố cục không bị tràn dòng hay lỗi trang mồ côi:

```powershell
# Kiểm tra tổng số trang và dung lượng văn bản mỗi trang
python -c "import pypdf; reader = pypdf.PdfReader('report/Bao_Cao_Nhung_Micromouse.pdf'); print(f'Tong so trang: {len(reader.pages)}'); [print('Trang', i+1, 'co', len(reader.pages[i].extract_text()), 'ky tu') for i in range(len(reader.pages))]"

# Render trang bìa thành ảnh PNG để kiểm tra khung viền
python -c "import pypdfium2 as pdfium; doc = pdfium.PdfDocument('report/Bao_Cao_Nhung_Micromouse.pdf'); doc[0].render(scale=2).to_pil().save('report/images/preview_cover.png'); print('Da luu anh bia thanh cong!')"
```

---

## 6. PROMPT MẪU DÀNH CHO CLAUDE CODE (SẴN SÀNG COPY & PASTE)

Dưới đây là nội dung prompt chuẩn xác nhất để người dùng gửi trực tiếp cho Claude Code khi cần mở rộng hoặc viết mới file báo cáo:

```text
Chào Claude, hãy đóng vai trò là một kỹ sư hệ thống nhúng và nghiên cứu viên xuất sắc của Trường Đại học Công nghệ – ĐHQGHN (VNU-UET). 

Nhiệm vụ của bạn là đọc kỹ tài liệu hướng dẫn tại file `docs/QUY_TRINH_BAO_CAO_TYPST.md`, sau đó chỉnh sửa và hoàn thiện file `report/main.typ` cùng `report/uet_template.typ` để xuất bản ra file PDF `report/Bao_Cao_Nhung_Micromouse.pdf`.

BẠN BẮT BUỘC PHẢI TUÂN THỦ CÁC QUY TẮC SAU:

1. ĐỌC TÀI LIỆU TRƯỚC KHI VIẾT:
Trước khi viết hoặc mở rộng bất kỳ chương nào, bạn hãy dùng công cụ đọc file để đọc kỹ các tài liệu kỹ thuật trong thư mục `docs/`:
- `docs/LUAT_THI_NHUNG_CHINH_THUC.md` (Luật thi, kích thước sân 180x120cm, 8 hộp tĩnh + 2 hộp ngẫu nhiên, công thức điểm, chiến thuật an toàn).
- `docs/GPIO_MAP.md` (Bảng phân bổ 18 chân GPIO V3, TIM2 PWM 20kHz, TIM3/TIM4 Encoder, ADC1 IN8/IN9 dò line, I2C1 4 ToF + IMU, XSHUT PB12..PB15, UART Bluetooth).
- `docs/PCB_ROUTING_PLAN_V3.md` & `docs/implementation_plan_pcb_v3.md` (Mạch in 2 lớp, độ rộng nét mạch 0.3mm / 0.8mm / 1.2mm, keepout 4 lỗ ốc H1-H4 bán kính 2.6mm, kết quả DRC 100% Pass, DFM JLCPCB).
- `docs/POWER.md` (Pin LiPo 2S 7.4V-8.4V, Buck MP1584 5V/3A, LDO 3.3V, cầu chia áp R1=100k, R2=33k trên PA4).
- `docs/LINE_SENSOR_INTEGRATION.md` (TCRT5000 cực phát chung, ADC1 IN8/IN9, Analog Watchdog).
- `docs/TOF_SENSOR_ARRAY_SPECIFICATION.md` (4 ToF VL53L0X cánh cung, đổi địa chỉ động qua XSHUT thành 0x30..0x33).
- `docs/SIMULATOR_AND_PATH_PLANNING_STRATEGY.md` & `docs/PATH_PLANNING_PLAN.md` (Động học vi sai, Pure Pursuit Ld=12cm, 9 quỹ đạo Bézier, ToF voting, khoảng cách an toàn >=9.4cm).
- `firmware/app/robot_config.h`, `firmware/app/main.c`, `firmware/tools/host_sim.c` (Cấu trúc mã bare-metal FSM, kết quả mô phỏng 9 kịch bản cán đích ~11s).

2. QUY CHUẨN TYPOGRAPHY & ĐỊNH DẠNG:
- Font chữ: Times New Roman, chữ thường (regular), màu đen tuyền (#000000), cỡ chữ thân bài 14pt.
- Giãn dòng: leading 0.95em (tương đương 1.35 - 1.4 lần), thụt đầu dòng 1cm, căn đều hai bên (justify: true).
- Căn lề trang A4 chuẩn UET: Trái 3.0cm, Phải 2.0cm, Trên 2.5cm, Dưới 2.5cm.
- Trang bìa có khung viền đôi nghệ thuật UET theo mẫu LaTeX Lê Duy Quang.
- Hình ảnh tham chiếu trong thư mục `report/images/`.

3. THÔNG TIN ĐỀ TÀI:
- Trường Đại học Công nghệ – ĐHQGHN
- Môn học: Nhập môn Hệ thống nhúng (Lớp học phần: 2627I_ELT3240_1)
- Đề tài: THIẾT KẾ VÀ CHẾ TẠO ROBOT MICROMOUSE TỰ HÀNH GIẢI MÊ CUNG VÀ NÉ VẬT CẢN TRÊN NỀN TẢNG STM32F4
- Giảng viên hướng dẫn: TS. Phạm Đức Quang
- Sinh viên: Nguyễn Thanh Thế (24022911), Phạm Quốc Hưng (24022877), Nguyễn Tài Đức (24021737)
- Hà Nội – 2026.

Sau khi chỉnh sửa xong, hãy chạy lệnh:
`typst compile report/main.typ report/Bao_Cao_Nhung_Micromouse.pdf`
và kiểm tra file PDF đầu ra không có lỗi biên dịch.
```
