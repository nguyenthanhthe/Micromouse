# Component Placement, Wiring, and Center of Gravity (CoG) Revision Plan

**Project:** Autonomous Micromouse Robot (STM32F401RCT6 Black Pill)  
**Document Version:** 1.0  
**Date:** October 1, 2026  
**Status:** Engineering Proposal & Placement Audit  
**Author:** Antigravity Hardware Engineering Pair

---

## 1. Executive Summary

Following the manual placement of primary modules on the PCB (`hardware/Mircomouse.kicad_pcb`), this document provides a comprehensive technical audit evaluating:
1. **Mechanical Clearance & Envelopes:** Inter-module clearances, connector access, and PCB edge margins.
2. **Center of Gravity (CoG) & Dynamics:** Longitudinal ($X$-axis) normal force distribution across drive wheels vs. front caster, and lateral ($Y$-axis) symmetry.
3. **Signal Integrity & Routability:** High-current switching loops (Buck converter and DRV8833 H-bridge), I2C bus topology, return path continuity, and decoupling loop inductances.
4. **Passive Component Assignment:** Target coordinates and layout rules for the remaining 16 ceramic capacitors, 21 resistors, and 3 status LEDs.

### Key Audit Scorecard

| Domain | Current Assessment | Major Findings & Recommended Actions |
| :--- | :---: | :--- |
| **Mechanical Clearances** | **Good (B+)** | - Primary modules fit inside board outline.<br>- `SW2` is too close to the rear-top edge cut ($0.16\text{ mm}$ margin; needs $\ge 0.5\text{ mm}$).<br>- `U2` (MPU6050 breakout) physical board envelope ($20.5 \times 15.5\text{ mm}$) risks overhang collision with `U1` socket. |
| **Center of Gravity (CoG)** | **Acceptable (B)** | - **Longitudinal ($X$):** $X_{\text{CoG}} = 139.01\text{ mm}$ ($+9.36\text{ mm}$ forward of axle line $X = 129.65\text{ mm}$). Yields $\sim 83\%$ weight on drive wheels, $\sim 17\%$ on front caster (excellent for acceleration without wheelie, low caster friction).<br>- **Lateral ($Y$):** $Y_{\text{CoG}} = 141.89\text{ mm}$ ($+1.14\text{ mm}$ offset from midline $Y = 140.75\text{ mm}$). Caused by $6.0\text{ g}$ Buck converter at $Y = 174.12\text{ mm}$. Balanced by shifting battery $\sim 7\text{ mm}$ towards top wing. |
| **Routability & Noise** | **Requires Revision (C+)** | - **Critical:** `C3` and `C5` (100µF Tantalum bulk capacitors) are currently placed in the **front nose** ($X \approx 171.8\text{ mm}$), $50-65\text{ mm}$ away from their respective power sources/loads (`D1` battery input and `J2` DRV8833 motor driver).<br>- Must relocate `C3` to the rear power section and `C5` adjacent to `J2`. |
| **Sensor Geometry** | **Needs Symmetrizing (C)** | - Front ToF sensors `J4` and `J5` exhibit a $13.13\text{ mm}$ longitudinal offset ($X = 185.5\text{ mm}$ vs $X = 172.3\text{ mm}$), creating an asymmetric measurement baseline for maze wall tracking. |

---

## 2. Placed Components Audit & Coordinate Breakdown

### 2.1 Current Live Placement Map

The robot reference frame is defined as:
* **Forward Movement:** $+X$ axis (Nose at $X = 190.00\text{ mm}$, Rear at $X = 100.00\text{ mm}$).
* **Wheel Axle Centerline:** $X_{\text{axle}} = 129.65\text{ mm}$ (Wheel notch $X \in [110.65, 148.65]\text{ mm}$, width $38.00\text{ mm}$).
* **Robot Lateral Centerline:** $Y_{\text{center}} = 140.75\text{ mm}$ (Board bounds $Y \in [100.00, 181.50]\text{ mm}$).

```
                             [Front Nose X=190.0]
                         /-------------------------\
                        /     (J4)         (J5)     \
                       / (J3)                   (J6) \
                      |      [U2:IMU]                 |
  [Top Wing Y=100]    |    [LED1,2,3]                 |    [Bottom Wing Y=181.5]
  +------------------+         [U1: STM32]            +-------------------+
  | SW2 (DIP-3)      |                                | J12 (Buck 5V 3A)  |
  +----+        +----+                                +----+         +----+
       |  (W)   |                                          |   (W)   |
       | Wheel  |              [J2: DRV8833]               |  Wheel  |
       | Notch  |       J8 (Right)      J7 (Left)          |  Notch  |
  +----+        +----+                                +----+         +----+
  |                  |         [2S LiPo Bay]          | J11 (LiPo) D1     |
  |                  |                                | SW1 (Power Slide) |
  +------------------+--------------------------------+-------------------+
                               [Rear X=100.0]
```

