---
name: micromouse-kicad-hardware
description: Comprehensive hardware design, schematic engineering, PCB layout, noise mitigation, and DFM workflow for autonomous Micromouse robots using KiCad and Konnect MCP.
---

# Micromouse KiCad Hardware Engineering Skill

## Overview

This skill establishes the production-grade engineering process for designing, reviewing, hardening, and manufacturing two-layer to four-layer SMD/mixed-technology printed circuit boards for autonomous maze-solving robots (Micromouse). It enforces industrial Design-for-Manufacturing (DFM), strict electromagnetic compatibility (EMC) / noise immunity practices, hand-soldering ergonomics, professional routing geometry, and systematic toolchain execution via the KiCad Konnect MCP server and CLI.

---

## 1. Toolchain & MCP Architecture: Konnect vs Legacy Tooling

When engineering KiCad designs with AI agents, always use the **Konnect MCP server** over legacy Python wrappers (`pcbnew` scripts or raw text regex).

### Technical Comparison Matrix

| Dimension | Konnect MCP Server (Rust) | Legacy KiCad Python Server / `pcbnew` |
| :--- | :--- | :--- |
| **Architecture** | Native Rust with live KiCad IPC socket client + AST fallback | Python `pcbnew` wrapper or standalone CLI invocation |
| **Scope of Coverage** | **Schematic & PCB** (20+ toolboxes, 221 tools across Eeschema & Pcbnew) | **PCB Layout only** (Eeschema historically lacks full Python API) |
| **Live GUI Sync** | Bidirectional IPC; edits immediately reflect with live undo in KiCad UI | Often requires closing and reopening KiCad to reload files |
| **AST & Formatting** | High-fidelity S-expression AST preserves custom formatting and UUIDs | Python scripts or regex frequently wipe out comments and formatting |
| **Integrated Tooling** | Built-in DRC runner, DFM and decoupling audits, live routing synthesis | Requires manual script piping and external CLI execution |
| **Execution Latency** | Sub-5ms response time; modular toolsets loaded on demand | High process spawn latency; Python GIL and environment binding issues |

### Konnect Toolset Loading Sequence
Before interacting with a KiCad project, call `load_toolset` to expose the necessary tools without bloating context:
1. `load_toolset("sch_components")` & `load_toolset("sch_wiring")`: Symbol and net manipulation.
2. `load_toolset("pcb_board")` & `load_toolset("pcb_components")`: Board outline and component footprint placement.
3. `load_toolset("pcb_routing")`: Traces, vias, copper pours, and differential pairs.
4. `load_toolset("verification")`: Real-time DRC and clearance checking.
5. `load_toolset("manufacturing")`: Production package validation (Gerbers, Drill, BOM, CPL).

---

## 2. Micromouse Hardware Architecture & Design Rules

A high-performance Micromouse operates in an environment characterized by intense electrical transients: dual high-current DC coreless/gearmotors subjected to high-frequency PWM switching ($20\text{ kHz}$), rapid H-bridge polarity reversals, pulsed high-current infrared emitters ($100\text{ mA} - 1\text{ A}$ pulses), sensitive analog phototransistor signals, and precision IMU sensor readings.

```
                      +-----------------------------------+
                      |      2S LiPo Battery (7.4V)       |
                      +-----------------+-----------------+
                                        |
                 +----------------------+----------------------+
                 | (High Current Path)                         | (Clean Power Path)
                 v                                             v
        +------------------+                          +-------------------+
        | Reverse Polarity |                          |  Low-Dropout LDO  |
        |  Protection PMOS |                          |  Regulator (3.3V) |
        +--------+---------+                          +---------+---------+
                 | (VBAT Raw)                                   | (+3.3V)
                 |                                              |
        +--------v---------+    Motor PWM / Direction +---------v---------+
        |  TB6612FNG Dual  |<=========================| STM32F405 Micro-  |
        |  H-Bridge Driver |                          | controller (Core) |
        +--------+---------+                          +----+----+----+----+
                 |                                         |    |    |
          (Motor Left/Right)                               |    |    |
                 v                                         |    |    |
        +------------------+       Encoder Signals (Quad)  |    |    |
        |  N20 DC Motors & |-------------------------------+    |    |
        | Optical/Magnetic |                                    |    |
        +------------------+    Diff ADC Readings               |    |
                 v             (Differential Sampling)          |    |
        +------------------+------------------------------------+    |
        | 6x IR Sensor Prs |                                         |
        | SFH4550/SFH300FA |                                         |
        +------------------+    Telemetry (SPI / UART)               |
                 v                                                   v
        +------------------+                                +-----------------+
        |  MPU6050 6-DoF   |                                |  ESP32-S3 WiFi  |
        | IMU Sensor (I2C) |                                | Webserver / OTA |
        +------------------+                                +-----------------+
```

