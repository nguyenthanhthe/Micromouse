# Hướng dẫn tự code firmware Micromouse từ đầu

Dành cho người tự viết lại firmware của xe nhóm 16 để hiểu từng phần. Đi theo **13 chặng**, mỗi chặng ra một thứ chạy được trên xe thật rồi mới sang chặng sau. Số liệu chân, hệ số lấy theo code nhóm ngày 21/11/2026 (`firmware/`), nên khi kẹt có thể mở file tương ứng trong repo để so.

> **Quy tắc an toàn suốt quá trình:** mọi lần thử động cơ đều **kê xe lên hộp cho bánh quay trên không**. Lần đầu cấp pin, tay để sẵn ở công tắc SW1.

---

## Mục lục
0. Chuẩn bị công cụ và project
1. Nháy LED, đọc nút
2. UART + Bluetooth HM-10: in chữ, nhận lệnh
3. Quay động cơ bằng PWM
4. Đọc encoder
5. Nhịp 1 kHz và giữ tốc độ bánh (PI)
6. Đo pin, bù sụt áp
7. I2C và con quay MPU-6050
8. 4 cảm biến ToF VL53L0X
9. Odometry: xe tự biết mình ở đâu
10. Lái tay qua Bluetooth (Lượt 1)
11. Bám đường bằng pure pursuit
12. Máy trạng thái + đường chạy tính sẵn (Lượt 2)
13. Né vật: phanh, đường vòng, A*

Phụ lục: bảng chân, lỗi hay gặp, thứ tự học thêm.

---

## 0. Chuẩn bị

### Công cụ
- **STM32CubeIDE** (miễn phí của ST): vừa cấu hình chân bằng giao diện (CubeMX), vừa viết code, vừa nạp và debug. Repo nhóm dùng CMake và ghi thẳng thanh ghi, nhưng để học thì CubeIDE + thư viện HAL dễ hơn nhiều; hiểu rồi mới đọc code nhóm.
- **ST-Link V2** để nạp và debug (nối 4 dây SWDIO, SWCLK, GND, 3V3 ở đầu kit). Không có thì nạp qua cổng USB-C bằng chế độ DFU (giữ BOOT0, nhấn NRST).
- Điện thoại cài app **Serial Bluetooth Terminal** hoặc máy tính có BLE, để nói chuyện với HM-10.
- Đồng hồ vạn năng.

### Tạo project
Từ STM32CubeIDE 2.x, phần cấu hình chân (CubeMX) đã tách ra thành phần mềm riêng **STM32CubeMX**. Cách làm: tạo và cấu hình bằng CubeMX, sinh code cho CubeIDE, rồi mở trong CubeIDE. (Bản 1.x cũ thì làm thẳng File → New → STM32 Project.)
1. CubeIDE → **File → STM32 Project Create/Import**. Nếu nó hỏi đường dẫn CubeMX mà máy chưa có thì cài STM32CubeMX từ trang ST rồi làm lại; hoặc mở thẳng STM32CubeMX → **New Project**.
2. Ô tìm chip gõ **STM32F411CEU** → chọn **STM32F411CEUx** → Start Project.
3. Pinout: **RCC → High Speed Clock (HSE) = Crystal/Ceramic Resonator**; **SYS → Debug = Serial Wire**.
4. **Project Manager:** đặt tên, chọn thư mục; **Toolchain/IDE = STM32CubeIDE**; tab Code Generator tick "Generate peripheral initialization as a pair of '.c/.h' files per peripheral".
5. **Clock** (tab Clock Configuration):
   - HSE = 25 MHz (thạch anh trên Black Pill), PLL: M = 25, N = 400, P = /4 → **SYSCLK 100 MHz**.
   - APB1 chia 2 → 50 MHz (timer trên APB1 vẫn chạy 100 MHz), APB2 chia 1 → 100 MHz.
   - Flash latency 3 (Cube tự đặt).
6. Bấm **GENERATE CODE**. Nếu đang dùng CubeMX riêng: quay lại CubeIDE → **File → STM32 Project Create/Import** (hoặc **Open Projects from File System**) → trỏ tới thư mục vừa sinh.
7. Build bằng nút búa (Ctrl+B). Không lỗi là xong chặng 0.

Muốn đổi cấu hình chân về sau: mở file `.ioc` trong project (bằng CubeMX), sửa, Generate lại. Code viết trong vùng `USER CODE` được giữ nguyên.

### Cách tổ chức code của mình
Viết code của mình trong các file riêng (`app.c`, `motor.c`...), trong `main.c` chỉ gọi `app_init()` trước vòng lặp và `app_loop()` trong `while(1)`. Như vậy khi CubeMX sinh lại code thì không mất gì. Code của mình đặt trong các cặp `/* USER CODE BEGIN */ ... /* USER CODE END */` nếu buộc phải sửa file Cube sinh.

```c
/* main.c, trong USER CODE */
app_init();
while (1) {
    app_loop();
}
```

**Nguyên tắc số thực:** chip có FPU đơn (float), nên luôn viết `0.5f`, `sqrtf`, `sinf`... Viết `0.5` là double, chạy chậm gấp nhiều lần.

---

## 1. Nháy LED, đọc nút

