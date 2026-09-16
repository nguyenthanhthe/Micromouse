# Comprehensive System Constraints, Contest Specifications & Redesign Architecture Survey

**Author**: System Constraints & Spec Explorer (`explorer_survey_3`)  
**Target Project**: Micromouse QA Audit & Redesign  
**Date**: 2026-09-16  
**Reference Assets**:
- Authoritative Mandate: `D:\Project\Micromouse\.agents\ORIGINAL_REQUEST.md`
- Documentation: `D:\Project\Micromouse\docs\uet micromouse.pdf`, `D:\Project\Micromouse\README.md`
- Reference Hardware Design: `D:\Project\Micromouse\hardware\micromouse_kicad_reference\`
  - Schematic: `Micromouse.kicad_sch`, `Microcontroller.kicad_sch`, `Power.kicad_sch`, `DistanceSensors.kicad_sch`, `Motors.kicad_sch`, `imu.kicad_sch`
  - PCB: `Micromouse.kicad_pcb`, `production/Micromouse_2024-03-28_10-48-47/bom.csv`, `positions.csv`, `netlist.ipc`
  - Reference Firmware: `Micromouse_STM32CUBEMX/`

---

## Executive Summary

This survey provides an exhaustive technical analysis of system constraints, contest regulations, hardware bloat elimination, hardened minimal subsystem architectures, component procurement criteria, and verification acceptance criteria for the UET Micromouse redesign.

The pre-redesign baseline reference ("The Mouse 2.0" / `hardware/micromouse_kicad_reference/`) exhibits severe architectural and physical liabilities:
1. **Critical Thermal & Fire Hazards**: A Darlington IR pulse driver (`IC501` / ULN2003ADR) dissipating $>1.2\text{W}$ peak is placed directly beneath/adjacent to the soft-pouch 2S LiPo battery bay with zero thermal insulation and zero mechanical puncture standoff.
2. **Architectural Bloat**: Inclusion of an ESP32-S3 Wi-Fi/BLE module (drawing up to 500mA peak, dissipating $>2.0\text{W}$ in the linear LDO), an SSD1306 0.96" OLED display (fragile glass substrate, high I2C bus loading), and a BNO055 9-DOF IMU (notorious I2C clock stretching bugs up to 450µs and fatal magnetometer corruption from motor currents).
3. **IMU Signal & Bus Hazards**: Absence of on-board SMD IMU integration (relying on loose through-hole headers `J601`/`J602`), complete omission of on-board I2C pull-up resistors, lack of I2C bus recovery logic, and lack of verified decoupling capacitance pinout.
4. **HMI & Operational Deficits**: Zero auditory feedback (no buzzer on PCB), no dedicated stationary gyro calibration routine, and no hardware-protected brownout cutoff.

This specification establishes the definitive engineering baseline for the hardened redesign (R2) and post-redesign verification (R3) ensuring 100% compliance with UET contest rules, safety constraints, and Embedded Systems course learning objectives.

---

## 1. Contest Rules, Environmental Constraints & Course Requirements

### 1.1. Contest Authority & Context
The target competition framework is the **UET Micromouse Dash / UET Makerthon**, organized annually by the **UETX Club** at the **VNU University of Engineering and Technology (Trường Đại học Công nghệ - ĐHQGHN)**, co-aligned with the capstone laboratory curriculum for the **Introduction to Embedded Systems ("Nhập môn Hệ thống nhúng")** course supervised by TS. Nguyễn Hoàng Quân and TS. Dương Việt Dũng (`docs/uet micromouse.pdf`, p. 1-5).

### 1.2. Maze Dimensions & Physical Topology
Based on international standards (IEEE Micromouse, All-Japan Micromouse) and specific UET competition specifications (`docs/uet micromouse.pdf`, p. 3, 9, 34-36):
- **Grid Size**: $16 \times 16$ orthogonal matrix, comprising 256 individual unit cells.
- **Unit Cell Dimensions**:
  - Center-to-center cell pitch: $180\text{ mm} \times 180\text{ mm} \pm 2\text{ mm}$.
  - Boundary Wall Thickness: $12\text{ mm} \pm 1\text{ mm}$.
  - Boundary Wall Height: $50\text{ mm} \pm 2\text{ mm}$.
  - Running Corridor / Lane Width: Nominal $168\text{ mm}$ ($180\text{ mm} - 12\text{ mm}$). In physical wooden/composite fabricated mazes used at UET, tolerances may reduce the narrowest corridor down to **$166\text{ mm}$** (`docs/uet micromouse.pdf`, p. 9).
  - Wall Coating & Optical Properties: Top rim painted red ($5\text{ mm}$); wall faces painted flat matte white (reflectivity $\ge 85\%$ in near-infrared $850\text{ nm}-950\text{ nm}$ spectrum); maze floor painted flat matte black.
- **Start Cell**:
  - Located at one of the four corners (conventionally $(0,0)$ South-West corner).
  - Enclosed on 3 sides by walls; single exit heading North or East.
- **Goal Area**:
  - Central $2 \times 2$ cell cluster (cells $(7,7), (7,8), (8,7), (8,8)$).
  - Enclosed on outer perimeter except for a single entry opening. A goal pole / marker post ($12\text{ mm} \times 12\text{ mm} \times 50\text{ mm}$) is positioned at the intersection of the 4 center cells.

### 1.3. Robot Physical Dimensions & Weight Envelope
To navigate a $166\text{ mm}-168\text{ mm}$ corridor safely without corner snagging during high-speed turns:
- **Maximum Width**: Must strictly not exceed **$100.0\text{ mm}$** (`docs/uet micromouse.pdf`, p. 9: *"chiều ngang của robot được tối ưu nhỏ hơn 10cm"*).
  - *Hardened Specification*: Body PCB width $\le 76.0\text{ mm}$; outer wheel track width $\le 94.0\text{ mm}$. This provides a minimum clearance of $(168 - 94)/2 = 37.0\text{ mm}$ per side when centered, guaranteeing optimal focal range for $45^\circ$ diagonal and $90^\circ$ lateral optical sensors.
- **Maximum Length**: $\le 100.0\text{ mm}$ (baseline reference design: $93.8\text{ mm}$). Excess length increases the swept turning radius during in-place spins, forcing the front sensor horns into wall collisions.
- **Maximum Height**: $\le 30.0\text{ mm}$ (excluding optional detachable antenna). Keeping height low lowers the Center of Gravity (CoG) to prevent vehicle roll-over under high lateral centrifugal acceleration ($>1.5\text{G}$).
- **Weight Envelope**:
  - Contest rule maximum: $\le 500\text{ g}$.
  - *Hardened Target*: Total curb weight including 2S LiPo battery must be between **$85\text{ g}$ and $125\text{ g}$**. Excessive mass reduces motor torque-to-inertia ratio, increases wheel slippage, and degrades braking deceleration.

### 1.4. Contest Operational Rules & Timing Constraints
- **Total Arena Dwell Time**: Each robot is allotted a total time window of **5 minutes (300 seconds)** or **7 minutes (420 seconds)** in the maze from start signal.
- **Attempt Allocation**: Up to **5 individual runs** permitted within the total time limit:
  - *Run 1 (Exploration / Search Run)*: Robot explores unknown maze cells, updates wall adjacency matrices, and solves for goal coordinates using Flood Fill.
  - *Runs 2 to 5 (Fast / Sprint Runs)*: Robot executes pre-computed shortest path with velocity profiling, diagonal routing, and smooth corner arc transitions.
- **Scoring Equation**:
  $$Score = T_{\text{fast}} + P + \frac{1}{30} T_{\text{search}}$$
  - $T_{\text{fast}}$: Elapsed time of the fastest sprint run from start to goal.
  - $T_{\text{search}}$: Total accumulated exploration time.
  - $P$: Penalty points ($+10\text{ s}$ per manual touch, abort, or wall touch necessitating manual recovery).
- **Strict Autonomy Mandate**:
  - Once the robot is placed in the start cell and started by the operator, **no external communication, telemetry uplink, or human intervention is permitted**.
  - Any RF transceiver (Wi-Fi, Bluetooth) transmitting during an official contest run is grounds for **immediate disqualification (DQ)**.

### 1.5. Embedded Systems Course Pedagogical Pillars
For academic defense at VNU-UET, the robot architecture must rigorously demonstrate compliance with the **4 Core Pillars of Embedded Systems**:

```
+-------------------------------------------------------------------------------+
|                       VNU-UET EMBEDDED SYSTEMS PILLARS                        |
+-------------------+-------------------+-------------------+-------------------+
|     PILLAR 1      |     PILLAR 2      |     PILLAR 3      |     PILLAR 4      |
|  HARDWARE & POWER | REAL-TIME CONTROL |    ALGORITHMS     |   VERIFICATION    |
+-------------------+-------------------+-------------------+-------------------+
| - LDO thermal bus | - 20kHz PWM timer | - Flood Fill maze | - Zero-rate gyro  |
| - Low-ESR decoupl.| - Quad encoder hw |   mapping         |   calibration     |
| - 2S LiPo safety  | - ADC DMA vi sai  | - Discrete PID    | - Brownout alert  |
| - EMI mitigation  | - Bus recovery    | - State machines  | - Non-EOL BOM     |
+-------------------+-------------------+-------------------+-------------------+
```

---

## 2. High-Risk / Bloated Modules Identified for Elimination

The reference design (`hardware/micromouse_kicad_reference/`) integrated three complex modules that introduce severe reliability, thermal, and mechanical failure modes:

| Module | Reference Designator | Footprint / Package | Direct Negative Impact | Action in Redesign |
| :--- | :--- | :--- | :--- | :--- |
| **ESP32-S3-MINI-1-N8** | `IC302` | `ESP32S3MINI1N8` ($18.0 \times 25.5\text{ mm}$) | Thermal overload on 3.3V LDO; RF noise in ADC; dual-MCU synchronization failure; contest DQ risk. | **ELIMINATE** |
| **0.96" I2C OLED Display** | `J302` | 4-Pin 2.54mm Header ($28 \times 28\text{ mm}$) | Fragile glass substrate; high continuous current; I2C bus traffic saturation blocking 1kHz control loop. | **ELIMINATE** |
| **BNO055 9-DOF IMU** | `J601` | 8-Pin 2.54mm Header Socket | Magnetometer corrupted by motor fields; notorious 450µs I2C clock stretching freezes STM32; high cost. | **ELIMINATE** |

```
                ORIGINAL BLOATED ARCHITECTURE (HIGH RISK)
   +---------------------------------------------------------------+
   |                      STM32F405 / STM32F103                    |
   +-------+--------------------+-------------------+--------------+
           | SPI (GPIO pins)    | I2C1 (Shared Bus) | J601 Socket
           v                    |                   v
     +-----------+       +------+------+     +--------------+
     | ESP32-S3  |       | OLED 0.96"  |     |   BNO055     |
     | (P=2.0W)  |       | (Glass/25ms)|     | (450us stretch|
     +-----------+       +-------------+     |  Mag corrupt)|
     [MASSIVE HEAT]      [FRAGILE/BUS JAM]   +--------------+
                                             [CPU FREEZE]

               HARDENED MINIMAL REDESIGN ARCHITECTURE
   +---------------------------------------------------------------+
   |               STM32F405 / STM32F103 (Primary MCU)             |
   +-------+--------------------+-------------------+--------------+
           | USART1             | Dedicated I2C1    | GPIO / TIM
           v                    v                   v
     +-----------+       +--------------+     +---------------+
     | Wired USB |       | SMD MPU-6050 |     | 2 State LEDs  |
     | + Detach. |       | (QFN-24 SMD) |     | 1 Buzzer      |
     | Bluetooth |       | Pin10=100nF  |     | 2 Pushbuttons |
     +-----------+       | Pin20=2.2nF  |     +---------------+
     [CONTEST-SAFE]      +--------------+     [ROBUST HMI]
                         [HARDENED IMU]
