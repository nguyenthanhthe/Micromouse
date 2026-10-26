/* Bench test for the Mircomouse carrier (Arduino IDE, STM32duino core).
 *
 * Checks the soldering and the wiring one block at a time, with raw PWM and
 * raw readings: nothing here uses the *_SIGN macros, the PID or the guards.
 * What it prints is what goes into the MEASURE lines of app/robot_config.h.
 *
 * Tools > Board: "Generic STM32F4 series", Board part number "Generic F411CEUx" (hoặc "BlackPill F411CE")
 *         USB support: "CDC (generic 'Serial' supersede U(S)ART)"
 *         Upload method: "STM32CubeProgrammer (DFU)" - hold BOOT0, tap NRST.
 * Console: the USB-C port and the HC-05 (115200) both work, at the same time.
 *
 * PUT THE CAR ON A STAND, WHEELS IN THE AIR, before any motor command.
 * Pin map: docs/GPIO_MAP.md.
 */
#include <Wire.h>

/* `Serial` is never used: without USB CDC it is USART2 on PA2/PA3 = MOT_IN3/4. */
HardwareSerial BT(PA10, PA9);          /* RX, TX - HC-05 on USART1 */
#if defined(USBCON) && defined(USBD_USE_CDC)
#define HAVE_USB 1
#else
#define HAVE_USB 0
#endif

class Console : public Print {
public:
  size_t write(uint8_t c) override
  {
    BT.write(c);
#if HAVE_USB
    SerialUSB.write(c);
#endif
    return 1;
  }
  int read()
  {
    int c = BT.read();
#if HAVE_USB
    if (c < 0) {
      c = SerialUSB.read();
    }
#endif
    return c;
  }
};
static Console con;

static const uint8_t PIN_IN[4] = { PA0, PA1, PA2, PA3 };       /* IN1..IN4, TIM2 CH1..4 */
static const uint8_t PIN_XSHUT[4] = { PB12, PB13, PB14, PB15 };
#define PIN_EEP          PA5
#define PIN_LINE_LED_EN  PA8
#define PIN_LED          PB10
#define PIN_BTN_START    PA15
#define PIN_BTN_MODE     PB5
#define PIN_LINE_L       PB0
#define PIN_LINE_R       PB1
#define PIN_VBAT         PA4

#define MPU_ADDR      0x68
#define TOF_BOOT_ADDR 0x29
#define TOF_BASE_ADDR 0x30
#define RUN_MS        2000U            /* a motor command stops by itself after this */
#define UM_PER_COUNT  120              /* 2*pi*16 mm / 840 counts, in micrometres */

static int32_t s_enc_l, s_enc_r;
static uint16_t s_last_l, s_last_r;
static int s_duty = 30;                /* percent */
static bool s_stream, s_running;
static uint32_t s_run_t0, s_stream_ms;
static int32_t s_run_l0, s_run_r0;

/* ---- encoders: TIM3 on PA6/PA7 (left), TIM4 on PB6/PB7 (right), x4 ------- */
static void encoder_timer_init(TIM_TypeDef *tim)
{
  tim->PSC = 0;
  tim->ARR = 0xFFFFU;
  tim->CCMR1 = (1U << TIM_CCMR1_CC1S_Pos) | (1U << TIM_CCMR1_CC2S_Pos) |
               (3U << TIM_CCMR1_IC1F_Pos) | (3U << TIM_CCMR1_IC2F_Pos);
  tim->CCER = 0;
  tim->SMCR = 3U << TIM_SMCR_SMS_Pos;
  tim->CNT = 0;
  tim->CR1 = TIM_CR1_CEN;
}

