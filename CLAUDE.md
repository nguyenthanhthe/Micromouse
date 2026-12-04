# Micromouse (STM32F411CEU6) Autonomous Maze Robot — Master Agent Guide

This repository contains the complete firmware, digital-twin simulator, desktop cockpit GUI, and KiCad PCB hardware for the autonomous **Micromouse** maze-solving robot.

---

## 1. Project Architecture

### Target System
- **MCU**: WeAct Blackpill V3.1 with STM32F411CEU6 (100 MHz, ARM Cortex-M4F, Single-Precision FPU FPv4-SP-D16, 512 KB Flash, 128 KB SRAM).
- **Actuators**: DRV8833 dual H-bridge MOSFET driver + 2x N20 500 RPM gearmotors with magnetic quadrature encoders (840 ticks/wheel rev).
- **Sensors**: 4x VL53L0X Time-of-Flight (ToF) Laser rangefinders (I2C 400 kHz), MPU-6050 6-DoF IMU (Yaw gyro), 1x ITR1502 infrared reflectance line sensor (**SENS1 Left / PB0 active**, ADC Analog Watchdog single-channel IN8; **SENS2 Right / PB1 hardware broken & disabled**), `LINE_LEFT_ENABLE = 1`, `LINE_RIGHT_ENABLE = 0`, `LINE_GUARD_ENABLE = 1`, runtime `LINE_EN` (default `0` until calibrated on floor) / `LINE_THR`.
- **Comms**: HM-10 / BT05 BLE module (USART1 9600 baud, stability over speed), MAC `00:35:FF:19:73:FE`. The laptop connects to it directly with Bleak; the Android bridge is optional (`server.py --bridge`).

### Software Stack (Hybrid Architecture)
- **Real-Time Core (C99 Bare-Metal)**: Hardware drivers (`bsp/`, `drivers/`), 1 kHz control timer ISR (`control_task.c`), Odometry (`odom.c`), Pure Pursuit path tracker (`pure_pursuit.c`), Safety Guard (`safety_guard.c`), Finite State Machine (`app_fsm.c`).
- **Algorithm Layer (C++17 Embedded)**: Dynamic A* Grid Replanner (`a_star_grid.cpp`) using Dial's Bucket Queue on static 35 KB memory union `Scratch` in BSS. Zero heap allocation (`malloc/free/new/delete` are forbidden).
- **Simulation & Testing (Python & C)**: Kinematic simulator (`sim/main.py`, `sim/solver.py`), host C plant simulator (`firmware/tools/host_sim.c`), Desktop Cockpit GUI (`desktop_hub/main.py`).

---

## 2. Invariant Rules for Coding Agents (Non-Negotiable)

1. **Always Use CodeGraph Before Reading/Editing Code**:
   - Run `codegraph explore "<symbol>"` in terminal or use the `codegraph_explore` MCP tool to inspect call graphs, definitions, and Blast Radius with minimal token usage.
   - If `codegraph` is not installed (cloud sessions), fall back to `grep`/`rg` for callers and definitions before editing.
2. **Apply Ponytail Principles**:
   - Shortest working diff wins. No unnecessary boilerplate or abstractions. Tag deliberate shortcuts with `// ponytail:`.
3. **Single-Precision Hardware FPU Discipline**:
   - 100% of floating-point literals MUST have the `f` suffix (e.g. `0.5f`, `10.0f`).
   - Use only single-precision math library functions (`sqrtf`, `fabsf`, `sinf`, `cosf`, `atan2f`).
   - Strict compiler check: `-Wdouble-promotion -mfloat-abi=hard -mfpu=fpv4-sp-d16`.
4. **Zero Dynamic Memory Allocation**:
   - Absolutely NO `malloc()`, `free()`, `new`, `delete`. All buffers are statically declared.
5. **Deterministic ISR Timing Budget**:
   - The 1 kHz `control_tick` timer interrupt must execute in $< 350\,\mu\text{s}$.
   - NO blocking delays (`bsp_delay_ms`), NO wire polling transactions in ISR.
6. **Bounded Loops with Timeout**:
   - Every peripheral register polling loop (`while (!FLAG)`) MUST enforce a millisecond timeout.
