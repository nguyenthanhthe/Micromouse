# Micromouse ToF Sensor Array Engineering Specification

## 1. Overview & Architecture

The autonomous Micromouse robot utilizes an array of four **VL53L0X / VL53L1X Time-of-Flight (ToF) laser ranging sensors** arranged in a forward-facing chevron (`>`) configuration. Unlike legacy infrared intensity sensors (phototransistor emitter-receiver pairs) that suffer from ambient lighting sensitivity, surface color reflectiveness variations, and non-linear calibration curves, Time-of-Flight sensors emit eye-safe $940\text{ nm}$ VCSEL laser photons and measure absolute photon transit time to calculate physical distance with millimeter accuracy regardless of wall reflectance.

```
                                  Forward (+X)
                                       ▲
                                       │
                      [Wall Front-Left]│[Wall Front-Right]
                               \       │       /
                                \  30° │ 30°  /
                                 ▼     │     ▼
                        +──────────────┴──────────────+
                        │       Chevron Peak (Apex)   │
                        │                             │
    [J4: Left Outer]     │    [J3: Left]   [J5: Right] │     [J6: Right Outer]
     (-45° Chamfer)      │     (+15°)        (-15°)    │      (+45° Chamfer)
      ◄──────────────    │                             │     ──────────────►
                         │      LED1 LED2 LED3 LED4    │
                         │        (Notch Status)       │
                         │                             │
                         │   STM32F401RCT6 Black Pill  │
                         +─────────────────────────────+
```

---

## 2. Physical Breakout Module & Spatial Orientation

### 2.1. Sensor Breakout Module (`VL53L0/1XV2`)
The physical hardware incorporates standard purple `VL53L0/1XV2` breakout modules. Each breakout includes:
- **VL53L0X Laser Ranging IC:** $940\text{ nm}$ VCSEL emitter and SPAD array inside a black optical aperture window ($4.4 \times 2.4 \times 1.0\text{ mm}$).
- **On-board Low-Dropout Regulator (LDO):** Steps down $+3.3\text{V}$ system power to internal $2.8\text{V}$ core voltage.
- **Level Shifter Circuitry:** Bi-directional MOSFET level translation for `SCL`, `SDA`, `GPIO1`, and `XSHUT`.
- **Mounting Tabs:** Dual $M2$ mounting ears spaced $15.0\text{ mm}$ apart for rigid mechanical fixation into the 3D-printed chassis.

### 2.2. Outward-Facing Optical Rule
To accurately map maze corridors and detect dynamic obstacles, **the black optical sensor window MUST face directly outward into the ambient environment**.

When viewing the breakout board from the **front** (facing the black optical window):
- The 6-pin connector header is positioned at the **bottom edge**.
- The pinout sequence from **left to right** is strictly:

| Pin # | Silk Label | Signal Function | Electrical Type | Micromouse Connection | Description |
| :---: | :---: | :---: | :---: | :---: | :---: |
| **1** | `VIN` | Power Supply Input | Power In (+3.3V) | Clean `+3V3` Digital Rail | Primary power for sensor and internal LDO |
| **2** | `GND` | System Ground | Power In (0V) | Solid Reference Ground Plane | Return path for signals and VCSEL driver |
| **3** | `SCL` | I2C Bus Clock | Bi-directional Open-Drain | `I2C1_SCL` (STM32 PB6) | $400\text{ kHz}$ Fast-Mode I2C Clock |
| **4** | `SDA` | I2C Bus Data | Bi-directional Open-Drain | `I2C1_SDA` (STM32 PB7) | Serial Data line shared by all 4 sensors |
| **5** | `GPIO1` | Interrupt / Data Ready | Digital Output | **NC (No Connect)** | Active-low threshold interrupt (polled mode used) |
| **6** | `XSHUT` | Hardware Shutdown | Digital Input (Active Low) | `XSHUT_1..4` (STM32 PB12..PB15) | Hardware enable pin for dynamic I2C readdressing |

