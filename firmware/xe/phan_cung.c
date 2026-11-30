/******************************************************************************
 * phan_cung.c - PHẦN CỨNG CHIP STM32F411
 * Tầng thấp nhất: chỉ làm việc với thanh ghi và ngoại vi của chip.
 * Clock 100 MHz, chân GPIO, ngắt 1 kHz, watchdog, PWM, encoder, ADC, I2C, UART, lưu flash.
 * Gộp từ các file gốc: bsp/bsp_system.c, bsp/bsp_pwm.c, bsp/bsp_encoder.c, bsp/bsp_adc.c, bsp/bsp_i2c.c, bsp/bsp_usart.c, bsp/syscalls.c
 ******************************************************************************/

#include <string.h>
#include <errno.h>
#include <stddef.h>
#include <sys/stat.h>

#include "xe.h"

/* ===================================================================== */
/* Clock, chân, ngắt 1 kHz, watchdog, flash, lý do reset  (file gốc: bsp/bsp_system.c) */
/* ===================================================================== */

/* Cây xung nhịp, GPIO, bộ đếm thời gian và nhịp điều khiển 1 kHz. */
static bool s_thach_anh_ok;

/* 100 MHz lấy từ thạch anh ngoài 25 MHz; nếu thạch anh không chạy thì dùng dao động RC
 * trong 16 MHz, xe vẫn chạy được (chỉ là tốc độ baud UART kém chính xác hơn). */
/* Đưa chip lên 100 MHz từ thạch anh 25 MHz (hỏng thạch anh thì dùng RC nội 16 MHz). */
static void clock_khoi_dong(void)
{
    RCC_OscInitTypeDef thach_anh = {0};
    RCC_ClkInitTypeDef xung_nhip = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    thach_anh.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    thach_anh.HSEState = RCC_HSE_ON;
    thach_anh.PLL.PLLState = RCC_PLL_ON;
    thach_anh.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    thach_anh.PLL.PLLM = 25;
    thach_anh.PLL.PLLN = 400;
    thach_anh.PLL.PLLP = RCC_PLLP_DIV4;
    thach_anh.PLL.PLLQ = 8;
    s_thach_anh_ok = (HAL_RCC_OscConfig(&thach_anh) == HAL_OK);
    if (!s_thach_anh_ok) {
        thach_anh.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        thach_anh.HSEState = RCC_HSE_OFF;
        thach_anh.HSIState = RCC_HSI_ON;
        thach_anh.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        thach_anh.PLL.PLLSource = RCC_PLLSOURCE_HSI;
        thach_anh.PLL.PLLM = 16;
        thach_anh.PLL.PLLN = 400;
        thach_anh.PLL.PLLP = RCC_PLLP_DIV4;
        thach_anh.PLL.PLLQ = 8;
        (void)HAL_RCC_OscConfig(&thach_anh);
    }

    xung_nhip.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    xung_nhip.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    xung_nhip.AHBCLKDivider = RCC_SYSCLK_DIV1;
    xung_nhip.APB1CLKDivider = RCC_HCLK_DIV2;   /* 50 MHz, timer chạy 100 MHz */
    xung_nhip.APB2CLKDivider = RCC_HCLK_DIV1;   /* 100 MHz */
    (void)HAL_RCC_ClockConfig(&xung_nhip, FLASH_LATENCY_3);
}

/* Cấu hình các chân vào/ra đơn giản (LED, nút, XSHUT, nSLEEP, chân ngắt IMU). */
static void gpio_khoi_dong(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_SYSCFG_CLK_ENABLE();

    /* Ngõ ra: PA5 MOT_EEP, PA8 LINE_LED_EN, PB10 LED_STATUS, PB12..15 XSHUT_1..4. Lưu ý:
     * LED_STATUS ở PB10 sáng ở mức thấp (cathode nối PB10, anode lên +3V3 qua R17). Đặt
     * PB10 mức cao để LED ban đầu tắt. Đặt PA8 mức cao để bật LED hồng ngoại của mắt dò
     * vạch qua MOSFET Q2. */
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15, GPIO_PIN_RESET);
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Pin = GPIO_PIN_5 | GPIO_PIN_8;
    HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_10;
    HAL_GPIO_Init(GPIOB, &g);
    /* Các chân XSHUT: chế độ đẩy-kéo để STM32 chủ động kéo cả lên CAO (3V3) lẫn xuống THẤP
     * (0V), sườn dứt khoát giúp bật nguồn từng ToF tin cậy. */
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Pin = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOB, &g);

    /* Nút: PB5/SW3 NUT_CHE_DO tích cực mức THẤP, dùng điện trở kéo lên 10k sẵn trên PCB
     * (nhấn = THẤP). PA15/SW4 luôn đọc THẤP (đường mạch chập GND) nên bị loại cứng trong
     * chip_nut_chay_dang_bam() - vẫn để làm ngõ vào nhưng không bao giờ tin. */
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    g.Pin = GPIO_PIN_15;
    HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_5;
    HAL_GPIO_Init(GPIOB, &g);

    /* PC13 MPU_INT: sườn lên = có dữ liệu mới. */
    g.Mode = GPIO_MODE_IT_RISING;
    g.Pull = GPIO_PULLDOWN;
    g.Pin = GPIO_PIN_13;
    HAL_GPIO_Init(GPIOC, &g);
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 4, 0);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