static void encoder_init(void)
{
  GPIO_InitTypeDef g = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_TIM3_CLK_ENABLE();
  __HAL_RCC_TIM4_CLK_ENABLE();
  g.Mode = GPIO_MODE_AF_PP;
  g.Pull = GPIO_PULLUP;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  g.Alternate = GPIO_AF2_TIM3;
  g.Pin = GPIO_PIN_6 | GPIO_PIN_7;
  HAL_GPIO_Init(GPIOA, &g);
  g.Alternate = GPIO_AF2_TIM4;
  HAL_GPIO_Init(GPIOB, &g);
  encoder_timer_init(TIM3);
  encoder_timer_init(TIM4);
}

static void encoder_poll(void)
{
  uint16_t l = (uint16_t)TIM3->CNT, r = (uint16_t)TIM4->CNT;

  s_enc_l += (int16_t)(uint16_t)(l - s_last_l);
  s_enc_r += (int16_t)(uint16_t)(r - s_last_r);
  s_last_l = l;
  s_last_r = r;
}

/* ---- motors: slow decay, same as drivers/drv8833.c ------------------------ */
static void motor(uint8_t side, int pct)      /* side 0 = left (IN1/IN2), 1 = right (IN3/IN4) */
{
  int off = 255 - abs(pct) * 255 / 100;

  analogWrite(PIN_IN[2 * side], pct >= 0 ? 255 : off);
  analogWrite(PIN_IN[2 * side + 1], pct >= 0 ? off : 255);
}

static void motors_coast(void)
{
  for (uint8_t i = 0; i < 4; i++) {
    analogWrite(PIN_IN[i], 0);
  }
}

static void run(int left_pct, int right_pct)
{
  digitalWrite(PIN_EEP, HIGH);
  motors_coast();
  if (left_pct != 0) {
    motor(0, left_pct);
  }
  if (right_pct != 0) {
    motor(1, right_pct);
  }
  encoder_poll();
  s_run_l0 = s_enc_l;
  s_run_r0 = s_enc_r;
  s_run_t0 = millis();
  s_running = true;
  con.printf("# run L=%d%% R=%d%% for %u ms (any key stops)\n", left_pct, right_pct, RUN_MS);
}

static void run_stop(void)
{
  uint32_t ms = millis() - s_run_t0;

  motors_coast();
  s_running = false;
  encoder_poll();
  if (ms == 0U) {
    ms = 1U;
  }
  long dl = (long)(s_enc_l - s_run_l0), dr = (long)(s_enc_r - s_run_r0);
  con.printf("# stopped after %lu ms: enc L %+ld (%ld mm/s)  R %+ld (%ld mm/s)\n", (unsigned long)ms, dl,
             dl * UM_PER_COUNT / (long)ms, dr, dr * UM_PER_COUNT / (long)ms);
  con.println("#   wheel rolled backward on a + command -> MOTOR_x_SIGN = -1");
  con.println("#   count fell while the wheel rolled forward -> ENC_x_SIGN = -1");
}

/* ---- analog ---------------------------------------------------------------- */
static int vbat_mv(void)
{
  /* 100k/33k divider (x4.03) behind P-FET AO3401A (Q1) reverse protection (negligible drop). */
  return (int)((long)analogRead(PIN_VBAT) * 3300L / 4095L * 403L / 100L);
}

/* ---- I2C ------------------------------------------------------------------- */
static bool wr8(uint8_t addr, uint8_t reg, uint8_t v)
{
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

static bool rd(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len)
{
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(addr, len) != len) {
    return false;
  }
  for (uint8_t i = 0; i < len; i++) {
    buf[i] = (uint8_t)Wire.read();
  }
  return true;
}

static void i2c_scan(void)
{
  con.print("# i2c:");
  for (uint8_t a = 0x08; a < 0x78; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      con.printf(" 0x%02X", a);
    }
  }
  con.println("   (0x68 = MPU-6050, 0x29 = ToF not yet addressed, 0x30..0x33 = ToF 1..4)");
}

