# MASTER PROMPT: MICROMOUSE AUTONOMOUS RUN & OBSTACLE AVOIDANCE SYSTEM
**Target Agent:** Claude Code (Opus 3.5 / 5.5)  
**Workspace:** `d:\Project\Mircomouse`  
**Target Hardware:** STM32F411CEU6 Blackpill V3.1 ("Micromouse")  
**Host Subsystem:** Desktop Hub (FastAPI + bleak BLE + Pygame Xbox Controller) on `http://127.0.0.1:8080`

---

## 1. MISSION OBJECTIVE & OPERATIONAL DIRECTIVE
You are acting as the Lead Embedded Systems & Autonomous Robotics Engineer for the STM32F411CEU6 Micromouse project. 

The robot must successfully complete **Lap 1 (Teaching/Mapping)** and **Lap 2 (High-Speed Autonomous Replay with 1 Random Obstacle)** in the official 180x120 cm U-arena competition.

### Core Non-Negotiable Invariants:
1. **FPU & Memory Discipline:** ARM Cortex-M4 single-precision hardware FPU. Every floating-point literal must use the `f` suffix (e.g. `10.0f`). Never promote to `double` (`-Wdouble-promotion` is active and fatal).
2. **Zero Dynamic Allocation:** Absolute prohibition of `malloc`, `calloc`, `free`. All buffers and structs must be statically allocated.
3. **Deterministic Real-Time Timing:** SysTick & speed PID loop runs at 1 kHz; ISR execution budget is strictly $< 350\,\mu\text{s}$.
4. **Flash Preservation:** Code lives in Flash sectors 0–4; runtime tunable parameters live in sector 6; taught path recording lives in sector 7. When flashing, **NEVER erase sectors 6 or 7** (do NOT use `-Erase` flag).
5. **Ponytail Simplicity:** The shortest, most robust diff wins. Never introduce complex dynamic A* splines when deterministic checkpoint logic or strategic routing solves the problem with 100% reliability.

---

## 2. HARDWARE & EMBEDDED SYSTEM SPECIFICATIONS
- **MCU:** STM32F411CEU6 (100 MHz, 512 KB Flash, 128 KB SRAM).
- **Drive System:** Differential drive, DRV8833 dual H-bridge motor driver, micro N20 gearmotors with quadrature Hall encoders (1560 ticks/wheel revolution, wheel base $L \approx 8.7\text{ cm}$, wheel radius $R \approx 1.6\text{ cm}$).
- **Sensors:**
  - **4x VL53L0X ToF:** Front Left (FL), Front Right (FR), Diagonal Left (DL), Diagonal Right (DR) over I2C.
  - **MPU-6050 6-DOF IMU:** I2C, yaw rate gyro integration for heading tracking ($GYRO\_SCALE \approx 1.035$).
  - **Reflective Line Sensors:** ITR1502 for finish line / tape edge detection.
- **Wireless & User Interface:**
  - **HM-10 BLE Module:** USART1 @ 115200 bps communicating with Desktop Hub.
  - **User Button SW3:** Connected to pin **PB5** (healthy, active-low). *Note: SW4/PA15 is electrically shorted to GND and unusable.*
  - **Status LED:** On-board LED for state & countdown indication.

---

## 3. ROOT CAUSE ANALYSIS OF TEST 1 & TEST 2 FAILURES
During real-track testing at home (videos `test 1.mp4` and `test 2.mp4` in `D:\Users\Admin\Downloads`):
1. **Lap 1 (Manual Teach Mode):** The car was driven with the Xbox 360 controller around the track, passing all obstacles and saving the 382 cm path into Flash Sector 7 (`# REC: taught path ... flash ok`).
2. **Lap 2 (Autonomous Replay `ST_RUN_TAUGHT`):**
   - The car tracked the taught path accurately through the Left Branch (0–90 cm), executed Turn 1 (90° right), and navigated the Top Branch past the stainless kettle cleanly.
   - **The Point of Failure:** Upon entering the Right Branch, the car faced a gray cylindrical spray bottle placed on the track.
   - The Front ToF sensors (FL/FR) saw a distance difference $> 6\text{ cm}$ compared to what was recorded in Lap 1 (`path_rec_front_unexpected`).
   - The firmware triggered `taught_detour(rolling=true)` to dynamically calculate a 4-point cubic spline detour, attempting to swing left by 12 cm (`params()->detour_side_cm = 12.0f`).
   - In a narrow 18 cm corridor with a 90° turn exit, swinging left caused the robot to cross the inner boundary tape into the forbidden center U-void.
   - Geometry violation check failed (`fence_dist > params()->fence_cm = 15.0f`), logging `# DETOUR: no route back to the path inside the fence`.
   - The safety guard intervened: `SG_TOF_HALT` $\rightarrow$ reversed 3 times (`SG_TOF_BACKOFF`) $\rightarrow$ gave up (`SG_TOF_GAVE_UP`), ending in `# RECOVERY (blocked)` with wheels locked.

