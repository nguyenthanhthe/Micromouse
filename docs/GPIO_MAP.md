# SƠ ĐỒ CHÂN GPIO — STM32F401RCT6 (Kit lkcg.vn, Black Pill V3.1, 2×20 @ 2.54 mm)

> **Phiên bản:** V3.0 (Cập nhật tối ưu toàn diện — 08/10/2026)  
> **Nguồn kit:** STM32F401RCT6 Type-C Development Board (lkcg.vn / WeAct Studio Black Pill V3.1)  
> **Socket carrier:** 2 hàng × 20 chân, pitch 2.54 mm, hai hàng cách nhau 15.24 mm (600 mil).  
> **Điểm mới bản V3:**  
> 1. Tích hợp 2 cảm biến dò vạch hồng ngoại trực tiếp vào chân ADC nội **PB0** (ADC1_IN8) và **PB1** (ADC1_IN9) — tốc độ quét 2.4 MSPS, không cần IC ngoài.  
> 2. Loại bỏ hoàn toàn DIP switch SW2 (thu hồi **PA8, PB3, PB4**).  
> 3. Tinh giản LED trạng thái: Giữ 1 đèn `LED_STATUS` tại **PB10** (giải phóng PB0, PB1 cho ADC dò vạch).  
> 4. Bảo vệ tuyệt đối chế độ nạp USB DFU: Bỏ trở R4, để hở **PB2 (BOOT1)**.

---

## 1. PHÂN BỔ NGOẠI VI THEO CHÂN MCU (BẢN V3 TỐI ƯU)

### 1.1 Động cơ & Driver DRV8833 (Timer đồng bộ hoàn hảo)

| Chân MCU | Chức năng | Tên Net | Peripheral | Đánh giá & Thiết kế phần cứng |
|---|---|---|---|---|
| **PA0** | PWM Motor Trái chiều 1 | `MOT_IN1` | **TIM2_CH1** (AF1) | Cả 4 kênh PWM động cơ đều nằm trên **cùng Timer 32-bit TIM2** (CH1–CH4). Đồng bộ pha $100\%$, tần số băm xung $20\text{ kHz}$ mượt mà, không lệch tần số giữa 2 bánh. |
| **PA1** | PWM Motor Trái chiều 2 | `MOT_IN2` | **TIM2_CH2** (AF1) |
| **PA2** | PWM Motor Phải chiều 1 | `MOT_IN3` | **TIM2_CH3** (AF1) |
| **PA3** | PWM Motor Phải chiều 2 | `MOT_IN4` | **TIM2_CH4** (AF1) |
| **PA5** | Kích hoạt driver (nSLEEP) | `MOT_EEP` | GPIO Output | Nối tiếp qua **R3 $2.2\text{ k}\Omega$** để bảo vệ MCU khỏi pull-up $47\text{ k}\Omega$ lên nguồn pin trên module DRV8833. |
| **PB2** | Chân BOOT1 phần cứng | `NC` | **BOOT1** | ⚠️ **CỰC KỲ QUAN TRỌNG:** PB2 là chân BOOT1 của STM32F401. **BẮT BUỘC KHÔNG HÀN R4 (DNP)**, để hở chân này để khi ấn giữ BOOT0 nạp code, chip vào đúng System Bootloader (DFU). IC DRV8833 đã có mạch tự ngắt bảo vệ quá dòng/quá nhiệt bằng phần cứng. |

### 1.2 Encoder 2 Động cơ N20 (Tự giải mã phần cứng x4)

| Chân MCU | Chức năng | Tên Net | Peripheral | Đánh giá & Cấu hình phần cứng |
|---|---|---|---|---|
| **PA6** | Encoder Trái pha A | `ENC_L_A` | **TIM3_CH1** (AF2) | **Encoder Trái:** Cấu hình **TIM3 Encoder Mode** (quadrature $\times 4$). Bộ đếm phần cứng của Timer tự tăng/giảm, giải phóng $100\%$ CPU khỏi việc ngắt đếm xung. |
| **PA7** | Encoder Trái pha B | `ENC_L_B` | **TIM3_CH2** (AF2) |
| **PB6** | Encoder Phải pha A | `ENC_R_A` | **TIM4_CH1** (AF2) | **Encoder Phải:** Cấu hình **TIM4 Encoder Mode** (quadrature $\times 4$). Chạy độc lập hoàn toàn với TIM3. |
| **PB7** | Encoder Phải pha B | `ENC_R_B` | **TIM4_CH2** (AF2) |