7. **Git: two active branches (`main` and `firmware-xe`), commit and push every change**:
   - `main`: primary branch for the main firmware (`firmware/app`, `bsp`, `control`, `drivers`, `navigation`, `tools`), Desktop Hub (`desktop_hub/`), simulator (`sim/`), and docs (`docs/`). Do not create ad-hoc feature branches or put `firmware/xe/` on `main`.
   - `firmware-xe`: member 2 (Hưng / `hoepepe`)'s separate branch for the Vietnamese firmware (`firmware/xe/`).
   - After each finished change on `main`: run the relevant tests, `git commit`, then `git push origin main`.
   - Pull first (`git pull --ff-only origin main`): the owner also commits from the Windows laptop.
   - Record what changed and what was verified in `CHANGELOG.md` (Vietnamese) in the same commit.

---

## 3. Unified MCP Configuration (`.mcp.json`)

The repository root defines `.mcp.json` providing native MCP tools across Claude Code, Antigravity, and ZCode:
- **`stm32`**: Firmware build (`stm32_build`), flash (`stm32_flash`), and serial communication.
- **`codegraph`**: AST knowledge graph exploration (`codegraph serve --mcp`).

Shared memory is mandatory: use agentmemory at `http://localhost:3113` (`AGENTMEMORY_URL` in the user-level MCP config and in `~/.claude/settings.json` for hooks). Save durable findings there so later sessions can reuse them. Port 3113 serves the same API and data as the engine on 3111.

---

## 4. Available Skills & Slash Commands

### Firmware & Navigation Skills (in `.claude/skills/` and `.zcode/skills/`)
- `/embedded-firmware-engineer` — Cortex-M4F bare-metal C99 & C++17 rules, timing determinism, and safety audits.
- `/micromouse-navigation` — Arena geometry, Golden Path, 4-candidate bypass branches, ToF voting, and A* replanner.
- `/micromouse-bringup` — Digital twin simulation, host simulation matrix (12 cases), and hardware bring-up procedures.

### Hardware & PCB Routing Skills (KiCadRoutingTools)
- `/plan-pcb-routing hardware/Mircomouse.kicad_pcb` — Generates a comprehensive step-by-step routing plan.
- `/pcb-free-agent full hardware/Mircomouse.kicad_pcb` — Executes end-to-end placement/routing with automated checkpoints.
- `/analyze-power-nets hardware/Mircomouse.kicad_pcb` — Identifies current requirements and trace widths.
- `/review-routed-board hardware/Mircomouse.kicad_pcb` — Post-route DRC, connectivity, and quality verification.

---

## 5. Standard Verification & Test Commands

```powershell
# 1. Parameter synchronization check (Firmware C vs Simulator Python):
python firmware/tools/check_firmware.py

# 2. Golden path generator (Layout 17 cubes -> C array):
python firmware/tools/gen_golden_path.py

# 3. Fast arena simulation (Tests Run-2 across all 4 random obstacle cases):
python -m sim.main --quick

# 4. Host C-level plant simulation (12/12 fault scenarios; on Linux add `-include stddef.h`):
clang -O2 -I firmware/app -I firmware/control -I firmware/navigation -I firmware/drivers firmware/tools/host_sim.c firmware/tools/test_matrix.c firmware/navigation/golden_path.c firmware/navigation/golden_path_data.c firmware/navigation/tof_ray.c firmware/control/pure_pursuit.c firmware/control/vel_profile.c firmware/control/params.c -o host_sim.exe; .\host_sim.exe matrix

# 5. A* Replanner test suite:
clang++ -std=c++17 -Wno-deprecated -I firmware/navigation -I firmware/app firmware/tools/test_a_star.cpp firmware/navigation/a_star_grid.cpp firmware/navigation/nav_bridge.cpp firmware/navigation/golden_path_data.c -o test_a_star.exe; .\test_a_star.exe

# 6. Binary hub protocol (binlink.c MODE/ACK, SEQ loss counters, 20-byte uplink):
gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -I firmware/app -I firmware/bsp -I firmware/control -I firmware/drivers firmware/tools/test_binlink.c -lm -o test_binlink.exe; .\test_binlink.exe

# 6b. Taught path recorder (lap 1 teach and repeat):
gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -I firmware/navigation -I firmware/app -I firmware/control firmware/tools/test_path_rec.c firmware/navigation/path_rec.c firmware/navigation/golden_path.c firmware/navigation/path_smooth.c firmware/control/params.c -lm -o test_path_rec.exe; .\test_path_rec.exe

# 7. Interactive Cockpit GUI (Virtual U-arena, keyboard W/A/S/D driving):
python desktop_hub/main.py --mock
```