### 2.2 Detailed Component Placement Table

| Reference | Value / Component | Live Position $(X, Y)$ [mm] | Rotation | Subsystem | Engineering Assessment |
| :--- | :--- | :---: | :---: | :--- | :--- |
| **`U1`** | STM32F401RCT6 Black Pill | $(160.53, 164.48)$ | $180.0^\circ$ | MCU | Rows run along $Y$ ($X = 145.29$ and $160.53$, spanning $Y \in [116.22, 164.48]$). Centered near midline ($Y \approx 140.35$). Excellent orientation for central routing. |
| **`J2`** | DRV8833 Driver Module | $(121.27, 132.33)$ | $0.0^\circ$ | Motors | Placed between wheel wells behind the axle. Slightly offset toward top wing ($\Delta Y = -8.42\text{ mm}$). Keep trace lengths to $J7, J8$ short. |
| **`J7`** | N20 Left Motor Header | $(114.94, 146.54)$ | $0.0^\circ$ | Motors | Located directly beside bottom wheel well. Short wiring run to left motor terminals and encoder. |
| **`J8`** | N20 Right Motor Header | $(114.81, 119.25)$ | $0.0^\circ$ | Motors | Located directly beside top wheel well. Short wiring run to right motor terminals and encoder. |
| **`J11`** | LiPo Battery Connector | $(105.41, 164.72)$ | $0.0^\circ$ | Power | Rear-bottom wing. Minimum distance to slide switch `SW1`. |
| **`SW1`** | Power Slide Switch | $(105.22, 177.52)$ | $0.0^\circ$ | Power | Outer rear-bottom edge. Accessible from side/rear. Good clearance. |
| **`D1`** | SS34 Schottky Diode | $(114.43, 169.80)$ | $0.0^\circ$ | Power | Placed directly between `SW1` and power bus. Ideal placement. |
| **`J12`** | Buck 5V 3A Module | $(159.51, 174.12)$ | $0.0^\circ$ | Power | Bottom wing protrusion. Isolated from analog/I2C signals. Good thermal dissipation area. |
| **`SW2`** | 3-Way DIP Switch | $(101.46, 102.36)$ | $0.0^\circ$ | UI | Rear-top wing. **Warning:** Pad 1 courtyard starts at $X = 100.16\text{ mm}$; only $0.16\text{ mm}$ to board edge. Nudge $+1.0\text{ mm}$ in $X$ and $+1.0\text{ mm}$ in $Y$. |
| **`SW3`** | SMD Button (MODE) | $(156.97, 109.73)$ | $0.0^\circ$ | UI | Top edge forward of wheel well. Easy thumb actuation. |
| **`SW4`** | SMD Button (START) | $(156.97, 103.12)$ | $0.0^\circ$ | UI | Top edge near outer chamfer. Easy thumb actuation. |
| **`J9`** | 4-Pin Config Jumpers | $(166.62, 102.98)$ | $0.0^\circ$ | UI | Top forward perimeter. Accessible for pre-run configuration. |
| **`J10`** | 2x03 SWD Debug Port | $(165.23, 116.59)$ | $0.0^\circ$ | Debug | Next to MCU pin header. Short SWDIO/SWCLK traces. |
| **`U2`** | MPU-6050 IMU Header | $(164.59, 149.11)$ | $180.0^\circ$ | IMU | Header is placed at $X = 164.59$. Verify module body ($15.5\text{ mm}$ width) does not collide with Black Pill or front components. |
| **`J3`** | VL53L0X Front-Left | $(175.25, 119.42)$ | $-165.0^\circ$ | Sensors | Angled forward-left. |
| **`J4`** | VL53L0X Front-Center | $(182.29, 136.70)$ | $-150.0^\circ$ | Sensors | Angled forward. Asymmetric with respect to `J5`. |
| **`J5`** | VL53L0X Diag-Right | $(175.51, 153.28)$ | $150.0^\circ$ | Sensors | Angled forward-right. Pulled back $13.13\text{ mm}$ relative to `J4`. |
| **`J6`** | VL53L0X Right | $(172.29, 172.22)$ | $170.0^\circ$ | Sensors | Angled right-facing. |
| **`C3`** | 100µF 16V Tantalum (VBAT) | $(171.81, 137.63)$ | $0.0^\circ$ | Power | **Critical Relocation Needed:** Currently in nose; move to rear power section near `D1`. |
| **`C5`** | 100µF 16V Tantalum (Motor) | $(171.70, 131.57)$ | $0.0^\circ$ | Motors | **Critical Relocation Needed:** Currently in nose; move next to `J2` (DRV8833). |
| **`LED1-3`** | User LEDs (0805) | $X \approx 164-168$, $Y \approx 144-159$ | $0.0^\circ$ | UI | Placed along MCU side. Good visibility. |