/* TIM5: bộ đếm micro giây 32 bit. */
static void micro_giay_khoi_dong(void)
{
    __HAL_RCC_TIM5_CLK_ENABLE();
    TIM5->PSC = (2U * HAL_RCC_GetPCLK1Freq() / 1000000U) - 1U;
    TIM5->ARR = 0xFFFFFFFFU;
    TIM5->EGR = TIM_EGR_UG;
    TIM5->CR1 = TIM_CR1_CEN;
}

/* Đọc bộ đếm chu kỳ CPU (mỗi số = 10 ns), dùng để đo thời gian chạy của ngắt. */
/* Bộ đếm chu kỳ DWT: mỗi xung nhịp lõi đếm một, đọc bằng chip_so_chu_ky(). */
static void chu_ky_khoi_dong(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/* Khởi động toàn bộ phần cứng: clock 100 MHz, chân, timer, ADC, I2C, UART. */
void chip_khoi_dong(void)
{
    HAL_Init();
    clock_khoi_dong();
    gpio_khoi_dong();
    micro_giay_khoi_dong();
    chu_ky_khoi_dong();
    chip_pwm_khoi_dong();
    chip_encoder_khoi_dong();
    chip_adc_khoi_dong();
    chip_i2c_khoi_dong();
    chip_uart_khoi_dong(9600U);   /* Tốc độ mặc định của HM-10. Hub là đường điều khiển chính: ưu tiên ổn định hơn tốc
                                   * độ, lệnh 30 Hz + telemetry 10 Hz dùng chưa tới 30 % băng thông */
}

/* Trả về true nếu chip đang chạy bằng thạch anh ngoài 25 MHz (false = đang dùng dao động RC dự phòng). */
bool chip_dung_thach_anh(void) { return s_thach_anh_ok; }
/* Số mili giây kể từ lúc bật nguồn. */
uint32_t chip_mili_giay(void) { return HAL_GetTick(); }
/* Số micro giây kể từ lúc bật nguồn (đọc thẳng bộ đếm TIM5). */
uint32_t chip_micro_giay(void) { return TIM5->CNT; }
/* Đứng chờ một số mili giây (chỉ dùng lúc khởi động, cấm dùng trong ngắt). */
void chip_cho_ms(uint32_t ms) { HAL_Delay(ms); }

/* LED2 nối từ +3V3 qua R17; chân chip hút dòng (sáng ở mức thấp). */
/* Bật/tắt LED trạng thái PB10 (LED sáng khi chân ở mức 0). */
void chip_led_dat(bool on) { HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, on ? GPIO_PIN_RESET : GPIO_PIN_SET); }
/* Bật/tắt LED hồng ngoại của 2 mắt dò vạch (chân PA8). */
void chip_led_do_vach_bat(bool on) { HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, on ? GPIO_PIN_SET : GPIO_PIN_RESET); }
/* SW4 / PA15: đọc 0,0 V dù có R9 kéo lên +3V3, đường mạch chập GND - khoá hẳn để máy trạng thái không bị kẹt. */
/* Nút SW4 (PA15) đang bấm? Luôn trả false vì chân này bị chập GND trên mạch. */
bool chip_nut_chay_dang_bam(void) { return false; }
/* SW3 / PB5: điện trở kéo lên tốt (3,14 V trên xe), tích cực mức THẤP (nhấn = chân xuống THẤP). */
bool chip_nut_che_do_dang_bam(void) { return HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_RESET; }
/* Đánh thức (true) hoặc cho ngủ (false) driver động cơ qua chân nSLEEP PA5. */
void chip_dong_co_ngu(bool dang_thuc) { HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, dang_thuc ? GPIO_PIN_SET : GPIO_PIN_RESET); }

