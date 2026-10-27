#set page(
  paper: "presentation-16-9",
  margin: (x: 1.2cm, y: 1.0cm),
  fill: rgb("ffffff"),
)

#set text(
  font: "Times New Roman",
  size: 11.2pt,
  fill: rgb("000000"),
  lang: "vi",
)

#align(center + horizon)[
  #table(
    columns: (18%, 18%, 18%, 46%),
    align: (center + horizon, center + horizon, center + horizon, left + horizon),
    stroke: 0.8pt + rgb("000000"),
    fill: (x, y) => rgb("ffffff"),
    inset: (x: 10pt, y: 9.5pt),

    // Header row - fill white, bold text
    table.header(
      [*Khối chức năng*],
      [*Chân MCU*],
      [*Ngoại vi phần cứng*],
      [*Cấu hình & Thông số kỹ thuật*],
    ),

    // Data rows
    [*PWM Động cơ*],
    [PA0, PA1, PA2, PA3],
    [TIM2 (CH1 -- CH4)],
    [PWM 20 kHz, Center-aligned mode, Prescaler = 0, ARR = 4999 (Clock 100 MHz). Điều khiển duty cycle 0 -- 100%.],

    [*Encoder Động cơ Trái*],
    [PA6, PA7],
    [TIM3 (CH1, CH2)],
    [Encoder Interface Mode (TI12, x4 count), 840 xung/vòng bánh xe (đĩa từ 7 xung, hộp số 1:30).],

    [*Encoder Động cơ Phải*],
    [PB6, PB7],
    [TIM4 (CH1, CH2)],
    [Encoder Interface Mode (TI12, x4 count), 840 xung/vòng bánh xe, hoạt động độc lập với TIM3.],

    [*Cảm biến Dò Vạch (Mũi xe)*],
    [PB0, PB1],
    [ADC1 (IN8, IN9)],
    [ADC 12-bit SAR, thời gian lấy mẫu ~0.4 µs. Đọc tín hiệu quang phản xạ từ phototransistor ITR1502.],

    [*Nguồn LED Phát IR*],
    [PA8],
    [GPIO Output],
    [Điều khiển Gate N-MOSFET AO3400A (Q2) đóng/ngắt nguồn cathode cho 2 LED phát ITR1502SR40A.],

    [*Bus Cảm biến (ToF & IMU)*],
    [PB8, PB9],
    [I2C1 (SCL, SDA)],
    [I2C Fast-mode 400 kHz, pull-up 4.7 k#math.Omega (song song trở bus). Giao tiếp 4x VL53L0X và 1x MPU-6050.],

    [*Đổi địa chỉ 4x ToF*],
    [PB12, PB13, PB14, PB15],
    [GPIO Output],
    [Chân XSHUT điều khiển khởi động tuần tự để cấu hình lại địa chỉ I2C (0x30, 0x31, 0x32, 0x33).],

    [*Giao tiếp Bluetooth HC-05*],
    [PA9, PA10],
    [USART1 (TX, RX)],
    [Baudrate 115200 bps (8N1). Nhận lệnh điều khiển Lượt 1 và truyền telemetry thời gian thực 50 Hz.],

    [*Đo Điện áp Pin LiPo*],
    [PA4],
    [ADC1 (IN4)],
    [Cầu phân áp 100 k#math.Omega / 33 k#math.Omega (tỷ số 4.03). Ngưỡng cảnh báo điện áp thấp: 6.6 V (3.3 V/cell).],
  )
]