**Mục tiêu:** chắc chắn nạp được code, chip chạy.

**Cấu hình chân:**
| Chân | Chế độ | Ghi chú |
|---|---|---|
| PB10 | GPIO_Output | LED trạng thái, **mức 0 = sáng** (LED nối lên 3V3) |
| PB5 | GPIO_Input, Pull-up | Nút SW3, **bấm = mức 0** |
| PA15 | (bỏ qua) | Nút SW4 đang chập GND trên xe nhóm, đừng dùng |

**Code:**
```c
void app_loop(void) {
    bool pressed = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_RESET;
    if (pressed) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, GPIO_PIN_RESET);   /* sáng */
    } else {
        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_10);                  /* nháy */
        HAL_Delay(250);
    }
}
```

**Kiểm tra:** LED nháy 2 lần/giây, giữ nút thì sáng liên tục.

**Học thêm — chống dội phím:** nút cơ khí khi bấm sẽ nảy vài ms. Cách đơn giản: chỉ coi là "đã bấm" khi đọc mức 0 liên tục 20 ms. Bấm giữ 1,5 s là "bấm dài". Xem `firmware/app/ui.c`.

---

## 2. UART + Bluetooth HM-10

**Mục tiêu:** in được chữ lên điện thoại và gửi lệnh từ điện thoại xuống xe. Từ chặng này trở đi mọi thứ đều kiểm tra qua đây, nên làm kỹ.

**Hiểu đúng:** chip không có Bluetooth. Module HM-10 nhận sóng Bluetooth rồi chuyển thành byte trên 2 dây UART nối vào chip. Với chip, nó chỉ là một cổng serial.

**Cấu hình:** USART1, Asynchronous, **9600 baud** (mặc định của HM-10), 8N1. PA9 = TX (nối RX của HM-10), PA10 = RX (nối TX của HM-10). Bật **USART1 global interrupt** trong NVIC.

**In chữ** — chuyển `printf` sang UART:
```c
int _write(int fd, char *p, int n) {
    HAL_UART_Transmit(&huart1, (uint8_t *)p, n, 50);
    return n;
}
```
Cách này chặn CPU trong lúc gửi (9600 baud ≈ 1 ms mỗi ký tự). Tạm ổn để học; về sau đổi sang gửi bằng ngắt có bộ đệm như `bsp/bsp_usart.c`.

**Nhận lệnh bằng ngắt + bộ đệm vòng** (không bao giờ mất ký tự, vòng lặp chính không phải chờ):
```c
#define RX_SIZE 128                      /* lũy thừa của 2 */
static uint8_t rx_buf[RX_SIZE], rx_byte;
static volatile uint16_t rx_head, rx_tail;

void uart_start(void) { HAL_UART_Receive_IT(&huart1, &rx_byte, 1); }

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h) {   /* chạy trong ngắt */
    if (h == &huart1) {
        uint16_t next = (rx_head + 1) & (RX_SIZE - 1);
        if (next != rx_tail) { rx_buf[rx_head] = rx_byte; rx_head = next; }
        HAL_UART_Receive_IT(&huart1, &rx_byte, 1);        /* chờ byte kế */
    }
}

int uart_getc(void) {                                    /* gọi ở vòng lặp chính */
    if (rx_tail == rx_head) return -1;
    uint8_t c = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) & (RX_SIZE - 1);
    return c;
}
```

**Kiểm tra:** điện thoại kết nối HM-10, xe in `hello` mỗi giây; gõ `a` trên điện thoại thì xe đáp lại `got a`.

**Câu hỏi tự trả lời:** 9600 baud gửi được bao nhiêu byte/giây? (≈ 960, vì mỗi byte tốn 10 bit kể cả bit start/stop.)

---

## 3. Quay động cơ bằng PWM

**Mục tiêu:** điều khiển 2 bánh tiến, lùi, dừng với tốc độ tùy ý.

### Hiểu nguyên lý
- Chip không đổi điện áp được, nên nó **bật tắt điện rất nhanh** (PWM). Bật 40 % thời gian thì động cơ thấy trung bình 40 % điện áp pin.
- Tần số **20 kHz**: trên ngưỡng tai nghe, động cơ không rít.
- Mạch DRV8833, mỗi động cơ 2 chân vào:

| IN_A | IN_B | Động cơ |
|---|---|---|
| 0 | 0 | thả trôi |
| 1 | 0 | quay thuận |
| 0 | 1 | quay nghịch |
| 1 | 1 | phanh (chập 2 đầu cuộn dây) |

### Cấu hình
- **TIM2**, Clock Source Internal, Channel 1–4 = **PWM Generation**: PA0, PA1, PA2, PA3.
- Prescaler = 0, Counter Period (ARR) = **4999** → 100 MHz / 5000 = 20 kHz. Giá trị so sánh (CCR) 0…5000 ứng với 0…100 %.
- **PA5** GPIO_Output: chân nSLEEP, mức 1 = bật driver.