---

## 6. Project Memory (session handoff, updated 04/11/2026)

Read this first in a new session; details and measured numbers live in `CHANGELOG.md`. The phase plan and its gates live in `docs/KE_HOACH_CAC_GIAI_DOAN.md`.

### Where things stand
- `firmware/xe/` (22/11/2026) is Hưng's Vietnamese firmware (16 files, from Thế's `d67e6e8`), with its own build and flash (`firmware/xe/nap_xe.ps1`, `-Thi` for the exam build, `-ChiBuild`) and host tests (`python firmware/xe/kiem_thu/chay_test.py`). **Hưng works only in `firmware/xe/`**; Thế's code in `firmware/app`, `bsp`, `control`, `drivers`, `navigation` stays untouched (do not edit or delete it for Hưng's requests). Only in xe: line guard on with the LEFT ITR only (SENS2 broken, `MAT_VACH_PHAI_DUNG_DUOC = 0`), armed only after the floor calibration succeeds. Read `firmware/xe/DOC_TRUOC.md`.
- Phase 1 (manual driving) is done: Xbox 360 driving through the hub works on the car. Motors, encoders, 4 ToF, MPU-6050 and HM-10 all work. Next is phase 2A in the plan.
- SW3 (PB5) is electrically fine: 3.27 V released, 0 V pressed (active-low). SW4 (PA15) is shorted to GND and ignored in firmware (`bsp_btn_start_down()` returns false). The rules require pressing a button on the car to start Lượt 2, so SW3 must work; the hub start is a backup.
- "Hold SW3 1.5 s does not run" is still unconfirmed on the car with the latest firmware. Firmware now logs `# SW3 down`, `# RUN request from SW3`, `# RUN refused (...)` or `# RECOVERY (<why>)`, which should name the cause.
- Test map at home: U-track of black tape with about 10 household objects, not at the official positions. The plan recommends 18 boxes of 10 cm at the official coordinates, because the firmware already holds that layout. VL53L0X cannot see clear glass. No walls, so the ToF wall re-localization never fires; odometry + gyro only.

### Hub ↔ car protocol (`firmware/app/binlink.c` ↔ `desktop_hub/core/framing.py`)
- Downlink 8 B @30 Hz `[AA 55 | CMD SL SR FLAGS SEQ | CRC8]`; CMD 6 = MODE (SL 1 RUN, 2 ARM, 3 MANUAL, 4 RESUME, 5 CAL_GYRO; SR = token 1..127; FLAGS = arg).
- Uplink 20 B @10 Hz, ends with TS (uplink counter), AK (last MODE token, bit7 = refused), LO (downlink frames lost).
- State commands go through `ModeChannel` (`core/link_policy.py`): resent with the same token every 150 ms until ACK, 3 s timeout; the car runs each token once. `$RUN/$ARM/$MAN/$RESUME[,n]/$CAL,GYRO` typed anywhere are routed there.
- Failsafe 500 ms stops MANUAL only; an autonomous run survives BLE drops. A latched hub E-STOP (BRAKE stream) refuses every run start, SW3 included.
- `HUB_START_ENABLE = 1` (hub may start/resume runs, independent of `LINK_BENCH_MODE`).

### Pad map (`core/arbitrator.py`, the only place buttons are handled)
Stick = drive (ARMED/RECOVERY/FINISHED auto-enter MANUAL) · B/A = E-STOP latch/release · Y = ARMED ⇄ MANUAL (other states → ARMED) · START = run (ARMED) / resume (RECOVERY) · X = gyro cal · LB/RB = speed cap −5 %/+5 % (15–80 %, default 70 % of 40 cm/s, shown in the top bar) · RT = turbo (cap × 1.6 up to 80 %, base 60 cm/s) · BACK = teach: start recording (ARMED) / save the path (MANUAL), ignored otherwise. pygame input wins over the browser Gamepad API; input older than 0.5 s counts as released. The dashboard hint bar says why the car ignores the pad.