```

### 2.1. Detailed Technical Analysis of Eliminated Modules

#### 2.1.1. Module 1: ESP32-S3-MINI-1-N8 (`IC302`)
1. **Architectural & Contest Rationale**:
   - The reference designer included the ESP32-S3 solely for experimental Over-The-Air (OTA) firmware updating and wireless debugging (`hardware/micromouse_kicad_reference/README.md`, line 3).
   - *Contest Legality*: Contest rules strictly prohibit wireless communications during competition. Transmitting RF energy during a run results in instant disqualification.
   - *Architectural Flaw*: Dividing tasks between an STM32 and an ESP32-S3 requires maintaining two disparate toolchains, dual-boot sequencing, and high-speed SPI framing. If the ESP32 locks up, crashes, or halts on a Wi-Fi stack exception, it can pull down SPI synchronization lines, freezing the primary navigation controller.
2. **Power & Thermal Budget Destruction**:
   - The ESP32-S3 requires up to **$240\text{ mA}$ to $500\text{ mA}$ peak current** during Wi-Fi calibration and RF transmissions at $3.3\text{V}$.
   - The reference power supply uses an on-board linear low-dropout regulator (`U202`, LDL1117S33R / AMS1117-3.3 in SOT-223 package) fed directly from the $7.4\text{V}$ nominal ($8.4\text{V}$ max) 2S LiPo battery.
   - Linear power dissipation across `U202` during ESP32 Wi-Fi bursts:
     $$P_{\text{LDO}} = (V_{\text{BATT}} - V_{\text{3.3V}}) \times I_{\text{load}} = (7.4\text{V} - 3.3\text{V}) \times 0.50\text{A} = 2.05\text{W} \quad (\text{Peak: } 2.55\text{W at } 8.4\text{V})$$
   - Thermal resistance of SOT-223 on standard FR4 copper plane is $\theta_{JA} \approx 65^\circ\text{C/W}$. Temperature rise:
     $$\Delta T = 2.05\text{W} \times 65^\circ\text{C/W} = 133.25^\circ\text{C}$$
   - *Result*: The LDO rapidly exceeds its maximum junction temperature ($125^\circ\text{C}$), enters internal thermal shutdown, drops the $3.3\text{V}$ rail to brownout levels ($<2.7\text{V}$), and causes continuous, irrecoverable STM32 hardware resets while racing!
3. **Board Real-Estate & RF EMI Contamination**:
   - Footprint dimensions: $18.0\text{ mm} \times 25.5\text{ mm}$ ($459\text{ mm}^2$).
   - RF Keep-out: Requires an additional $15\text{ mm} \times 10\text{ mm}$ zone cleared of all copper on all PCB layers beneath the antenna. On a compact $76\text{ mm} \times 94\text{ mm}$ board, this consumes over **$15\%$ of total routing area**.
   - RF bursts at $2.4\text{ GHz}$ couple directly into high-impedance phototransistor collector nodes (`Q501`-`Q506`) and long ADC routing tracks, producing spurious voltage spikes that masquerade as false wall detections.
4. **Boot Pin & Strapping Vulnerabilities**:
   - The ESP32-S3 features delicate strapping pins (`GPIO0`, `GPIO45`, `GPIO46`). Any residual voltage during power transients can latch the device into ROM download mode, preventing system startup.

#### 2.1.2. Module 2: 0.96" I2C OLED Display (`J302`, SSD1306)
1. **Contest & Operational Rationale**:
   - An OLED screen is completely unreadable when the robot maneuvers autonomously inside a $50\text{ mm}$ walled maze at velocities between $1.5\text{ m/s}$ and $3.5\text{ m/s}$.
   - All critical pre-run configuration (maze selection, gyro bias status, battery charge) can be unambiguously communicated via a deterministic baseline of **2 multi-color LEDs and 1 piezo buzzer**.
2. **Mechanical Fragility**:
   - The SSD1306 display consists of a raw $0.7\text{ mm}$ thick glass substrate connected by a flexible polyimide ribbon cable.
   - Micromouse robots frequently encounter high-speed decelerations and wall collisions during diagonal sprints ($>3\text{G}$ shocks). Impact shocks crack the glass substrate instantly, causing open-circuits or shorting the $3.3\text{V}$ power bus.
3. **I2C Bus Contention & Latency Bottlenecks**:
   - The reference schematic routes the OLED connector `J302` directly to the same I2C bus (`I2C1_SDA`, `I2C1_SCK`) shared with the IMU!
   - Updating a $128 \times 64$ monochrome display requires transferring $1024\text{ bytes}$ of framebuffer data plus command bytes ($\approx 1100\text{ bytes} = 9900\text{ bits}$).
   - Over standard Fast-Mode I2C ($400\text{ kHz}$), a single screen refresh requires:
     $$T_{\text{frame}} \approx \frac{9900\text{ bits}}{400\text{ kbit/s}} \approx 24.75\text{ ms}$$
   - *Catastrophic Timing Impact*: The robot's inner PID control loop and gyro angular rate integration must run at **$1.0\text{ kHz}$ ($1.0\text{ ms}$ period)**. Blocking the I2C bus for $\approx 25\text{ ms}$ starves the PID loop of IMU heading updates for 25 consecutive execution cycles, causing immediate loss of trajectory stability and wall collisions!
4. **Current Consumption**:
   - The SSD1306 internal charge pump and OLED emissive matrix draw **$20\text{ mA}$ to $40\text{ mA}$** continuously, adding unnecessary quiescent heat load to the 3.3V rail.

#### 2.1.3. Module 3: BNO055 9-DOF IMU (`J601`)
1. **Magnetic Distortions in Micromouse Environment**:
   - The BNO055 integrates a 3-axis triaxial magnetometer for absolute heading referencing.
   - However, inside a Micromouse:
     - Two Micro DC N20 motors draw up to **$3.2\text{ A}$ stall current**, generating massive, dynamic electromagnetic field transients ($B \propto I$).
     - The motor gearboxes contain ferromagnetic steel gears.
     - The magnetic wheel encoders utilize diametrically magnetized neodymium disc rings rotating directly adjacent to the chassis.
   - *Result*: The BNO055 internal sensor fusion algorithm (running on an internal ARM Cortex-M0) experiences catastrophic magnetic heading divergence, causing false gyro bias compensation and erratic steering maneuvers.
2. **Silicon Errata & Fatal I2C Clock Stretching**:
   - The BNO055 internal microcontroller executes background fusion algorithms that periodically halt I2C communications by pulling the SCL clock line low (**I2C clock stretching for up to $450\text{ µs}$**).
   - *STM32 Hardware Bug*: The hardware I2C peripheral on STM32F103 and STM32F405 microcontrollers has well-documented silicon errata regarding multi-master/clock-stretching timing. Unexpected clock stretching triggers permanent bus lockups where the STM32 `BUSY` flag locks high, requiring a full hardware reset.
3. **Economic & Procurement Constraints**:
   - The BNO055 IC is priced between **$10.00\text{ and } $18.00\text{ USD}$** per unit.
   - For a student team adhering to the VNU-UET target budget of $<250.000\text{ VND}$ ($\approx \$10.00\text{ USD}$ total robot BOM), a single BNO055 exceeds the entire project bill of materials!

---

## 3. Hardened Minimal Hardware Specifications

### 3.1. Subsystem 1: Hardened IMU Architecture (MPU-6050 / ICM Series)

#### 3.1.1. Physical SMD Integration
- Eliminate through-hole pin header sockets `J601` (8-pin) and `J602` (5-pin). Sockets vibrate loose, introduce contact resistance, and add $10\text{ mm}$ of vertical height.
- Integrate a surface-mount **InvenSense MPU-6050** (or pin-compatible TDK InvenSense ICM-20600 / ICM-42605 / ICM-42688-P) directly onto the primary PCB in a **QFN-24 ($4 \times 4 \times 0.9\text{ mm}$)** package.
- Position the IMU at the exact geometrical midpoint between the two drive wheels to align the Z-axis yaw gyroscope with the robot's physical center of rotation.

#### 3.1.2. Exact Decoupling Pinout Specification
Decoupling capacitors must adhere strictly to the InvenSense manufacturer silicon specifications. Any deviation causes severe internal failure:

```
                    MPU-6050 HARDENED PINOUT & DECOUPLING
                           +-------------------+
            +3.3V ---------| 13  VDD           |
            [100nF + 10uF] |                   |
            +3.3V ---------| 8   VLOGIC        |
            [100nF]        |                   |
            GND -----------| 18  GND           |
                           |                   |
   (CRITICAL INTERNAL LDO) |                   |
            GND ---||------| 10  REGOUT        |
                 100nF     |                   |
                           |                   |
   (CRITICAL CHARGE PUMP)  |                   |
            GND ---||------| 20  CPOUT         |
                 2.2nF     |                   |
                           |                   |
            STM32 PB6 -----| 23  SCL           |---[ 2.2k Pullup ]--- +3.3V
            STM32 PB7 -----| 24  SDA           |---[ 2.2k Pullup ]--- +3.3V
            STM32 PA15 ----| 12  INT           |
                           +-------------------+