### Code (cách "slow decay" như nhóm dùng)
Giữ một chân ở 1, băm chân kia. Lúc chân băm ở 0 → chạy, ở 1 → phanh. Kết quả: tốc độ gần tỉ lệ thẳng với duty, động cơ giữ lực tốt ở tốc độ thấp.
```c
#define PWM_MAX 5000

static void channel(float duty, volatile uint32_t *a, volatile uint32_t *b) {
    if (duty > 1.0f) duty = 1.0f;
    if (duty < -1.0f) duty = -1.0f;
    uint32_t off = (uint32_t)((1.0f - fabsf(duty)) * PWM_MAX);
    if (duty >= 0.0f) { *a = PWM_MAX; *b = off; }
    else              { *a = off;     *b = PWM_MAX; }
}

/* left, right: -1..+1, dương = tiến */
void motor_set(float left, float right) {
    channel(right * -1.0f, &TIM2->CCR1, &TIM2->CCR2);   /* PA0/PA1 lái BÁNH PHẢI (xem dưới) */
    channel(left  * +1.0f, &TIM2->CCR3, &TIM2->CCR4);   /* PA2/PA3 lái BÁNH TRÁI */
}

void motor_brake(void) { TIM2->CCR1 = TIM2->CCR2 = TIM2->CCR3 = TIM2->CCR4 = PWM_MAX; }

void motor_init(void) {
    for (uint32_t ch = TIM_CHANNEL_1; ch <= TIM_CHANNEL_4; ch += 4) HAL_TIM_PWM_Start(&htim2, ch);
    motor_brake();
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);  /* đánh thức driver */
}
```

> **Bẫy của xe nhóm:** mạch in ghi PA0/PA1 là "trái", nhưng thực tế cặp này **lái bánh phải**, và một động cơ bị ngược cực. Nhóm phát hiện ngày 04/11 khi gyro và encoder báo quay ngược dấu nhau. Dấu `-1.0f` / `+1.0f` ở trên là theo xe nhóm; **đừng tin, hãy thử**: gửi lệnh `motor_set(0.3f, 0)` rồi xem bánh nào quay, quay chiều nào, sửa cho đúng "bánh trái, tiến".

**Kiểm tra (kê xe lên!):** lệnh từ điện thoại `w` = cả hai tiến 30 %, `s` = lùi, `a`/`d` = quay tại chỗ, `x` = phanh. Cho mỗi lệnh tự tắt sau 1,5 s (nếu quên thì xe không chạy mãi).

---

## 4. Đọc encoder

**Mục tiêu:** biết mỗi bánh đã quay bao xa.

### Hiểu nguyên lý
Encoder có 2 tín hiệu A, B lệch nhau 1/4 chu kỳ. Nhìn A hay B lên trước sẽ biết chiều quay. Timer của STM32 có sẵn **chế độ encoder**: tự đếm lên/xuống ở cả 4 sườn, CPU không phải làm gì.

N20 của nhóm: 7 xung/kênh × 4 sườn × hộp số 30 = **840 xung mỗi vòng bánh**. Bán kính bánh đã đo thực tế **1,71 cm** → chu vi 10,7 cm → mỗi xung ≈ **0,128 mm**.

### Cấu hình
- **TIM3** Combined Channels = **Encoder Mode**, chế độ TI1 and TI2: PA6, PA7.
- **TIM4** tương tự: PB6, PB7.
- Counter Period = 65535. Bật Input Filter khoảng 6 để lọc nhiễu.

```c
void encoder_init(void) {
    HAL_TIM_Encoder_Start(&htim3, TIM_CHANNEL_ALL);
    HAL_TIM_Encoder_Start(&htim4, TIM_CHANNEL_ALL);
}

/* Số xung kể từ lần gọi trước. Ép kiểu int16_t xử lý được khi bộ đếm tràn 65535 -> 0. */
static uint16_t last3, last4;
int16_t enc_right_delta(void) { uint16_t n = TIM3->CNT; int16_t d = (int16_t)(n - last3); last3 = n; return d; }
int16_t enc_left_delta(void)  { uint16_t n = TIM4->CNT; int16_t d = (int16_t)(n - last4); last4 = n; return -d; }
```
(TIM3 = bánh phải, TIM4 = bánh trái, dấu theo xe nhóm — **lại phải tự kiểm**.)

**Kiểm tra:**
1. In tổng xung mỗi bánh. Lấy tay quay bánh **đúng 10 vòng về phía trước**: phải được khoảng **+8400**. Âm thì đảo dấu.
2. Đẩy xe trên thước 100 cm: xung × 0,128 mm phải ra khoảng 100 cm. Lệch thì sửa bán kính (nhóm đã làm: 3 lần đẩy, trung bình 7803 xung).

---

## 5. Nhịp 1 kHz và giữ tốc độ bánh (PI)

**Mục tiêu:** ra lệnh "bánh trái 20 cm/s" và bánh giữ đúng 20 cm/s dù pin yếu hay sàn ma sát khác.

### 5.1 Ngắt đều 1000 lần mỗi giây
- **TIM10** (trên APB2, 100 MHz): Prescaler 99, Period 999 → 1 kHz. Bật **TIM1 update / TIM10 global interrupt**.
```c
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *h) {
    if (h == &htim10) control_tick();     /* phải xong dưới ~350 µs */
}
```
**Luật của ngắt:** không `HAL_Delay`, không `printf`, không đọc I2C. Chỉ tính toán nhanh và ghi thanh ghi.