### 1.3 Cảm biến Dò Vạch Mép Mũi Xe (Tích hợp ADC nội siêu tốc — Điểm mới V3)

| Chân MCU | Chức năng | Tên Net | Peripheral | Đánh giá kỹ thuật |
|---|---|---|---|---|
| **PB0** | Mắt dò vạch Mép Trái | `LINE_SENS_L` | **ADC1_IN8** (12-bit) | Đọc tín hiệu analog từ phototransistor mũi xe mép trái. Tốc độ lấy mẫu ADC1 đạt tới **$2.4\text{ MSPS}$**, độ trễ micro-giây, phản xạ phanh tức thì khi chớm chạm vạch đen biên. |
| **PB1** | Mắt dò vạch Mép Phải | `LINE_SENS_R` | **ADC1_IN9** (12-bit) | Đọc tín hiệu analog từ phototransistor mũi xe mép phải. Hiệu chỉnh ngưỡng (threshold) tự động bằng phần mềm. |
| **PA8** | Bật LED phát hồng ngoại | `LINE_LED_EN` | GPIO Output | Điều khiển cực Gate của N-MOSFET Q2 (AO3400A) để cấp nguồn Catot cho 2 LED phát hồng ngoại ITR1502. Xuất mức 1 để bật LED phát. |

### 1.4 Bus I2C cho 4× ToF VL53L0X & IMU MPU6050

| Chân MCU | Chức năng | Tên Net | Peripheral | Đánh giá kỹ thuật |
|---|---|---|---|---|
| **PB8** | Xung nhịp I2C | `I2C1_SCL` | **I2C1_SCL** (AF4) | Chạy chuẩn Fast Mode $400\text{ kHz}$. Pull-up ngoài $4.7\text{ k}\Omega$ (R5/R6) song song với pull-up onboard module $\approx 2.35\text{ k}\Omega$. Cả 4 ToF và MPU6050 dùng chung bus này. |
| **PB9** | Dữ liệu I2C | `I2C1_SDA` | **I2C1_SDA** (AF4) |
| **PB12** | Đổi địa chỉ ToF Chéo-Trái (+45°) | `XSHUT_1` | GPIO Output | Địa chỉ sau khởi tạo: `0x30` |
| **PB13** | Đổi địa chỉ ToF Trước-Trái (+10°) | `XSHUT_2` | GPIO Output | Địa chỉ sau khởi tạo: `0x31` |
| **PB14** | Đổi địa chỉ ToF Trước-Phải (-10°) | `XSHUT_3` | GPIO Output | Địa chỉ sau khởi tạo: `0x32` |
| **PB15** | Đổi địa chỉ ToF Chéo-Phải (-45°) | `XSHUT_4` | GPIO Output | Địa chỉ sau khởi tạo: `0x33` |
| **PC13** | Ngắt dữ liệu IMU | `MPU_INT` | EXTI13 | Ngõ vào ngắt nhận tín hiệu Data Ready từ MPU6050 (địa chỉ I2C `0x68`). |

### 1.5 Bluetooth HC-05 (Điều khiển không dây Lượt 1) & Đo Pin

| Chân MCU | Chức năng | Tên Net | Peripheral | Đánh giá kỹ thuật |
|---|---|---|---|---|
| **PA9** | UART TX | `UART1_TX` | **USART1_TX** (AF7) | Nối chân RX của HC-05. Tốc độ baud $115200\text{ bps}$, phục vụ nhận lệnh lái thủ công ở Lượt 1. |
| **PA10** | UART RX | `UART1_RX` | **USART1_RX** (AF7) | Nối chân TX của HC-05. |
| **PA4** | Đo điện áp Pin LiPo | `VBAT_SENSE` | **ADC1_IN4** | Phân áp $R_1 = 100\text{ k}\Omega / R_2 = 33\text{ k}\Omega$ (hệ số chia 4.03). Mạch chống ngược pin dùng P-MOSFET Q2 (AO3401A) sụt áp $\approx 0\text{ V}$. Khi pin đầy $8.4\text{ V} \rightarrow 2.08\text{ V}$ an toàn. Ngưỡng báo pin yếu đặt tại $6.6\text{ V}$. |

### 1.6 Nút nhấn & LED chỉ thị