> [!CAUTION]
> **Pin Inversion Safety Prevention:**
> The breakout board silkscreen places `GPIO1` on Pin 5 and `XSHUT` on Pin 6. 
> Connecting an MCU output driver to Pin 5 (`GPIO1`) would cause pin driver contention against the sensor's internal output buffer. 
> Driving Pin 6 (`XSHUT`) correctly allows the STM32 to hold the chip in low-power shutdown ($< 5\mu\text{A}$) and sequence address assignments.

---

## 3. Geometric Placement & 3D Mechanical Integration

### 3.1. Chevron Layout Parameters
The PCB layout locates the four 1x6 female socket headers (`J3`, `J4`, `J5`, `J6`) along the forward perimeter:

```
PCB Coordinates Frame: Origin (100.0, 100.0), Robot Centerline Y = 140.75 mm
```

> [!IMPORTANT]
> **Designator-to-position reconciliation (October 1, 2026).**
> The table below predates the symmetrisation in
> `docs/COMPONENT_PLACEMENT_AND_COG_REVISION_PLAN.md` section 6, and the two
> documents assign the outer/centre roles to different designators. The
> placement plan's mapping is the one built, because it is the one whose
> coordinates were executed:
>
> | Designator | As built | XSHUT | Physically at |
> | :---: | :--- | :---: | :--- |
> | `J3` | Front-Left **Outer** | `XSHUT_1` | (176.0, 115.0) - left chamfer |
> | `J4` | Front-Left **Centre** | `XSHUT_2` | (182.0, 133.0) - inner |
> | `J5` | Front-Right **Centre** | `XSHUT_3` | (182.0, 148.5) - inner |
> | `J6` | Front-Right **Outer** | `XSHUT_4` | (176.0, 166.5) - right chamfer |
>
> The `XSHUT_1..4` binding above matches both the netlist and section 5.2, so
> the boot sequence and I2C address assignment are unaffected. Only the
> human-readable role names differ. **Before writing firmware that treats a
> specific sensor as the "centre" or "outer" one, reconcile this table with
> the placement plan** - either update this table, or swap the `J3`/`J4` and
> `J5`/`J6` designators in the schematic. The board's silkscreen labels each
> header by physical position (`ToF_FRONT_L_OUT`, `..._L_IN`, `..._R_IN`,
> `..._R_OUT`), matching the as-built column above.


| Header | Sensor Name | Center Position (X, Y) | Rotation Angle | Pin 1 (VIN) Coords | Pin 6 (XSHUT) Coords | Target Field of View |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **`J4`** | Front-Left Outer | `(178.0, 110.0)` | $-45.0^\circ$ (Chamfer) | `(173.5, 105.5)` | `(182.5, 114.5)` | Sweeps left diagonal wall & corridor entry |
| **`J3`** | Front-Left Center | `(185.0, 126.0)` | $+15.0^\circ$ (Forward-Left) | `(183.4, 119.9)` | `(186.6, 132.1)` | Front-left obstacle & corridor centering ($+15^\circ$) |
| **`J5`** | Front-Right Center | `(185.0, 146.0)` | $-15.0^\circ$ (Forward-Right) | `(186.6, 139.9)` | `(183.4, 152.1)` | Front-right obstacle & corridor centering ($-15^\circ$) |
| **`J6`** | Front-Right Outer | `(178.0, 165.0)` | $+45.0^\circ$ (Chamfer) | `(173.5, 169.5)` | `(182.5, 160.5)` | Sweeps right diagonal wall & corridor entry |

### 3.2. Geometric Symmetry & Optical Convergence
1. **Sweeping Coverage Arc:** 
   - The four sensors form a smooth $-45^\circ \to +15^\circ \to -15^\circ \to +45^\circ$ forward-scanning radar fan. **None of the sensors stand vertically ($0^\circ$)**.
   - The outer sensors `J4` and `J6` are mounted flush behind the $45^\circ$ corner chamfers of the chassis with $> 4.0\text{ mm}$ edge clearance, eliminating the risk of edge collisions while sweeping side corridor openings.