### 5.2 Đo tốc độ
Cứ 5 lần ngắt (5 ms, tức 200 Hz) cộng dồn xung rồi đổi ra cm/s, có lọc cho bớt giật:
```c
#define CM_PER_COUNT (6.2831853f * 1.71f / 840.0f)
static int32_t acc_l, acc_r; static int div5;
static float speed_l, speed_r;              /* cm/s, đã lọc */

void control_tick(void) {
    acc_l += enc_left_delta();
    acc_r += enc_right_delta();
    if (++div5 < 5) return;
    div5 = 0;
    float dt = 0.005f;
    speed_l += 0.3f * (acc_l * CM_PER_COUNT / dt - speed_l);   /* lọc thông thấp */
    speed_r += 0.3f * (acc_r * CM_PER_COUNT / dt - speed_r);
    acc_l = acc_r = 0;
    speed_loop(dt);
}
```

### 5.3 Bộ PI tính ra **điện áp**, không phải duty
Tính ra volt rồi chia cho điện áp pin mới thành duty, nên pin yếu tự được bù (chặng 6).
```c
typedef struct { float integ; } pi_t;
static pi_t pi_l, pi_r;
static float target_l, target_r;                 /* cm/s, do phần trên đặt */

static float pi_step(pi_t *p, float target, float meas, float vbat, float dt) {
    const float KV = 0.0645f, KS = 0.60f;      /* bù thuận: V cho mỗi cm/s, V thắng ma sát */
    const float KP = 0.045f,  KI = 0.50f;
    float err = target - meas;
    float ff = KV * target + (target > 0.5f ? KS : target < -0.5f ? -KS : 0.0f);
    float limit = vbat < 6.0f ? vbat : 6.0f;   /* motor định mức 6 V */
    float v = ff + KP * err + p->integ;
    if (v > limit) v = limit;
    if (v < -limit) v = -limit;
    /* chống tích phân bão hoà: chỉ cộng dồn khi chưa chạm trần theo hướng sai số */
    if (!((v >= limit && err > 0.0f) || (v <= -limit && err < 0.0f))) p->integ += KI * err * dt;
    return v / vbat;                            /* duty -1..+1 */
}

static void speed_loop(float dt) {
    float vbat = battery_volts();               /* chặng 6; tạm thời trả 8.0f */
    motor_set(pi_step(&pi_l, target_l, speed_l, vbat, dt),
              pi_step(&pi_r, target_r, speed_r, vbat, dt));
}
```
**Hiểu từng phần:**
- **Bù thuận (ff):** đoán trước cần bao nhiêu volt cho tốc độ đó. Đoán đúng thì PI chỉ phải sửa phần nhỏ còn lại.
- **P:** sai nhiều thì đẩy mạnh.
- **I:** sai nhỏ kéo dài (ví dụ sàn ráp) thì cộng dần cho hết sai.
- **Chống bão hoà:** khi đã chạm trần điện áp mà vẫn cộng I, lúc hết vướng xe sẽ vọt. Nên dừng cộng.

**Kiểm tra (kê xe):** đặt 20 cm/s, in `speed_l, speed_r` 10 lần/giây. Lấy tay hãm nhẹ bánh: tốc độ tụt rồi phải tự về 20. Đặt xe xuống sàn, chạy thẳng 1 m, đo bằng thước.

**Chỉnh hệ số:** đặt KP, KI = 0, chỉnh KV, KS cho tốc độ gần đúng chỉ bằng bù thuận; rồi tăng KP tới khi bám nhanh mà không rung; cuối cùng thêm KI cho hết sai lệch nhỏ.

---

## 6. Đo pin, bù sụt áp

**Hiểu:** cầu chia 100k/33k chia điện áp pin cho 4,03. Pin đầy 8,4 V → chân PA4 thấy 2,08 V, an toàn dưới 3,3 V.

**Cấu hình:** ADC1 IN4 (PA4), 12 bit, **Sampling Time 480 cycles** (vì trở chia lớn, phải cho tụ lấy mẫu đủ thời gian nạp).

```c
float battery_volts(void) {            /* gọi ở vòng lặp chính, lưu vào biến cho ngắt đọc */
    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, 2);
    float v = HAL_ADC_GetValue(&hadc1) * (3.3f / 4095.0f) * 4.03f;
    static float filt = 8.0f;
    filt += 0.05f * (v - filt);         /* lọc trung bình */
    return filt;
}
```
Đúng ra: đo ở vòng lặp chính, lưu vào biến `volatile float g_vbat`, ngắt chỉ đọc biến đó. Dưới **6,6 V** thì in cảnh báo pin yếu.

**Kiểm tra:** so với đồng hồ vạn năng đo ở cực pin, lệch dưới 0,1 V. Lệch đều thì sửa hệ số 4,03 theo số đo thật.

**Vì sao bù pin:** duty = volt mong muốn / volt pin. Pin 8,4 V cần 4,2 V → 50 %; pin còn 7,0 V → tự lên 60 %. Động cơ vẫn nhận 4,2 V.

---

## 7. I2C và con quay MPU-6050