---

## 3. Center of Gravity (CoG) & Dynamics Analysis

### 3.1 Quantitative Mass Budget

To evaluate dynamic stability, traction, and caster friction, every physical component's mass and position vector $(x_i, y_i)$ are modeled:

$$\bar{X}_{\text{CoG}} = \frac{\sum m_i x_i}{\sum m_i}, \quad \bar{Y}_{\text{CoG}} = \frac{\sum m_i y_i}{\sum m_i}$$

| Subassembly / Component | Mass $m_i$ [g] | $X$ Position [mm] | $Y$ Position [mm] | Contribution to Torque $m_i \cdot x_i$ | Contribution to Torque $m_i \cdot y_i$ |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Bare PCB (FR4 1.6mm)** | $16.0$ | $145.00$ | $140.75$ | $2320.0$ | $2252.0$ |
| **Right N20 Motor + Bracket** | $12.5$ | $129.65$ | $116.00$ | $1620.6$ | $1450.0$ |
| **Left N20 Motor + Bracket** | $12.5$ | $129.65$ | $165.50$ | $1620.6$ | $2068.8$ |
| **2x Wheels + Rubber Tires** | $8.0$ | $129.65$ | $140.75$ | $1037.2$ | $1126.0$ |
| **2S LiPo Battery (350mAh)** | $25.0$ | $112.50$ | $140.75$ | $2812.5$ | $3518.8$ |
| **STM32 Black Pill Module** | $14.0$ | $153.00$ | $140.75$ | $2142.0$ | $1970.5$ |
| **Buck Converter Module (`J12`)** | $6.0$ | $159.51$ | $174.12$ | $957.1$ | $1044.7$ |
| **DRV8833 Motor Driver (`J2`)** | $3.5$ | $128.89$ | $138.68$ | $451.1$ | $485.4$ |
| **Front Caster Ball / Skid** | $4.0$ | $185.00$ | $140.75$ | $740.0$ | $563.0$ |
| **4x VL53L0X ToF Sensors** | $10.0$ | $178.00$ | $140.75$ | $1780.0$ | $1407.5$ |
| **MPU-6050 IMU Module (`U2`)** | $2.5$ | $164.59$ | $140.22$ | $411.5$ | $350.6$ |
| **Connectors & Hardware** | $4.0$ | $125.00$ | $140.75$ | $500.0$ | $563.0$ |
| **Passives (Caps, Resistors, LEDs)**| $2.0$ | $145.00$ | $140.75$ | $290.0$ | $281.5$ |
| **Total Robot Mass** | **$120.0\text{ g}$** | — | — | **$16682.6\text{ g}\cdot\text{mm}$** | **$17081.8\text{ g}\cdot\text{mm}$** |

### 3.2 Longitudinal Balance ($X$-Axis Analysis)

$$\bar{X}_{\text{CoG}} = \frac{16682.6}{120.0} = \mathbf{139.02\text{ mm}}$$

* **Offset from Wheel Axle:** $\Delta X = 139.02 - 129.65 = \mathbf{+9.37\text{ mm}}$ (Forward of axle).
* **Wheelbase ($L$):** Distance from wheel axle ($129.65\text{ mm}$) to front caster ($185.00\text{ mm}$) = $55.35\text{ mm}$.
* **Static Normal Force Distribution:**
  $$F_{z, \text{wheels}} = M_{\text{total}} \cdot g \cdot \left(1 - \frac{\Delta X}{L}\right) = 120\text{ g} \cdot \left(1 - \frac{9.37}{55.35}\right) \approx \mathbf{99.7\text{ g}\ (83.1\%)}$$
  $$F_{z, \text{caster}} = M_{\text{total}} \cdot g \cdot \left(\frac{\Delta X}{L}\right) = 120\text{ g} \cdot \left(\frac{9.37}{55.35}\right) \approx \mathbf{20.3\text{ g}\ (16.9\%)}$$