/* Bật/tắt nguồn một cảm biến ToF qua chân XSHUT (0..3 = PB12..PB15). */
void chip_xshut_ghi(uint8_t chi_so, bool cao)
{
    if (chi_so < 4U) {
        HAL_GPIO_WritePin(GPIOB, (uint16_t)(GPIO_PIN_12 << chi_so), cao ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

/* ---- nhịp điều khiển 1 kHz trên TIM10 ------------------------------------ */
/* Bật ngắt TIM10 chạy 1000 lần mỗi giây (nhịp điều khiển). */
void chip_ngat_1khz_bat(void)
{
    __HAL_RCC_TIM10_CLK_ENABLE();
    TIM10->PSC = (HAL_RCC_GetPCLK2Freq() / 1000000U) - 1U;
    TIM10->ARR = 1000U - 1U;
    TIM10->EGR = TIM_EGR_UG;
    TIM10->SR = 0;
    TIM10->DIER = TIM_DIER_UIE;
    HAL_NVIC_SetPriority(TIM1_UP_TIM10_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM1_UP_TIM10_IRQn);
    TIM10->CR1 = TIM_CR1_CEN;
}

/* Bật watchdog: chương trình treo quá ~200 ms thì chip tự reset. */
void chip_watchdog_bat(void)
{
    uint32_t t0 = HAL_GetTick();

    IWDG->KR = 0xCCCCU;          /* Bắt đầu bộ đếm watchdog */
    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U && HAL_GetTick() - t0 < 50U) {}
    IWDG->KR = 0x5555U;          /* Mở khoá ghi thanh ghi PR và RLR */
    IWDG->PR = IWDG_PR_PR_2;     /* Chia trước /64 -> 32 kHz / 64 = 500 Hz (2 ms mỗi nhịp) */
    IWDG->RLR = 100U - 1U;       /* 100 * 2 ms = hết giờ sau ~200 ms */
    t0 = HAL_GetTick();
    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U && HAL_GetTick() - t0 < 50U) {}
    IWDG->KR = 0xAAAAU;          /* Giá trị nạp lại */
}

/* "Cho watchdog ăn": nạp lại bộ đếm 200 ms, gọi đều trong vòng lặp chính. */
void chip_watchdog_cho_an(void)
{
    IWDG->KR = 0xAAAAU;          /* Nạp lại bộ đếm */
}

/* Sector 6 và 7, mỗi sector 128 KB, file linker giữ chúng nằm ngoài vùng chương trình. */
#define LUU_DIA_CHI(o_luu)   ((o_luu) == CHIP_LUU_DUONG_DI ? 0x08060000U : 0x08040000U)
#define LUU_SECTOR(o_luu) ((o_luu) == CHIP_LUU_DUONG_DI ? FLASH_SECTOR_7 : FLASH_SECTOR_6)

/* Xoá một sector lâu hơn 200 ms của watchdog, mà watchdog không tắt được: kéo dài nó
 * lên 32 s trong lúc ghi, chip_watchdog_bat() sẽ trả lại như cũ. */
/* Kéo dài watchdog lên ~32 s trong lúc xoá flash (xoá flash lâu hơn 200 ms). */
static void watchdog_keo_dai(void)
{
    uint32_t t0 = HAL_GetTick();

    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U && HAL_GetTick() - t0 < 50U) {}
    IWDG->KR = 0x5555U;
    IWDG->PR = IWDG_PR_PR_2 | IWDG_PR_PR_1;   /* /256 -> 125 Hz */
    IWDG->RLR = 4095U;
    /* Nạp lại trước khi RLR kịp đồng bộ sẽ dùng giá trị cũ 99: ở /256 tức là 0,8 s, ngắn
     * hơn thời gian xoá sector chậm, và xe từng bị reset giữa lúc ghi. */
    t0 = HAL_GetTick();
    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U && HAL_GetTick() - t0 < 100U) {}
    IWDG->KR = 0xAAAAU;
}

/* Đọc vùng lưu trong flash (sector 6 = tham số, sector 7 = đường lái mẫu). */
const uint32_t *chip_flash_doc(uint8_t o_luu) { return (const uint32_t *)LUU_DIA_CHI(o_luu); }

/* Xoá rồi ghi một vùng lưu trong flash (chip đứng ~1-2 s, chỉ gọi khi xe đứng yên). */
bool chip_flash_ghi(uint8_t o_luu, uint32_t ma_nhan_dang, uint32_t dem, uint32_t crc, const void *du_lieu, uint32_t so_byte)
{
    FLASH_EraseInitTypeDef e = { 0 };
    uint32_t loi = 0U, dia_chi = LUU_DIA_CHI(o_luu);
    const uint32_t du_dia[3] = { ma_nhan_dang, dem, crc };
    bool ok;

    watchdog_keo_dai();
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR | FLASH_FLAG_PGAERR |
                           FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
    e.TypeErase = FLASH_TYPEERASE_SECTORS;
    e.Sector = LUU_SECTOR(o_luu);
    e.NbSectors = 1U;
    e.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    ok = HAL_FLASHEx_Erase(&e, &loi) == HAL_OK;
    if (du_lieu != NULL) {
        for (uint32_t i = 0U; ok && i < 3U; i++, dia_chi += 4U) {
            ok = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, dia_chi, du_dia[i]) == HAL_OK;
        }
        for (uint32_t i = 0U; ok && i < so_byte; i += 4U, dia_chi += 4U) {
            uint32_t w = 0xFFFFFFFFU;

            memcpy(&w, (const uint8_t *)du_lieu + i, so_byte - i < 4U ? so_byte - i : 4U);
            ok = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, dia_chi, w) == HAL_OK;
        }
    }
    HAL_FLASH_Lock();
    chip_watchdog_bat();
    return ok;
}