**Mục tiêu:** đo xe đang quay nhanh bao nhiêu (độ/giây) để biết hướng xe.

**Cấu hình:** I2C1 trên **PB8 (SCL), PB9 (SDA)**, Fast Mode **400 kHz**. (Cube mặc định để I2C1 ở PB6/PB7 — **phải đổi** vì PB6/PB7 đang là encoder.) PC13 = GPIO_EXTI13 nếu muốn dùng chân ngắt "có dữ liệu mới"; lúc đầu chưa cần.

```c
#define MPU 0x68 << 1                           /* HAL dùng địa chỉ dịch trái 1 bit */
static void mpu_w(uint8_t reg, uint8_t v) { HAL_I2C_Mem_Write(&hi2c1, MPU, reg, 1, &v, 1, 10); }

void mpu_init(void) {
    mpu_w(0x6B, 0x80); HAL_Delay(100);   /* reset */
    mpu_w(0x6B, 0x01); HAL_Delay(10);    /* thức dậy, clock theo gyro */
    mpu_w(0x1A, 0x03);                   /* lọc 42 Hz */
    mpu_w(0x19, 0x01);                   /* 500 mẫu/s */
    mpu_w(0x1B, 0x08);                   /* ±500 độ/s -> 65,5 đơn vị mỗi độ/s */
}

float gyro_z_dps(void) {
    uint8_t b[2];
    HAL_I2C_Mem_Read(&hi2c1, MPU, 0x47, 1, b, 2, 10);   /* GYRO_ZOUT_H */
    return (int16_t)((b[0] << 8) | b[1]) / 65.5f;
}
```

### Bias (độ lệch khi đứng yên)
Con quay đứng yên vẫn đọc ra một số nhỏ khác 0, và cộng dồn lâu sẽ trôi hướng. Khi xe đứng yên lúc khởi động: lấy trung bình 2 giây (khoảng 1000 mẫu), rồi luôn trừ số đó đi.

### Thang đo
Nhóm đã thử: xoay tay 5 vòng (1800°) mà gyro chỉ đếm được khoảng 1735°, tức đọc thiếu ~3,6 %. Nên nhân thêm hệ số **1,035**. Bạn tự làm lại phép thử này với con chip của mình.

**Kiểm tra:** cộng dồn `gyro_z * dt` ra góc, xoay xe tay 90° → in ra ~90. Ngược chiều kim đồng hồ phải ra **dương**.

**Đọc I2C ở đâu:** chỉ ở **vòng lặp chính**, cất kết quả vào biến cho ngắt dùng. Đọc I2C trong ngắt mà bus bị treo thì cả chip kẹt, mất luôn phanh.

---

## 8. Bốn cảm biến ToF VL53L0X

**Mục tiêu:** 4 khoảng cách (mm), mỗi cảm biến ~50 lần/giây.

### Đổi địa chỉ — vì cả 4 đều mặc định 0x29
**XSHUT:** PB12, PB13, PB14, PB15 (GPIO_Output). Mức 0 = cảm biến tắt.
1. Kéo cả 4 XSHUT xuống 0, chờ 10 ms.
2. Bật XSHUT của cảm biến 1, chờ 2 ms → nó dậy ở 0x29 → ghi thanh ghi `0x8A` = `0x30` → giờ nó là 0x30.
3. Bật cảm biến 2 → đổi thành 0x31; rồi 0x32, 0x33.

| XSHUT | Vị trí | Địa chỉ |
|---|---|---|
| PB12 | chéo trái +40° | 0x30 |
| PB13 | trước trái +10° | 0x31 |
| PB14 | trước phải −10° | 0x32 |
| PB15 | chéo phải −40° | 0x33 |

### Khởi động cảm biến — **đừng tự viết**
VL53L0X cần một chuỗi khởi động rất dài, ST không công bố tài liệu thanh ghi (chỉ có thư viện API). Cách thực tế:
- Dùng lại `firmware/drivers/vl53l0x.c` + `.h` của nhóm (bản viết lại từ thư viện Pololu, đã chạy được trên xe), chỉ thay hàm đọc/ghi I2C bằng `HAL_I2C_Mem_Read/Write`.
- Hoặc dùng thư viện **VL53L0X API** chính thức của ST.

Phần **nên tự hiểu** là đọc kết quả:
- Đọc 12 byte từ thanh ghi `0x14`. Byte 0: mã trạng thái (bit 6..3, bằng 11 là đo tốt). Byte 10–11: khoảng cách mm (16 bit, byte cao trước).
- Bỏ kết quả khi trạng thái ≠ 11, tín hiệu phản xạ quá yếu, hoặc ≥ 2000 mm → coi như "không thấy gì".

**Đọc không chờ:** đặt cảm biến ở chế độ đo liên tục; mỗi vòng lặp chính chỉ hỏi "có số mới chưa?" (bit sẵn sàng), có thì đọc, chưa thì bỏ qua làm việc khác. Đừng đứng chờ 20 ms cho một lần đo.

**Kiểm tra:** in 4 số mm. Đưa tay trước từng cảm biến, đúng cảm biến đó phải giảm. Đặt hộp cách 20 cm, đọc 190–210 mm.

---