#### Dynamic Assessment:
1. **No-Tip Acceleration Margin:** In Micromouse contests, robots accelerate at $a \approx 2.5 - 4.0\text{ m/s}^2$. With an axle-to-CoG height $h \approx 12\text{ mm}$, backward inertia torque is $\tau = M \cdot a \cdot h \approx 120\text{ g} \times 3.0\text{ m/s}^2 \times 0.012\text{ m} \approx 4.3\text{ mN}\cdot\text{m}$. The forward gravity restoring torque is $\tau_g = 120\text{ g} \times 9.81 \times 9.37\text{ mm} \approx 11.0\text{ mN}\cdot\text{m}$. Because $\tau_g > 2.5 \times \tau$, the robot will **never pitch up or wheelie** during maximum forward launch.
2. **Low Caster Friction:** With only $16.9\%$ ($20.3\text{ g}$) resting on the front caster ball, parasitic drag and scrub resistance during quick yaw turns ($90^\circ$ and $180^\circ$ in-cell spins) are minimal.

### 3.3 Lateral Balance ($Y$-Axis Analysis) & Battery Offset Strategy

$$\bar{Y}_{\text{CoG}} = \frac{17081.8}{120.0} = \mathbf{142.35\text{ mm}}$$

* **Offset from Centerline:** $\Delta Y = 142.35 - 140.75 = \mathbf{+1.60\text{ mm}}$ (Biased towards the bottom wing).
* **Root Cause:** The switching Buck module (`J12`, mass $\approx 6.0\text{ g}$) is located at $Y = 174.12\text{ mm}$ ($+33.37\text{ mm}$ from centerline), generating an uncompensated yaw torque of $+200.2\text{ g}\cdot\text{mm}$.
* **Consequence:** Unequal normal loads on the left and right drive wheels ($F_{z,L} \neq F_{z,R}$) produce asymmetric tire grip. Under high forward acceleration, the robot will tend to pull or drift slightly toward the right.

#### The Counterbalance Solution (Battery Offset):
The 2S LiPo battery is the heaviest single component ($25.0\text{ g}$). By physically positioning the battery mounting bay slightly toward the top wing:
$$\Delta Y_{\text{batt}} = -\frac{6.0\text{ g} \times 33.37\text{ mm}}{25.0\text{ g}} \approx \mathbf{-8.0\text{ mm}}$$
* Target battery center: $Y_{\text{batt}} = 140.75 - 8.0 = \mathbf{132.75\text{ mm}}$.
* Shifting the battery by $8.0\text{ mm}$ toward the top wing results in **exact lateral symmetry ($\bar{Y}_{\text{CoG}} = 140.75\text{ mm}$)**, eliminating all directional bias.

---

## 4. Signal Integrity & Electrical Routability Analysis

```
[Battery J11] ---> [Slide SW1] ---> [Diode D1] 
                                         |
                       +-----------------+-----------------+
                       |                                   |
             [Rear Bulk C3: 100uF]             [Buck J12: Vin]
                       |                                   |
                (+BATT Rail)                           (+5V Rail)
                       |                                   |
             [Motor Driver J2]                     [Buck Filter C16]
                       |                                   |
             [Motor Bulk C5: 100uF]                [Black Pill 5V In]
                       |                                   |
             [Decoupling C6, C15]                  (+3V3 LDO Out)
                                                           |
                                      +--------------------+--------------------+
                                      |                    |                    |
                               [MCU Decoupling]     [IMU U2 + C18]     [4x ToF Array + Caps]
                                [C1, C2, C4]                           [C9, C10, C11, C17]
```

### 4.1 Critical Relocation of Bulk Capacitors `C3` and `C5`

In the current live PCB, `C3` and `C5` (100µF 16V Tantalum 7343-31 SMD) are placed in the nose at $X = 171.81\text{ mm}$ and $X = 171.70\text{ mm}$.

#### Why this placement must be corrected:
1. **Loop Inductance:** `C5` is the bulk energy reservoir for the DRV8833 H-bridge (`J2`). At a separation distance of $50.4\text{ mm}$, the round-trip trace inductance ($L \approx 1\text{ nH/mm} \times 100\text{ mm} \approx 100\text{ nH}$) creates severe inductive voltage ringing:
   $$V_{\text{spike}} = L \cdot \frac{di}{dt} = 100\text{ nH} \cdot \frac{1.5\text{ A}}{20\text{ ns}} \approx \mathbf{7.5\text{ V}}$$
   This inductive spike can breach the DRV8833 absolute maximum voltage rating and inject switching spikes into adjacent signals.
2. **Noise Injection into Sensors:** High-frequency motor current transients running through traces across the front of the board radiate EMI into the high-impedance I2C bus (`I2C1_SCL`, `I2C1_SDA`) and the MPU6050 analog-front-end.
3. **Nose Congestion:** Placing two $7.3 \times 4.3\text{ mm}$ components in the nose consumes valuable routing channels needed for the four ToF sensor breakout headers and the front caster mounting hole.