/* Các cờ dồn lại cho tới khi bị xoá, và lần reset nào cũng bật cờ PIN (bật nguồn còn
 * bật cả BOR và PIN), nên lấy cờ cụ thể nhất. Lỗi phần mềm hiện ra dưới dạng IWDG:
 * dung_khan_khi_loi() ngừng cho watchdog ăn. */
const char *chip_lay_ly_do_reset(void)
{
    uint32_t thanh_ghi_csr = RCC->CSR;

    RCC->CSR |= RCC_CSR_RMVF;
    if (thanh_ghi_csr & RCC_CSR_IWDGRSTF) {
        return "IWDG";
    }
    if (thanh_ghi_csr & RCC_CSR_WWDGRSTF) {
        return "WWDG";
    }
    if (thanh_ghi_csr & RCC_CSR_LPWRRSTF) {
        return "LPWR";
    }
    if (thanh_ghi_csr & RCC_CSR_SFTRSTF) {
        return "SOFT";
    }
    if (thanh_ghi_csr & RCC_CSR_PORRSTF) {
        return "POWER-ON";
    }
    if (thanh_ghi_csr & RCC_CSR_BORRSTF) {
        return "BROWNOUT";
    }
    return (thanh_ghi_csr & RCC_CSR_PINRSTF) ? "NRST" : "?";
}

/* Gọi ở cuối nhịp: nếu cờ cập nhật lại bật nghĩa là hàm xử lý đã chạy hết cả một chu
 * kỳ và nhịp kế tiếp đã bị trễ. */
/* Ngắt 1 kHz có chạy quá 1 ms không (nhịp kế tiếp đã bị trễ). */
bool chip_ngat_1khz_qua_gio(void) { return (TIM10->SR & TIM_SR_UIF) != 0U; }

__attribute__((weak)) void chip_ngat_1khz_goi_lai(void) {}
__attribute__((weak)) void chip_imu_ngat_goi_lai(void) {}

/* ---- các hàm xử lý ngắt ------------------------------------------------- */
void SysTick_Handler(void) { HAL_IncTick(); }

void TIM1_UP_TIM10_IRQHandler(void)
{
    if (TIM10->SR & TIM_SR_UIF) {
        TIM10->SR = ~TIM_SR_UIF;
        chip_ngat_1khz_goi_lai();
    }
}

void EXTI15_10_IRQHandler(void)
{
    if (EXTI->PR & EXTI_PR_PR13) {
        EXTI->PR = EXTI_PR_PR13;
        chip_imu_ngat_goi_lai();
    }
}

/* Chip gặp lỗi nặng: tắt động cơ, nháy LED, để watchdog reset. */
static void dung_khan_khi_loi(void)
{
    /* Tắt động cơ trước: ngõ ra mức thấp cho DRV8833 thả trôi, kéo nSLEEP xuống thì tắt hẳn driver. */
    TIM2->CCR1 = TIM2->CCR2 = TIM2->CCR3 = TIM2->CCR4 = 0;
    GPIOA->BSRR = (uint32_t)GPIO_PIN_5 << 16;
    for (;;) {
        GPIOB->ODR ^= GPIO_PIN_10;
        for (volatile uint32_t i = 0; i < 400000U; i++) {}
    }
}

void NMI_Handler(void) { dung_khan_khi_loi(); }
void HardFault_Handler(void) { dung_khan_khi_loi(); }
void MemManage_Handler(void) { dung_khan_khi_loi(); }
void BusFault_Handler(void) { dung_khan_khi_loi(); }
void UsageFault_Handler(void) { dung_khan_khi_loi(); }
void SVC_Handler(void) {}
void DebugMon_Handler(void) {}
void PendSV_Handler(void) {}

/* ===================================================================== */
/* PWM 20 kHz cho động cơ (TIM2)  (file gốc: bsp/bsp_pwm.c) */
/* ===================================================================== */