2. **Center Clearance & Headlights:**
   - The gap between `J3` and `J5` leaves room for the central status indicator cluster (`LED1`..`LED4`).
   - Two high-intensity SMD headlights (`LED5`, `LED6`) with series current limiters (`R20`, `R21`) illuminate the corner fields at $(187.5, 114.0)$ and $(187.5, 161.0)$.
3. **3D Printed Chassis Fixture:**
   - The custom U-shaped 3D-printed bracket (white PLA/PETG) snaps onto the robot chassis, interlocking with the M2 mounting tabs of the breakout boards.
   - The bracket fixes the outward angles at precisely $\pm 15.0^\circ$ (center sensors) and $\pm 45.0^\circ$ (chamfer sensors), locking the modules rigidly in place.

---

## 4. Electrical Circuit & Bus Design

### 4.1. Schematic Interconnect Diagram

```
                             +3.3V Digital Rail
                                    │
                  ┌─────────────────┴─────────────────┐
                  │                                   │
             [R5: 4.7k]                          [R6: 4.7k]
                  │                                   │
                  ├───────────── I2C1_SCL ────────────┤
                  │                                   │
                  │              I2C1_SDA ────────────┼─────────────┐
                  │                                   │             │
                  │             +3.3V                 │             │
                  │               │                   │             │
                  ▼               ▼                   ▼             ▼
          +───────────────+   [R13: 10k]      +───────────────+ [R14: 10k]
          │   ToF J3      │       │           │   ToF J4      │     │
          │ (Front-L Ctr) │       │           │ (Front-L Out) │     │
          │ 1: VIN ◄──────┼───────┘           │ 1: VIN ◄──────┼─────┘
          │ 2: GND        │                   │ 2: GND        │
          │ 3: SCL ◄──────┼───────────────────┤ 3: SCL ◄──────┤
          │ 4: SDA ◄──────┼───────────────────┤ 4: SDA ◄──────┤
          │ 5: GPIO1 (NC) │                   │ 5: GPIO1 (NC) │
          │ 6: XSHUT ◄────┼─── XSHUT_1 (PB12) │ 6: XSHUT ◄────┼─ XSHUT_2 (PB13)
          +───────────────+                   +───────────────+
                  ▲                                   ▲
                  │                                   │
             [C9: 100nF]                         [C10: 100nF]
                  │                                   │
                 GND                                 GND
```

### 4.2. Decoupling & Noise Immunity
- **Local Decoupling:** Every ToF header has an adjacent $100\text{ nF}$ 0603 X7R ceramic capacitor (`C9`, `C10`, `C11`, `C17`) placed within $2.0\text{ mm}$ of the `VIN` pad to buffer the pulsed current drawn by the internal VCSEL laser diode ($\approx 35\text{ mA}$ instantaneous current pulses).
- **Pull-Up Resistors:**
  - `I2C1_SCL` and `I2C1_SDA` are pulled up to `+3V3` via $4.7\text{k}\Omega$ resistors `R5` and `R6`.
  - `XSHUT_1`..`XSHUT_4` are pulled up to `+3V3` via individual $10\text{k}\Omega$ resistors `R13`..`R16`, ensuring reliable default-on states while allowing open-drain MCU pull-down.

---

## 5. Multi-Sensor Dynamic I2C Readdressing Protocol

All VL53L0X sensors power up with a hardcoded factory default I2C 7-bit slave address of **`0x29`**. Because all four sensors share the single hardware `I2C1` peripheral (`PB6`/`PB7`), powering them on simultaneously would cause an unrecoverable address bus conflict.

### 5.1. Boot Sequence Algorithm

