# Mircomouse firmware (STM32F401RCT6, Black Pill V3.1)

Bare-metal C on the ST HAL/CMSIS in `vendor/`. Pin map: [`docs/GPIO_MAP.md`](../docs/GPIO_MAP.md).
Rules: [`docs/LUAT_THI_NHUNG_CHINH_THUC.md`](../docs/LUAT_THI_NHUNG_CHINH_THUC.md).

## Layout

| Folder | Contents |
|---|---|
| `bsp/` | clock (84 MHz HSE, HSI fallback), GPIO, TIM2 PWM, TIM3/TIM4 encoders, ADC1, I2C1, USART1, 1 kHz tick |
| `drivers/` | `drv8833`, `vl53l0x`, `mpu6050`, `tcrt5000`, `hc05` |
| `control/` | `odometry`, `motor_pid`, `vel_profile`, `pure_pursuit`, `safety_guard` |
| `navigation/` | `path_library_9cases` (+ generated `_data.c`), `tof_voting` |
| `app/` | `robot_config.h` (all tunables), `control_task` (1 kHz ISR), `sensor_hub`, `ui`, `app_fsm`, `main` |
| `tools/` | STM32 MCP server, path generator, placeholder layout, host simulation |

## Build / flash

With the `stm32` MCP server: `stm32_build` → `stm32_flash file=firmware/build/Release/mircomouse.elf`
(`interface="dfu"` over USB-C: hold BOOT0, tap NRST).

By hand: `cmake -S firmware -B firmware/build/Release -G Ninja -DARM_TOOLCHAIN_BIN=<gcc bin dir>` then `cmake --build firmware/build/Release`.

## Operating the robot

| State | LED | Buttons |
|---|---|---|
| **ARMED** (power-up) – learns gyro bias and floor brightness on its own | slow blink → solid when ready | START = run, MODE = manual mapping |
| **RUN** (Run 2) | fast blink | any button = stop → RECOVERY |
| **RECOVERY** | N flashes = checkpoint N (1 = start line, then one per static cube in course order) | MODE = next checkpoint, START = resume |
| **FINISHED** | solid | MODE = back to ARMED |
| **MANUAL** (Run 1) – also entered by holding MODE at power-up | short flash every second | MODE = back to ARMED |

Bluetooth (HC-05, 115200 8N1; the module must be set to that baud with `AT+UART=115200,0,0`):

- any state: `?` prints a status line (battery, sensors present, raw line/ToF readings).
- MANUAL: `F` `B` `L` `R` `S` drive, `1`–`9` speed, `X` stop and print elapsed time.
  The robot streams `P,t_ms,x_mm,y_mm,heading_cdeg,tof0..3_mm,lineL,lineR` at 10 Hz and
  `O,sensor,x_mm,y_mm` for every ToF return under 60 cm – the cube faces in arena coordinates.
- RUN: `R,t_ms,s_mm,x_mm,y_mm,heading_cdeg,xte_mm,v_mm/s,spots,decided` at 5 Hz, plus `# VOTE …`, `# FINISH …`.

## Between Run 1 and Run 2

1. Put the measured static-cube centres and the 6 draw spots into `tools/layout_placeholder.json` (cm).
2. `python firmware/tools/gen_path_library.py` – plans the 9 trajectories and fails loudly if one is too tight.
3. Optional check, no hardware needed (run from `firmware/`):
   `gcc -O2 -Iapp -Icontrol -Inavigation tools/host_sim.c navigation/*.c control/pure_pursuit.c control/vel_profile.c -lm -o build/host_sim && build/host_sim`
4. Rebuild and flash.

## Before the first drive

Everything marked `MEASURE` in `app/robot_config.h`: motor/encoder/gyro signs, encoder counts per
wheel revolution, ToF mounting poses, and the line-sensor polarity (`LINE_TAPE_IS_LOW`).
`TUNE` values (speed-loop gains, guard timings, vote thresholds) are starting points.