/* TIM2 kênh 1..4 trên PA0..PA3: bốn ngõ PWM 20 kHz cùng pha cho DRV8833. */
/* Cấu hình TIM2 phát 4 kênh PWM 20 kHz cho driver động cơ (PA0..PA3). */
void chip_pwm_khoi_dong(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_TIM2_CLK_ENABLE();
    g.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLDOWN;          /* động cơ thả trôi trong lúc chip đang reset */
    g.Speed = GPIO_SPEED_FREQ_MEDIUM;
    g.Alternate = GPIO_AF1_TIM2;
    HAL_GPIO_Init(GPIOA, &g);

    TIM2->PSC = 0;
    TIM2->ARR = CHIP_PWM_TOI_DA - 1U;    /* 100 MHz / 5000 = 20 kHz */
    /* PWM chế độ 1, có nạp trước, ở cả bốn kênh. */
    TIM2->CCMR1 = (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE | (6U << TIM_CCMR1_OC2M_Pos) | TIM_CCMR1_OC2PE;
    TIM2->CCMR2 = (6U << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE | (6U << TIM_CCMR2_OC4M_Pos) | TIM_CCMR2_OC4PE;
    TIM2->CCR1 = TIM2->CCR2 = TIM2->CCR3 = TIM2->CCR4 = 0;
    TIM2->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E | TIM_CCER_CC4E;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

/* Ghi độ rộng xung 4 kênh PWM (0..5000 = 0..100%). */
void chip_pwm_dat(uint16_t chan1, uint16_t chan2, uint16_t chan3, uint16_t chan4)
{
    TIM2->CCR1 = chan1 > CHIP_PWM_TOI_DA ? CHIP_PWM_TOI_DA : chan1;
    TIM2->CCR2 = chan2 > CHIP_PWM_TOI_DA ? CHIP_PWM_TOI_DA : chan2;
    TIM2->CCR3 = chan3 > CHIP_PWM_TOI_DA ? CHIP_PWM_TOI_DA : chan3;
    TIM2->CCR4 = chan4 > CHIP_PWM_TOI_DA ? CHIP_PWM_TOI_DA : chan4;
}

/* ===================================================================== */
/* Đếm xung encoder 2 bánh (TIM3, TIM4)  (file gốc: bsp/bsp_encoder.c) */
/* ===================================================================== */

/* Giải mã encoder bằng phần cứng (x4): TIM3 ở PA6/PA7 (bánh trái), TIM4 ở PB6/PB7 (bánh phải). */
static uint16_t s_trai_cuoi, s_phai_cuoi;

static void encoder_timer_khoi_dong(TIM_TypeDef *bo_dem_thoi_gian)
{
    bo_dem_thoi_gian->PSC = 0;
    bo_dem_thoi_gian->ARR = 0xFFFFU;
    /* TI1/TI2 nối vào IC1/IC2, có bộ lọc số ngắn chống nhiễu động cơ. */
    bo_dem_thoi_gian->CCMR1 = (1U << TIM_CCMR1_CC1S_Pos) | (1U << TIM_CCMR1_CC2S_Pos) |
                 (3U << TIM_CCMR1_IC1F_Pos) | (3U << TIM_CCMR1_IC2F_Pos);
    bo_dem_thoi_gian->CCER = 0;
    bo_dem_thoi_gian->SMCR = 3U << TIM_SMCR_SMS_Pos;   /* chế độ encoder 3: đếm theo cả hai ngõ vào */
    bo_dem_thoi_gian->CNT = 0;
    bo_dem_thoi_gian->CR1 = TIM_CR1_CEN;
}

/* Cấu hình TIM3, TIM4 tự đếm xung encoder 2 bánh (chế độ x4). */
void chip_encoder_khoi_dong(void)
{
    GPIO_InitTypeDef g = {0};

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

    encoder_timer_khoi_dong(TIM3);
    encoder_timer_khoi_dong(TIM4);
    s_trai_cuoi = s_phai_cuoi = 0;
}

/* Số xung encoder TIM3 kể từ lần đọc trước (có dấu, tự xử lý tràn bộ đếm). */
int16_t chip_encoder_trai_tang(void)
{
    uint16_t bay_gio = (uint16_t)TIM3->CNT;
    int16_t d = (int16_t)(uint16_t)(bay_gio - s_trai_cuoi);
    s_trai_cuoi = bay_gio;
    return d;
}

/* Số xung encoder TIM4 kể từ lần đọc trước (có dấu, tự xử lý tràn bộ đếm). */
int16_t chip_encoder_phai_tang(void)
{
    uint16_t bay_gio = (uint16_t)TIM4->CNT;
    int16_t d = (int16_t)(uint16_t)(bay_gio - s_phai_cuoi);
    s_phai_cuoi = bay_gio;
    return d;
}

/* ===================================================================== */
/* ADC đo pin và mắt dò vạch  (file gốc: bsp/bsp_adc.c) */
/* ===================================================================== */

/* ADC1 chạy liên tục: nhóm thường là IN4 (PA4, cầu phân áp pin); nhóm chèn là IN8
 * (PB0, vạch trái) và IN9 (PB1, vạch phải), tự chèn sau mỗi lần đổi nhóm thường. Canh
 * gác analog chỉ trông nhóm chèn, nên khi mắt dò vạch vượt ngưỡng vạch thì có ngắt
 * trong vòng một lượt quét (~27 us), còn kênh pin không bao giờ làm nó báo. */
/* Cấu hình ADC1 đo pin (PA4) và 2 mắt dò vạch (PB0, PB1) liên tục. */
void chip_adc_khoi_dong(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_ADC1_CLK_ENABLE();
    g.Mode = GPIO_MODE_ANALOG;
    g.Pull = GPIO_NOPULL;
    g.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    HAL_GPIO_Init(GPIOB, &g);

    ADC->CCR = (ADC->CCR & ~ADC_CCR_ADCPRE) | ADC_CCR_ADCPRE_0;   /* PCLK2 / 4 = 25 MHz */

    /* Thời gian lấy mẫu: 480 chu kỳ cho cầu phân áp pin trở kháng cao, 84 chu kỳ cho mắt
     * dò vạch. */
    ADC1->SMPR2 = (7U << ADC_SMPR2_SMP4_Pos) | (4U << ADC_SMPR2_SMP8_Pos) | (4U << ADC_SMPR2_SMP9_Pos);
    ADC1->SQR1 = 0;                                   /* 1 lần đổi nhóm thường */
    ADC1->SQR3 = 4U;                                  /* IN4 */
    /* 2 lần đổi nhóm chèn dùng JSQ3, JSQ4; kết quả nằm ở JDR1, JDR2. */
    ADC1->JSQR = (1U << ADC_JSQR_JL_Pos) | (8U << ADC_JSQR_JSQ3_Pos) | (9U << ADC_JSQR_JSQ4_Pos);
    ADC1->LTR = 0;
    ADC1->HTR = 0x0FFFU;
#if MAT_VACH_PHAI_DUNG_DUOC
    ADC1->CR1 = ADC_CR1_SCAN | ADC_CR1_JAUTO | ADC_CR1_JAWDEN;
#else
    /* Mắt phải hỏng: canh gác chỉ trông một kênh IN8 (mắt trái, AWDSGL + AWDCH = 8),
     * nếu không số đọc bậy của mắt hỏng sẽ làm ngắt phanh xe liên tục. */
    ADC1->CR1 = ADC_CR1_SCAN | ADC_CR1_JAUTO | ADC_CR1_JAWDEN | ADC_CR1_AWDSGL | (8U << ADC_CR1_AWDCH_Pos);
#endif
    ADC1->CR2 = ADC_CR2_CONT | ADC_CR2_ADON;
    for (volatile uint32_t i = 0; i < 2000U; i++) {}  /* thời gian ổn định tSTAB */
    ADC1->SR = 0;
    ADC1->CR2 |= ADC_CR2_SWSTART;

    HAL_NVIC_SetPriority(ADC_IRQn, 0, 0);             /* ưu tiên cao nhất: phản xạ vạch */
    HAL_NVIC_EnableIRQ(ADC_IRQn);
}

/* Giá trị ADC thô của mắt dò vạch trái (PB0). */
uint16_t chip_adc_vach_trai(void) { return (uint16_t)ADC1->JDR1; }
/* Giá trị ADC thô của mắt dò vạch phải (PB1). */
uint16_t chip_adc_vach_phai(void) { return (uint16_t)ADC1->JDR2; }
/* Giá trị ADC thô của chân đo pin PA4. */
uint16_t chip_adc_pin(void) { return (uint16_t)ADC1->DR; }

/* Đặt ngưỡng cho bộ giám sát ADC: vượt ngưỡng (chạm vạch) thì báo ngắt. */
void chip_adc_canh_gac_nguong(uint16_t thap, uint16_t cao)
{
    ADC1->LTR = thap & 0x0FFFU;
    ADC1->HTR = cao & 0x0FFFU;
}

/* Bật/tắt ngắt chạm vạch của bộ giám sát ADC. */
void chip_adc_canh_gac_ngat(bool bat)
{
    if (bat) {
        ADC1->SR = ~ADC_SR_AWD;
        ADC1->CR1 |= ADC_CR1_AWDIE;
    } else {
        ADC1->CR1 &= ~ADC_CR1_AWDIE;
    }
}

__attribute__((weak)) void chip_adc_canh_gac_goi_lai(void) {}

void ADC_IRQHandler(void)
{
    if ((ADC1->SR & ADC_SR_AWD) && (ADC1->CR1 & ADC_CR1_AWDIE)) {
        /* Bắn một lần: nhịp 1 kHz xác nhận sự kiện rồi bật lại. */
        ADC1->CR1 &= ~ADC_CR1_AWDIE;
        ADC1->SR = ~ADC_SR_AWD;
        chip_adc_canh_gac_goi_lai();
    }
}

/* ===================================================================== */
/* Bus I2C cho ToF và IMU  (file gốc: bsp/bsp_i2c.c) */
/* ===================================================================== */

/* I2C1 ở PB8 (SCL) / PB9 (SDA), 400 kHz, dùng chung cho MPU-6050 và 4 VL53L0X. Truyền
 * kiểu chờ có hết giờ ngắn; chỉ gọi từ vòng lặp chính. */
#define I2C_HET_GIO_MS 5U

static I2C_HandleTypeDef s_i2c;
static uint32_t s_so_loi;
static uint32_t s_ban_us;

static void chan_ve_i2c(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    g.Mode = GPIO_MODE_AF_OD;
    g.Pull = GPIO_NOPULL;            /* điện trở kéo lên 4,7k bên ngoài */
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &g);
}

static void cho_ngan(void)
{
    for (volatile uint32_t i = 0; i < 200U; i++) {}
}

/* Thiết bị bị ngắt giữa một byte có thể giữ SDA ở mức thấp mãi: phát xung nhịp cho nó
 * nhả ra rồi phát STOP. Cũng gỡ lỗi "kẹt BUSY sau reset" của dòng F4. */
/* Gỡ bus I2C bị treo: phát 9 xung clock và điều kiện STOP. */
static void go_ket_bus(void)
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
        cho_ngan();
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET);
        cho_ngan();
    }
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_RESET);   /* STOP: SDA lên trong lúc SCL đang cao */
    cho_ngan();
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_SET);
    cho_ngan();
}

