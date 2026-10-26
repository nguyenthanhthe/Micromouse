# Mircomouse firmware (STM32F411CEU6, Black Pill V3.1)

Bare-metal C on the ST HAL/CMSIS in `vendor/`. Pin map: [`docs/GPIO_MAP.md`](../docs/GPIO_MAP.md).
Rules: [`docs/Luat thi Nhung.pdf`](../docs/Luat%20thi%20Nhung.pdf) (12/10/2026).

## Layout

| Folder | Contents |
|---|---|
| `bsp/` | clock (100 MHz HSE, HSI fallback), GPIO, TIM2 PWM, TIM3/TIM4 encoders, ADC1, I2C1, USART1, 1 kHz tick |
| `drivers/` | `drv8833`, `vl53l0x`, `mpu6050`, `itr1502`, `hc05` |
| `control/` | `odometry`, `motor_pid`, `vel_profile`, `pure_pursuit`, `safety_guard` |
| `navigation/` | `golden_path` (+ generated `_data.c`), `tof_ray` |
| `app/` | `robot_config.h` (all tunables), `control_task` (1 kHz ISR), `sensor_hub`, `ui`, `app_fsm`, `main` |
| `tools/` | STM32 MCP server, golden-path generator, host simulation |

## Build / flash

With the `stm32` MCP server: `stm32_build` → `stm32_flash file=firmware/build/Release/mircomouse.elf`
(`interface="dfu"` over USB-C: hold BOOT0, tap NRST).

By hand: `cmake -S firmware -B firmware/build/Release -G Ninja -DARM_TOOLCHAIN_BIN=<gcc bin dir>` then `cmake --build firmware/build/Release`.

## Operating the robot

| State | LED | Buttons |
|---|---|---|
| **ARMED** (power-up) – learns gyro bias and floor brightness on its own | slow blink → solid when ready | START = run, MODE = manual mapping |
| **RUN** (Run 2) | fast blink | any button = stop → RECOVERY |
| **RECOVERY** | N flashes = part line N − 1 (1 flash = start line) | MODE = next part line, START = resume |
| **FINISHED** | solid | MODE = back to ARMED |
| **MANUAL** (Run 1) – also entered by holding MODE at power-up | short flash every second | MODE = back to ARMED |

Bluetooth (HC-05, 115200 8N1; the module must be set to that baud with `AT+UART=115200,0,0`):

- any state: `?` prints a status line (battery, sensors present, raw line/ToF readings).
- MANUAL: `W` `A` `S` `D` (`Q` `E` `Z` `C` arcs) drive, space stop, `1`–`9` speed, `X` print elapsed
  time, `M` back to ARMED. `$O,sensor,x_mm,y_mm` reports every ToF return under 60 cm.
- every state: a checksummed `$T` state frame at 50 Hz (pose, wheel targets and speeds, path
  progress and cross-track error, ToF, line, guard) and a `$L` loop-health line once a second,
  plus `# START …`, `# FINISH …` events.
- `$` commands tune PID/speed/lookahead (`$SET,KP,0.05`), recalibrate, change the rate or start
  a bench run without reflashing. Bench-only commands are locked with `LINK_BENCH_MODE 0`
  (competition). Full sentence and command list: [docs/TELEMETRY_PROTOCOL.md](../docs/TELEMETRY_PROTOCOL.md).
- `tools/live_telemetry.py` logs and lets you type commands. `tools/link_selftest.py --port COMx`
  verifies the link and the 350 µs loop budget on the robot.

## Coordinates: (0, 0) is the car

There is no arena origin to enter. Releasing START (or entering MANUAL) zeroes the odometry:
the axle centre is **(0, 0)**, **+Y is straight ahead**, +X is to the right, heading 90°.
The golden path is stored in that same frame, so its first point is (0, 0) too.

What still matters is *where* the car is put down, because the path was planned from one
spot on the start line. `gen_golden_path.py` prints it; for the official map:

> axle centre **19.5 cm** from the inner edge of the left tape, nose **0.7 cm** behind the
> start line, pointing straight up the lane.

`# START` prints the offset (`arena = pose + (195,-70) mm`) to overlay telemetry on the
simulator figures. A 1.5° aiming error is ~4 cm sideways after 1.5 m – square the car up
against something straight.

## Run 2