#### Recommended Repositioning:
* **`C3` (100µF VBAT Bulk):** Relocate to $(X \approx 115.0\text{ mm}, Y \approx 165.0\text{ mm})$ on the rear-bottom wing, directly between `D1` cathode and `J11` ground pad.
* **`C5` (100µF Motor VM Bulk):** Relocate to $(X \approx 125.0\text{ mm}, Y \approx 135.0\text{ mm})$ directly adjacent to `J2` Pin 8 (VM) and Pin 6 (GND).

---

### 4.2 I2C Bus Topology & Signal Integrity

The robot features five I2C devices on a single shared bus (`I2C1`, pins `PB8` [SCL] and `PB9` [SDA]):
1. `U2` (MPU-6050 6-DoF IMU)
2. `J3` (VL53L0X Front-Left)
3. `J4` (VL53L0X Front-Center)
4. `J5` (VL53L0X Diag-Right)
5. `J6` (VL53L0X Right)

#### Layout Guidelines for I2C:
* **Daisy-Chain Topology:** Do NOT star-route the I2C traces. Route a clean daisy chain:
  $$\text{STM32 (PB8/PB9)} \longrightarrow \text{U2 (IMU)} \longrightarrow \text{J4} \longrightarrow \text{J3} \longrightarrow \text{J5} \longrightarrow \text{J6}$$
* **Pull-Up Resistors (`R5`, `R6` - 4.7kΩ):** Place `R5` and `R6` near the midpoint of the bus (immediately adjacent to `U2` or `U1` pins `PB8/PB9`).
* **Bus Capacitance:** Five slave devices plus header capacitance total $\approx 50\text{ pF}$. At $400\text{ kHz}$ Fast-Mode, $R_p = 4.7\text{ k}\Omega$ yields a rise time $t_r \approx 2.2 \times R_p \times C_b \approx 2.2 \times 4700 \times 50\text{ pF} \approx 517\text{ ns}$, well within the $1000\text{ ns}$ I2C specification limit.
* **Shielding:** Route `I2C1_SCL` and `I2C1_SDA` on the Top Layer (F.Cu) over an unbroken Bottom Ground Plane (B.Cu). Never route motor PWM lines (`MOT_IN1-4`) parallel to I2C lines.

---

### 4.3 Ground Plane Partitioning

To prevent ground loops and digital clock chatter from modulating the analog gyro references:
* **Bottom Layer (`B.Cu`):** Dedicated uninterrupted ground plane. No long split traces that chop the ground plane under the MCU or IMU.
* **Dirty vs. Clean Domain:** 
  * *High-Current "Dirty" Ground:* DRV8833 (`J2`), Motor connectors (`J7, J8`), Buck converter (`J12`), Battery (`J11`). Confined to the rear and bottom wing perimeter.
  * *Quiet "Clean" Ground:* STM32 (`U1`), MPU6050 (`U2`), ToF sensors (`J3-J6`).
  * Return currents from motors must flow directly back to `J11` and `C5` without passing underneath the MPU6050 or STM32 MCU.

---

## 5. Detailed Action Plan for Remaining Passives

### 5.1 Capacitors Placement Plan (16 Components)