static void ngoai_vi_khoi_dong(void)
{
    go_ket_bus();
    __HAL_RCC_I2C1_FORCE_RESET();
    __HAL_RCC_I2C1_RELEASE_RESET();
    chan_ve_i2c();

    s_i2c.Instance = I2C1;
    s_i2c.Init.ClockSpeed = 400000U;
    s_i2c.Init.DutyCycle = I2C_DUTYCYCLE_2;
    s_i2c.Init.OwnAddress1 = 0;
    s_i2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    s_i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    s_i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    s_i2c.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    s_i2c.State = HAL_I2C_STATE_RESET;
    (void)HAL_I2C_Init(&s_i2c);
}

/* Cấu hình bus I2C1 400 kHz (PB8 SCL, PB9 SDA) cho ToF và IMU. */
void chip_i2c_khoi_dong(void)
{
    __HAL_RCC_I2C1_CLK_ENABLE();
    ngoai_vi_khoi_dong();
}

static bool ve_dich(HAL_StatusTypeDef st)
{
    if (st == HAL_OK) {
        return true;
    }
    s_so_loi++;
    /* NACK là câu trả lời bình thường "không có thiết bị"; lỗi khác nghĩa là chính bus
     * đang có vấn đề và cần reset. */
    if (HAL_I2C_GetError(&s_i2c) != HAL_I2C_ERROR_AF) {
        ngoai_vi_khoi_dong();
    }
    return false;
}