---

## 4. NEW OFFICIAL COMPETITION RULES (CRITICAL CONTEXT)
Official announcement from the competition organizers (Zalo ELT3 screenshot update):
1. **Arena Layout:** $180 \times 120\text{ cm}$ U-shape arena. 17 fixed obstacles ($T_1$ to $T_{17}$) remain identical to `docs/Luat thi Nhung.pdf`.
2. **Lap 1 (Lượt 1):** Map has ONLY the 17 fixed obstacles. Driven or taught to establish the path.
3. **Lap 2 (Lượt 2) - THE BIG CHANGE:**
   - **There is ONLY ONE random obstacle** (not 2 or 3).
   - This single obstacle is randomly drawn and placed strictly within **Ô 4** OR **Ô 5** (both located in the Right Branch):
     - **Ô 4:** Top-left of the Right Branch ($x \approx 135..145\text{ cm}, y \approx 110..120\text{ cm}$).
     - **Ô 5:** Bottom-left of the Right Branch, right before the finish line ($x \approx 125..135\text{ cm}, y \approx 10..20\text{ cm}$).
   - **Ô 1, Ô 2, and Ô 3 WILL NEVER HAVE A RANDOM OBSTACLE.**
4. **Right Corridor Geometry:**
   - The entire Right Branch is **60 cm wide** ($x = 120$ to $180\text{ cm}$).
   - The finish line is **60 cm wide** ($x = 120$ to $180\text{ cm}$).
   - Fixed obstacles $T_{14}, T_{15}, T_{16}$ are aligned vertically along $x \approx 140\text{ cm}$.
   - **Crucial Spatial Insight:** The outer lane ($x \approx 155..165\text{ cm}$) is a **wide-open, 25 cm clear corridor from the top of the Right Branch all the way through the right half of the finish line.** It bypasses BOTH Ô 4 and Ô 5!

---

## 5. TECHNICAL TASKS REQUIRED

### TASK 1: IMMEDIATE PARAMETER STABILIZATION VIA CLI
To prevent the car from self-sabotaging with erratic dynamic spline detours on the current map:
Send the following commands over the Desktop Hub BLE CLI:
```powershell
python desktop_hub/cli/car.py send '$SET,DET_MAX,0'
python desktop_hub/cli/car.py send '$SET,CORRIDOR,3.5'
python desktop_hub/cli/car.py send '$SET,CRUISE,10'
python desktop_hub/cli/car.py send '$SAVE'
```
*Why this works immediately:* Setting `DET_MAX = 0` disables the brittle continuous spline detour (`taught_detour`), forcing the car to strictly follow the taught trajectory without erratic swerves into walls.

---

### TASK 2: FIX PHYSICAL SW3 BUTTON RESPONSIVENESS (`firmware/app/ui.h`, `ui.c`, `app_fsm.c`)
**Problem:** The user reported "nút bấm trên xe không còn tác dụng nữa" (buttons on the car no longer work).
In `firmware/app/ui.h`:
```c
#define UI_LONG_PRESS_MS 1500U  /* 1.5 seconds is too long for human hand feel */
```
In `firmware/app/app_fsm.c`:
`step_armed()` requires `ui_long_press(BTN_MODE)` ($1.5\text{ s}$) to trigger `begin_run(..., "SW3")`. If released at $1.3\text{ s}$, it triggers `ui_click()`, which either enters bench manual mode or advances checkpoints without starting!
**Solution:**
1. In `firmware/app/ui.h`, reduce `UI_LONG_PRESS_MS` from `1500U` to `500U` (snappy 0.5 s hold).
2. Ensure that in `app_fsm.c` under `step_armed()`:
   - When SW3 is held for $\ge 500\text{ ms}$, immediately invoke `begin_run(s_ckpt_sel != 0U, s_ckpt_sel, "SW3")`.
   - Provide distinct LED feedback (e.g. countdown blink `ui_led_pattern(LED_PATTERN_COUNTDOWN)`) so the user visually sees the car accepting the command.
   - This ensures 100% standalone competition readiness if judges forbid laptop/controller usage on the mat.

