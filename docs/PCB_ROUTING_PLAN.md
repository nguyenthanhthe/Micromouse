# MICROMOUSE PCB COMPLETION & ROUTING MASTER PLAN
## Optimized for ZCode Harness with DeepSeek V4.1 / Flash Model

> **Project:** `D:\Project\Mircomouse`  
> **Target Board:** 2-Layer Carrier Board ($90.0 \times 81.5\text{ mm}$) for STM32F401RCT6 Kit + DRV8833 + 4x VL53L0X ToF  
> **Course Profile:** University Course Competition Arena ($180 \times 120\text{ cm}$, $3 \times 2$ grid of $60 \times 60\text{ cm}$ cells with D-pillars & central U-barrier)  
> **Template Structure:** `Task → Material → Constraints → Output → Review`

---

## 0. STRATEGIC CONTEXT & COURSE MAP IMPLICATIONS

### 0.1. Course Characteristics vs. Traditional Micromouse
```
+------------------+------------------+------------------+  Y = 120 cm (Top Wall)
| [D-Obstacle 2]   |    Open Hallway  |                  |
|                  |                  |                  |
|                  +---+          +---+                  |
|                      |  U-Wall  |                      |
| [D-Obstacle 1]       |          |        [GOAL: X]     |
|                      |          |                      |
+--------^---------+---+----------+---+------------------+  Y = 0 cm (Start Line)
      Start (Col 1/2)                     Col 3
      X = 0 cm          X = 60 cm          X = 120 cm      X = 180 cm
```
* **Grid & Scale:** 3 cells wide $\times$ 2 cells high, cell size $60 \times 60\text{ cm}$. Total arena $180 \times 120\text{ cm}$.
* **Robot-to-Arena Ratio:** Robot dimensions are $90 \times 81.5\text{ mm}$ ($\approx 15\%$ of cell width). The robot enjoys high maneuverability and wide safety margins compared to 16x16 maze mice (which occupy 50–60% of cell width).
* **Navigation Trajectory:**
  1. **Launch:** Start at bottom arrow, enter Col 1 / Col 2.
  2. **Obstacle Avoidance:** Bypass two D-shaped obstacles on the left (Col 1) and avoid the bottom opening of the inverted U-wall in Col 2.
  3. **High-Speed Corridor:** Traverse the top $60\text{ cm}$ corridor above the U-wall.
  4. **Goal Descent:** Turn right into Col 3 and descend to target **X** at bottom-right.

### 0.2. Hardware & PCB Implications
1. **ToF Sensor Orientation & Clear FoV:**
   - 4x VL53L0X sensors operating at $3.3\text{V}$ (range up to $1.2\text{ m} - 2.0\text{ m}$).
   - **J4 (Front-Left, $45^\circ$) & J6 (Front-Right, $45^\circ$):** Critical for wall-following along outer perimeter and detecting diagonal obstacles while turning.
   - **J3 (Front-Center-Left) & J5 (Front-Center-Right):** Forward-facing detection of distant walls, D-pillars, and the central U-wall.
   - *Requirement:* All 4 ToF headers must sit right at the PCB perimeter with zero copper/silk obstruction in their $25^\circ$ field-of-view cone.
2. **User Interface for Strategy Selection:**
   - **SW2 (3-Position DIP Switch):** Select run profiles (e.g., DIP 1 = Safe/Slow vs. Fast/Aggressive, DIP 2 = Obstacle Avoidance Profile, DIP 3 = Sensor Test Mode).
   - **SW3 (Start) & SW4 (Mode):** Hardware debounced buttons for starting run and cycle-selecting mission states.
   - **LED1 (3V3 Power) & LED2–LED4 (MCU Status):** Visual feedback for sensor lock, calibration, and goal arrival.

---

## 1. PHASE 1: COMPONENT PLACEMENT REFINEMENT

### 1.1. Task
Optimize the physical placement of all 56 footprints on `hardware/Mircomouse.kicad_pcb` to:
* Shorten high-frequency motor and buck switching current loops.
* Eliminate courtyard overlaps, pad clearance violations, and silk collisions.
* Ensure clear access to connectors (battery, motor plugs, ToF headers, USB-C programming port).