```

1. **Pin 10 (`REGOUT`) Decoupling**:
   - **Required Value**: Exactly **$100\text{ nF} \pm 10\%$ ($0.1\text{ µF}$)**, ceramic X7R, voltage rating $\ge 10\text{V}$, package 0603 or 0402.
   - **Function**: Stabilizes the internal $1.8\text{V}$ low-dropout linear regulator feeding the digital processing core and ADC converters.
   - **Failure Analysis if Miswired**: Installing a smaller capacitor (e.g. $2.2\text{ nF}$) causes the internal LDO control loop to oscillate, inducing brownout resets of the internal registers and sporadic I2C NACK responses. Installing $>1\text{ µF}$ causes excessive power-up slew latency, resulting in initialization timeouts.
2. **Pin 20 (`CPOUT`) Decoupling**:
   - **Required Value**: Exactly **$2.2\text{ nF} \pm 10\%$ ($2200\text{ pF}$)**, ceramic X7R/C0G, voltage rating $\ge 50\text{V}$, package 0603.
   - **Function**: Serves as the reservoir tank capacitor for the internal high-frequency charge pump that generates the high bias voltage required for electrostatic MEMS sensing elements.
   - **Failure Analysis if Miswired**: Swapping Pin 10 and Pin 20 (placing $100\text{ nF}$ on `CPOUT` and $2.2\text{ nF}$ on `REGOUT`) is a fatal design bug:
     - The $100\text{ nF}$ cap overloads the charge pump oscillator, collapsing the high-voltage MEMS bias generator. The sensor registers will read zero angular rate even during violent spins!
3. **Pin 13 (`VDD`) & Pin 8 (`VLOGIC`) Decoupling**:
   - `VDD` (Pin 13): $100\text{ nF}$ ceramic capacitor placed $\le 2.0\text{ mm}$ from pin, paralleled with a $10\text{ µF}$ bulk ceramic capacitor.
   - `VLOGIC` (Pin 8): $100\text{ nF}$ ceramic capacitor placed immediately adjacent to pin.
4. **Mandatory On-Board I2C Pull-Up Resistors**:
   - In the reference design, no pull-ups existed on the PCB.
   - Redesign mandate: Install dedicated **$2.2\text{ k}\Omega$ (or $4.7\text{ k}\Omega$) $1\%$ precision resistors** on `I2C1_SCL` and `I2C1_SDA` pulled up directly to $+3.3\text{V}$.

#### 3.1.3. Firmware I2C Bus Recovery Routine
To prevent CPU freeze when motor commutation spikes disrupt I2C clocking:
- **Condition**: During startup or runtime, if the IMU holds `SDA` low (`GPIO_PIN_RESET`) for $>5\text{ ms}$, the hardware peripheral will lock.
- **Recovery Sequence**:
  1. De-initialize the STM32 I2C peripheral (`HAL_I2C_DeInit`).
  2. Reconfigure `SCL` and `SDA` pins as GPIO Open-Drain Output with internal pull-up enabled.
  3. Ensure `SDA` is set high (floating).
  4. Generate **9 successive clock pulses on `SCL`** at $\approx 100\text{ kHz}$ (toggle low for $5\text{ µs}$, high for $5\text{ µs}$). This clocks out any incomplete 8-bit byte stuck in the IMU output shift register until the IMU releases `SDA`.
  5. Generate an explicit I2C **STOP condition**: pull `SDA` low while `SCL` is low, release `SCL` high, then release `SDA` high.
  6. Re-initialize the STM32 hardware I2C peripheral (`HAL_I2C_Init`).

---

### 3.2. Subsystem 2: LiPo Battery Bay Safety & Thermal Architecture

```
        BATTERY BAY MECHANICAL & THERMAL ISOLATION STACK-UP
   +---------------------------------------------------------------+
   |            2S LiPo Soft Pouch (7.4V 450mAh 25C)               |
   +---------------------------------------------------------------+
   |    Non-conductive Silicone / High-Density Foam Pad (0.5mm)    |
   +---------------------------------------------------------------+
   |        Solid FR4 / 3D-Printed Isolation Deck (1.5mm)          |
   |              (NO Through-Hole Leads, NO Vias)                 |
   +---------------------------------------------------------------+
   |==================== AIR GAP (>= 2.0mm) =======================|
   +---------------------------------------------------------------+
   | Top Layer PCB Traces & Low-Profile SMD Components             |
   | (Discrete N-MOSFETs DMG2302UK, P < 45mW, T <= 35°C)           |
   +---------------------------------------------------------------+