| Chân MCU | Chức năng | Tên Net | Ghi chú |
|---|---|---|---|
| **PB5** | Nút chọn chế độ | `BTN_MODE` | GPIO Input, pull-up $10\text{ k}\Omega$ (R8). Chống dội 20ms bằng phần mềm (mức 0 = nhấn). |
| **PA15** | Nút bấm xuất phát | `BTN_START` | GPIO Input, pull-up $10\text{ k}\Omega$ (R9). Cấu hình GPIO bình thường qua `HAL_GPIO_Init()` (mức 0 = nhấn). |
| **PB10** | Đèn báo trạng thái MCU | `LED_STATUS` | GPIO Output, điều khiển LED2 trắng qua R17 $390\Omega$. Cực Catot nối PB10, Anot nối +3V3 (Active-Low: mức 0 = SÁNG, mức 1 = TẮT). |
| — | Đèn báo nguồn 3.3V | `LED_PWR` | LED1 xanh lá nối cứng vào rail +3V3 qua R7 $470\Omega$. |

### 1.7 Chân không sử dụng / Dự phòng

| Chân MCU | Trạng thái | Ghi chú |
|---|---|---|
| **PB2** | NC | Chân BOOT1 phần cứng của STM32F4, để hở tự do |
| **PB3, PB4** | NC | Không sử dụng |
| **PC14, PC15** | Header J9 | Đưa ra header cắm dự phòng (tắt LSE) |
| **PA11, PA12** | USB Type-C | Dành riêng cho cổng USB-C DFU của kit Black Pill |
| **PA13, PA14** | Header SWD | Dành riêng cho cổng nạp ST-Link SWD của kit |

---

## 2. BẢNG ĐỐI CHIẾU 40 CHÂN SOCKET KIT TRÊN PCB (BẢN V3)

> 🔌 **QUY TẮC CẮM KIT:** Đầu **USB-C của kit phải quay về mép TRÊN của board** (phía pad 39/40).  
> Nhìn board từ **mặt trên (F.Cu)**:  
> - Hàng bên **PHẢI** = Cột chân LẺ (pad 1, 3, …, 39), Pad 1 ở góc dưới-phải.  
> - Hàng bên **TRÁI** = Cột chân CHẴN (pad 2, 4, …, 40), Pad 2 ở góc dưới-trái.

| Pos (từ trên xuống) | Hàng Phải (Pad lẻ) | Tên Net V3 | Hàng Trái (Pad chẵn) | Tên Net V3 |
|:---:|---|---|---|---|
| **1 (Đầu USB-C)** | Pad 39 (+5V) | `+5V0` | Pad 40 (PB12) | `XSHUT_1` |
| **2** | Pad 37 (GND) | `GND` | Pad 38 (PB13) | `XSHUT_2` |
| **3** | Pad 35 (+3V3) | `+3V3` | Pad 36 (PB14) | `XSHUT_3` |
| **4** | Pad 33 (PB10) | `LED_STATUS` | Pad 34 (PB15) | `XSHUT_4` |
| **5** | Pad 31 (PB2) | `NC` | Pad 32 (PA8) | `LINE_LED_EN` |
| **6** | Pad 29 (PB1) | `LINE_SENS_R` | Pad 30 (PA9) | `UART1_TX` |
| **7** | Pad 27 (PB0) | `LINE_SENS_L` | Pad 28 (PA10) | `UART1_RX` |
| **8** | Pad 25 (PA7) | `ENC_L_B` | Pad 26 (PA11) | `NC` (USB D−) |
| **9** | Pad 23 (PA6) | `ENC_L_A` | Pad 24 (PA12) | `NC` (USB D+) |
| **10** | Pad 21 (PA5) | `MOT_EEP` | Pad 22 (PA15) | `BTN_START` |
| **11** | Pad 19 (PA4) | `VBAT_SENSE` | Pad 20 (PB3) | `NC` |
| **12** | Pad 17 (PA3) | `MOT_IN4` | Pad 18 (PB4) | `NC` |
| **13** | Pad 15 (PA2) | `MOT_IN3` (TIM2_CH3) | Pad 16 (PB5) | `BTN_MODE` (Nút bấm) |
| **14** | Pad 13 (PA1) | `MOT_IN2` (TIM2_CH2) | Pad 14 (PB6) | `ENC_R_A` (TIM4_CH1) |
| **15** | Pad 11 (PA0) | `MOT_IN1` (TIM2_CH1) | Pad 12 (PB7) | `ENC_R_B` (TIM4_CH2) |
| **16** | Pad 9 (NRST) | `NRST` (Reset ngoài) | Pad 10 (PB8) | `I2C1_SCL` (ToF/IMU) |
| **17** | Pad 7 (PC15) | `J9_PC15` (Header J9) | Pad 8 (PB9) | `I2C1_SDA` (ToF/IMU) |
| **18** | Pad 5 (PC14) | `J9_PC14` (Header J9) | Pad 6 (+5V) | `+5V0` |
| **19** | Pad 3 (PC13) | `MPU_INT` (Ngắt IMU) | Pad 4 (GND) | `GND` |
| **20 (Đuôi kit)** | Pad 1 (VBAT) | `NC` | Pad 2 (+3V3) | `+3V3` |