### 1.2. Material
* PCB File: [`hardware/Mircomouse.kicad_pcb`](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_pcb)
* Schematic Netlist: [`hardware/Mircomouse.net`](file:///D:/Project/Mircomouse/hardware/Mircomouse.net)
* Footprint Library: [`hardware/Mircomouse.pretty/`](file:///D:/Project/Mircomouse/hardware/Mircomouse.pretty)
* Prototype Reference Layout: [`recon/pcb_full.png`](file:///D:/Project/Mircomouse/recon/pcb_full.png)
* Python Placement Automation: [`hardware/tools/sync_pcb.py`](file:///D:/Project/Mircomouse/hardware/tools/sync_pcb.py)

### 1.3. Constraints
* Board boundary: $90.0 \times 81.5\text{ mm}$ on `Edge.Cuts` with 2 wheel cutouts and 2 front chamfers.
* All components must stay $\ge 0.5\text{ mm}$ inside `Edge.Cuts` (except headers designed to hang over edges like ToFs and battery pads).
* Motor mounting holes: 4x $\varnothing 5.0\text{ mm}$ holes at $(120.75, 113.50)$, $(138.55, 113.50)$, $(120.75, 168.00)$, $(138.55, 168.00)$ must have $\ge 1.5\text{ mm}$ annular clearance for bracket screws.
* Thermal & Noise Segregation:
  - **Noisy Power Domain (Buck J12, Battery J11, Switch SW1, Bulk Caps C3/C10):** Confined to board periphery/bottom.
  - **Motor Driver Domain (DRV8833 J2, Headers J7/J8, VM Caps C4/C5):** Confined between wheel cutouts.
  - **Quiet Digital Domain (STM32 Kit U1, ToF Array J3–J6, I2C pullups):** Top and forward sections.

### 1.4. Output
* Updated placement coordinates in `hardware/tools/sync_pcb.py`.
* Cleaned board file `hardware/Mircomouse.kicad_pcb`.
* Generated top-view render `hardware/pcb_top_render.png`.

### 1.5. Review Criteria
* Run: `kicad-cli pcb drc --severity-all hardware/Mircomouse.kicad_pcb`
* **Pass criteria:** 0 `shorting_items`, 0 `clearance` violations, 0 `invalid_outline`, 0 `courtyards_overlap`.

---

## 2. PHASE 2: NETCLASSES & DESIGN RULES DEFINITION

### 2.1. Task
Configure JLCPCB-compatible 2-layer design rules and classify all 53 nets into appropriate Netclasses with dedicated trace widths, via diameters, and clearances.

### 2.2. Material
* Project File: [`hardware/Mircomouse.kicad_pro`](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_pro)
* JLCPCB Standard Capabilities: Min track 0.127mm (5mil), Min via drill 0.3mm / pad 0.6mm, Clearance 0.127mm (5mil).
* Current Capacity Table (IPC-2152, 1oz copper, $10^\circ\text{C}$ temp rise):
  - $1.5\text{ mm}$ trace $\approx 3.0\text{ A}$ (Motor Peak & Main Battery Rail)
  - $0.8\text{ mm}$ trace $\approx 1.8\text{ A}$ (+5V0 Buck Output)
  - $0.5\text{ mm}$ trace $\approx 1.2\text{ A}$ (+3V3 Logic Supply)
  - $0.25\text{ mm}$ trace $\approx 0.5\text{ A}$ (Standard Signals & I2C)

### 2.3. Constraints
* Configure 4 Netclasses in `Mircomouse.kicad_pro`:
  1. `Power_HighCurrent` (+BATT, MOT_L_P, MOT_L_N, MOT_R_P, MOT_R_N):
     - Track width: $1.20\text{ mm}$ (motor branches) to $1.50\text{ mm}$ (main battery loop)
     - Clearance: $0.30\text{ mm}$
     - Via drill: $0.40\text{ mm}$, Via diameter: $0.80\text{ mm}$
  2. `Power_Regulated` (+5V0, +3V3):
     - Track width: $0.60\text{ mm} - 0.80\text{ mm}$
     - Clearance: $0.25\text{ mm}$
     - Via drill: $0.30\text{ mm}$, Via diameter: $0.60\text{ mm}$
  3. `Signal_I2C` (I2C1_SCL, I2C1_SDA):
     - Track width: $0.30\text{ mm}$
     - Clearance: $0.25\text{ mm}$ (spaced away from high dV/dt motor PWM lines)
  4. `Default` (All other GPIOs, DIP, LEDs, Encoders):
     - Track width: $0.25\text{ mm}$
     - Clearance: $0.20\text{ mm}$
     - Via drill: $0.30\text{ mm}$, Via diameter: $0.60\text{ mm}$

### 2.4. Output
* Updated `"net_settings"` block in `hardware/Mircomouse.kicad_pro`.
* Netclass assignment script/verification in `hardware/tools/route_pcb.py`.

### 2.5. Review Criteria
* Verify netclass assignments in KiCad CLI: all power nets correctly inherit $\ge 0.6\text{ mm}$ minimum width.

---

## 3. PHASE 3: ROUTING STRATEGY & IMPLEMENTATION

### 3.1. Task
Execute complete PCB routing for all 146 unrouted connections using a systematic topological priority order:
1. Ground return paths & bulk power trunk lines.
2. Motor driver H-bridge power and motor output paths.
3. Sensitive analog / ToF I2C bus lines and hardware debounce filters.
4. General GPIOs, user interface, and LEDs.

### 3.2. Material
* KiCad 10 Python API (`pcbnew`)
* Schematic net definitions: [`hardware/Mircomouse.net`](file:///D:/Project/Mircomouse/hardware/Mircomouse.net)
* Board file: [`hardware/Mircomouse.kicad_pcb`](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_pcb)
* Routing Script: `hardware/tools/route_pcb.py` or interactive KiCad PCB editor.

### 3.3. Constraints
* **Layer Allocation Strategy:**
  - **F.Cu (Top Layer):** Primary signal layer, localized power branches, and component SMD connections.
  - **B.Cu (Bottom Layer):** Unbroken solid Ground plane (GND return), orthogonal jumper tracks when routing on F.Cu is blocked.
* **Critical Routing Rules:**
  - **Motor Loop:** Traces from DRV8833 `OUT1/OUT2` to `J7` and `OUT3/OUT4` to `J8` must be $\ge 1.2\text{ mm}$ wide, routed as parallel pairs to cancel inductive loop area.
  - **Switching Noise Isolation:** Keep buck converter `SW` nodes and high-frequency motor PWM tracks (PA0–PA3) separated from ToF I2C lines (`PB8/PB9`) and ADC line (`PA4`).
  - **Decoupling Placement:** Decoupling capacitors (C9, C11, C12, C13 for MCU; C4, C5, C6 for DRV8833) must be routed in series before the supply enters the IC pin:
    $$\text{Supply Pad} \longrightarrow \text{Capacitor Pad} \longrightarrow \text{IC Supply Pin}$$
  - **Via Budget:** Maximize top-layer routing to keep B.Cu ground plane continuous; avoid clusters of vias that slice ground return slots.

### 3.4. Output
* Fully routed `hardware/Mircomouse.kicad_pcb` with 0 unrouted nets.
* Ratsnest status: $100\%$ connected (0 unrouted airwires).

### 3.5. Review Criteria
* Run: `kicad-cli pcb drc hardware/Mircomouse.kicad_pcb`
* **Pass criteria:** `unconnected_items: 0`.

---

## 4. PHASE 4: GROUND POURS & THERMAL MANAGEMENT

### 4.1. Task
Create solid Copper Zones (Ground Pours) on both F.Cu and B.Cu layers, configure thermal reliefs for through-hole soldering, and place stitching vias.

### 4.2. Material
* `hardware/Mircomouse.kicad_pcb`
* Ground Net: `GND` (Net Code 1)
* Board Outline Bounding Polygon from `Edge.Cuts`.

### 4.3. Constraints
* Zone Clearance: $0.35\text{ mm}$ from non-GND copper; $0.50\text{ mm}$ from `Edge.Cuts`.
* Thermal Relief Settings:
  - Spoke width: $0.40\text{ mm}$
  - Gap: $0.30\text{ mm}$
  - 4 spokes ($90^\circ$) on all through-hole pads (J1, J2, J3..J10) to facilitate hand-soldering.
  - Solid connection on SMD ground thermal pads where heat dissipation is needed.
* Ground Stitching Vias:
  - Array of $\varnothing 0.6\text{ mm}$ / drill $0.3\text{ mm}$ vias spaced every $10\text{ mm} - 15\text{ mm}$ throughout ground islands.
  - Dense stitching around DRV8833 thermal zone and buck converter module.
* Island Removal: Discard unconnected copper islands $< 5.0\text{ mm}^2$.

### 4.4. Output
* Filled copper zones on F.Cu and B.Cu in `hardware/Mircomouse.kicad_pcb`.
* Thermal relief connections verified on all 56 component ground pins.

### 4.5. Review Criteria
* Zone fill check: No floating/isolated copper islands (`isolated_copper: 0`).
* DRC check: `starved_thermal: 0`, `zones_intersect: 0`.

---

## 5. PHASE 5: SILKSCREEN, DFM & MANUFACTURING AUDIT

### 5.1. Task
Polish silkscreen annotations for clear lab debugging and perform full Design For Manufacturing (DFM) verification for 2-layer fabrication.

### 5.2. Material
* Board file: `hardware/Mircomouse.kicad_pcb`
* Silkscreen Guidelines: Text size $\ge 1.0\text{ mm}$, line thickness $\ge 0.15\text{ mm}$ for legibility.
* JLCPCB DFM check rules.

### 5.3. Constraints
* Silkscreen Labels Required:
  - J11 battery polarity: Clear bold **`+`** and **`-`** marks.
  - J1 socket: Mark Pin 1, Row A, Row B, and USB-C orientation.
  - ToF headers J3–J6: Mark pin functions `VCC GND SCL SDA XSH`.
  - Motor headers J7/J8: Mark `M+ 3V3 A B GND M-`.
  - LEDs: Label functions (`3V3`, `STAT1`, `STAT2`, `STAT3`).
  - DIP Switch: Label `ON` and positions `1 2 3`.
  - Buttons: Label `START` and `MODE`.
  - Project Title & Revision: `UET Micromouse v2.0` on F.SilkS and B.SilkS.
* No silkscreen over exposed copper pads or within solder mask apertures (`silk_over_copper: 0`).

### 5.4. Output
* Cleaned silkscreen layers on `F.SilkS` and `B.SilkS`.
* Manufacturing Gerbers (`.gbr`) and Drill files (`.drl`) exported to `fab/`.
* High-resolution 3D renders (Top, Bottom, Isometric) in `hardware/renders/`.

### 5.5. Review Criteria
* Run: `kicad-cli pcb drc --severity-all hardware/Mircomouse.kicad_pcb`
* **Final Pass Bar:**
  - `errors: 0`
  - `warnings: 0` (or only deliberate design waivers recorded in doc)
  - `unconnected_items: 0`
* Gerber verification via KiCad Gerbview or online DFM viewer.

---

## 6. PHASE 6: HARDWARE-FIRMWARE INTEGRATION GATE

### 6.1. Task
Cross-check final PCB pinout and net assignments against firmware HAL initialization for the university arena navigation algorithm.

### 6.2. Material
* GPIO Mapping Doc: [`docs/GPIO_MAP.md`](file:///D:/Project/Mircomouse/docs/GPIO_MAP.md)
* Schematic Netlist: [`hardware/Mircomouse.net`](file:///D:/Project/Mircomouse/hardware/Mircomouse.net)
* Firmware Pinout Header (`Inc/main.h` or `Src/gpio.c`).

### 6.3. Constraints & Firmware Mapping Checklist
| Function | STM32 Pin | Timer / Peripheral | Hardware Role on Map |
|---|---|---|---|
| Motor Left PWM (IN1/IN2) | `PA0 / PA1` | TIM2_CH1 / TIM2_CH2 | Variable speed drive & differential steering |
| Motor Right PWM (IN3/IN4) | `PA2 / PA3` | TIM2_CH3 / TIM2_CH4 | Variable speed drive & differential steering |
| Left Wheel Encoder (A/B) | `PA6 / PA7` | TIM3 Encoder Mode | Odometry & dead-reckoning |
| Right Wheel Encoder (A/B) | `PB6 / PB7` | TIM4 Encoder Mode | Odometry & dead-reckoning |
| ToF Laser Bus (SCL/SDA) | `PB8 / PB9` | I2C1 (AF4, 400kHz Fast Mode) | Distance measurement to walls & obstacles |
| ToF XSHUT 1–4 | `PB12–PB15` | GPIO Output | Dynamic I2C address assignment ($0x52 \to 0x30..0x36$) |
| Battery Voltage Sense | `PA4` | ADC1_IN4 (Divider $10\text{k}\Omega / 3.3\text{k}\Omega$) | Low-battery alarm & motor voltage compensation |
| Start Button | `PA15` | EXTI15 / GPIO Input (Pull-up) | Trigger run from start line |
| Mode Button | `PB5` | EXTI5 / GPIO Input (Pull-up) | Switch course algorithms |
| DIP Switch 1–3 | `PA8, PB3, PB4` | GPIO Input (Pull-ups) | Course mission configuration |
| Status LEDs 2–4 | `PB0, PB1, PB10` | GPIO Output | Goal reached / obstacle detected / state indicator |

### 6.4. Output
* Verified hardware-software mapping table.
* Pin configuration sanity report.

### 6.5. Review Criteria
* No peripheral pin conflict (TIM2, TIM3, TIM4, I2C1, ADC1 all operate simultaneously without overlapping DMA/timer resources).