## 9. Odometry: xe tự biết mình ở đâu

**Mục tiêu:** luôn biết (x, y, θ) — vị trí và hướng — kể từ chỗ xuất phát.

### Toán (động học vi sai)
Mỗi nhịp 1 ms, bánh trái đi `dL` cm, bánh phải `dR` cm, khoảng cách 2 bánh `L = 7,2` cm:
- Tâm xe đi: `ds = (dL + dR) / 2`
- Xe quay: `dθ = (dR − dL) / L` (theo encoder) — hoặc lấy từ gyro.
- Cập nhật, dùng góc ở giữa nhịp cho chính xác:
```c
typedef struct { float x, y, th; } pose_t;
static volatile pose_t pose;            /* gốc (0,0) là chỗ đặt xe, θ = 90° (mũi hướng +y) */
static volatile float gyro_w;           /* rad/s, vòng lặp chính cập nhật */

void odom_update(float dL, float dR) {  /* gọi trong control_tick, mỗi 1 ms */
    float ds = 0.5f * (dL + dR);
    float dth_enc = (dR - dL) / 7.2f;
    float dth_gyro = gyro_w * 0.001f;
    /* gyro tin được hơn khi bánh trượt; nếu 2 nguồn lệch nhau nhiều thì chỉ dùng gyro */
    float dth = fabsf(dth_enc - dth_gyro) * 1000.0f > 1.5f ? dth_gyro
              : 0.85f * dth_gyro + 0.15f * dth_enc;
    float mid = pose.th + 0.5f * dth;
    pose.x += ds * cosf(mid);
    pose.y += ds * sinf(mid);
    pose.th += dth;
    if (pose.th > 3.14159265f) pose.th -= 6.2831853f;
    if (pose.th < -3.14159265f) pose.th += 6.2831853f;
}
```
`dL = enc_left_delta() * CM_PER_COUNT`, tương tự `dR`.

**Biến dùng chung giữa ngắt và vòng lặp chính:** khi vòng lặp chính đọc `pose` (3 số), tắt ngắt thật ngắn để không đọc phải nửa cũ nửa mới:
```c
pose_t odom_get(void) { __disable_irq(); pose_t p = pose; __enable_irq(); return p; }
```

**Kiểm tra trên sàn:**
1. Chạy thẳng 1 m: in ra y ≈ 100, x ≈ 0.
2. Quay tại chỗ 360°: θ về lại đúng giá trị ban đầu.
3. Đi một hình vuông 50 cm rồi về chỗ cũ: x, y cuối lệch dưới vài cm. Đây là phép thử quan trọng nhất của cả xe.

---

## 10. Lái tay qua Bluetooth (Lượt 1)

**Mục tiêu:** điện thoại/máy tính lái xe như xe điều khiển.

Từ lệnh tốc độ tiến `v` (cm/s) và tốc độ quay `ω` (rad/s), đổi ra 2 bánh:
```c
void drive(float v, float w) {
    target_l = v - w * 7.2f / 2.0f;
    target_r = v + w * 7.2f / 2.0f;
}
```
Lệnh từ điện thoại: `w` = tiến 20 cm/s, `s` = lùi, `a` = quay trái 2 rad/s, `d` = quay phải, `x` = dừng.

**Failsafe bắt buộc:** nhớ thời điểm nhận lệnh cuối. Quá **500 ms** không có lệnh mới (mất sóng, điện thoại khóa màn hình) → `drive(0, 0)` và phanh. Điện thoại phải gửi lặp lại lệnh liên tục khi đang giữ nút.

Nhóm làm bản đầy đủ: Desktop Hub trên máy tính đọc tay cầm Xbox, gửi khung nhị phân 8 byte 30 lần/giây có mã kiểm tra CRC (`app/binlink.c`). Bản chữ cái đơn giản ở trên đủ để học.

**Kiểm tra:** lái được xe qua vài vật, tắt Bluetooth giữa chừng → xe phải tự dừng trong nửa giây.

---

## 11. Bám đường bằng pure pursuit

**Mục tiêu:** cho một danh sách điểm, xe tự chạy theo.

### Đường đi
Một mảng điểm cách đều nhau (nhóm dùng 2 cm):
```c
typedef struct { float x, y; } pt_t;
static const pt_t path[] = { {0,0}, {0,20}, {0,40}, {10,57}, {27,67}, {47,67} };  /* ví dụ: thẳng rồi rẽ phải */
#define N (sizeof path / sizeof path[0])
```
(Đường thật lấy từ `navigation/golden_path_data.c`, chặng 12.)

### Thuật toán — "nhìn xa phía trước rồi lái về đó"
1. Tìm điểm trên đường **gần xe nhất** (chỉ tìm về phía trước điểm lần trước, để không quay ngược).
2. Từ đó đi tiếp dọc đường thêm **Ld** (7,5–12 cm, đi nhanh thì nhìn xa hơn) → được **điểm đích tạm**.
3. Đổi điểm đó sang hệ trục của xe (x_r hướng mũi xe, y_r sang trái):
   - `dx = gx − x`, `dy = gy − y`
   - `x_r =  cos θ · dx + sin θ · dy`
   - `y_r = −sin θ · dx + cos θ · dy`