/* Ghi nhiều byte vào một thanh ghi của thiết bị I2C (có giới hạn thời gian chờ). */
bool chip_i2c_ghi(uint8_t dia_chi_7bit, uint8_t thanh_ghi, const uint8_t *du_lieu, uint16_t do_dai)
{
    uint32_t t0 = chip_micro_giay();
    HAL_StatusTypeDef st = HAL_I2C_Mem_Write(&s_i2c, (uint16_t)(dia_chi_7bit << 1), thanh_ghi, I2C_MEMADD_SIZE_8BIT,
                                             (uint8_t *)du_lieu, do_dai, I2C_HET_GIO_MS);
    s_ban_us += chip_micro_giay() - t0;
    return ve_dich(st);
}

/* Đọc nhiều byte từ một thanh ghi của thiết bị I2C (có giới hạn thời gian chờ). */
bool chip_i2c_doc(uint8_t dia_chi_7bit, uint8_t thanh_ghi, uint8_t *du_lieu, uint16_t do_dai)
{
    uint32_t t0 = chip_micro_giay();
    HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&s_i2c, (uint16_t)(dia_chi_7bit << 1), thanh_ghi, I2C_MEMADD_SIZE_8BIT,
                                            du_lieu, do_dai, I2C_HET_GIO_MS);
    s_ban_us += chip_micro_giay() - t0;
    return ve_dich(st);
}

/* Tổng số lần giao dịch I2C bị lỗi từ lúc bật. */
uint32_t chip_i2c_so_loi(void) { return s_so_loi; }
/* Tổng thời gian bus I2C bận (để tính tải bus). */
uint32_t chip_i2c_ban_us(void) { return s_ban_us; }

/* ===================================================================== */
/* UART nối Bluetooth  (file gốc: bsp/bsp_usart.c) */
/* ===================================================================== */

/* USART1 ở PA9 (TX) / PA10 (RX) cho HM-10. Bộ đệm vòng chạy bằng ngắt: lệnh ghi không
 * bao giờ làm khựng code điều khiển, đường truyền chậm thì bỏ bớt byte. */