### 2.1. Trace Width and Geometry Calculations
Calculated for 1 oz copper ($35\mu\text{m}$ thickness), IPC-2152 standard:
* **Motor Power Rails (VBAT, Motor Outputs A01/A02, B01/B02, PGND):**
  * Current: Peak stall $\sim 1.5\text{ A} - 2.5\text{ A}$.
  * Minimum trace width: **$0.8\text{ mm} - 1.2\text{ mm}$** ($32 - 48\text{ mil}$).
  * Keep loop area between outgoing and return traces as close to zero as possible.
* **Battery Distribution Rail (+BATT, 8V_BATT):**
  * Minimum trace width: **$1.0\text{ mm} - 1.5\text{ mm}$** ($40 - 60\text{ mil}$).
  * **Star Distribution Architecture:** The heavy inductive Motor drive rail (`U401` `VM`) and the sensor emitter rail (`R502-R512`) must separate into distinct branches immediately at the primary input filter capacitors (`C202`/`C203`). They must never daisy-chain through motor drivers before reaching optical sensors.
  * **Loop Area Elimination:** Power rails running to the front sensor array must strictly follow inner corridors directly above a solid ground plane; never run a giant $>150\text{ mm}$ outer perimeter antenna loop that radiates EMI into adjacent phototransistor analog traces.
  * **Test Point Isolation:** Power rail test points (`TP206`, `TP205`) must be connected via full-width pads without arbitrary thin stubs, and must never sit directly above high-frequency or encoder tracks (`TIM_ENCODER_B2`) on the opposing layer to prevent capacitive transient coupling.
* **System Digital Power (+3.3V Logic, LDO_VIN):**
  * Current: Continuous $\sim 300\text{ mA} - 500\text{ mA}$ (with ESP32 active RF).
  * Minimum trace width: **$0.5\text{ mm} - 0.7\text{ mm}$** ($20 - 28\text{ mil}$).
* **Analog Signals (Phototransistor Collector to ADC Inputs):**
  * Trace width: **$0.25\text{ mm}$** ($10\text{ mil}$).
  * Shielded or flanked by ground; kept away from motor PWM and high-speed clock traces.
* **Digital Signal Traces (SPI, I2C, UART, Encoders, PWM):**
  * Minimum trace width: **$0.20\text{ mm}$** ($8\text{ mil}$). Minimum clearance: **$0.20\text{ mm}$** ($8\text{ mil}$).

---

## 3. Electromagnetic Compatibility (EMC) & Noise Mitigation

### 3.1. Grounding Strategy: The Unbroken Ground Plane
1. **Layer 2 (Bottom Layer) as Solid Reference Ground:**
   * Allocate the entire bottom copper layer (`B.Cu`) primarily as a ground plane (`GND`).
   * Avoid routing long signal traces on `B.Cu` that slice the ground plane into disconnected islands.
   * If a bottom trace is unavoidable, jump back to `F.Cu` immediately ($< 5\text{ mm}$) and place ground stitching vias on both sides of the crossing.
2. **Star Grounding at Power Entry:**
   * Ground return from the TB6612 motor driver (PGND) and the bulk capacitors must return directly to the negative terminal of the battery connector (XT30), rather than passing underneath the MCU or IMU.

### 3.2. Decoupling & Bulk Capacitor Placement Hierarchy
* **MCU VDD Pins (High-Frequency Decoupling):**
  * Place a **$100\text{ nF}$ ceramic capacitor (0402 or 0603 X7R)** within **$2\text{ mm}$** of *every* `VDD`/`VDDA` pin of the STM32.
  * Routing topology: `Power Plane / Trace` $\rightarrow$ `Capacitor Pad` $\rightarrow$ `MCU VDD Pin`.
  * The capacitor's ground pad must have a via directly to the ground plane; never share a long ground stub trace with another component.