/* Same sequence as app/sensor_hub.c: all off, then one at a time 0x29 -> 0x30+i. */
static void tof_check(void)
{
  uint8_t id;

  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(PIN_XSHUT[i], LOW);
  }
  delay(10);
  Wire.beginTransmission(TOF_BOOT_ADDR);
  if (Wire.endTransmission() == 0) {
    con.println("# ToF: something answers at 0x29 with every XSHUT low -> an XSHUT line is open");
  }
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(PIN_XSHUT[i], HIGH);
    delay(5);
    id = 0;
    bool ok = rd(TOF_BOOT_ADDR, 0xC0, &id, 1) && id == 0xEE;      /* IDENTIFICATION_MODEL_ID */
    if (ok) {
      ok = wr8(TOF_BOOT_ADDR, 0x8A, TOF_BASE_ADDR + i) && rd(TOF_BASE_ADDR + i, 0xC0, &id, 1) && id == 0xEE;
    } else {
      digitalWrite(PIN_XSHUT[i], LOW);
    }
    con.printf("# ToF %u (XSHUT_%u, PB%u): %s\n", i + 1, i + 1, 12 + i, ok ? "ok" : "MISSING");
  }
  i2c_scan();
}

static bool imu_read(int *ax_mg, int *ay_mg, int *az_mg, int *gz_cdps)
{
  uint8_t b[14];

  if (!rd(MPU_ADDR, 0x3B, b, 14)) {
    return false;
  }
  /* Reset defaults: +-2 g (16384 LSB/g), +-250 dps (131 LSB/dps). */
  *ax_mg = (int16_t)(b[0] << 8 | b[1]) * 1000L / 16384L;
  *ay_mg = (int16_t)(b[2] << 8 | b[3]) * 1000L / 16384L;
  *az_mg = (int16_t)(b[4] << 8 | b[5]) * 1000L / 16384L;
  *gz_cdps = (int16_t)(b[12] << 8 | b[13]) * 100L / 131L;
  return true;
}

static void imu_check(void)
{
  uint8_t who = 0;
  int ax, ay, az, gz;

  if (!rd(MPU_ADDR, 0x75, &who, 1)) {
    con.println("# IMU: no answer at 0x68");
    return;
  }
  wr8(MPU_ADDR, 0x6B, 0x00);            /* wake up */
  delay(50);
  con.printf("# IMU: WHO_AM_I=0x%02X%s", who, who == 0x68 ? "" : " (not a genuine MPU-6050)");
  if (imu_read(&ax, &ay, &az, &gz)) {
    con.printf("  acc %d,%d,%d mg (flat: z near +1000)  gz %d.%02d dps", ax, ay, az, gz / 100, abs(gz) % 100);
  }
  con.printf("  INT(PC13)=%d\n", digitalRead(PC13));
}

/* ---- reports --------------------------------------------------------------- */
static void snapshot(void)
{
  int ax, ay, az, gz = 0;

  encoder_poll();
  imu_read(&ax, &ay, &az, &gz);
  con.printf("E %ld %ld | vbat %d mV | line %d %d | btn START=%d MODE=%d | gz %d cdps\n", (long)s_enc_l, (long)s_enc_r,
             vbat_mv(), analogRead(PIN_LINE_L), analogRead(PIN_LINE_R), !digitalRead(PIN_BTN_START),
             !digitalRead(PIN_BTN_MODE), gz);
}

/* Both wheels, 20..100 %: volts against speed gives PID_KV (slope) and PID_KS (offset). */
static void sweep(void)
{
  con.println("# sweep: duty%, volts_mV, left mm/s, right mm/s   (any key aborts)");
  digitalWrite(PIN_EEP, HIGH);
  for (int pct = 20; pct <= 100; pct += 20) {
    motor(0, pct);
    motor(1, pct);
    for (uint32_t t0 = millis(); millis() - t0 < 300U;) {
      encoder_poll();
    }
    int32_t l0 = s_enc_l, r0 = s_enc_r;
    for (uint32_t t0 = millis(); millis() - t0 < 700U;) {
      encoder_poll();
      if (con.read() >= 0) {
        motors_coast();
        con.println("# aborted");
        return;
      }
    }
    con.printf("K %d %ld %ld %ld\n", pct, (long)vbat_mv() * pct / 100L, (long)(s_enc_l - l0) * UM_PER_COUNT / 700L,
               (long)(s_enc_r - r0) * UM_PER_COUNT / 700L);
  }
  motors_coast();
}