```

#### 3.2.1. 2S LiPo Pouch Characteristics & Vulnerabilities
- **Battery Configuration**: 2S1P Lithium Polymer soft pouch, $7.4\text{V}$ nominal, $8.4\text{V}$ maximum charge, $300\text{ mAh}$ to $450\text{ mAh}$, $25\text{C}-45\text{C}$ continuous discharge rating.
- **Pouch Vulnerability**: Unlike cylindrical 18650 steel-cased cells, LiPo pouches are encased in a thin ($<0.1\text{ mm}$) aluminum-plastic laminate envelope. Any sharp mechanical contact (such as a clipped through-hole resistor leg, pin header stub, or solder burr) will pierce the separator, causing an internal short circuit that triggers exothermic thermal runaway ($>500^\circ\text{C}$), toxic gas venting, and violent combustion!

#### 3.2.2. Mechanical Clearance & Isolation Deck Specification
- **Clearance Rule**: A minimum **physical standoff of $\ge 2.0\text{ mm}$** must be maintained between the soft battery pouch and any PCB surface, solder joint, active component, or test point.
- **Mechanical Isolation Deck Design**:
  - A custom 3D-printed (PETG / ABS) or secondary FR4 mezzanine deck must be mounted above the PCB chassis on brass or nylon standoffs ($H \ge 3.5\text{ mm}$).
  - The deck surface contacting the battery must be completely smooth, planar, and free of apertures.
  - A $0.5\text{ mm}$ vibration-damping, non-conductive silicone or EVA foam cushion must line the tray base.
  - The battery must be mechanically constrained using a dual Velcro strap or elastic TPU retention band to prevent any sliding under $>2\text{G}$ lateral cornering accelerations.

#### 3.2.3. Thermal Mitigation of IR Pulse Driver
- **Baseline Audit Finding**: In the reference PCB (`Micromouse.kicad_pcb`), `IC501` (ULN2003ADR Darlington transistor array, SOIC-16) is placed at coordinate $(186.2, -94.6)$ on the top layer, situated immediately under the battery bay footprint!
- **Darlington Heat Analysis**:
  - The ULN2003ADR has a collector-emitter saturation voltage of $V_{CE(sat)} \approx 1.1\text{V}$ to $1.3\text{V}$.
  - Under a $1.0\text{A}$ pulsed load (6 IR emitters pulsed at $\approx 160\text{ mA}$ each), instantaneous power dissipation is:
    $$P_{\text{pulse}} = V_{CE(sat)} \times I_{\text{peak}} = 1.2\text{V} \times 1.0\text{A} = 1.20\text{W}$$
  - With continuous pulsing during exploration runs, the SOIC-16 package surface temperature rapidly exceeds $65^\circ\text{C}-75^\circ\text{C}$, radiating heat directly into the adjacent battery pouch!
- **Thermal Rule & Acceptance Threshold**: Thermal dissipation from the IR pulse driver must **not elevate the battery pouch temperature above $40.0^\circ\text{C}$** under continuous $1\text{A}$ pulsed operation (ambient $25^\circ\text{C}$).
- **Hardened Redesign Fix**:
  1. *Replace Darlington with Logic-Level MOSFETs*: Replace the bipolar ULN2003 with discrete ultra-low $R_{DS(on)}$ N-channel MOSFETs (e.g. **DMG2302UK** in SOT-23, $R_{DS(on)} \le 45\text{ m}\Omega$ at $V_{GS} = 2.5\text{V}$, or dual DMN2050UV6).
  2. *Power Dissipation Calculation*:
     $$P_{\text{MOSFET}} = I_{\text{peak}}^2 \times R_{DS(on)} = (1.0\text{A})^2 \times 0.045\Omega = 45\text{ mW peak}$$
     At a $10\%$ pulse duty cycle, average dissipation is:
     $$P_{\text{avg}} = 45\text{ mW} \times 0.10 = 4.5\text{ mW}$$
     *Result*: Dissipation drops by **$99.6\%$** (from $1200\text{ mW}$ to $4.5\text{ mW}$), operating at ambient temperature ($<30^\circ\text{C}$) and eliminating all thermal risk to the battery pouch!
  3. *Relocation*: Move all emitter switching devices forward toward the front sensor array, completely outside the battery bay perimeter.

#### 3.2.4. Battery Monitoring & Undervoltage Brownout Protection
- **Voltage Divider Topology**:
  - High-side resistor $R_{205} = 82\text{ k}\Omega \pm 1\%$ (or $10\text{ k}\Omega \pm 1\%$).
  - Low-side resistor $R_{206} = 51\text{ k}\Omega \pm 1\%$ (or $10\text{ k}\Omega \pm 1\%$).
  - Filter capacitor $C_{206} = 100\text{ nF}$ in parallel with $R_{206}$ to eliminate motor switching ripple.
  - Divided ratio: $K = 51 / (82 + 51) = 0.3834$.
  - At full charge ($8.4\text{V}$), $V_{\text{ADC}} = 8.4 \times 0.3834 = 3.22\text{V}$ (safely within STM32 $3.3\text{V}$ ADC range).
- **Firmware Protection Thresholds**:
  - **Warning Alert Level**: $V_{\text{cell}} \le 3.50\text{V}$ ($V_{\text{pack}} \le 7.00\text{V}$). Orange LED pulses, buzzer emits warning chirp.
  - **Emergency Motor Cutoff**: $V_{\text{cell}} \le 3.30\text{V}$ ($V_{\text{pack}} \le 6.60\text{V}$). Software instantly drives motor driver inputs low (`AIN1=AIN2=BIN1=BIN2=0`) and sets `STBY=0` (standby), cutting all motor current.
  - **Deep Sleep Emergency Shutdown**: $V_{\text{cell}} \le 3.20\text{V}$ ($V_{\text{pack}} \le 6.40\text{V}$). System enters STM32 Standby/Stop mode to prevent cell reversal, swelling, or permanent capacity destruction.

---

### 3.3. Subsystem 3: Deterministic HMI Baseline

```
+-------------------------------------------------------------------------------+
|                            HARDENED HMI INTERFACE                             |
+-------------------------------------------------------------------------------+
|  INPUTS:                                                                      |
|  - PB_MODE  (PC14 / PA11): Mode Selection Button (Debounced 100nF + 10k PU)   |
|  - PB_START (PC15 / PA12): Start / Gyro Calibration Button (Debounced)        |
|                                                                               |
|  OUTPUTS:                                                                     |
|  - LED_STATUS (PC13): Green/Blue (1Hz Blink = Run; Solid = Calibrating)       |
|  - LED_MODE   (PB5):  Orange/Red (Blink count = Mode 1-4; Fast Strobe = Err)  |
|  - BUZZER     (PB4):  Piezo Transducer via NPN Transistor (Audio Confirmation)|
+-------------------------------------------------------------------------------+
```

#### 3.3.1. Minimum Visual & Acoustic Hardware Baseline
1. **Status LED (Heartbeat / Health)**:
   - Green or Blue SMD 0603 LED (`LED_STATUS`), driven via $1\text{ k}\Omega$ resistor from STM32 GPIO (e.g. `PC13`).
   - Normal operation: $1\text{ Hz}$ heartbeat flash.
   - Gyro calibration: Solid ON for the entire calibration duration.
2. **Mode / Fault LED**:
   - Orange or Red SMD 0603 LED (`LED_MODE`), driven via $1\text{ k}\Omega$ resistor (e.g. `PB5`).
   - Mode display: Blinks $N$ times corresponding to selected operating mode (Mode 1 to 4).
   - Fault status: Continuous fast strobe ($10\text{ Hz}$) indicates low battery ($<6.6\text{V}$) or IMU failure.
3. **Piezo Acoustic Buzzer**:
   - Compact $9 \times 9\text{ mm}$ or $8.5 \times 8.5\text{ mm}$ SMD/through-hole magnetic/piezo sounder driven by a general-purpose NPN transistor (e.g. MMBT3904) or directly from a hardware timer PWM channel (e.g. `TIM2_CH2` / `PB4` or `TIM4`).
   - Acoustic signals:
     - Short click ($2\text{ kHz}$, $20\text{ ms}$): Tactile button feedback.
     - Ascending melody ($1\text{ kHz} \to 2\text{ kHz} \to 4\text{ kHz}$): Gyro zero-rate calibration successful.
     - Descending siren ($4\text{ kHz} \to 1\text{ kHz}$): Low battery warning / emergency motor halt.
     - Victory fanfare: Maze goal cell reached.

#### 3.3.2. Mode Selection & Stationary Gyro Calibration Procedure
- **Tactile Inputs**: Two tactile pushbuttons (`SW_MODE` and `SW_START`) with hardware RC debounce ($10\text{ k}\Omega$ pull-up + $100\text{ nF}$ ceramic capacitor to GND).
- **Mode Roster**:
  - **Mode 1**: Basic Left/Right Wall Follower (initial track testing).
  - **Mode 2**: Full Maze Exploration (Flood Fill search run, mapping unknown cells).
  - **Mode 3**: Speed Sprint Run (diagonal fast run using pre-computed shortest path).
  - **Mode 4**: Hardware Diagnostics (optical sensor raw ADC and encoder stream via UART).
- **Zero-Rate Stationary Gyro Calibration Sequence**:
  ```
  [Robot placed stationary in Start Cell]
               |
  [User presses SW_START]
               |
  [Buzzer emits 2 short beeps; LED_STATUS illuminates SOLID]
               |
  [Dwell 1.0s (ensure all hand vibrations and chassis oscillations damp out)]
               |
  [STM32 acquires N = 1000 consecutive gyro Z-axis samples via I2C at 1kHz]
               |
  [Calculate Mean Zero-Rate Bias: omega_bias = sum(sample) / 1000]
               |
  [Validate Noise Variance: if variance > threshold -> Abort (Chassis moved!)]
               |
  [Store omega_bias in RAM / Flash; LED_STATUS resumes 1Hz blink]
               |
  [Buzzer plays ascending confirmation melody; 3-second countdown to motor start]
  ```

---

### 3.4. Subsystem 4: Deterministic Telemetry Architecture

```
                       HARDENED TELEMETRY CHANNELS
   +-----------------------------------------------------------------+
   |                          STM32 MCU                              |
   +------------------------------+----------------------------------+
                                  | USART1 (PA9-TX, PA10-RX)
                                  v
                    +-----------------------------+
                    | Shared High-Speed UART Bus  |
                    +--------------+--------------+
                                   |
         +-------------------------+-------------------------+
         |                                                   |
         v                                                   v
   +-----------------------------+             +-----------------------------+
   |  PRIMARY WIRED INTERFACE    |             |  OPTIONAL DETACHABLE BT     |
   |  - USB-C Receptacle         |             |  - 4-Pin 2.54mm Header      |
   |  - USB-UART Bridge / ESD    |             |  - Plug-in HC-05 / JDY-31   |
   |  - Deterministic 921600baud |             |  - USED ONLY IN BENCH LAB   |
   |  - 100% Noise Immune        |             |  - DETACHED FOR CONTEST     |
   +-----------------------------+             +-----------------------------+