* **Motor Driver (TB6612 VM Bulk Buffering):**
  * Place an electrolytic or tantalum bulk capacitor (**$100\mu\text{F} - 220\mu\text{F}$, low-ESR, rated $\ge 16\text{V}$**) immediately adjacent to the TB6612 `VM` and `PGND` pins.
  * Supplement with a **$100\text{ nF}$ ceramic capacitor** directly across `VM` and `GND` to suppress high-frequency PWM switching spikes.
* **LDO Regulator Decoupling:**
  * Minimum $4.7\mu\text{F} - 10\mu\text{F}$ ceramic capacitor on input and output to ensure control loop stability.

### 3.3. Sensor Signal Integrity (IR Phototransistors & IMU)
* **Differential IR Sensing Principle:**
  * Emitters are pulsed for a brief interval ($\sim 50\mu\text{s} - 100\mu\text{s}$) to sample $ADC_{\text{active}}$, then switched off to sample $ADC_{\text{ambient}}$.
  * To prevent emitter switching current spikes from polluting the phototransistor ADC supply:
    * Emitter cathodes must sink to power ground through the ULN2003 Darlington array.
    * Phototransistor pull-down/pull-up resistors must connect to the clean analog rail (`VDDA`/`VSSA`), filtered from digital VDD via a ferrite bead ($100\Omega @ 100\text{MHz}$) and $1\mu\text{F} + 100\text{nF}$ LC filter.
