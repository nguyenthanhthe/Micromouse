# Micromouse (STM32F411CEU6) Autonomous Maze Robot — Master Agent Guide

This repository contains the complete firmware, digital-twin simulator, desktop cockpit GUI, and KiCad PCB hardware for the autonomous **Micromouse** maze-solving robot.

---

## 1. Project Architecture

### Target System
- **MCU**: WeAct Blackpill V3.1 with STM32F411CEU6 (100 MHz, ARM Cortex-M4F, Single-Precision FPU FPv4-SP-D16, 512 KB Flash, 128 KB SRAM).
- **Actuators**: DRV8833 dual H-bridge MOSFET driver + 2x N20 500 RPM gearmotors with magnetic quadrature encoders (840 ticks/wheel rev).
- **Sensors**: 4x VL53L0X Time-of-Flight (ToF) Laser rangefinders (I2C 400 kHz), MPU-6050 6-DoF IMU (Yaw gyro), 2x ITR1502 infrared reflectance line sensors (ADC Analog Watchdog active brake).
- **Comms**: HM-10 BLE module (USART1 9600 baud, stability over speed).

### Software Stack (Hybrid Architecture)
- **Real-Time Core (C99 Bare-Metal)**: Hardware drivers (`bsp/`, `drivers/`), 1 kHz control timer ISR (`control_task.c`), Odometry (`odom.c`), Pure Pursuit path tracker (`pure_pursuit.c`), Safety Guard (`safety_guard.c`), Finite State Machine (`app_fsm.c`).
- **Algorithm Layer (C++17 Embedded)**: Dynamic A* Grid Replanner (`a_star_grid.cpp`) using Dial's Bucket Queue on static 35 KB memory union `Scratch` in BSS. Zero heap allocation (`malloc/free/new/delete` are forbidden).
- **Simulation & Testing (Python & C)**: Kinematic simulator (`sim/main.py`, `sim/solver.py`), host C plant simulator (`firmware/tools/host_sim.c`), Desktop Cockpit GUI (`desktop_hub/main.py`).

---

## 2. Invariant Rules for Coding Agents (Non-Negotiable)

1. **Always Use CodeGraph Before Reading/Editing Code**:
   - Run `codegraph explore "<symbol>"` in terminal or use the `codegraph_explore` MCP tool to inspect call graphs, definitions, and Blast Radius with minimal token usage.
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

---

## 3. Unified MCP Configuration (`.mcp.json`)

The repository root defines `.mcp.json` providing native MCP tools across Claude Code, Antigravity, and ZCode:
- **`stm32`**: Firmware build (`stm32_build`), flash (`stm32_flash`), and serial communication.
- **`codegraph`**: AST knowledge graph exploration (`codegraph serve --mcp`).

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

# 4. Host C-level plant simulation (12/12 fault scenarios):
clang -O2 -I firmware/app -I firmware/control -I firmware/navigation -I firmware/drivers firmware/tools/host_sim.c firmware/tools/test_matrix.c firmware/navigation/golden_path.c firmware/navigation/golden_path_data.c firmware/navigation/tof_ray.c firmware/control/pure_pursuit.c firmware/control/vel_profile.c firmware/control/params.c -o host_sim.exe; .\host_sim.exe matrix

# 5. A* Replanner test suite:
clang++ -std=c++17 -I firmware/navigation -I firmware/app firmware/tools/test_a_star.cpp firmware/navigation/a_star_grid.cpp firmware/navigation/nav_bridge.cpp -o test_a_star.exe; .\test_a_star.exe

# 6. Binary hub protocol (binlink.c MODE/ACK, SEQ loss counters, 20-byte uplink):
gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -I firmware/app -I firmware/bsp -I firmware/control -I firmware/drivers firmware/tools/test_binlink.c -lm -o test_binlink.exe; .\test_binlink.exe

# 7. Interactive Cockpit GUI (Virtual U-arena, keyboard W/A/S/D driving):
python desktop_hub/main.py --mock
```