The map is published, so the car simply drives the golden path through the 17 static cubes.
After a "chỉnh xe" the rules put the car back just past the part line it last crossed
completely; RECOVERY preselects that line (checkpoint table, 0 = start … 23).

The random cube (rule 1: one of 4 marked spots, positions not published) is **not planned
around** – its spots are unknown. The ToF guard handles it instead: every return is compared
with the 17 known cubes; one that none of them explains and is closer than
`TOF_UNKNOWN_HALT_MM` (110 mm) halts the car before it touches. If the way stays blocked it
backs off and retries `GUARD_TOF_MAX_RETRIES` times, then waits in RECOVERY.

## When the map or the robot geometry changes

1. Edit `sim/layouts/official_2026-10-12.json` (cube centres, cm) or `sim/params.py`.
2. `python firmware/tools/gen_golden_path.py` – plans with the simulator's solver, writes
   `navigation/golden_path_data.c`, prints the placement spot; fails loudly if the route is too tight.
3. Check without hardware (run from `firmware/`):
   `gcc -O2 -Iapp -Icontrol -Inavigation tools/host_sim.c navigation/*.c control/pure_pursuit.c control/vel_profile.c -lm -o build/host_sim && build/host_sim`
   – also `build/host_sim 0.5 1.5` (car misplaced 0.5 cm / 1.5°) and `build/host_sim 0 0 135 65` (extra cube).
4. Rebuild and flash.

## Motors

N20, 6 V, 1:30 (500 rpm no load), 7 PPR hall encoder ⇒ **840 counts per wheel turn**.
Seller data is in `docs/O1CN01*`; the derived numbers come from `python -m sim.params`.

| | no load | rated | stall |
|---|---|---|---|
| 6 V | 500 rpm, 30 mA | 400 rpm, 150 mA, 0.15 kg·cm | 1.2 kg·cm, 300 mA |

Motor plug (ZH1.5-6P): M2 · VCC · C2 (B) · C1 (A) · GND · M1. Board J7/J8 (JST-PH 2.0):
M+ · 3V3 · A · B · GND · M−. Plugged straight, power is right and both the motor and the
encoder direction are swapped together – which is what the `*_SIGN` macros are for.
**A reversed cable swaps 3V3 and GND on the hall sensors**; check with a meter before power-up.

## Bench test (Arduino IDE)

`bench/bench.ino` checks a freshly soldered board block by block with raw PWM and raw readings –
no `*_SIGN`, PID or guard in the way. **Wheels off the ground.**

Board manager URL `https://raw.githubusercontent.com/stm32duino/BoardManagerFiles/master/STM32/package_stm_index.json`
→ install *STM32 MCU based boards*. Tools: *Generic STM32F4 series* / *Generic F411CEUx* (hoặc *BlackPill F411CE*), USB support
*CDC (generic 'Serial' supersede U(S)ART)*, upload method *STM32CubeProgrammer (DFU)* (needs
STM32CubeProgrammer installed; hold BOOT0, tap NRST). The console is on USB-C and on the HC-05, 115200.

| Key | Checks |
|---|---|
| `s` / `t` | snapshot / 5 Hz stream: encoder counts, battery, line ADC, buttons, gyro z |
| `i`, `x`, `m` | I2C scan, ToF XSHUT + addressing (0x30…0x33), MPU-6050 |
| `1`–`9`, `l` `L` `r` `R` `f` `b` | duty, then one 2 s run; prints the encoder delta → `MOTOR_*_SIGN`, `ENC_*_SIGN` |
| `z` | zero the counters; 10 wheel turns by hand must read 8400 |
| `k` | duty sweep `K duty mV left right` (mm/s) → `PID_KV_V_PER_CMS` (slope), `PID_KS_V` (offset) |

The LED blinks at 1 Hz and stays on while a button is held. ToF *ranging* is not in the sketch:
flash the real firmware and send `?`.

## Before the first drive

Everything marked `MEASURE` in `app/robot_config.h`: motor/encoder/gyro signs, encoder counts per
wheel revolution (10 wheel turns by hand should count 8400), and the line-sensor polarity
(`LINE_TAPE_IS_LOW`). The ToF poses come from the PCB; the sensor window offset is still a guess.
`TUNE` values (speed-loop gains, guard timings, ToF halt distances) are starting points.