---

### TASK 3: IMPLEMENT DETERMINISTIC "CHECKPOINT IF-ELSE OBSTACLE AVOIDANCE"
Instead of unconstrained real-time spline generation, implement a deterministic, state-bounded Checkpoint If-Else mechanism in the taught path runner (`firmware/app/app_fsm.c` / `navigation/`):

#### Checkpoint Logic:
1. **Zone 1 (Checkpoint Ô 4 - Arc length $s \approx 250..280\text{ cm}$):**
   - Condition: Robot has completed Turn 1 and is entering the Right Branch heading south.
   - Evaluation:
     ```c
     if (s_pp.s >= 250.0f && s_pp.s <= 280.0f) {
         uint16_t front = min_u16(tof_mm(TOF_FRONT_LEFT), tof_mm(TOF_FRONT_RIGHT));
         if (front < 250U) {
             /* Obstacle detected in Ô 4! Shift target trajectory +15.0 cm right (outer lane) */
             s_pp.lateral_bias_cm = 15.0f;
             hm10_printf("# IF-ELSE: Obstacle in O4 detected (%u mm) -> Shift Outer Lane\n", front);
         }
     }
     ```
2. **Zone 2 (Checkpoint Ô 5 - Arc length $s \approx 320..350\text{ cm}$):**
   - Condition: Robot is approaching the finish line.
   - Evaluation:
     ```c
     if (s_pp.s >= 320.0f && s_pp.s <= 350.0f) {
         uint16_t front = min_u16(tof_mm(TOF_FRONT_LEFT), tof_mm(TOF_FRONT_RIGHT));
         if (front < 250U) {
             /* Obstacle detected in Ô 5! Ensure car angles into the right half of the 60 cm finish line */
             s_pp.lateral_bias_cm = 15.0f;
             hm10_printf("# IF-ELSE: Obstacle in O5 detected (%u mm) -> Shift Outer Finish\n", front);
         }
     }
     ```
3. **Safety Guarantee:** If no obstacle is detected within 250 mm at these specific checkpoints, `lateral_bias_cm = 0.0f` and the robot follows the recorded golden path with sub-centimeter fidelity.

---

### TASK 4: STANDARDIZE THE "OMNI-SAFE" RUNBOOK FOR LAP 1 & LAP 2
Document and instruct the user on the optimal operational procedure:

#### Lap 1 (Teaching - The Omni-Safe Strategy):
1. Place the car at the starting corner against the L-tapes.
2. Arm via Desktop Hub or Pad (press `X` or CLI command).
3. Drive Lap 1 using the Xbox 360 controller sticks at a steady $10..15\text{ cm/s}$:
   - Hug the left corridor comfortably.
   - Make a smooth 90° right turn into the top corridor.
   - Make a smooth 90° right turn into the right corridor, **deliberately steering into the OUTER LANE ($x \approx 155..165\text{ cm}$)**.
   - Drive straight down the outer lane across the right half of the finish line.
4. Press `BACK` or `Y` to conclude recording. Verify log output: `# REC: taught path ... flash ok`.

#### Lap 2 (Autonomous Replay):
1. Pick up the car, place it back at the exact start corner against the L-tapes.
2. Trigger RUN via SW3 button on the car (press & hold 0.5 s) OR click `RUN` on Desktop Hub.
3. Verify log output: `# path: TAUGHT`, `CRUISE = 10.0 cm/s`.
4. The car will execute the replay autonomously, passing safely along the outer corridor regardless of whether the judges place the random obstacle in Ô 4 or Ô 5.

---

## 6. BUILD & VERIFICATION COMMANDS
Execute all builds and checks from the workspace root `d:\Project\Mircomouse`:

1. **Compilation (GCC ARM):**
   ```powershell
   ninja -C build
   # Ensure zero warnings, -Wdouble-promotion clean, 0 double conversions
   ```

2. **Flashing Firmware to STM32 (Preserving Sectors 6 & 7):**
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\firmware\tools\flash.ps1
   # DO NOT pass -Erase
   ```

3. **Verify Link & Parameters:**
   ```powershell
   python desktop_hub/cli/car.py send '$STATE'
   python desktop_hub/cli/car.py send '$PARAMS'
   ```

4. **Verify Live Telemetry:**
   Open `http://127.0.0.1:8080` in Chrome to inspect live ToF distances, IMU yaw, and battery voltage ($\ge 8.0\text{ V}$).

---
**Execute the above tasks systematically, maintaining single-precision FPU discipline and minimal clean diffs.**