```mermaid
sequenceDiagram
    autonumber
    participant MCU as STM32F103 (Firmware)
    participant J3 as ToF J3 (Front-L Ctr)
    participant J4 as ToF J4 (Front-L Out)
    participant J5 as ToF J5 (Front-R Ctr)
    participant J6 as ToF J6 (Front-R Out)

    Note over MCU,J6: Stage 1: Global Hardware Reset
    MCU->>J3: Assert XSHUT_1 LOW (Standby)
    MCU->>J4: Assert XSHUT_2 LOW (Standby)
    MCU->>J5: Assert XSHUT_3 LOW (Standby)
    MCU->>J6: Assert XSHUT_4 LOW (Standby)
    Note over J3,J6: All sensors unpowered / in hardware shutdown (< 5uA)

    Note over MCU,J3: Stage 2: Initialize Sensor 1
    MCU->>J3: Release XSHUT_1 HIGH
    Note over J3: Boots at default 0x29
    MCU->>J3: I2C Write to 0x29: Set Address = 0x30
    Note over J3: Sensor 1 now responds ONLY to 0x30

    Note over MCU,J4: Stage 3: Initialize Sensor 2
    MCU->>J4: Release XSHUT_2 HIGH
    Note over J4: Boots at default 0x29 (J3 ignores 0x29)
    MCU->>J4: I2C Write to 0x29: Set Address = 0x31
    Note over J4: Sensor 2 now responds ONLY to 0x31

    Note over MCU,J5: Stage 4: Initialize Sensor 3
    MCU->>J5: Release XSHUT_3 HIGH
    Note over J5: Boots at default 0x29
    MCU->>J5: I2C Write to 0x29: Set Address = 0x32
    Note over J5: Sensor 3 now responds ONLY to 0x32

    Note over MCU,J6: Stage 5: Initialize Sensor 4
    MCU->>J6: Release XSHUT_4 HIGH
    Note over J6: Boots at default 0x29
    MCU->>J6: I2C Write to 0x29: Set Address = 0x33
    Note over J6: Sensor 4 now responds ONLY to 0x33

    Note over MCU,J6: Stage 6: Continuous Measurement Mode Ready
```

### 5.2. I2C Bus Address Map

| Device Description | Designator | Hardware Net | Default Address | Assigned Runtime Address | Bus Speed |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Front-Left Center ToF** | `J3` | `XSHUT_1` | `0x29` | **`0x30`** | $400\text{ kHz}$ Fast-Mode |
| **Front-Left Outer ToF** | `J4` | `XSHUT_2` | `0x29` | **`0x31`** | $400\text{ kHz}$ Fast-Mode |
| **Front-Right Center ToF** | `J5` | `XSHUT_3` | `0x29` | **`0x32`** | $400\text{ kHz}$ Fast-Mode |
| **Front-Right Outer ToF** | `J6` | `XSHUT_4` | `0x29` | **`0x33`** | $400\text{ kHz}$ Fast-Mode |
| **MPU-6050 6-DoF IMU** | `U2` | AD0 tied to GND | `0x68` | **`0x68`** | $400\text{ kHz}$ Fast-Mode |

---

## 6. Silkscreen Legend & Net Parity Verification

Each header footprint on `F.SilkS` includes explicit pin indicators and orientation labels:
- **Pin 1 Indicator:** Marked with rectangular pad geometry and clear `VIN` legend.
- **Pin Sequence Legend:** `[VIN | GND | SCL | SDA | GP1 | XSH]` printed along each connector axis.
- **Orientation Check:**
  - For `J3` ($+30.0^\circ$): `VIN` is at the outer corner, `XSH` is at the chevron apex.
  - For `J5` ($+150.0^\circ$): `VIN` is at the outer corner, `XSH` is at the chevron apex.
  - For `J4` ($0.0^\circ$): `VIN` is at the top pad, `XSH` is at the bottom pad.
  - For `J6` ($180.0^\circ$): `VIN` is at the bottom pad, `XSH` is at the top pad.
- **Netlist Verification:** All four headers pass $100\%$ net-silk parity verification with zero DRC violations.