---

## 3. GHI CHÚ QUAN TRỌNG KHI VIẾT FIRMWARE

1. **Khởi tạo PB3, PB4 và PA15 làm GPIO:**
   - **Tuyệt đối KHÔNG gọi macro `__HAL_AFIO_REMAP_SWJ_NOJTAG()`** (macro này chỉ tồn tại trên dòng STM32F1 do có ngoại vi AFIO).
   - Trên **STM32F401 không có ngoại vi AFIO**. Chỉ cần dùng hàm chuẩn `HAL_GPIO_Init()`:
     ```c
     GPIO_InitTypeDef GPIO_InitStruct = {0};
     GPIO_InitStruct.Pin = GPIO_PIN_15; // BTN_START
     GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
     GPIO_InitStruct.Pull = GPIO_PULLUP;
     HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
     ```
     Phần cứng STM32F4 sẽ tự động chuyển cổng sang GPIO Input mà vẫn giữ nguyên cổng nạp SWD (PA13/PA14).
2. **Cấu hình Đọc Cảm biến Dò Vạch ADC (PB0 & PB1):**
   - Bật xung nhịp `ADC1`, cấu hình scan mode hoặc continuous conversion qua DMA.
   - Channel 8 (`PB0`) và Channel 9 (`PB1`) đọc luân phiên. Do mạch dùng cấu hình cực phát chung (Emitter-Follower với trở pull-down xuống GND):
     * Mặt sàn gạch trắng phản xạ cao: Phototransistor dẫn mạnh, điện áp Emitter dâng cao $\rightarrow$ ADC $\approx 2500\text{--}3800$ (HIGH).
     * Băng dính đen hấp thụ ánh sáng: Phototransistor ngắt, trở kéo xuống GND $\rightarrow$ ADC $\approx 300\text{--}800$ (LOW).
     * Ngưỡng phát hiện vạch đen (LINE_TAPE_IS_LOW = 1 trong firmware) đặt ở mức trung bình (ví dụ $\sim 1800$, tự động cân chỉnh lúc khởi động trong 30s đầu).
3. **Cấu hình Encoder Phần cứng (TIM3 & TIM4):**
   - TIM3 đếm encoder động cơ trái qua PA6/PA7.
   - TIM4 đếm encoder động cơ phải qua PB6/PB7.
   - Cấu hình chế độ `TIM_ENCODERMODE_TI12` để nhân tần số xung lên 4 lần ($\times 4$), nâng cao độ phân giải góc quay bánh xe.
4. **Cấu hình PWM Động cơ (TIM2):**
   - TIM2 chạy ở tần số $20\text{ kHz}$ với prescaler $= 0$, period $= 4200 - 1$ (với APB1 Timer Clock = $84\text{ MHz}$).
   - Duty cycle điều khiển từ $0\text{--}4200$ tương ứng $0\text{--}100\%$.
5. **Cảnh báo Pin yếu:**
   - Đọc ADC1 Channel 4 (`PA4`). Mạch nguồn sử dụng P-MOSFET AO3401A (Q1) chống cắm ngược cực với điện trở nội $R_{DS(on)} \approx 40\text{ m}\Omega$ (sụt áp $\approx 0\text{ V}$, không còn diode Schottky sụt áp 0.45V). Ngưỡng pin yếu đặt tại **$6.6\text{ V}$** (tương ứng $3.3\text{ V}$/cell LiPo) để bảo vệ cell pin và chống sụt nguồn buck làm reset chip.