4. Độ cong cần đi theo vòng tròn qua điểm đó: **κ = 2 · y_r / Ld²**.
5. Lệnh: `ω = v · κ`, gọi `drive(v, ω)`.
6. Nếu điểm tạm nằm sau lưng hoặc lệch hướng quá nhiều (`atan2(y_r, x_r)` lớn) → quay tại chỗ trước.
7. Còn cách cuối đường ≤ 1 cm → xong, phanh.

**Tốc độ:** 28 cm/s là tốc độ của nhóm; người mới bắt đầu 10 cm/s. Tăng tốc từ từ (60 cm/s²), và giảm tốc trước khúc cua: ở khúc cong κ, giữ `v ≤ sqrt(a_ngang / |κ|)` với a_ngang ≈ 350 cm/s² để bánh không trượt.

**Chạy ở đâu:** vòng lặp chính, mỗi 10 ms (100 Hz). Không đặt trong ngắt — nó dùng nhiều phép tính lượng giác.

**Kiểm tra:** đặt xe đúng điểm (0,0), mũi hướng +y, cho chạy đường ví dụ. Xe đi thẳng 40 cm rồi rẽ phải mượt. In lệch đường (khoảng cách tới điểm gần nhất), mong muốn dưới 1 cm.

---

## 12. Máy trạng thái + đường chạy tính sẵn (Lượt 2)

### Máy trạng thái
Mỗi 10 ms, vòng lặp chính chạy đúng hàm của trạng thái hiện tại:
```c
typedef enum { ST_ARMED, ST_START_DELAY, ST_RUN, ST_FINISHED, ST_RECOVERY, ST_MANUAL, ST_CALIBRATE } state_t;
static state_t st = ST_ARMED;

void fsm_step(void) {
    switch (st) {
    case ST_ARMED:       if (start_requested()) { st = ST_START_DELAY; t0 = HAL_GetTick(); } break;
    case ST_START_DELAY: if (HAL_GetTick() - t0 > 1500) { begin_run(); st = ST_RUN; } break;
    case ST_RUN:         step_run(); break;          /* chặng 11 + 13; xong thì st = ST_FINISHED */
    case ST_FINISHED:    motor_brake(); break;
    case ST_RECOVERY:    motor_brake(); if (start_requested()) { st = ST_START_DELAY; t0 = HAL_GetTick(); } break;
    case ST_MANUAL:      step_manual(); break;       /* chặng 10 */
    case ST_CALIBRATE:   if (gyro_bias_done()) st = ST_ARMED; break;
    }
}
```
- ARMED: đứng yên → đo bias gyro.
- START_DELAY 1,5 s: cho tay rời xe, xe đứng yên.
- `begin_run()`: đặt odometry về (0, 0, 90°), nạp đường, tốc độ về 0.
- Ở bất kỳ trạng thái nào: bấm nút khi đang chạy → RECOVERY (dừng khẩn).

**Vì sao dùng máy trạng thái:** xe luôn biết chính xác đang làm gì, và mỗi tình huống có một lối ra rõ ràng.

### Đường chạy tính sẵn
Sa bàn và 17 vật đã biết trước, nên đường được tính trên PC:
```bash
python firmware/tools/gen_golden_path.py
```
Script đọc `sim/layouts/official_2026-10-12.json`, chia lưới, chạy **floodfill** từ vạch đích, đi xuôi dốc ra đường, làm mượt, rồi ghi ra `golden_path_data.c` (mảng điểm `int16_t` theo mm + tốc độ tối đa từng điểm). Bạn copy file đó và `golden_path.h` vào project, cho pure pursuit của chặng 11 chạy theo mảng này.

**Đặt xe:** gốc (0,0) của đường là trục bánh xe lúc xuất phát; file có `g_path_origin_arena` cho biết đặt xe ở đâu trên sa bàn (cách mép trái 19,5 cm).

**Kiểm tra:** chạy trên sa bàn thật không có vật trước, rồi đặt dần 17 vật.

---

## 13. Né vật: phanh, đường vòng, A*

Làm theo thứ tự từ đơn giản tới khó, mỗi lớp là một lưới an toàn cho lớp trên.

### 13.1 Phanh khi có vật lạ phía trước (bắt buộc)
- Với mỗi số đo ToF, tính **điểm chạm** trên sa bàn: vị trí cảm biến + khoảng cách theo hướng cảm biến.
- Nếu điểm chạm **không** nằm trong (hoặc sát) một trong 17 vật đã biết → là vật lạ.
- Vật lạ gần hơn **11 cm**, 2 lần đo liên tiếp → phanh. Xem `navigation/tof_ray.c` (hàm `tof_ray_hits_static`).

### 13.2 Đường vòng tính sẵn
- `gen_golden_path.py` cũng sinh sẵn 1 đường vòng cho mỗi vị trí bốc thăm (`g_bypass_paths[]`).
- Khi **một** cảm biến trước thấy vật lạ ở **15–25 cm**, **3 lần liên tiếp**, và điểm chạm nằm trong 10 cm quanh một vị trí bốc thăm → đổi con trỏ đường của pure pursuit sang đường vòng đó, xe không cần dừng.
- Mỗi cảm biến đếm riêng (bài học nhóm: đếm chung thì cảm biến kia nhìn thấy vật tĩnh và xóa bộ đếm, đường vòng không bao giờ bật).