static void help(void)
{
  con.println("# Mircomouse bench - WHEELS OFF THE GROUND");
  con.println("#  s snapshot   t stream on/off (5 Hz)   z zero encoders");
  con.println("#  i i2c scan   x ToF XSHUT/address check   m IMU");
  con.println("#  1-9 duty 10..90 %   l/L left fwd/back   r/R right fwd/back   f/b both   k speed sweep");
  con.println("#  space or 0: stop   e: driver sleep (nSLEEP low)");
  con.println("#  10 wheel turns by hand must move its counter by 8400");
}

static void command(char c)
{
  if (s_running) {                       /* any key is a stop */
    run_stop();
    return;
  }
  if (c >= '1' && c <= '9') {
    s_duty = (c - '0') * 10;
    con.printf("# duty %d%%\n", s_duty);
    return;
  }
  switch (c) {
  case '?': case 'h': help(); break;
  case 's': snapshot(); break;
  case 't': s_stream = !s_stream; break;
  case 'z': encoder_poll(); s_enc_l = s_enc_r = 0; con.println("# encoders zeroed"); break;
  case 'i': i2c_scan(); break;
  case 'x': tof_check(); break;
  case 'm': imu_check(); break;
  case 'l': run(s_duty, 0); break;
  case 'L': run(-s_duty, 0); break;
  case 'r': run(0, s_duty); break;
  case 'R': run(0, -s_duty); break;
  case 'f': run(s_duty, s_duty); break;
  case 'b': run(-s_duty, -s_duty); break;
  case 'k': sweep(); break;
  case 'e': motors_coast(); digitalWrite(PIN_EEP, LOW); con.println("# driver asleep"); break;
  case ' ': case '0': motors_coast(); break;
  default: break;                        /* CR/LF and noise */
  }
}

void setup()
{
  pinMode(PIN_EEP, OUTPUT);
  digitalWrite(PIN_EEP, LOW);
  pinMode(PIN_LINE_LED_EN, OUTPUT);
  digitalWrite(PIN_LINE_LED_EN, HIGH);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BTN_START, INPUT_PULLUP);
  pinMode(PIN_BTN_MODE, INPUT_PULLUP);
  pinMode(PC13, INPUT_PULLDOWN);
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(PIN_XSHUT[i], LOW);
    pinMode(PIN_XSHUT[i], OUTPUT_OPEN_DRAIN);
  }
  analogReadResolution(12);
  analogWriteFrequency(20000);
  motors_coast();
  encoder_init();

  BT.begin(115200);
#if HAVE_USB
  SerialUSB.begin(115200);
#endif
  Wire.setSCL(PB8);
  Wire.setSDA(PB9);
  Wire.begin();
  Wire.setClock(400000);
  wr8(MPU_ADDR, 0x6B, 0x00);
  help();
}

void loop()
{
  uint32_t now = millis();

  encoder_poll();
  for (int c = con.read(); c >= 0; c = con.read()) {
    command((char)c);
  }
  if (s_running && now - s_run_t0 >= RUN_MS) {
    run_stop();
  }
  if (s_stream && now - s_stream_ms >= 200U) {
    s_stream_ms = now;
    snapshot();
  }
  /* Heartbeat; the LED stays on while a button is held, so both can be checked
   * without a console. LED2 hangs from +3V3: the pin sinks it, LOW = on. */
  digitalWrite(PIN_LED, (!digitalRead(PIN_BTN_START) || !digitalRead(PIN_BTN_MODE)) ? LOW : (now / 500U) % 2U);
}