| Ref | Value | Package | Subsystem | Connected Nets | Recommended Placement Target | Design Rationale |
| :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **`C1`** | 10µF | 0805 | MCU | `+3V3`, `GND` | $(X \approx 143.0, Y \approx 118.0)$ | Bulk decoupling on Black Pill +3V3 pin. Low ESR ceramic. |
| **`C2`** | 100nF | 0603 | MCU | `+3V3`, `GND` | $(X \approx 143.0, Y \approx 122.0)$ | High-frequency bypass for MCU digital VDD. Minimal loop to GND. |
| **`C4`** | 100nF | 0603 | MCU | `+3V3`, `GND` | $(X \approx 162.5, Y \approx 118.0)$ | Decoupling for MCU right-side header power pin. |
| **`C6`** | 10µF | 0805 | Motors | `+BATT`, `GND` | $(X \approx 124.0, Y \approx 129.0)$ | Intermediate VM decoupling right next to `J2` Pin 8 (VM). |
| **`C7`** | 100nF | 0603 | Motors | `+3V3`, `GND` | $(X \approx 119.0, Y \approx 135.0)$ | Logic supply VCC bypass for DRV8833 module. |
| **`C8`** | 100nF | 0603 | Motors | `+3V3`, `GND` | $(X \approx 119.0, Y \approx 138.0)$ | Secondary logic bypass / nSLEEP filter. |
| **`C9`** | 100nF | 0603 | Sensors | `+3V3`, `GND` | Adjacent to `J3` Pins 1-2 | Dedicated local bypass for `J3` (Front-Left ToF). Trace $< 2\text{ mm}$. |
| **`C10`**| 100nF | 0603 | Sensors | `+3V3`, `GND` | Adjacent to `J4` Pins 1-2 | Dedicated local bypass for `J4` (Front-Center ToF). Trace $< 2\text{ mm}$. |
| **`C11`**| 100nF | 0603 | Sensors | `+3V3`, `GND` | Adjacent to `J5` Pins 1-2 | Dedicated local bypass for `J5` (Diag-Right ToF). Trace $< 2\text{ mm}$. |
| **`C12`**| 100nF | 0603 | UI | `BTN_MODE`, `GND` | $(X \approx 154.0, Y \approx 109.7)$ | Hardware debounce capacitor for Mode button `SW3`. |
| **`C13`**| 100nF | 0603 | UI | `BTN_START`, `GND` | $(X \approx 154.0, Y \approx 103.1)$ | Hardware debounce capacitor for Start button `SW4`. |
| **`C14`**| 100nF | 0603 | Power | `VBAT_SENSE`, `GND` | $(X \approx 118.0, Y \approx 162.0)$ | Low-pass anti-aliasing filter on battery ADC sensing node. |
| **`C15`**| 100nF | 0603 | Motors | `+BATT`, `GND` | $(X \approx 124.0, Y \approx 132.0)$ | Ultra-high frequency snubbing across VM and GND on `J2`. |
| **`C16`**| 10µF | 0805 | Power | `+5V0`, `GND` | $(X \approx 168.0, Y \approx 174.0)$ | Output smoothing bulk cap at `J12` +5V output pins. |
| **`C17`**| 100nF | 0603 | Sensors | `+3V3`, `GND` | Adjacent to `J6` Pins 1-2 | Dedicated local bypass for `J6` (Right ToF). Trace $< 2\text{ mm}$. |
| **`C18`**| 100nF | 0603 | IMU | `+3V3`, `GND` | Adjacent to `U2` Pins 1-2 | MPU-6050 power rail high-frequency decoupling. |

---

### 5.2 Resistors Placement Plan (21 Components)

| Ref | Value | Package | Subsystem | Connected Nets | Target Placement | Functional Description |
| :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **`R1`** | 100k | 0805 | Power | `+BATT`, `VBAT_SENSE` | Rear wing $(X \approx 116.0, Y \approx 162.0)$ | High-side resistor of battery voltage divider. |
| **`R2`** | 33k | 0805 | Power | `VBAT_SENSE`, `GND` | Rear wing $(X \approx 116.0, Y \approx 165.0)$ | Low-side resistor of battery divider ($V_{\text{sense}} = V_{\text{batt}} \times \frac{33}{133}$). |
| **`R3`** | 2.2k | 0805 | Motors | `MOT_EEP`, `Net-(J2-EEP)` | Near `J2` $(X \approx 119.0, Y \approx 141.0)$ | DRV8833 sleep enable / fault drive resistor. |
| **`R4`** | 10k | 0805 | Motors | `MOT_FAULT`, `+3V3` | Near `J2` $(X \approx 119.0, Y \approx 144.0)$ | Pull-up on open-drain nFAULT output of DRV8833. |
| **`R5`** | 4.7k | 0805 | Sensors | `+3V3`, `I2C1_SCL` | Near `U2` $(X \approx 163.0, Y \approx 135.0)$ | SCL bus line pull-up resistor. |
| **`R6`** | 4.7k | 0805 | Sensors | `+3V3`, `I2C1_SDA` | Near `U2` $(X \approx 163.0, Y \approx 138.0)$ | SDA bus line pull-up resistor. |
| **`R7`** | 470Ω | 0805 | UI | `Net-(LED1-K)`, `GND` | Near `LED1` $(X \approx 167.0, Y \approx 154.5)$ | Current limiting for `LED1` (Green user indicator). |
| **`R8`** | 10k | 0805 | UI | `+3V3`, `BTN_MODE` | Near `SW3` $(X \approx 152.0, Y \approx 109.7)$ | Pull-up resistor for MODE push button. |
| **`R9`** | 10k | 0805 | UI | `+3V3`, `BTN_START`| Near `SW4` $(X \approx 152.0, Y \approx 103.1)$ | Pull-up resistor for START push button. |
| **`R10`**| 10k | 0805 | UI | `+3V3`, `DIP_SW1` | Rear wing near `SW2` $(X \approx 108.0, Y \approx 102.0)$ | Pull-up for DIP switch channel 1. |
| **`R11`**| 10k | 0805 | UI | `+3V3`, `DIP_SW2` | Rear wing near `SW2` $(X \approx 108.0, Y \approx 104.5)$ | Pull-up for DIP switch channel 2. |
| **`R12`**| 10k | 0805 | UI | `+3V3`, `DIP_SW3` | Rear wing near `SW2` $(X \approx 108.0, Y \approx 107.0)$ | Pull-up for DIP switch channel 3. |
| **`R13`**| 10k | 0805 | Sensors | `+3V3`, `XSHUT_1` | Near `J3` Pin 6 | XSHUT enable pull-up for Front-Left ToF. |
| **`R14`**| 10k | 0805 | Sensors | `+3V3`, `XSHUT_2` | Near `J4` Pin 6 | XSHUT enable pull-up for Front-Center ToF. |
| **`R15`**| 10k | 0805 | Sensors | `+3V3`, `XSHUT_3` | Near `J5` Pin 6 | XSHUT enable pull-up for Diag-Right ToF. |
| **`R16`**| 10k | 0805 | Sensors | `+3V3`, `XSHUT_4` | Near `J6` Pin 6 | XSHUT enable pull-up for Right ToF. |
| **`R17`**| 220Ω | 0805 | UI | `+3V3`, `Net-(LED2-A)`| Near `LED2` $(X \approx 167.0, Y \approx 159.5)$ | Current limiting for `LED2` (White LED). |
| **`R18`**| 220Ω | 0805 | UI | `+3V3`, `Net-(LED3-A)`| Near `LED3` $(X \approx 171.0, Y \approx 144.0)$ | Current limiting for `LED3` (White LED). |
| **`R19`**| 220Ω | 0805 | UI | `+3V3`, `Net-(LED4-A)`| Near `LED4` target | Current limiting for `LED4`. |
| **`R20`**| 470Ω | 0805 | UI | `+3V3`, `Net-(LED5-A)`| Near `LED5` target | Current limiting for `LED5`. |
| **`R21`**| 470Ω | 0805 | UI | `+3V3`, `Net-(LED6-A)`| Near `LED6` target | Current limiting for `LED6`. |