### 13.3 Lùi và thử lại
Bị phanh rồi mà sau 1,5 s vật vẫn đó → lùi ~1 cm, thử lại, tối đa 3 lần.

### 13.4 A* trên chip (nâng cao, làm cuối)
Vẫn bị chặn → tự tìm đường mới:
1. Lưới 100 × 70 ô, mỗi ô 2 cm. Đánh dấu tường, 17 vật, và các điểm ToF lạ; **nới mỗi vật thêm 4 cm** (nửa bề rộng xe), để đường cho tâm xe tự tránh được thân xe.
2. A*: từ ô đang đứng, luôn mở rộng ô có `f = g + h` nhỏ nhất (g = đã đi, h = ước lượng còn lại tới đích). Đi thẳng tốn 10, đi chéo tốn 14.
3. Lần ngược từ đích ra đường, bỏ điểm thừa, làm mượt, nạp cho pure pursuit.
- **Không dùng `malloc`**: mảng lưới và hàng đợi khai báo tĩnh. 100 × 70 ô × vài byte ≈ 36 KB RAM.
- Chạy ở vòng lặp chính, lúc xe đang đứng.
- Viết thử trên PC trước (C thuần, in lưới ra màn hình) rồi mới đưa lên chip. Tham khảo `navigation/a_star_grid.cpp` và `firmware/tools/test_a_star.cpp`.

---

## Phụ lục A — Bảng chân xe nhóm 16

| Chân | Chức năng | Ngoại vi |
|---|---|---|
| PA0, PA1 | Motor **bánh phải** IN1/IN2 | TIM2 CH1/CH2 PWM |
| PA2, PA3 | Motor **bánh trái** IN3/IN4 | TIM2 CH3/CH4 PWM |
| PA5 | nSLEEP driver (1 = bật) | GPIO out |
| PA6, PA7 | Encoder **bánh phải** A/B | TIM3 encoder |
| PB6, PB7 | Encoder **bánh trái** A/B | TIM4 encoder |
| PB8, PB9 | I2C SCL/SDA (4 ToF + IMU) | I2C1 400 kHz |
| PB12–PB15 | XSHUT ToF 1–4 | GPIO out |
| PC13 | IMU có dữ liệu mới | EXTI13 |
| PA9, PA10 | UART TX/RX ↔ HM-10 | USART1 9600 |
| PA4 | Điện áp pin (÷4,03) | ADC1 IN4 |
| PB0, PB1 | Mắt dò vạch (chưa lắp) | ADC1 IN8/IN9 |
| PA8 | Bật LED hồng ngoại dò vạch | GPIO out |
| PB5 | Nút SW3 (bấm = 0) | GPIO in |
| PB10 | LED (0 = sáng) | GPIO out |
| PA15 | Nút SW4 — **hỏng, bỏ qua** | |
| PA11/12, PA13/14 | USB, SWD — **không đụng** | |

"Phải/trái" ở đây là bánh thật của xe, đã tính lỗi đảo kênh trên PCB.

## Phụ lục B — Lỗi hay gặp

| Triệu chứng | Nguyên nhân thường gặp |
|---|---|
| Nạp xong không chạy gì | Clock HSE sai (thạch anh 25 MHz), hoặc kẹt trong `HAL_Delay` vì tắt SysTick |
| Bluetooth ra chữ rác | Sai baud (HM-10 là 9600) hoặc nối nhầm TX–TX |
| Động cơ không quay | Quên kéo PA5 lên 1, hoặc quên `HAL_TIM_PWM_Start` |
| Động cơ rít | Sai tần số PWM (không phải 20 kHz) |
| Encoder nhảy số linh tinh | Chưa bật Input Filter, hoặc dây encoder lỏng |
| I2C không thấy thiết bị | Cube để I2C1 ở PB6/PB7 thay vì PB8/PB9; quên dịch địa chỉ `<< 1` |
| Chỉ thấy 1 ToF | Chưa làm quy trình XSHUT, cả 4 cùng 0x29 |
| Xe chạy được một lúc thì đứng | Đọc I2C hoặc `printf` trong ngắt; bus I2C treo |
| Xe đi lệch dần một bên | Bias gyro chưa trừ, hoặc bán kính bánh/vệt bánh sai |
| Rẽ ngược hướng mong muốn | Dấu motor/encoder/gyro chưa khớp nhau (chặng 3, 4, 7) |
| Xe vọt lố sau khi bị hãm | Thiếu chống tích phân bão hoà |

## Phụ lục C — Sau khi tự viết xong
1. So từng module với code nhóm: `bsp/` (chặng 1–8), `control/` (5, 9, 11), `app/app_fsm.c` (10, 12, 13), `navigation/` (11–13).
2. Học cách nhóm kiểm thử không cần xe: `firmware/tools/host_sim.c` chạy chính code điều hướng trên PC với robot ảo.
3. Thêm watchdog IWDG (chip treo thì tự khởi động lại) và giám sát thời gian ngắt bằng bộ đếm chu kỳ DWT.
