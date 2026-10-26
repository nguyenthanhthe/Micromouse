# 📑 TÀI LIỆU CHUẨN BỊ BÁO CÁO GIỮA KỲ & PHẢN BIỆN (NHÓM 16)
> **Học phần:** Nhập môn Hệ thống nhúng (`2627I_ELT3240_1`) — Trường ĐH Công nghệ, ĐHQGHN (VNU-UET)  
> **Giảng viên hướng dẫn:** TS. Phạm Đức Quang  
> **Sinh viên thực hiện (Nhóm 16):**
> - **Nguyễn Thanh Thế** — MSSV: `24022911`
> - **Phạm Quốc Hưng** — MSSV: `24022877`
> - **Nguyễn Tài Đức** — MSSV: `24021737`
> **Nền tảng:** Robot tự hành Micromouse STM32F411CEU6 (Arm Cortex-M4 @ 100MHz)

---

## MỤC LỤC
1. [Cấu trúc Slide Báo cáo Giữa kỳ (11 Slide Chuẩn)](#1-cấu-trúc-slide-báo-cáo-giữa-kỳ)
2. [Sơ đồ Chân & Bảng Phân bổ Ngoại vi Vi điều khiển](#2-sơ-đồ-chân--bảng-phân-bổ-ngoại-vi)
3. [Kiến trúc Hệ thống Tổng thể](#3-kiến-trúc-hệ-thống-tổng-thể)
4. [Trả lời Chi tiết 5 Câu hỏi Phản biện Trọng tâm của Giảng viên](#4-trả-lời-chi-tiết-5-câu-hỏi-phản-biện)
   - [Câu 1: Làm sao để điều hướng được motor?](#câu-1-làm-sao-để-điều-hướng-được-motor)
   - [Câu 2: Làm sao để thay đổi được: độ rộng xung, biên độ xung, tần số xung?](#câu-2-làm-sao-để-thay-đổi-được-độ-rộng-xung-biên-độ-xung-tần-số-xung)
   - [Câu 3: Cách lập trình dùng Polling hay Interrupt? So sánh & Show code](#câu-3-cách-lập-trình-dùng-polling-hay-interrupt)
   - [Câu 4: Hệ thống gồm những cấu phần nào? Code & Lý do lựa chọn](#câu-4-hệ-thống-gồm-những-cấu-phần-nào-lý-do-lựa-chọn)
   - [Câu 5: Tại sao phải đọc tín hiệu vào? Cổng vào & So sánh giao thức UART/I2C/SPI](#câu-5-tại-sao-phải-đọc-tín-hiệu-vào-cổng-vào--giao-thức-truyền-thông)

---

## 1. CẤU TRÚC SLIDE BÁO CÁO GIỮA KỲ

| Slide | Tiêu đề | Nội dung chính cần trình bày | Điểm nhấn kỹ thuật |
|:---:|---|---|---|
| **Slide 1** | **Trang bìa** | Tên đề tài, Nhóm 16, GVHD TS. Phạm Đức Quang, Logo VNU-UET | Thiết kế chuyên nghiệp, nêu rõ lớp học phần |
| **Slide 2** | **Bài toán & Yêu cầu Kỹ thuật** | Sa bàn chữ U ($180 \times 120\text{ cm}$), 8 vật cản tĩnh + 2 ngẫu nhiên ($3 \times 3 = 9$ kịch bản). Khe giữa cấm đi tắt. | Chiến lược: Chạy sạch & Né vật cản $\gg$ Tốc độ (phạt đè vạch $-15$đ, đâm hộp $-30$đ). |
| **Slide 3** | **Kiến trúc Hệ thống Tổng thể** | Sơ đồ khối 5 phần cứng: Xử lý, Động lực, Cảm biến, Nguồn, Giao tiếp. | Phân nhánh nguồn động lực/điều khiển; module hóa 100% qua header $2.54\text{ mm}$. |
| **Slide 4** | **Sơ đồ Chân & Phân bổ Ngoại vi** | Bảng phân bổ chân MCU STM32F411: TIM2 PWM, TIM3/4 Encoder x4, ADC1 AWD, I2C1, USART1. | Tận dụng tối đa bộ giải mã encoder phần cứng, PWM đồng bộ pha và ngắt Analog Watchdog. |
| **Slide 5** | **Thiết kế Phần cứng Bo mạch Carrier V3** | Kích thước $90 \times 81.5\text{ mm}$, 2 lớp (KiCad 10). Mạch tiếp địa GND liền khối ($>5100\text{ mm}^2$). | Vượt qua 100% DRC (0 unconnected, 0 clearance errors). Mạch bảo vệ SS34 chống ngược pin. |
| **Slide 6** | **Khối Cảm biến & Cơ chế Nhận diện** | Mảng 4 cảm biến laser ToF VL53L0X góc $+45^\circ, +10^\circ, -10^\circ, -45^\circ$. Đổi địa chỉ động qua chân XSHUT. IMU MPU-6050. | Đo cự ly độc lập với màu sắc vật cản; thuật toán biểu quyết (Voting Matrix) xác định hộp ngẫu nhiên. |
| **Slide 7** | **Kiến trúc Phần mềm Bare-metal C** | Mô hình phân tầng: `bsp` $\rightarrow$ `drivers` $\rightarrow$ `control` $\rightarrow$ `navigation` $\rightarrow$ `app`. | Dung lượng tối ưu ($40.6\text{ KB}$ Flash, $3.6\text{ KB}$ RAM). Máy trạng thái FSM 6 pha (`ARMED`, `RUN`, `RECOVERY`...). |
| **Slide 8** | **Nguyên lý Điều khiển Động cơ & Bám Quỹ đạo** | Điều khiển vi sai 2 bánh; vòng kín PI vận tốc $200\text{ Hz}$ bù điện áp thực tế $u/V_{bat}$ và ma sát tĩnh; Pure Pursuit bám 9 quỹ đạo. | Tuyến tính hóa qua Slow Decay; quỹ đạo nới rộng biên an toàn $\ge 9.4\text{ cm}$. |
| **Slide 9** | **Cơ chế An toàn: Ngắt Analog Watchdog** | 2 mắt quang ITR1502SR40A nối thẳng kênh ADC chèn (Injected). Ngắt phần cứng AWD phản xạ phanh $\approx 33\ \mu\text{s}$. | Độ trễ cực thấp: ở $28\text{ cm/s}$, xe đi chưa tới $0.01\text{ mm}$ đã phanh, chống đè vạch tuyệt đối. |
| **Slide 10** | **Kết quả Mô phỏng & Tiến độ** | Kết quả mô phỏng máy tính `host_sim.c`: 9/9 kịch bản vượt chướng ngại vật thành công 100%, thời gian $11 - 12\text{ s}$. | Đã xuất Gerber gia công PCB, hoàn thiện 100% firmware và bộ mô phỏng. |
| **Slide 11** | **Kế hoạch Hoàn thiện & Thử nghiệm** | Kế hoạch lắp ráp phần cứng, đo đạc ngưỡng phản xạ sàn thực tế, hiệu chỉnh tham số PID thực tế. | Sẵn sàng cho ngày thi đấu chính thức. |

---

## 2. SƠ ĐỒ CHÂN & BẢNG PHÂN BỔ NGOẠI VI

| Chân MCU | Tên Net | Ngoại vi STM32 | Chức năng kỹ thuật trong hệ thống |
|:---:|---|---|---|
| **PA0** | `MOT_IN1` | **TIM2_CH1** (AF1) | PWM Động cơ Trái (chiều 1) — Tần số băm xung $20\text{ kHz}$ đồng bộ pha |
| **PA1** | `MOT_IN2` | **TIM2_CH2** (AF1) | PWM Động cơ Trái (chiều 2) |
| **PA2** | `MOT_IN3` | **TIM2_CH3** (AF1) | PWM Động cơ Phải (chiều 1) |
| **PA3** | `MOT_IN4` | **TIM2_CH4** (AF1) | PWM Động cơ Phải (chiều 2) |
| **PA4** | `VBAT_SENSE` | **ADC1_IN4** | Đo điện áp pin Li-Po 2S qua cầu phân áp $R_1=100\text{k}\Omega, R_2=33\text{k}\Omega$ |
| **PA5** | `MOT_EEP` | GPIO Output | Kích hoạt chân `nSLEEP` của Driver DRV8833 |
| **PA6** | `ENC_L_A` | **TIM3_CH1** (AF2) | Kênh A Encoder Trái (Chế độ đếm xung phần cứng x4) |
| **PA7** | `ENC_L_B` | **TIM3_CH2** (AF2) | Kênh B Encoder Trái |
| **PA8** | `LINE_LED_EN` | GPIO Output | Kích hoạt N-MOSFET cấp nguồn LED phát hồng ngoại cảm biến vạch |
| **PA9** | `UART1_TX` | **USART1_TX** (AF7) | Truyền dữ liệu telemetry Bluetooth ($115200\text{ bps}$) |
| **PA10** | `UART1_RX` | **USART1_RX** (AF7) | Nhận lệnh điều khiển lái tay Lượt 1 qua Bluetooth |
| **PA15** | `BTN_START` | GPIO Input (Pull-up) | Nút nhấn xuất phát Lượt 2 (tích hợp khử rung $20\text{ ms}$) |
| **PB0** | `LINE_SENS_L` | **ADC1_IN8** | Tín hiệu tương tự cảm biến dò vạch mép Trái (chân chèn Injected + AWD) |
| **PB1** | `LINE_SENS_R` | **ADC1_IN9** | Tín hiệu tương tự cảm biến dò vạch mép Phải (chân chèn Injected + AWD) |
| **PB5** | `BTN_MODE` | GPIO Input (Pull-up) | Nút chọn chế độ hoạt động (Mapping / Recovery) |
| **PB6** | `ENC_R_A` | **TIM4_CH1** (AF2) | Kênh A Encoder Phải (Chế độ đếm xung phần cứng x4) |
| **PB7** | `ENC_R_B` | **TIM4_CH2** (AF2) | Kênh B Encoder Phải |
| **PB8** | `I2C1_SCL` | **I2C1_SCL** (AF4) | Xung nhịp bus I2C chung ($400\text{ kHz}$) cho 4 ToF và IMU |
| **PB9** | `I2C1_SDA` | **I2C1_SDA** (AF4) | Đường truyền dữ liệu bus I2C chung |
| **PB10** | `LED_STATUS` | GPIO Output | Đèn LED báo trạng thái robot (Active Low) |
| **PB12** | `XSHUT_1` | GPIO Output (OD) | Chân chọn địa chỉ ToF Chéo-Trái (+45°, chuyển sang `0x30`) |
| **PB13** | `XSHUT_2` | GPIO Output (OD) | Chân chọn địa chỉ ToF Trước-Trái (+10°, chuyển sang `0x31`) |
| **PB14** | `XSHUT_3` | GPIO Output (OD) | Chân chọn địa chỉ ToF Trước-Phải (−10°, chuyển sang `0x32`) |
| **PB15** | `XSHUT_4` | GPIO Output (OD) | Chân chọn địa chỉ ToF Chéo-Phải (−45°, chuyển sang `0x33`) |
| **PC13** | `MPU_INT` | **EXTI13** Input | Ngắt sườn lên báo dữ liệu sẵn sàng (Data Ready) từ IMU MPU-6050 |

---

## 3. KIẾN TRÚC HỆ THỐNG TỔNG THỂ

```
+---------------------------------------------------------------------------------+
|                                 PIN LI-PO 2S                                    |
|                             (7.4V - 8.4V, 450mAh)                               |
+---------------------------------------+-----------------------------------------+
                                        |
                 +----------------------+----------------------+
                 | (Nhánh Động lực)                            | (Nhánh Điều khiển)
                 v                                             v
       +-------------------+                         +-------------------+
       |  TI DRV8833 (VM)  |                         |  Buck MP1584EN    |
       |  Dual H-Bridge    |                         |  5V / 3A          |
       +---------+---------+                         +---------+---------+
                 | (PWM 20kHz)                                 | (5V)
                 v                                             v
       +-------------------+                         +-------------------+
       | 2x GA12-N20 Motor |                         | Kit STM32F411CEU6 |
       | 1:30 (500rpm 6V)  |                         | (LDO nội 3.3V)    |
       +---------+---------+                         +---------+---------+
                 |                                             |
                 | (Xung A/B Encoder)                          |
                 +-------------------------------------------->| TIM3, TIM4 (PA6/7, PB6/7)
                                                               |
  [2x Mắt dò vạch ITR1502SR40A]  ---(Analog IN8/IN9)--------->| ADC1 + AWD (PB0, PB1)
  [Phân áp đo pin 100k/33k]      ---(Analog IN4)------------->| ADC1 (PA4)
  [4x Laser ToF VL53L0X]         <--(I2C 400kHz + XSHUT)----->| I2C1 (PB8/9) + PB12..15
  [IMU 6-DoF MPU-6050]           <--(I2C 400kHz + EXTI13)---->| I2C1 (PB8/9) + PC13
  [Bluetooth HC-05]              <--(UART 115200 bps)-------->| USART1 (PA9, PA10)
  [2x Nút START / MODE]          ---(GPIO Pull-up)----------->| PA15, PB5
```

---

## 4. TRẢ LỜI CHI TIẾT 5 CÂU HỎI PHẢN BIỆN

### CÂU 1: LÀM SAO ĐỂ ĐIỀU HƯỚNG ĐƯỢC MOTOR?

#### 1. Nguyên lý Điều khiển Vi sai 2 bánh (Differential Drive):
Robot chuyển động dựa trên sự chênh lệch vận tốc giữa bánh trái ($v_L$) và bánh phải ($v_R$). Thuật toán Pure Pursuit tính ra vận tốc dài $v$ và vận tốc góc quay $\omega$, từ đó quy đổi:
$$v_L = v - \frac{\omega \cdot L}{2}, \quad v_R = v + \frac{\omega \cdot L}{2} \quad (L = 72\text{ mm})$$
- **Đi thẳng:** $v_L = v_R > 0$
- **Lùi xe:** $v_L = v_R < 0$
- **Rẽ trái:** $v_L < v_R$ (hoặc quay tại chỗ: $v_L = -v_R < 0$)
- **Rẽ phải:** $v_L > v_R$ (hoặc quay tại chỗ: $v_R = -v_L < 0$)

#### 2. Nguyên lý Cầu H DRV8833 & Chế độ Slow Decay (Drive/Brake):
Mỗi động cơ được cấp bởi 2 chân logic điều khiển cầu H:
- **Quay thuận:** 1 chân giữ mức CAO ($100\%$), chân còn lại cấp PWM bù $(1 - \text{duty})$. Chế độ Slow Decay giữ mối quan hệ giữa duty cycle và tốc độ mang tính tuyến tính.
- **Đảo chiều (Quay nghịch):** Hoán đổi vai trò mức tín hiệu giữa 2 chân.
- **Phanh điện động (Brake):** Cả 2 chân cùng lên mức CAO ($100\%$) $\rightarrow$ Nối tắt 2 cực motor xuống GND qua 2 FET dưới của cầu H, triệt tiêu quán tính tức thì.
- **Thả trôi (Coast):** Cả 2 chân cùng về mức THẤP ($0\%$) $\rightarrow$ Cầu H ở trạng thái trở kháng cao (Hi-Z).

#### 3. Minh chứng mã nguồn (`firmware/drivers/drv8833.c`):
```c
static void channel(float duty, uint16_t *in_a, uint16_t *in_b)
{
    if (duty > 1.0f)  duty = 1.0f;
    if (duty < -1.0f) duty = -1.0f;

    uint16_t off = (uint16_t)((1.0f - (duty < 0.0f ? -duty : duty)) * (float)BSP_PWM_MAX);
    if (duty >= 0.0f) {
        *in_a = BSP_PWM_MAX; // Chân A giữ HIGH
        *in_b = off;         // Chân B phát xung PWM đảo
    } else {
        *in_a = off;         // Đảo chiều: Chân A mang PWM đảo
        *in_b = BSP_PWM_MAX; // Chân B giữ HIGH
    }
}

void drv8833_set(float left, float right)
{
    uint16_t in1, in2, in3, in4;
    channel(left * (float)MOTOR_LEFT_SIGN, &in1, &in2);
    channel(right * (float)MOTOR_RIGHT_SIGN, &in3, &in4);
    bsp_pwm_set(in1, in2, in3, in4); // Ghi trực tiếp vào TIM2->CCR1..4
}
```

---

### CÂU 2: LÀM SAO ĐỂ THAY ĐỔI ĐƯỢC: ĐỘ RỘNG XUNG, BIÊN ĐỘ XUNG, TẦN SỐ XUNG?

#### 1. Thay đổi Tần số xung (PWM Frequency):
- **Công thức:**
  $$f_{PWM} = \frac{f_{TIM\_CLK}}{(PSC + 1) \times (ARR + 1)}$$
- **Cách thay đổi:** Thay đổi giá trị thanh ghi Prescaler (`PSC`) hoặc Auto-Reload Register (`ARR`) của Timer.
- **Thực tế trong bài (`firmware/bsp/bsp_pwm.c`):**
  TIM2 chạy từ xung nhịp bus APB1 Timer Clock = $84\text{ MHz}$. Nhóm cấu hình:
  ```c
  TIM2->PSC = 0;
  TIM2->ARR = BSP_PWM_MAX - 1U; // BSP_PWM_MAX = 4200
  ```
  $\Rightarrow f_{PWM} = \frac{84\text{ MHz}}{(0 + 1) \times 4200} = \mathbf{20\ kHz}$.
  *(Tần số $20\text{ kHz}$ nằm ngoài dải nghe thấy của người $20\text{ Hz} - 20\text{ kHz}$, triệt tiêu hoàn toàn tiếng rít của motor).*

#### 2. Thay đổi Độ rộng xung (Pulse Width / Duty Cycle):
- **Công thức:** Duty cycle $D = \frac{CCR}{ARR + 1}$, thời gian mức cao $t_{on} = \frac{CCR}{f_{TIM\_CLK} / (PSC + 1)}$.
- **Cách thay đổi:** Nạp giá trị mới vào thanh ghi Capture/Compare Register `TIM2->CCRx` ($x = 1..4$).
- **Thực tế trong bài (`firmware/bsp/bsp_pwm.c`):**
  ```c
  void bsp_pwm_set(uint16_t in1, uint16_t in2, uint16_t in3, uint16_t in4)
  {
      TIM2->CCR1 = in1 > BSP_PWM_MAX ? BSP_PWM_MAX : in1;
      TIM2->CCR2 = in2 > BSP_PWM_MAX ? BSP_PWM_MAX : in2;
      TIM2->CCR3 = in3 > BSP_PWM_MAX ? BSP_PWM_MAX : in3;
      TIM2->CCR4 = in4 > BSP_PWM_MAX ? BSP_PWM_MAX : in4;
  }
  ```
  Giá trị nạp từ $0$ đến $4200$, tương ứng độ rộng xung biến thiên từ $0\%$ đến $100\%$.

#### 3. Thay đổi Biên độ xung (Pulse Amplitude) — *(Phân tích bẫy kỹ thuật)*:
- **Tại chân GPIO của Vi điều khiển (STM32):**
  - Biên độ xung logic luôn cố định ở **$3.3\text{ V}$** (chuẩn CMOS theo điện áp $V_{DD}$ của MCU).
  - **Phần mềm và thanh ghi vi điều khiển KHÔNG THỂ thay đổi biên độ xung này.**
- **Tại đầu ra động cơ (Sau Driver DRV8833):**
  - Đỉnh biên độ xung cấp vào động cơ bằng chính điện áp nguồn động lực $V_M$ ($V_{BAT} \approx 7.4\text{V} - 8.4\text{V}$ từ pin Li-Po 2S).
  - Muốn thay đổi biên độ xung vật lý: Bắt buộc phải thay đổi **nguồn cấp phần cứng $V_M$** (dùng mạch hạ áp Buck/Boost hoặc chiết áp công suất).
  - Trong thực tế điều khiển nhúng, ta không cần thay đổi biên độ đỉnh, mà thay đổi **Điện áp trung bình hiệu dụng**:
    $$V_{avg} = D \times V_{BAT}$$
    bằng cách điều biến độ rộng xung ($D$).

---

### CÂU 3: CÁCH LẬP TRÌNH DÙNG POLLING HAY INTERRUPT?

#### 1. Bảng so sánh bản chất:
- **Polling (Hỏi vòng):** CPU liên tục chạy vòng lặp kiểm tra cờ trạng thái ngoại vi. Ưu điểm: Đơn giản, dễ kiểm soát thứ tự. Nhược điểm: Chiếm dụng CPU vô ích, độ trễ phụ thuộc vào chu kỳ vòng lặp, dễ trễ sự kiện khẩn cấp.
- **Interrupt (Ngắt):** Ngoại vi tự phát tín hiệu phần cứng báo cho CPU; CPU lập tức tạm dừng luồng chính để thực thi hàm phục vụ ngắt (ISR). Ưu điểm: Phản xạ tức thì (nano/micro giây), tiết kiệm CPU. Nhược điểm: Phức tạp, nguy cơ tranh chấp tài nguyên (race condition), nếu ISR bị nghẽn sẽ treo hệ thống.

#### 2. Chiến lược của Nhóm 16: KIẾN TRÚC LAI (HYBRID ARCHITECTURE)

##### A. Các tác vụ dùng INTERRUPT:
1. **Ngắt Analog Watchdog (AWD) của ADC1 (Ưu tiên 0 — Cao nhất):** Phát hiện tức thời khi mắt dò vạch chớm chạm vạch băng dính đen, phanh xe trong $\approx 33\ \mu\text{s}$.
2. **Ngắt định thời Timer TIM10 chu kỳ $1\text{ kHz}$ (Ưu tiên 1):** Đảm bảo chu kỳ lấy mẫu Odometry và vòng điều khiển PI vận tốc $200\text{ Hz}$ chính xác tuyệt đối (Deterministic).
3. **Ngắt truyền nhận USART1 (Ưu tiên 3):** Đẩy dữ liệu vào/ra Ring Buffer của Bluetooth HC-05 không làm chặn (non-blocking) CPU.
4. **Ngắt ngoài EXTI13 (Ưu tiên 4):** Nhận sườn lên Data Ready từ MPU-6050.

##### B. Các tác vụ dùng POLLING:
1. **Giao tiếp I2C với 4 cảm biến ToF VL53L0X và MPU-6050:** Chạy trong vòng lặp nền `app_loop()` với thời gian chờ an toàn (timeout $5\text{ ms}$).
2. **Quét nút bấm START (PA15) và MODE (PB5):** Quét định kỳ chu kỳ $10\text{ ms}$ kèm thuật toán khử rung (debounce).
3. **Đo điện áp pin LiPo:** Lấy mẫu định kỳ $20\text{ ms}$ kết hợp bộ lọc trung bình trượt EMA 95/5.

#### 3. Minh chứng mã nguồn trong bài:

* **Code ngắt Analog Watchdog (`firmware/bsp/bsp_adc.c`):**
```c
void ADC_IRQHandler(void)
{
    if ((ADC1->SR & ADC_SR_AWD) && (ADC1->CR1 & ADC_CR1_AWDIE)) {
        ADC1->CR1 &= ~ADC_CR1_AWDIE; // Tắt ngắt tức thời
        ADC1->SR = ~ADC_SR_AWD;      // Xóa cờ ngắt
        bsp_adc_watchdog_callback();  // Gọi hàm phanh khẩn cấp safety_guard_line_irq()
    }
}
```

* **Code ngắt Timer điều khiển $1\text{ kHz}$ (`firmware/bsp/bsp_system.c`):**
```c
void TIM1_UP_TIM10_IRQHandler(void)
{
    if (TIM10->SR & TIM_SR_UIF) {
        TIM10->SR = ~TIM_SR_UIF;
        bsp_control_tick_callback(); // Cập nhật encoder, chạy vòng lặp PI vận tốc
    }
}
```

* **Code Polling cảm biến trong vòng lặp nền (`firmware/app/sensor_hub.c`):**
```c
void sensor_hub_poll(void)
{
    imu_service();   // Polling đọc IMU khi có cờ sẵn sàng
    tof_service();   // Polling lần lượt (Round-robin) 4 ToF qua bus I2C
    vbat_service();  // Polling đọc kênh ADC pin mỗi 20ms
}
```

#### 4. Lý do thiết kế:
- **Tại sao vạch biên phải dùng Ngắt?** Ở tốc độ $28\text{ cm/s}$, nếu dùng Polling gặp lúc CPU đang bận đọc cảm biến I2C mất $3\text{ ms}$, xe sẽ trôi thêm $1\text{ mm}$ và đè vạch (bị phạt $-15$ điểm). Dùng ngắt AWD, phản xạ chỉ mất $\approx 33\ \mu\text{s}$, xe di chuyển chưa tới $0.01\text{ mm}$ đã phanh.
- **Tại sao I2C không được dùng Ngắt?** Bus I2C rất dễ bị treo đường SDA (SDA stuck low) khi module cảm biến chập chờn hoặc nhiễu nguồn động cơ. Nếu đưa I2C vào trong ISR, CPU sẽ bị kẹt vĩnh viễn trong ngắt, làm mất toàn bộ khả năng điều khiển và phanh khẩn cấp.

---

### CÂU 4: HỆ THỐNG GỒM NHỮNG CẤU PHẦN NÀO? LÝ DO LỰA CHỌN?

| Cấu phần | Linh kiện lựa chọn | File mã nguồn | Lý do chọn (So sánh với phương án khác) |
|---|---|---|---|
| **Vi điều khiển trung tâm** | **STM32F411CEU6** *(Black Pill V3.1)* | [`bsp/`](file:///d:/Project/Mircomouse/firmware/bsp/) | **So với ATmega328P (Arduino Uno):** Uno là chip 8-bit, $16\text{ MHz}$, không FPU (tính số thực rất chậm), không đủ Timer 32-bit.<br>**So với ESP32:** ESP32 ngốn nguồn lớn ($>100\text{ mA}$), RTOS lõi kép gây trễ phi tất định, ít chân ngoại vi. STM32F411 có Cortex-M4 $84\text{ MHz}$, FPU phần cứng tính lượng giác Pure Pursuit tức thời, Timer phần cứng đếm xung encoder độc lập. |
| **Driver Động cơ** | **TI DRV8833** *(Dual H-Bridge MOSFET)* | [`drivers/drv8833.c`](file:///d:/Project/Mircomouse/firmware/drivers/drv8833.c) | **So với L298N:** L298N dùng BJT Darlington gây sụt áp $1.5 - 2.0\text{V}$, tỏa nhiệt lớn, kích thước cồng kềnh. DRV8833 dùng khóa MOSFET $R_{DS(on)} \approx 0.2\,\Omega$, không sụt áp, kích thước siêu nhỏ $15 \times 15\text{ mm}$, băm xung tới $50\text{ kHz}$ êm ái. |
| **Động cơ & Encoder** | **2x GA12-N20 (1:30, 500rpm 6V) + Encoder từ** | [`bsp/bsp_encoder.c`](file:///d:/Project/Mircomouse/firmware/bsp/bsp_encoder.c) | **So với động cơ bước:** Động cơ bước rất nặng và ngốn dòng liên tục.<br>**Động cơ N20:** Nhỏ nhẹ ($9\text{ g}$), hộp số kim loại cho mô-men xoắn khỏe, đĩa từ encoder 7 PPR giải mã 4x cho độ phân giải $840\text{ xung/vòng}$ bánh xe ($83.6\text{ xung/cm}$), đảm bảo điều khiển hồi tiếp vòng kín chính xác. |
| **Cảm biến khoảng cách** | **4x VL53L0X** *(Laser ToF 940nm)* | [`drivers/vl53l0x.c`](file:///d:/Project/Mircomouse/firmware/drivers/vl53l0x.c) | **So với siêu âm HC-SR04:** Siêu âm góc mở rộng ($30^\circ - 45^\circ$) bị dội góc tù, phản xạ sai ở cạnh hộp xốp, chu kỳ quét chậm ($20 - 50\text{ ms}$).<br>**So với Sharp IR GP2Y0A21:** Bị sai lệch cự ly do màu sắc vật thể.<br>**VL53L0X:** Đo trực tiếp thời gian bay photon độc lập với màu sắc hộp xốp, góc mở hẹp ($25^\circ$), chính xác từng mm. |
| **Cảm biến dò vạch** | **2x ITR1502SR40A** *(Quang phản xạ)* | [`drivers/itr1502.c`](file:///d:/Project/Mircomouse/firmware/drivers/itr1502.c) | Nối thẳng phototransistor vào ADC1 của vi điều khiển thay vì dùng module so sánh LM393 có biến trở cơ học. Loại bỏ nguy cơ rung lắc làm lệch biến trở, cho phép tự cân chỉnh ngưỡng sáng theo sàn thật và kích hoạt ngắt phần cứng Analog Watchdog. |
| **Cảm biến quán tính** | **IMU MPU-6050** *(Con quay 3 trục)* | [`drivers/mpu6050.c`](file:///d:/Project/Mircomouse/firmware/drivers/mpu6050.c) | Encoder bánh xe bị sai số nghiêm trọng khi bánh trượt trên sàn trơn. Con quay hồi chuyển (trục Z) đo trực tiếp vận tốc góc $\omega_z$, giúp bù trôi góc và định vị chính xác khi quay cua. |
| **Mạch nguồn** | **Pin LiPo 2S + Buck MP1584** | [`bsp/bsp_adc.c`](file:///d:/Project/Mircomouse/firmware/bsp/bsp_adc.c) | Tách riêng 2 nhánh: Động lực cấp thẳng pin $V_{BAT}$ cho động cơ; mạch điều khiển hạ qua Buck $5\text{V}/3\text{A}$ rồi qua LDO $3.3\text{V}$ trên kit. Chống sụt áp tức thời làm sập nguồn vi điều khiển. |

---

### CÂU 5: TẠI SAO PHẢI ĐỌC TÍN HIỆU VÀO? CỔNG VÀO & GIAO THỨC TRUYỀN THÔNG?

#### 1. Tại sao phải đọc tín hiệu vào?
- Robot tự hành là hệ thống điều khiển **phản hồi vòng kín (Closed-Loop Cyber-Physical System)**. Chu trình bắt buộc:
  $$\text{Sense (Cảm nhận)} \longrightarrow \text{Think (Xử lý)} \longrightarrow \text{Act (Hành động)}$$
- Không đọc tín hiệu vào, hệ thống trở thành **vòng hở (Open-Loop)**:
  - Không đọc Encoder & IMU $\rightarrow$ Robot không biết tọa độ $(x, y, \theta)$, đi lệch do bất đối xứng cơ khí.
  - Không đọc ToF $\rightarrow$ Không thể nhận diện được vị trí 2 khối hộp xốp bốc thăm ngẫu nhiên.
  - Không đọc cảm biến dò vạch $\rightarrow$ Chắc chắn đè vạch biên và bị xử thua.
  - Không đọc điện áp pin $\rightarrow$ Không thể bù sụt áp cho bộ điều khiển PI khi pin yếu dần.

#### 2. Tín hiệu vào dùng cổng gì trên vi điều khiển?
- **Cổng ADC tương tự (Analog Input):**
  - `PB0` (`ADC1_IN8`): Đọc tín hiệu cảm biến dò vạch Trái.
  - `PB1` (`ADC1_IN9`): Đọc tín hiệu cảm biến dò vạch Phải.
  - `PA4` (`ADC1_IN4`): Đọc điện áp pin LiPo qua cầu phân áp.
- **Cổng Timer đếm xung (Hardware Encoder Input):**
  - `PA6`, `PA7`: Kênh 1, 2 của `TIM3` (Encoder bánh Trái).
  - `PB6`, `PB7`: Kênh 1, 2 của `TIM4` (Encoder bánh Phải).
- **Cổng Số & Ngắt ngoài (Digital Input & EXTI):**
  - `PA15`: Ngõ vào nút bấm START (Pull-up).
  - `PB5`: Ngõ vào nút bấm MODE (Pull-up).
  - `PC13`: Chân ngắt ngoài `EXTI13` nhận sườn lên Data Ready từ MPU-6050.

---

#### 3. So sánh các Giao thức Truyền thông & Lý do Lựa chọn:

| Tiêu chí | UART | I2C | SPI |
|---|---|---|---|
| **Đặc tính truyền** | **Bất đồng bộ** (Không dây clock) | **Đồng bộ** (Có dây xung nhịp SCL) | **Đồng bộ** (Có dây xung nhịp SCK) |
| **Số dây tín hiệu** | **2 dây** (`TX`, `RX`) | **2 dây** (`SDA`, `SCL`) | **4 dây** (`MOSI`, `MISO`, `SCK`, `CS`) |
| **Chế độ truyền** | Full-Duplex (Song công toàn phần) | Half-Duplex (Bán song công) | Full-Duplex (Song công toàn phần) |
| **Cấu hình mạng** | Điểm - Điểm (Point-to-Point, 1-1) | Đa điểm bus (Multi-master/slave), phân biệt bằng **Địa chỉ (Address)** | Master - Đa Slave, phân biệt bằng **Dây chọn chip (CS riêng)** |
| **Tốc độ truyền** | Trung bình ($9600 - 115200\text{ bps}$) | Chuẩn $100\text{ kHz}$, Fast $400\text{ kHz}$, Fast+ $1\text{ MHz}$ | Rất cao (hàng chục $\text{MHz}$) |
| **Mạch phần cứng** | Đẩy-kéo (Push-Pull) | Cực máng hở (Open-Drain), **cần trở kéo lên (Pull-up)** | Đẩy-kéo (Push-Pull) |

#### Lý do chọn trong bài:
1. **Tại sao chọn I2C cho 4x ToF VL53L0X và IMU MPU-6050?**
   - **Tiết kiệm chân:** Chỉ cần đúng 2 dây (`PB8` - SCL, `PB9` - SDA) để mắc song song cả 5 thiết bị. Nếu dùng SPI, cần tối thiểu $3 + 5\text{ (chân CS riêng)} = 8\text{ chân GPIO}$, gây thiếu chân nghiêm trọng trên chip.
   - **Khả năng đổi địa chỉ động:** Dùng 4 chân `XSHUT` (`PB12..PB15`) để lần lượt đổi địa chỉ 4 ToF từ `0x29` sang `0x30..0x33`. Tốc độ $400\text{ kHz}$ hoàn toàn đáp ứng chu kỳ lấy mẫu của cảm biến.
2. **Tại sao chọn UART cho Bluetooth HC-05?**
   - Phù hợp với chuẩn truyền thông nối tiếp điểm-điểm giữa vi điều khiển và máy tính/điện thoại ở tốc độ $115200\text{ bps}$.
   - Dữ liệu dạng ký tự ASCII dễ dàng gỡ lỗi (debug) và theo dõi telemetry trực tiếp.
3. **Tại sao KHÔNG dùng SPI?**
   - Các module cảm biến ToF VL53L0X thương mại trên thị trường không có giao diện SPI.
   - Tốc độ $400\text{ kHz}$ của I2C đã hoàn toàn đáp ứng chu kỳ lấy mẫu $30\text{ ms}$, việc dùng SPI sẽ gây lãng phí chân GPIO không cần thiết.