* **IMU Isolation (I2C Bus):**
  * Route I2C lines (`SCL`, `SDA`) with external $2.2\text{k}\Omega - 4.7\text{k}\Omega$ pull-up resistors to +3.3V.
  * Keep the MPU6050 module isolated from mechanical vibration (place near the robot's center of gravity and wheel rotational axis, clearance $\ge 20\text{ mm}$ from N20 motor magnets and magnetic encoders).

---

## 4. Footprints, Silkscreen Polarity & Hand-Soldering Ergonomics

For prototypes assembled manually in university or lab environments, footprints and silkscreen legends must be optimized for human readability and solderability.

### 4.1. Footprint Selection Rules
1. **Passive Sizes (Resistors & Capacitors):**
   * Default to **0603 (1608 Metric)** for passives wherever board area allows.
   * If **0402** must be used for ultra-dense MCU decoupling, use KiCad `HandSolder` footprint variants (which provide an extended toe pad for soldering iron tip access).
2. **Polarized Components:**
   * **Electrolytic / Tantalum Capacitors:** Must use clear courtyard and bold '+' symbol on both Silkscreen and Fabrication layers.
   * **Schottky Diodes:** Include a clear cathode bar on silkscreen matching the physical package band. Avoid ambiguous diode schematic symbols that look symmetric on silkscreen.
   * **LEDs (IR and Status):** Mark the cathode pad with a distinct corner notch, 'K' marking, or thickened pad silkscreen.
3. **Mounting Holes for N20 Motor Brackets:**
   * Standard GA12-N20 plastic/aluminum motor mounts use **M2 machine screws**.
   * Mounting hole footprints **MUST BE** specified as **$2.2 \times 4.0\text{ mm}$ oval slotted holes or $2.2\text{ mm} - 2.5\text{ mm}$ round through-holes** with an annular copper ring of at least **$4.0\text{ mm}$** diameter to support the screw head / nut washer.
   * *Never* use $5.0\text{ mm}$ mounting holes for N20 brackets, as M2 screw heads ($3.8\text{ mm}$) will slip through.
   * Pitch between the two mounting holes must measure exactly **$16.0\text{ mm}$**.

### 4.2. Silkscreen Legend Quality Guidelines
* **Reference Designators & Values:**
  * Text size: Minimum height **$1.0\text{ mm}$**, width **$1.0\text{ mm}$**, thickness **$0.15\text{ mm}$** for clear legibility on $0.1\text{ mm}$ silkscreen resolution.
  * Both Component Reference (`R1`, `C3`) and Component Value (`10k`, `100n`) must be placed adjacent to the component boundary, oriented in only two reading directions (Left-to-Right or Bottom-to-Top).
* **Pin 1 Indicators:**
  * High-pin-count SMD ICs (STM32 LQFP-64, ESP32-S3, TB6612 SSOP-24, ULN2003 SOIC-16):
    * Must feature a bold dot ($\ge 0.5\text{ mm}$ diameter) immediately outside Pad 1 on the silkscreen layer (`F.SilkS`).
    * Pad 1 shape should ideally be rectangular or chamfered, while remaining pads are rounded rectangles.
* **Connector Function Labels:**
  * Label pinouts of debug and expansion headers directly on the board:
    * SWD Header: `[3V3 | SWDIO | SWCLK | GND]`
    * IMU Header: `[3V3 | GND | SCL | SDA | INT]`
    * Battery Jack: Bold `+` and `-` at the XT30 footprint.

---

## 5. Professional PCB Routing Architecture & Algorithmic Constraints

Wavy, meandering, serpentine ("sợi mì"), or stair-stepping tracks are strictly forbidden. All routing must adhere to industrial layout aesthetics and physical signal integrity rules:

### 5.1. Directional Bend Penalty ($C_{\text{bend}}$) for Pathfinders
When using algorithmic routers (A*, Dijkstra, Maze Router, or programmatic scripts):
* **The Root Cause of Serpentine Routing:**
  Minimizing only geometric Euclidean length ($L$) creates degenerate paths where a straight 10 mm segment has the identical cost to a zigzag 10 mm path.
* **Mandatory Cost Formulation:**
  The pathfinder state must encode incoming direction: `State = (layer, x, y, dir_idx)`.
  $$\text{Cost}(u \to v) = \text{EdgeLength} + C_{\text{bend}} \cdot [\text{dir}(u \to v) \neq \text{dir}_{\text{prev}}] + C_{\text{via}} \cdot [\text{layer}_v \neq \text{layer}_u]$$
  * **$C_{\text{bend}}$ Bar:** Must be set to at least **$1.0\text{ mm} - 2.5\text{ mm}$** (equivalent to 20–50 grid cells).
  * **Turn Angle Discrimination:** $45^\circ$ mitered turns incur $1 \times C_{\text{bend}}$; $90^\circ$ sharp turns incur $2.5 \times C_{\text{bend}}$.
  * **Result:** The pathfinder strictly favors long, uninterrupted straight runs and refuses micro-wiggles.

### 5.2. Geometric Alignment & Miter Discipline
* **Orthogonal & $45^\circ$ Mitering Only:**
  * Traces must only travel horizontally ($0^\circ$), vertically ($90^\circ$), or along exact diagonals ($45^\circ$).
  * Acute angles ($< 90^\circ$) and arbitrary non-45-degree cuts (e.g. 17°, 33°, 62°) are strictly prohibited as they create acid traps during PCB etching and impedance discontinuities.
* **String-Pulling & Smoothing Post-Processor Bar:**
  * Never use unconstrained Euclidean ray-casting smoothers that cut arbitrary diagonal angles across free space.
  * Smoothers must snap vertices to standard $45^\circ$ chamfer corners with minimum leg lengths $\ge 0.5\text{ mm}$.

### 5.3. Bus Bundling & Quadrature Pair Hugging
* **Encoder & Differential Channels:**
  * Quadrature channels (`TIM_ENCODER_A` and `TIM_ENCODER_B`) must be routed together as a tightly coupled, parallel bus.
  * **Corridor Width:** Constant track width ($0.20\text{ mm} - 0.25\text{ mm}$) and uniform edge-to-edge gap ($0.20\text{ mm} - 0.25\text{ mm}$).
  * **Concentric Mitering:** When turning corners, outer and inner tracks must turn concentrically with matched bend points.
  * **Never split channels:** Do not route Channel A on top layer and Channel B wandering on bottom layer across different obstacles.

### 5.4. Via Discipline & Column Array Strategy
* **Via Budget:**
  * Digital signals: **Maximum 1–2 vias** per net. (Zero vias preferred).
  * If a signal must change layers, it must do so once to cross a congested corridor and immediately return or terminate.
  * Multi-hop serpentine via ping-ponging (e.g., F.Cu $\to$ B.Cu $\to$ F.Cu $\to$ B.Cu) is a fatal routing defect.
* **Via Array Alignment:**
  * Vias must be aligned in orderly orthogonal rows or columns (Via Banks) matching the pin pitch of the source IC or destination connector.
  * Never scatter isolated vias randomly in copper zones.
* **Teardrop Reinforcement:**
  * All vias and SMD pad junctions must feature teardrops (KiCad Teardrop filter: length $0.5\text{ mm}$, curved ratio $\ge 70\%$) to eliminate stress concentration and drill breakout risks.

---

## 6. Schematic Engineering & Zero-Tolerance ERC Discipline

A clean schematic is the prerequisite for flawless PCB synchronization. The Electrical Rules Check (ERC) must pass with **0 Errors**.

### 6.1. Complete Pin Termination Protocol
* **Unused Microcontroller / IC Pins:**
  * Never leave unused MCU pins floating without an explicit KiCad `(no_connect)` symbol.
  * The `(no_connect)` symbol must sit exactly on the pin endpoint ($0.0\text{ mm}$ offset / coincident coordinates). A 1-grid ($2.54\text{ mm}$) offset fails ERC.
* **Dedicated Pull-ups / Pull-downs:**
  * Active-low reset lines (`NRST`) must have a $10\text{k}\Omega$ pull-up and $100\text{nF}$ filter to GND.
  * Boot configuration pins (`BOOT0`) must have a $10\text{k}\Omega$ pull-down.

### 6.2. Power Net Driving via `power:PWR_FLAG`
* **Root Cause of `power_pin_not_driven`:**
  KiCad classifies IC power pins (VDD, VI, VM, GND) as "Power Input", expecting a "Power Output" pin to drive them. Because batteries (XT30), USB receptacles, switches, PMOS transistors, and ferrite beads have passive or bidirectional pins, KiCad flags every unflagged power rail.
* **Mandatory Flag Placements:**
  Place an explicit `power:PWR_FLAG` symbol connected to:
  1. `+BATT`: At the battery input terminal / reverse protection PMOS drain.
  2. `LDO_VIN`: At the switched power net feeding the 3.3V voltage regulator.
  3. `VBUS`: At the USB Type-C receptacle 5V bus.
  4. `GND`: At the main ground return bus near the power entry.
  5. `VDDA`: At the filtered analog supply node after the ferrite bead / LC filter.

### 6.3. Hierarchical Label Scoping & Net Parity
* **Cross-Sheet Signals:**
  * Inter-sheet nets (`ESP_USB_DP`, `ESP_USB_DN`, motor PWM/direction, encoder channels) MUST use `global_label` or `hierarchical_label` matching across all sub-sheets.
  * Local `(label ...)` is strictly sheet-scoped; using local labels for signals expected by another sheet creates silent floating nets and severe ERC dangling label errors.

---

## 7. Awesome-KiCad Toolchain Integration & Advanced Automation

Drawing from the open-source hardware best practices indexed in [awesome-kicad](https://github.com/joanbono/awesome-kicad), hardware agents must leverage the modern ecosystem for routing synthesis, layout replication, continuous integration, and visual assembly verification:

### 7.1. Local Surgical Routing (Strict Prohibition of Global Autorouters)
When refining an almost-completed board ($>95\%$ routed):
* **Prohibition of Global Autorouting (FreeRouting / Specctra DSN):**
  * Never invoke global autorouters (such as FreeRouting or DSN session batchers) on nearly finished boards.
  * A global autorouter will indiscriminately rip up hand-tuned power planes, RF impedance geometries, and sensitive analog sensor returns.
* **Surgical Coordinate-Based Rerouting:**
  * AI agents (DeepSeek Harness) must perform **surgical routing** directly via KiCad `pcbnew` or Konnect MCP:
    1. Identify target net endpoints (pad coordinates).
    2. Rip up ONLY the defective local segments (e.g. the 10mm MPU6050 arrowhead or the 0.2mm TP206 stub).
    3. Insert strictly orthogonal $45^\circ$-mitered tracks connecting directly between source and target pads.
    4. Trigger a zone re-pour (`ZONE_FILLER.FillAll()`) to seal the surrounding ground planes.

### 7.2. Automated Quality Pipelines (KiBot & akcli)
* **Declarative CI/CD Hardware Testing:**
  * Hardware commits must pass automated ERC/DRC regression gates via tools like `KiBot` or `akcli`.
  * Ensure rules clearance matrices are codified using `NCCM (Net Class Clearance Matrix)`:
    * `Default` $\leftrightarrow$ `Default`: $0.15\text{ mm}$ ($6\text{ mil}$).
    * `Power_Motor` $\leftrightarrow$ `Digital_Logic`: $\ge 0.30\text{ mm}$ ($12\text{ mil}$).
    * `High_Voltage_BATT` $\leftrightarrow$ `Sensitive_Analog`: $\ge 0.40\text{ mm}$ ($16\text{ mil}$).

### 7.3. Visual Assembly Verification (InteractiveHtmlBom & PcbDraw)
* **Pre-Fabrication Parity Inspection:**
  * Before releasing production Gerbers, generate visual assembly artifacts:
    * `InteractiveHtmlBom`: Correlates component references, values, LCSC part numbers, and pad coordinates in an interactive browser canvas to catch orientation errors before soldering.
    * `PcbDraw`: Renders 2D photorealistic vector graphics of the board with footprint pinouts to physically audit silkscreen label alignment against actual component pin functions.

---

## 8. Autonomous Agent Convergence Loop (DeepSeek Harness Iteration Protocol)

When AI agents (such as DeepSeek Harness) operate iteratively on the PCB layout, they must execute in a strictly governed closed loop. Raw open-loop script editing leads to cumulative DRC violations, broken zones, or inverted silkscreen labels.

```
       +-------------------------------------------------------+
       |                  1. Pre-Flight Audit                  |
       |  kicad-cli sch erc && kicad-cli pcb drc --severity-all |
       |          Extract Baseline Errors & Warnings           |
       +---------------------------+---------------------------+
                                   |
                                   v
       +-------------------------------------------------------+
       |            2. Targeted Surgical Operation             |
       |  - Obstacle rip-up / Pinout repositioning             |
       |  - Straight 45° orthogonal routing (C_bend >= 1.5mm)  |
       |  - Silkscreen label alignment & duplicate elimination |
       +---------------------------+---------------------------+
                                   |
                                   v
       +-------------------------------------------------------+
       |         3. Zone Unfill & Re-Pour Synchronization      |
       |   ZONE_FILLER.UnfillAll() -> ZONE_FILLER.FillAll()    |
       |       Eliminate Ghost Outlines & Disconnected Islands |
       +---------------------------+---------------------------+
                                   |
                                   v
       +-------------------------------------------------------+
       |            4. Verification & Parity Gate              |
       |  - DRC: Violations == 0, Unconnected == 0             |
       |  - ERC: Errors == 0, Dangling == 0                    |
       |  - Net-Silkscreen Parity Audit: 100% Match            |
       +---------------------------+---------------------------+
                                   |
                     +-------------+-------------+
                     | Pass                      | Fail (Regressions)
                     v                           v
       +---------------------------+   +-----------------------+
       |   5. Success Convergence  |   | 6. Rollback / Adjust  |
       |     Commit Artifacts      |   | Parameters & Re-try   |
       +---------------------------+   +-----------------------+
```

### Protocol Execution Rules:
1. **Never write open-ended unconstrained traces:** Every trace must begin and end at an explicit pad coordinate or via center.
2. **Atomic Zone Refill:** Always un-fill before re-pouring. KiCad 10 retains previous zone polygon vertices if not cleanly flushed, leading to self-clearance DRC warnings.
3. **Loop Termination Criteria:** The loop terminates ONLY when all three gates are achieved simultaneously:
   * DRC Violations = 0, Unconnected = 0.
   * ERC Errors = 0.
   * Silkscreen Pinout Parity = 100% verified against physical pad netnames.

---

## 9. Silkscreen, Pinout & Assembly Parity Enforcement

Mismatched silkscreen legends on connector pinouts represent a catastrophic failure mode in robotics hardware (Class-A DFM/Assembly Hazard).

### 9.1. The Net-Silkscreen Parity Rule
* **Physical Spatial Order Matching:**
  The silkscreen labels printed on `F.SilkS` adjacent to pin headers (`J401`, `J402`, `J602`, `J301`) must correspond **pad-by-pad in physical spatial coordinates** to the underlying net connected to each pad.
* **Pin 1 Indexing:**
  Pad 1 (indicated by the square footprint pad) MUST have its corresponding silkscreen text as the first entry on that side.
* **Prohibition of Inverted / Mirrored Legends:**
  Never copy-paste a left-hand connector's silkscreen legend onto a right-hand connector if the physical rotation flips the pin order!
  * Example: If Pin 1 is at the top on J401 and at the bottom on J402, the silkscreen sequence must be inverted accordingly.

### 9.2. Silkscreen Clearance & Cleanliness Rules
* **No Silkscreen on Solderable Copper:** Silkscreen text and outlines must be clipped with a minimum $0.15\text{ mm}$ clearance from all exposed copper pads (SMD and THT).
* **No Ghost Overlapping Silkscreen:**
  Never print updated text on top of legacy text. All obsolete graphical text strings (`(gr_text ...)`) must be purged from the board file.
* **Courtyard Non-Interference:**
  Passive passives (0402/0603 decoupling capacitors) must not have their silkscreen or courtyard borders overlapping the physical envelope or insertion boundaries of through-hole headers.

---

## 10. Comprehensive Verification Checklist & Quality Gates

Before declaring any KiCad hardware artifact ready for manufacturing:

- [ ] **Electrical Rules Check (ERC):**
  - Run KiCad Eeschema ERC: `kicad-cli sch erc --severity-all Micromouse.kicad_sch`.
  - Quality Bar: **0 Errors**, **0 Dangling Labels**, **0 Unconnected Wires**.
- [ ] **Design Rules Check (DRC):**
  - Run KiCad Pcbnew DRC: `kicad-cli pcb drc --severity-all Micromouse.kicad_pcb`.
  - Quality Bar: **0 Violations**, **0 Unconnected Items**, **0 Parity Mismatches**.
  - Minimum trace width: $0.15\text{ mm}$ ($6\text{ mil}$).
  - Minimum clearance: $0.15\text{ mm}$ ($6\text{ mil}$).
  - Minimum hole drill: $0.3\text{ mm}$, minimum annular ring: $0.15\text{ mm}$.
- [ ] **Routing Aesthetic & Geometry Audit:**
  - Zero serpentine / wavy / stair-stepping tracks.
  - All corners mitered at $45^\circ$; no acute angles ($< 90^\circ$) or odd-angle cuts.
  - Maximum 1–2 vias per signal trace; encoder pairs bundled as parallel buses.
  - Zero arbitrary detours (e.g. IMU traces must take direct 45° orthogonal trajectories).
- [ ] **Silkscreen & Assembly Parity Audit:**
  - `J401` Left Motor Header matches: `Pad 1 (+3.3V) | Pad 2 (B2) | Pad 3 (AO1) | Pad 4 (A2) | Pad 5 (AO2) | Pad 6 (GND)`.
  - `J402` Right Motor Header matches: `Pad 1 (+3.3V) | Pad 2 (B1) | Pad 3 (BO1) | Pad 4 (A1) | Pad 5 (BO2) | Pad 6 (GND)`.
  - `J602` IMU Header matches: `Pad 1 (3V3) | Pad 2 (GND) | Pad 3 (SCK) | Pad 4 (SDA) | Pad 5 (INT)`.
  - Zero ghost overlapping texts.
- [ ] **Copper Zone Refill & Island Removal:**
  - Run `ZONE_FILLER.Fill()` with unfill pre-pass across all 26 zones.
  - Zero unpoured islands and zero isolated antenna copper fragments.
- [ ] **Thermal & Copper Relief:**
  - Through-hole pads connected to ground planes must use thermal relief (spoke width $\ge 0.3\text{ mm}$) to prevent excessive heat sinking during manual soldering.
- [ ] **Edge Clearance:**
  - All copper traces and pours must be pulled back at least **$0.3\text{ mm} - 0.5\text{ mm}$** from the `Edge.Cuts` contour.
- [ ] **Production Package Inspection:**
  - Gerbers generated with Protel naming extension.
  - Drill files generated in Excellon format, metric units, 3:3 format.
  - CPL / Centroid (Positions) file exported with bottom-mounted components marked correctly.