### Logs and tools
- Tunable values belong in `firmware/control/params.c` and on the dashboard (Tham số page, `core/params_meta.py`; a test checks both tables match), not as constants. `$SAVE` keeps them in flash sector 6, the taught path is in sector 7, and code must stay under 256 KB. Saved params survive a reflash; adding or removing a param changes the count and falls back to the defaults.
- Agents drive and read the car through the running Hub with `desktop_hub/cli/car.py` (`status`, `send`, `teach start|stop`, `run --cruise N`, `watch`, `stop`). `run` and `watch` write `logs/run_<time>.csv` and print a JSON summary. Someone must be at the car: it moves. The old `cli/hub_cli.py` opens its own BLE link and cannot run beside the Hub.
- Hub log: console + `desktop_hub/logs/hub_<date>.log` (chip `#` lines, MODE results, FSM transitions, E-STOP). Ask the owner for this file when debugging the car.
- Python changes need a Hub restart: a `git pull` does not touch a running `server.py`. Check its start time against the last pull before trusting what it shows. Live state without touching the link: read `ws://127.0.0.1:8080/ws`. After a Hub restart the HM-10 can take 20 s or more to reappear; once it stayed away until the car was power-cycled.
- Flash from the Windows laptop: `.\firmware\tools\flash.ps1` (STM32CubeProgrammer + ST-Link). A cloud session cannot reach the ST-Link; it needs Remote Control on the laptop.
- Cloud/Linux setup: `apt-get install gcc-arm-none-eabi libnewlib-arm-none-eabi`, then `cmake -S firmware -B <dir> -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake -DCMAKE_BUILD_TYPE=Release`. Hub tests need `pip install pytest pygame fastapi PyQt6` plus `libegl1 libgl1 libxkbcommon0`, run with `QT_QPA_PLATFORM=offscreen python -m pytest desktop_hub/tests -q`.
- Last verified (03-04/11/2026): ARM build clean (ROM 56.0 KB, RAM 47.4 KB, no heap), hub tests 81/81, `test_path_rec` 9/9, `test_binlink` 28/28, `test_link` 82/82, host matrix 12/12, `sim.main --quick` 4/4, A* all pass, `check_firmware` in sync.