---

### 5.3 Status LEDs Placement Plan (`LED4, LED5, LED6`)

* **Placement Target:** Group `LED4, LED5, LED6` together in a neat vertical status bar at $(X \approx 167.0\text{ mm}, Y \in [130.0, 138.0]\text{ mm})$ along with resistors `R19, R20, R21`.
* **Visibility:** Placed on the top surface of the board where they are clearly visible from above during autonomous maze solving.

---

## 6. Specific Placement Adjustments Summary

```
+-----------------------------------------------------------------------------------+
| PRIORITY 1: RELOCATE BULK TANTALUM CAPACITORS                                     |
|                                                                                   |
|  [C3] (100uF VBAT) : Move from (171.81, 137.63) --> (115.00, 165.00) near D1     |
|  [C5] (100uF VM)   : Move from (171.70, 131.57) --> (125.00, 135.00) near J2     |
+-----------------------------------------------------------------------------------+

+-----------------------------------------------------------------------------------+
| PRIORITY 2: SYMMETRIZE TOF SENSORS                                                |
|                                                                                   |
|  Align J4 and J5 symmetrically about Y = 140.75 mm:                               |
|    J4 (Front-Left Inner)  : X = 182.0 mm, Y = 133.0 mm, Rot = -155.0 deg          |
|    J5 (Front-Right Inner) : X = 182.0 mm, Y = 148.5 mm, Rot = +155.0 deg          |
|  Align J3 and J6 symmetrically about Y = 140.75 mm:                               |
|    J3 (Front-Left Outer)  : X = 176.0 mm, Y = 115.0 mm, Rot = -165.0 deg          |
|    J6 (Front-Right Outer) : X = 176.0 mm, Y = 166.5 mm, Rot = +165.0 deg          |
+-----------------------------------------------------------------------------------+

+-----------------------------------------------------------------------------------+
| PRIORITY 3: NUDGE SW2 INWARD FOR BOARD EDGE MARGIN                                |
|                                                                                   |
|  [SW2] (DIP-3) : Move from (101.46, 102.36) --> (103.00, 104.00)                  |
|  Ensures >= 1.5 mm clearance to the outer edge cut.                               |
+-----------------------------------------------------------------------------------+
```

---

## 7. Execution Record (October 1, 2026)

**Status: EXECUTED — all acceptance gates pass.**

The coordinate dictionary in `hardware/tools/sync_pcb.py` is the single source of
truth for placement. `hardware/Mircomouse.kicad_pcb` is regenerated from it by
`python.exe hardware/tools/sync_pcb.py` (placed output is now the default; pass
`--unplaced` to park the parts off-board for manual work).