#define GUI_KICH_THUOC 1024U   /* luỹ thừa của 2 */
#define NHAN_KICH_THUOC 256U

static volatile uint8_t s_gui[GUI_KICH_THUOC], s_nhan[NHAN_KICH_THUOC];
static volatile uint16_t s_gui_dau, s_gui_cuoi, s_nhan_dau, s_nhan_cuoi;
static uint32_t s_gui_bo;   /* chỉ gọi từ vòng lặp chính, giống chip_uart_ghi() */

/* Cấu hình USART1 (PA9/PA10) với tốc độ baud cho module Bluetooth. */
void chip_uart_khoi_dong(uint32_t toc_do_baud)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_USART1_CLK_ENABLE();
    g.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &g);

    USART1->CR1 = 0;
    USART1->BRR = (HAL_RCC_GetPCLK2Freq() + toc_do_baud / 2U) / toc_do_baud;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    HAL_NVIC_SetPriority(USART1_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
}

/* Lấy 1 byte đã nhận (trả -1 nếu chưa có gì). */
int chip_uart_lay_ky_tu(void)
{
    if (s_nhan_dau == s_nhan_cuoi) {
        return -1;
    }
    uint8_t c = s_nhan[s_nhan_cuoi];
    s_nhan_cuoi = (uint16_t)((s_nhan_cuoi + 1U) & (NHAN_KICH_THUOC - 1U));
    return c;
}

/* Đẩy dữ liệu vào bộ đệm gửi; ngắt UART tự gửi dần (đệm đầy thì bỏ byte, không chờ). */
size_t chip_uart_ghi(const void *du_lieu, size_t do_dai)
{
    const uint8_t *p = du_lieu;
    size_t n = 0;

    while (n < do_dai) {
        uint16_t tiep = (uint16_t)((s_gui_dau + 1U) & (GUI_KICH_THUOC - 1U));
        if (tiep == s_gui_cuoi) {
            break;                       /* đầy: bỏ phần còn lại */
        }
        s_gui[s_gui_dau] = p[n++];
        s_gui_dau = tiep;
    }
    s_gui_bo += (uint32_t)(do_dai - n);
    if (n > 0U) {
        USART1->CR1 |= USART_CR1_TXEIE;
    }
    return n;
}

/* Số byte phải bỏ vì bộ đệm gửi đầy. */
uint32_t chip_uart_so_byte_bo(void) { return s_gui_bo; }

void USART1_IRQHandler(void)
{
    uint32_t sr = USART1->SR;

    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        uint8_t c = (uint8_t)USART1->DR;   /* đọc DR cũng xoá cờ ORE */
        uint16_t tiep = (uint16_t)((s_nhan_dau + 1U) & (NHAN_KICH_THUOC - 1U));
        if (tiep != s_nhan_cuoi) {
            s_nhan[s_nhan_dau] = c;
            s_nhan_dau = tiep;
        }
    }
    if ((sr & USART_SR_TXE) && (USART1->CR1 & USART_CR1_TXEIE)) {
        if (s_gui_dau != s_gui_cuoi) {
            USART1->DR = s_gui[s_gui_cuoi];
            s_gui_cuoi = (uint16_t)((s_gui_cuoi + 1U) & (GUI_KICH_THUOC - 1U));
        } else {
            USART1->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}

/* ===================================================================== */
/* Hàm hệ thống tối thiểu cho thư viện C  (file gốc: bsp/syscalls.c) */
/* ===================================================================== */

/* Các hàm newlib tối thiểu: firmware không đọc ghi file và tự định dạng chuỗi bằng
 * in_chuoi, nhưng thư viện C vẫn tham chiếu các tên này. */
int _close(int fd) { (void)fd; return -1; }
int _lseek(int fd, int do_lech, int whence) { (void)fd; (void)do_lech; (void)whence; return 0; }
int _read(int fd, char *bo_dem, int do_dai) { (void)fd; (void)bo_dem; (void)do_dai; return 0; }
int _write(int fd, const char *bo_dem, int do_dai) { (void)fd; (void)bo_dem; return do_dai; }
int _fstat(int fd, struct stat *st) { (void)fd; st->st_mode = S_IFCHR; return 0; }
int _isatty(int fd) { (void)fd; return 1; }
int _getpid(void) { return 1; }
int _kill(int pid, int sig) { (void)pid; (void)sig; errno = EINVAL; return -1; }

/* Không có heap. Firmware không cấp phát gì; nếu thư viện nào đó lỡ thử, malloc() sẽ
 * nhận NULL ở đây chứ không âm thầm lấn về phía stack. */
void *_sbrk(ptrdiff_t incr)
{
    (void)incr;
    errno = ENOMEM;
    return (void *)-1;
}
