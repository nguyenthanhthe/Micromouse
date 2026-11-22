/* I2C1 on PB8 (SCL) / PB9 (SDA), 400 kHz, shared by the MPU-6050 and 4x VL53L0X.
 * Blocking transfers with a short timeout; main-loop context only.
 */
#include "bsp.h"

#define I2C_TIMEOUT_MS 5U

static I2C_HandleTypeDef s_i2c;
static uint32_t s_errors;
static uint32_t s_busy_us;

static void pins_as_i2c(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    g.Mode = GPIO_MODE_AF_OD;
    g.Pull = GPIO_NOPULL;            /* external 4.7k pull-ups */
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &g);
}

static void short_delay(void)
{
    for (volatile uint32_t i = 0; i < 200U; i++) {}
}

/* A slave interrupted mid-byte can hold SDA low forever: clock it out, then
 * issue a STOP. Also clears the F4 "BUSY stuck after reset" condition. */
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

static void peripheral_init(void)
{
    bus_unstick();
    __HAL_RCC_I2C1_FORCE_RESET();
    __HAL_RCC_I2C1_RELEASE_RESET();
    pins_as_i2c();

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

void bsp_i2c_init(void)
{
    __HAL_RCC_I2C1_CLK_ENABLE();
    peripheral_init();
}

static bool finish(HAL_StatusTypeDef st)
{
    if (st == HAL_OK) {
        return true;
    }
    s_errors++;
    /* NACK is a normal "device absent" answer; anything else means the bus
     * itself is in trouble and needs a reset. */
    if (HAL_I2C_GetError(&s_i2c) != HAL_I2C_ERROR_AF) {
        peripheral_init();
    }
    return false;
}

bool bsp_i2c_write(uint8_t addr7, uint8_t reg, const uint8_t *data, uint16_t len)
{
    uint32_t t0 = bsp_micros();
    HAL_StatusTypeDef st = HAL_I2C_Mem_Write(&s_i2c, (uint16_t)(addr7 << 1), reg, I2C_MEMADD_SIZE_8BIT,
                                             (uint8_t *)data, len, I2C_TIMEOUT_MS);
    s_busy_us += bsp_micros() - t0;
    return finish(st);
}

bool bsp_i2c_read(uint8_t addr7, uint8_t reg, uint8_t *data, uint16_t len)
{
    uint32_t t0 = bsp_micros();
    HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&s_i2c, (uint16_t)(addr7 << 1), reg, I2C_MEMADD_SIZE_8BIT,
                                            data, len, I2C_TIMEOUT_MS);
    s_busy_us += bsp_micros() - t0;
    return finish(st);
}

uint32_t bsp_i2c_error_count(void) { return s_errors; }
uint32_t bsp_i2c_busy_us(void) { return s_busy_us; }