```

1. **Primary Wired Telemetry (USB / UART)**:
   - Dedicated USB-C receptacle (`J202`) with rail ESD clamp protection (`U201`, USBLC6-2SC6).
   - High-speed UART routed to hardware `USART1` (`PA9` TX, `PA10` RX) operating at **$115200\text{ baud}$ to $921600\text{ baud}$**.
   - Serves as the primary deterministic logging interface for motor step responses, PID step responses, and IR sensor calibration curves with zero packet drop and zero RF interference.
2. **Optional Detachable Bluetooth Sub-Module**:
   - Implemented as a simple **4-pin keyed female socket header** ($+3.3\text{V}$, GND, RX, TX) accepting a commercial miniature Bluetooth module (HC-05, JDY-31, or HM-10).
   - *Operational Protocol*:
     - **Laboratory & Bench Tuning**: Bluetooth module is plugged into the socket. Engineers wirelessly stream live telemetry to a tablet or PC plotting utility.
     - **Official Contest Staging**: Prior to placing the robot in the official contest starting cell, the operator **physically unplugs and detaches the Bluetooth module**.
     - *Result*: Zero RF transmission risk (100% contest rule compliance), zero standby power draw on the 3.3V LDO, and an immediate $4.5\text{ g}$ reduction in payload weight!

---

## 4. Bill of Materials (BOM) Procurement & SMT Assembly Criteria

All selected components must meet strict industrial manufacturing and student budget criteria:
1. **Lifecycle Status**: Must be classified as **Active, In-Production, Non-EOL (End-of-Life)** with high stock availability on global distributors (LCSC Electronics, JLCPCB SMT Parts Library, DigiKey, Mouser).
2. **SMT Assembly Class**: Selected components must be categorized under the **JLCPCB Basic Components** or **Preferred Extended Components** library to eliminate costly SMT reel feeder setup surcharges ($<\$3.00\text{ USD}$ per extended type).
3. **Passive Sizing**: Standardize all passive resistors and capacitors to **0603 ($1608\text{ Metric}$)** or **0805 ($2012\text{ Metric}$)** packages. Avoid 0402 where possible to facilitate rapid student hand-inspection, probe rework, and avoid component tombstoning during reflow.
4. **Target Budget Ceiling**: Total robot BOM cost (batch of 5 units) must remain under **$250.000\text{ VND} - 350.000\text{ VND}$ ($\approx \$10.00 - \$14.00\text{ USD}$)** per robot.

### 4.1. Certified BOM Component Selection Matrix

| Subsystem | Part Value / Description | Manufacturer Part # | Package / Footprint | JLCPCB / LCSC ID | Lifecycle Status | Technical Role & Justification |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **MCU** | STM32 ARM Cortex-M4 168MHz 512KB | `STM32F405RGT6` (or `STM32F103C8T6`) | LQFP-64 (10x10mm) | `C15742` (`C8734`) | Active | Main controller, floating point unit, hardware timers for PWM and encoders. |
| **IMU** | 6-Axis MotionTracking (Gyro + Accel) | `MPU-6050` (or `ICM-42688-P`) | QFN-24 (4x4mm) | `C24112` (`C2837691`) | Active | Core inertial yaw rate and forward acceleration sensing. |
| **Motor Driver** | Dual H-Bridge Driver IC, Peak 3.2A | `TB6612FNG,C,8,EL` | SSOP-24 (0.65mm) | `C85489` | Active | Drives 2x N20 motors via 20kHz PWM; low on-resistance MOSFET bridge. |
| **LDO Regulator**| 3.3V Low-Dropout Regulator, 1.2A | `AMS1117-3.3` / `LDL1117S33R` | SOT-223-3 | `C6186` / `C136323` | Active | Supplies stable 3.3V to MCU, IMU, and sensor pull-ups. |
| **IR Pulse Switch**| N-Channel MOSFET 20V 2.8A ($45\text{m}\Omega$) | `DMG2302UK-7` / `SI2302CDS` | SOT-23 | `C12762` / `C20917` | Active | High-efficiency 1A pulsed driver for 6-channel IR array ($P < 45\text{mW}$). |
| **IR Emitters** | 940nm High-Power Infrared Emitter | `SFH 4550` (or `Everlight IR333C`) | 3mm T-1 / SMD Radial | `C116773` | Active | Narrow optical beam angle ($\pm 3^\circ$), high radiant intensity. |
| **IR Receivers**| NPN Phototransistor w/ Daylight Filter| `SFH 300 FA` / `Everlight PT204-6B`| 3mm T-1 Black Epoxy | `C116776` / `C92131` | Active | Peak sensitivity at 940nm; blocks visible ambient daylight and classroom lighting. |
| **ESD Protection**| 4-Channel Low-Capacitance TVS Array | `USBLC6-2SC6` | SOT-23-6 | `C7519` | Active | High-speed ESD suppression on USB D+/D- lines. |
| **Reverse Diode**| P-Channel MOSFET Reverse Polarity | `AO3401A` | SOT-23 | `C15127` | Active | Low-loss battery reverse insertion protection ($V_{\text{drop}} < 0.05\text{V}$). |
| **Crystal** | 16.000MHz Fundamental Crystal $\pm 10\text{ppm}$ | `X322516MLB4SI` | SMD 3225-4P | `C13738` | Active | Master clock reference for STM32 PLL. |
| **Decoupling C1** | 100nF (0.1µF) 50V X7R Ceramic | Standard Multilayer | 0603 | `C14663` | Active (Basic) | MCU VDD, IMU REGOUT (Pin 10), LDO output filter. |
| **Decoupling C2** | 2.2nF (2200pF) 50V X7R Ceramic | Standard Multilayer | 0603 | `C12530` | Active (Basic) | IMU CPOUT (Pin 20) charge pump reservoir capacitor. |
| **Bulk Cap** | 10µF 16V X5R Ceramic | Standard Multilayer | 0805 | `C15850` | Active (Basic) | Power rail bulk bypass at motor driver and battery input. |
| **Electrolytic** | 220µF 16V Low-ESR Solid Aluminum | Aluminum SMD 6.3x5.4mm | SMD D6.3mm | `C134444` | Active | Absorbs inductive motor flyback surges and prevents brownout. |
| **Buzzer** | 4kHz Magnetic Transducer / Piezo 3.6V | `MLT-8530` / `SMD-9032` | SMD 8.5x8.5mm | `C96395` | Active | Auditory state feedback and calibration signaling. |
| **Battery Conn**| High-Current DC Connector Male | `Amass XT30U-M` | 2-Pin THT | `C967228` | Active | Secure, low-resistance battery connection. |

---

## 5. Verification & Acceptance Criteria Mapping

To guarantee absolute compliance with the mandate established in `ORIGINAL_REQUEST.md`, this matrix maps every technical requirement and acceptance criterion against its verification protocol, pass/fail threshold, and responsible milestone:

```
+-------------------------------------------------------------------------------+
|                       QA AUDIT VERIFICATION MATRIX                            |
+---------+----------------------------+-----------------------+----------------+
| REQ ID  | CRITERION DESCRIPTION      | PASS / FAIL THRESHOLD | AUDIT METHOD   |
+---------+----------------------------+-----------------------+----------------+
| R1.1    | LiPo Bay Mechanical Clear. | Air Gap >= 2.0 mm     | CAD 3D Check   |
| R1.2    | IR Driver Thermal Impact   | Pouch Temp <= 40.0°C  | Thermal Sim/IR |
| R1.3    | 6-Ch IR Noise Immunity     | 3-Layer Rejection     | Scope & ADC    |
| R2.1    | MPU-6050 Pin 10 Decoupling | REGOUT = 100nF exact  | Netlist & BOM  |
| R2.2    | MPU-6050 Pin 20 Decoupling | CPOUT = 2.2nF exact   | Netlist & BOM  |
| R2.3    | I2C Bus Lockup Recovery    | 9 SCL Pulses + STOP   | Logic Analyzer |
| R2.4    | Battery Brownout Cutoff    | Motors halt @ 6.6V    | DC Supply Test |
| R2.5    | HMI Baseline Implemented   | 2 LEDs + 1 Buzzer     | Functional Run |
| R3.1    | KiCad DRC & ERC Sign-Off   | 0 Violations, 0 Unconn| KiCad DRC CLI  |
| R3.2    | Master Pinout Allocation   | 0 Collision (TIM/DMA) | CubeMX Matrix  |
| R3.3    | Legacy Silkscreen Purged   | 0 "koNar" / "Adam"    | Text Grep Scan |
+---------+----------------------------+-----------------------+----------------+
```

### 5.1. Detailed Requirement Mapping & Verification Protocol

#### 5.1.1. Requirement Category R1: Pre-Redesign Baseline Audit
- **R1.1: Thermal & Mechanical Hazards at Battery Bay**:
  - *Audit Scope*: Verify `IC501` placement and mechanical clearance under battery bay.
  - *Pass/Fail Threshold*: Pouch must not sit directly on active silicon; air gap $\ge 2.0\text{ mm}$.
  - *Verification Tool*: KiCad 3D viewer, physical coordinate inspection of `positions.csv`.
- **R1.2: Optical Sensor Array Noise Vulnerability**:
  - *Audit Scope*: 6-channel IR array emitter/phototransistor bias circuits and optical shielding.
  - *Pass/Fail Threshold*: Must demonstrate 3-layer noise rejection: optical daylight filtering epoxy ($850-950\text{ nm}$), 3D-printed directional lens hood geometry, and synchronous differential firmware sampling ($\Delta V = V_{\text{on}} - V_{\text{off}}$).
- **R1.3: MCU Peripheral Collisions & I2C Bus Vulnerability**:
  - *Audit Scope*: Pin mapping of STM32 timers, ADC channels, DMA streams, and I2C pull-ups.
  - *Pass/Fail Threshold*: Complete absence of floating I2C buses, no DMA stream sharing conflicts between ADC1 and TIM timers.
- **R1.4: HMI & Brownout Deficits**:
  - *Audit Scope*: Inspect audio/visual feedback devices and low-voltage cutoff.
  - *Pass/Fail Threshold*: Zero-rate stationary calibration must be supported; battery monitoring must alert before cell voltage $<3.3\text{V}$.

#### 5.1.2. Requirement Category R2: Redesign Specification & Constraints Architecture
- **R2.1: Bloat Elimination**:
  - *Audit Scope*: Confirm complete removal of ESP32-S3 (`IC302`), OLED (`J302`), and BNO055 (`J601`).
  - *Pass/Fail Threshold*: 0 footprints on PCB, 0 symbols in schematic, 0 mA draw on 3.3V rail from eliminated modules.
- **R2.2: Hardened IMU Pinout & Bus Recovery**:
  - *Audit Scope*: Verify MPU-6050 schematic nets, decoupling capacitors, and recovery code.
  - *Pass/Fail Threshold*: Pin 10 `REGOUT` connected to $100\text{ nF}$ to GND; Pin 20 `CPOUT` connected to $2.2\text{ nF}$ to GND; on-board $2.2\text{ k}\Omega$ pull-ups to $+3.3\text{V}$; 9-pulse SCL recovery firmware routine present.
- **R2.3: Battery Isolation Deck & Thermal Standoff**:
  - *Audit Scope*: Physical mechanical CAD design of isolation spacer deck.
  - *Pass/Fail Threshold*: Mechanical clearance $\ge 2.0\text{ mm}$ between pouch and PCB; battery bay temperature $\le 40.0^\circ\text{C}$ under $1\text{A}$ pulsed load.
- **R2.4: Deterministic HMI & Detachable Telemetry**:
  - *Audit Scope*: Presence of 2 state LEDs, 1 buzzer, wired USB/UART, and detachable Bluetooth.
  - *Pass/Fail Threshold*: Audio feedback on state transitions, wired logging up to $921600\text{ baud}$, wireless module 100% detachable before contest entry.

#### 5.1.3. Requirement Category R3: Post-Redesign Verification & DRC Sign-Off
- **R3.1: Electrical & Design Rule Checks (ERC & DRC)**:
  - *Audit Scope*: Execute full automated KiCad DRC and ERC test suites.
  - *Pass/Fail Threshold*: **0 unconnected nets, 0 clearance violations, 0 short circuits, 0 unrouted nets**.
- **R3.2: Bill of Materials (BOM) Supply Chain Certification**:
  - *Audit Scope*: Cross-check all BOM parts against JLCPCB/LCSC in-stock database.
  - *Pass/Fail Threshold*: $100\%$ parts active, non-EOL, SMT compatible, total cost $<350.000\text{ VND}$.
- **R3.3: Master Pinout Collision Matrix**:
  - *Audit Scope*: Verify STM32 pinout table against timer channels, ADC triggers, and DMA channels.
  - *Pass/Fail Threshold*: Zero peripheral resource conflicts (e.g. `TIM3` allocated strictly to Left Encoder, `TIM4` strictly to Right Encoder, `TIM2` strictly to Motor PWM at $20\text{ kHz}$, `ADC1` with DMA for 6-channel IR sampling).
- **R3.4: Legacy Silkscreen Text Purge**:
  - *Audit Scope*: Search entire PCB layout and schematics for legacy strings.
  - *Pass/Fail Threshold*: Complete absence of `"koNar"`, `"Adam Iwachów"`, or Polish project strings; full replacement with official UET student team branding.

---

## 6. Actionable Recommendations for Downstream Worker & Milestone Teams

1. **For Milestone 1 (Baseline Audit Worker)**:
   - Use the coordinate map from `positions.csv` to document the exact physical conflict between `IC501` $(186.2, -94.6)$ and the battery bay envelope.
   - Trace the floating `I2C1_SDA` and `I2C1_SCK` nets to confirm the lack of pull-up resistors on the reference PCB.
2. **For Milestone 2 (Redesign Worker & Schematic Architect)**:
   - Delete schematic sheets / blocks for ESP32-S3, OLED, and BNO055.
   - Embed SMD MPU-6050 with Pin 10 ($100\text{ nF}$) and Pin 20 ($2.2\text{ nF}$) capacitors placed within $2.0\text{ mm}$ of the package.
   - Replace ULN2003ADR with DMG2302UK N-channel MOSFETs.
   - Add piezo buzzer circuit with MMBT3904 driver on an available timer/GPIO pin.
3. **For Milestone 3 (PCB Layout & DRC Worker)**:
   - Route $2.2\text{ k}\Omega$ pull-up resistors adjacent to the IMU.
   - Design the physical outline with width $\le 76\text{ mm}$ and track $\le 94\text{ mm}$.
   - Ensure the battery bay has a $\ge 2.0\text{ mm}$ clearance envelope and contains no vias or sharp component stubs.
   - Purge all legacy silkscreen strings and stamp official UET branding (`"UET MICROMOUSE - ROBOTICS LAB"`).
4. **For Forensic Auditor & Sentinel**:
   - Verify every checkmark against the quantitative criteria detailed in Section 5.1 before granting final victory sign-off.