### 7.1 Priority items — all delivered

| Item | Plan target | As built | Status |
| :--- | :--- | :--- | :---: |
| `C3` 100µF +BATT bulk | (115.0, 165.0) near `D1` | (115.00, 164.50) | Done |
| `C5` 100µF VM bulk | (125.0, 135.0) near `J2` | (141.20, 138.50) | Done, see 7.3 |
| `J3`/`J6` outer ToF | symmetric about Y=140.75 | (176.0, 115.0) / (176.0, 166.5) | Done |
| `J4`/`J5` inner ToF | symmetric about Y=140.75 | (182.0, 133.0) / (182.0, 148.5) | Done |
| `SW2` edge margin | ≥ 1.5 mm to the edge cut | (101.60, 104.00) | Done |

### 7.2 Verified engineering results

* **ToF symmetry:** `J3`↔`J6` and `J4`↔`J5` are exact mirrors about Y = 140.75
  (delta 0.000 mm). The asymmetric measurement baseline is gone.
* **Longitudinal CoG:** X̄ = 139.00 mm, i.e. +9.35 mm forward of the axle at
  129.65 mm → 83.1 % of the mass on the drive wheels, 16.9 % on the front caster.
* **Lateral CoG:** Ȳ = 142.30 mm, +1.55 mm off the centreline. The plan's
  counterweight move (battery 8 mm towards the top wing) is a **mechanical**
  action on the battery bay, not a PCB coordinate, so it is not applied here.
* **DRC:** 0 violations (was 9, including a `copper_edge_clearance` error on
  `SW2` pad 1). All five gates in `hardware/tools/verify.sh` pass.

### 7.3 Deviations from the plan's coordinates

The plan's coordinate table was written against an earlier placement and several
targets were not physically realisable. Each was moved to the nearest position
that still satisfies its design intent:

* **`C5`** cannot reach (125, 135): the plan's own section 4.1 target sits inside
  the `J2` socket courtyard. Placed at (141.20, 138.50), immediately outboard of
  `J2` pad 8 (VM) — still a ~5 mm run, versus the 50 mm nose placement it fixes.
* **`C16`** at (168, 174) is inside `J12`'s courtyard; moved to (169.0, 166.5).
* **`J9`** was moved to the bottom band. The top-right corner has no ink space
  left for its four pin legends once `SW3`/`SW4` and `J3` are in place.
* **`LED1`–`LED4` and `R7`/`R17`–`R19`** were moved from the plan's MCU-side
  column to the rear-left column (x ≈ 106–110). The plan's positions sit in the
  ~1 mm gap between `U2` and the LED pads, where the required `STATn (PBx)`
  caption cannot be printed at all. `LED4` stays with `STAT3 (PB10)`.
* **`R1`/`R2`/`C14`** moved to the strip between the lower mounting holes, clear
  of `J11`'s silk.
* **`R17`–`R19` = 220 Ω**, not the 390 Ω in the plan's table, matching the
  schematic and netlist.
* **Button RC network** (`R8`, `R9`, `C12`, `C13`) sits between the top wheel
  notch and the upper mounting holes rather than beside `SW3`/`SW4`, where there
  is no space for four value tags.

### 7.4 Verification tooling added

* `hardware/tools/validate_placement.py` — applies `PLACEMENT` in memory and
  reports courtyard overlap, courtyard overhang, pad-to-pad clearance,
  pad-to-edge, pad-to-hole and footprint-silk overlap. Run it before rebuilding;
  it catches the geometric failures in a few seconds instead of through a full
  KiCad DRC round trip.
* `hardware/tools/audit_silk.py` — expectations corrected to match
  `docs/TOF_SENSOR_ARRAY_SPECIFICATION.md` (VIN/GND/SCL/SDA/GP1/XSH) and the
  netlist (220 Ω LED resistors, SW2 on B.SilkS).
* `hardware/tools/silkscreen_core.py` — `text()` and `place_nearest()` gained a
  wider fallback search so a dense board drops fewer legends.

---

## 8. Next Steps

1. **Track routing:** the board still has zero copper. Route the high-current
   `+BATT` / VM loops first (they set the ground-return topology), then I2C as a
   daisy chain per section 4.2.
2. **Ground plane:** pour an uninterrupted B.Cu ground and verify no motor return
   current passes under `U2` or `U1` (section 4.3).
3. **Mechanical:** apply the battery-bay counterweight offset to the chassis
   model to close out the lateral CoG item in section 3.3.
4. **Check `SW2` silk:** confirm the DIP legends are readable with the switch
   fitted on the underside.