### Open items / next steps
**The final exam is on 01/12/2026**: the schedule, gates and random cube choice are in the Strategy section of `docs/KE_HOACH_CAC_GIAI_DOAN.md`, and they take priority over the order below. Start here (05/11/2026). Replay with no map works once: a 130 cm path through 11-18 cm gaps finished from the jig in 12.9 s with no halts, nothing touched, inside the tape. It is one run, not reliability. In order: (1) done 08/11/2026: `tof_fix` read n=84 on a run after a power-cycle (81 and 64 right after teaching); the end point is repeatable but short and left of where teaching ended, likely a different start placement, so teach from a taped L corner; (2) the 5-replay gate; (3) detour test with a 10 cm box on an open stretch: on tight gaps it escaped the bottle but did not finish; (4) the whole U; (5) SW3 start 10/10 and an exam build rehearsal: `LINK_BENCH_MODE = 0` locks `$SET`, `$SAVE`, `$CAL`, `$RUN`; (6) ask the lecturer: restart rule 5 on a taught path, hub start, real gap sizes. The owner wants the exam procedure explained plainly: `docs/KE_HOACH_CAC_GIAI_DOAN.md`, phase 4.
0. Power loss while driving was the battery working loose when the rear of the car tips up (owner's finding, 04/11/2026). A foam shim stopped it: no `reset=POWER-ON` for about 34 min, after 10 such boots between 00:20 and 01:02 (some may be the owner switching the car back on). One boot repeats its `# boot` line, so count boots, not lines. Replace the foam with a strap and find out why the rear tips. Telemetry `# boot: reset=...` still names every reset: `POWER-ON` = supply loss, `IWDG` = firmware hang or fault (`fault_stop` stops feeding the watchdog). Reseating the ST-Link can itself reset the car, and a stuck probe shows `DEV_CONNECT_ERR` even when listing probes (replug its USB).
1. The last telemetry on 04/11/2026 read 5.7 V: measure the pack with a meter and charge it before the next drive.
2. Telemetry display fixes are flashed with the Hub restarted (04/11/2026): EL/ER are in units of 4 counts (`BINLINK_ENC_SCALE`), yaw is relative to the start heading, and the dashboard integrates each frame once. Firmware and Hub must change together, because a mismatch shows encoders 4 times off. On the car, driving above 15.2 cm/s now reads the right sign. Still to check: pushing it exactly 1 m reads 1 m in the right direction. `tof_mask=0xE` appeared once on ST-Link power; all 4 ToF read targets on battery. The `reset=POWER-ON` boots at 02:15-02:23 were the owner changing the battery.
3. Crossed wheels, fixed, flashed and confirmed in MANUAL (04/11/2026: yaw and encoders agree in 168/168 frames, slope 0.98). `$RUN` at 10 cm/s no longer hunts and tracks the path; it stopped with `RECOVERY (blocked)` at a real object the official map does not have, which is the designed behaviour. A full run on a clear floor is still untested. Cause: the channels the PCB labels left drive the car's right wheel, so yaw and the encoder turn rate had opposite signs (slope -0.99) and `$RUN` hunted in place. The gyro is right (turning CCW by hand raises yaw). `drv8833_set()` and `control_tick()` now cross the channels, and `arbitrator.py` no longer flips steering. Firmware and Hub must change together: a new Hub with old firmware steers backwards. Next: run the whole path on a clear floor with `$SET,CRUISE,10` (`$SET` params are lost at power-off).
   Teach and repeat no longer needs a map or a reflash (flashed 04/11/2026; a 144 cm path through narrow gaps replayed to the end once at 10 cm/s, the whole U and the 5-replay gate are still open): `$REC,STOP` builds the path on the chip and stores it in flash sector 7, then `$RUN`, pad START and SW3 hold replay it. In a taught run the published cubes, wall nudge, bypass and A* are off, and the car halts only when a front ToF sees a return inside the 10 cm corridor ahead (the diagonals keep only a 15 mm halt, 28 mm on the golden path). The taught path also stores the diagonal ToF readings, and a replay nudges odometry toward them (`path_rec_tof_fix`, reported as `tof_fix` on the FINISH and RECOVERY lines), because replay 2 stopped from a 2-3 cm start placement error. Changing `path_rec_image_t` needs a new `REC_STORE_MAGIC`; with no valid image `$RUN` falls back to the golden path, so re-teach right after flashing. When the guard gives up on a taught run the car detours (`taught_detour`, at most 2 per run, 12 cm to the side, then back on the taught path): the side comes from comparing live and taught diagonal readings, else from which side has more room. A new object seen by a front ToF at 15-25 cm, one the taught run did not see, starts the detour while rolling. A software fence replaces the tape: detours stay within 15 cm of the taught path and a run straying over 18 cm goes to `RECOVERY (fence)`. Recording caps the speed at 15 cm/s. The car still cannot see tape, so an offset start can cross it. Built and host tested only until `CHANGELOG.md` says otherwise. Steps in the plan. Open: no detour around the random cube yet, rule 5 restart. The gate is 5 replays at 10 cm/s, no object touched, end error at most 3 cm. A new source file under `firmware/` needs a CMake reconfigure, because the sources are globbed and `flash.ps1` only runs ninja. The simulators cannot show wiring faults like this.
   A bug audit on 04/11/2026 fixed the items in `CHANGELOG.md`, flashed with the Hub restarted but **not yet tried with the car moving**: A* replan (it could almost never reach the goal and could cut through the U), rule 5 restart heading (now the lane direction, `path_lane_heading()`), SW3 part line selection in the exam build, Hub E-STOP presses lost during ASCII sends, and a `$RUN` that fired on E-STOP release. Not audited in depth: `scripts/`, the Qt UI, the Android bridge, the DFU flash tools.
4. Then follow `docs/KE_HOACH_CAC_GIAI_DOAN.md` from phase 2A: calibration, golden path at 10 then 15 cm/s, the 4 random positions, then competition setup (SW3 start, `LINK_BENCH_MODE = 0`, questions for the lecturer).

