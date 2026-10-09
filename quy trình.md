# Micromouse PCB Engineering Workflow: Motor Subsystem Re-layout & Autorouting

> **Target Agent**: Claude Code / Claude Agent  
> **Repository Root**: `d:\Project\Mircomouse`  
> **Primary PCB File**: `hardware/Mircomouse.kicad_pcb`  
> **Schematic File**: `hardware/03_Motor_Drive.kicad_sch`  
> **Toolchain**: KiCad 10.0, KiCadRoutingTools, Konnect MCP Server  
> **Manufacturing Standard**: JLCPCB 2-Layer Standard Capabilities  

---

## 1. Executive Summary & Context

The project is an autonomous maze-solving **Micromouse robot** featuring an STM32F405 microcontroller, 4x VL53L0X ToF distance sensors, MPU6050 IMU, ESP32 wireless telemetry, 5V/3A buck converter, and dual N20 gearmotors driven by a DRV8833 breakout board carrier module.

### Recent Layout Revision
In the original baseline, the dual N20 motors collided mechanically with the DRV8833 carrier module located in the board center. The user performed a manual relocation:
1. **DRV8833 Carrier (`J2`)**: Shifted left to $(X \approx 105.6\text{ mm}, Y \approx 92.0\text{ mm})$, providing ample physical clearance for the N20 motor gearboxes and rear encoder extensions.
2. **Passives (`R3`, `C6`, `C15`)**: Placed underneath the elevated DRV8833 DIP-12 socket.
3. **Motor Connectors (`J7`, `J8`)**: Repositioned horizontally above and below the DRV8833 carrier ($Y \approx 81.7\text{ mm}$ for `J8`, $Y \approx 110.1\text{ mm}$ for `J7`), matching silkscreen legends.

> [!WARNING]
> **CRITICAL AGENT RULE: DO NOT USE MANUAL REGEX OR RAW TEXT SCRIPTS ON `.kicad_pcb`!**  
> KiCad files use deeply nested S-expressions. Naive slicing, regex matching, or line replacement will truncate footprints, zones, or tracks and corrupt the board. Use KiCad GUI, native `pcbnew` Python API (`C:\Program Files\KiCad\10.0\bin\python.exe`), `KiCadRoutingTools`, or Konnect MCP.
> A verified backup of the user's manual placement is preserved at `scratch/user_placement_backup.kicad_pcb` and `hardware/.history/Mircomouse.kicad_pcb`.

---

## 2. Pinout & Footprint Specifications

### 2.1. Connector Migration: JST-PH 2.00 mm (6-pin Vertical)
- **Old Footprint**: `PinHeader_1x06_P2.54mm_Mircomouse` (2.54 mm pitch).
- **New Target Footprint**: `Connector_JST:JST_PH_B6B-PH-K_1x06_P2.00mm_Vertical` (2.00 mm pitch through-hole, vertical shroud).
- **Installed Library Path**: `C:\Program Files\KiCad\10.0\share\kicad\footprints\Connector_JST.pretty\JST_PH_B6B-PH-K_1x06_P2.00mm_Vertical.kicad_mod`.
- **3D Model Path**: `${KICAD10_3DMODEL_DIR}/Connector_JST.3dshapes/JST_PH_B6B-PH-K_1x06_P2.00mm_Vertical.step`.

### 2.2. Exact Pin Assignment (N20 Encoder to PCB)
Based on the physical motor encoder wire sequence (verified from vendor documentation):

| Pin | Symbol Name | Net (J7 - Left Motor) | Net (J8 - Right Motor) | Function / Description |
| :---: | :---: | :---: | :---: | :--- |
| **1** | `M+` | `MOT_L_P` | `MOT_R_P` | Motor terminal (+) from DRV8833 output |
| **2** | `3V3` | `+3V3` | `+3V3` | Hall sensor VCC power supply |
| **3** | `ENC_A` | `ENC_L_A` | `ENC_R_A` | Encoder channel A digital pulse |
| **4** | `ENC_B` | `ENC_L_B` | `ENC_R_B` | Encoder channel B digital pulse |
| **5** | `GND` | `GND` | `GND` | System Ground reference |
| **6** | `M-` | `MOT_L_N` | `MOT_R_N` | Motor terminal (-) from DRV8833 output |

*Note: The schematic `hardware/03_Motor_Drive.kicad_sch` has already been updated with these footprints and net connections.*

---

## 3. Step-by-Step Execution Procedure

```mermaid
flowchart TD
    A["Step 1: Update Footprints in KiCad (F8)"] --> B["Step 2: Unroute Stale Motor & DRV8833 Tracks"]
    B --> C["Step 3: Route 45° Traces via KiCadRoutingTools"]
    C --> D["Step 4: Refill Copper Zones (B)"]
    D --> E["Step 5: Run DRC Verification via Konnect MCP"]
    E --> F{"DRC Violations = 0?"}
    F -- No --> G["Adjust Clearances / Obstacles"] --> C
    F -- Yes --> H["Ready for Manufacturing Package Export"]
```

### Step 1: Update Footprints from Schematic
1. Open the board in KiCad PCB Editor (`hardware/Mircomouse.kicad_pcb`).
2. Press **`F8`** (or go to **Tools $\rightarrow$ Update PCB from Schematic...**).
3. Ensure the option *"Re-link footprints to schematic symbols based on their reference designators"* is enabled.
4. Click **Update PCB**.
5. Verify that `J7` and `J8` now render as 2.0 mm pitch JST-PH vertical connectors with their rotation oriented horizontally ($180^\circ$ or $-90^\circ$ relative to pad orientation) matching the silkscreen text.

---

### Step 2: Unroute / Strip Stale Tracks in the Motor Domain
Because `J2`, `R3`, `C6`, `C15`, `J7`, and `J8` were moved, the previous copper tracks form disconnected stubs and create direct short circuits with the new pad positions.

**Nets to strip:**
- `MOT_IN1`, `MOT_IN2`, `MOT_IN3`, `MOT_IN4`
- `MOT_L_P`, `MOT_L_N`, `MOT_R_P`, `MOT_R_N`
- `ENC_L_A`, `ENC_L_B`, `ENC_R_A`, `ENC_R_B`
- `Net-(J2-EEP)`, `MOT_EEP`

**Execution Methods:**
- **In KiCad GUI**: Go to **Edit $\rightarrow$ Global Deletions...** $\rightarrow$ select **Tracks and Vias** filtered by target nets, or select the old track segments around the old motor center area and press `Delete`.
- **Automatic via Router**: `KiCadRoutingTools` will automatically rip stale tracks when invoked with `--force-reroute`.

---

### Step 3: Autoroute with KiCadRoutingTools (45° Noise-Immune Geometry)

`KiCadRoutingTools` is located in `hardware/KiCadRoutingTools` and is also installed as an external KiCad plugin at `D:\Users\Admin\Documents\KiCad\10.0\3rdparty\plugins\KiCadRoutingTools`.

#### Routing Constraints & Geometry Standards
1. **Motor Power Lines (`MOT_L_*`, `MOT_R_*`, `+BATT`)**:
   - Current: Up to $2.0\text{ A}$ stall per motor.
   - Trace width: **$\ge 0.8\text{ mm}$** ($32\text{ mil}$).
   - Keep loop areas tight between forward and return current paths.
2. **Encoder & Control Lines (`ENC_*`, `MOT_IN*`, `MOT_EEP`)**:
   - Trace width: **$0.20\text{ mm} - 0.25\text{ mm}$** ($8 - 10\text{ mil}$).
   - Clearance: **$\ge 0.20\text{ mm}$** ($8\text{ mil}$).
   - Corner geometry: **Strict 45° octilinear chamfers** (no 90° corners to minimize EMI and impedance discontinuities).
3. **Ground & Power Return**:
   - Solid unbroken ground plane on Layer 2 (`B.Cu`). Avoid crossing long signal traces on `B.Cu` under the motor driver.

#### Command-Line Execution
Run from the repository root:
```bash
python hardware/KiCadRoutingTools/py_router/route.py \
    hardware/Mircomouse.kicad_pcb \
    hardware/Mircomouse.kicad_pcb \
    --nets "MOT_*" "ENC_*" "Net-(J2-EEP)" \
    --force-reroute \
    --fab-tier standard \
    --layers F.Cu B.Cu \
    --layer-costs 1.0 3.0 \
    --write-fill
```

**Key CLI Arguments explained:**
- `--nets`: Restricts routing strictly to the motor and encoder subsystem, leaving all ToF sensors, line sensors, and MCU routing untouched.
- `--force-reroute`: Completely strips existing tracks on the selected nets before finding optimal paths.
- `--fab-tier standard`: Enforces standard JLCPCB capability floors ($0.15\text{ mm}$ min width/clearance, $0.3\text{ mm}$ drill).
- `--layers F.Cu B.Cu --layer-costs 1.0 3.0`: Heavily favors top copper (`F.Cu`), preserving bottom copper (`B.Cu`) as an unbroken GND reference plane.
- `--write-fill`: Automatically refills all copper pour zones with KiCad's `ZONE_FILLER`.

---

### Step 4: Refill Copper Zones
If running inside KiCad GUI:
- Press **`B`** to recalculate and refill all copper pours (`F.Cu` and `B.Cu` ground zones).
- Verify that thermal relief spokes properly connect ground pads of `J2` (pin 6), `J7` (pin 5), and `J8` (pin 5) to the ground planes.

---

### Step 5: Verification via Konnect MCP (Design Rules Check)

Run KiCad DRC using the integrated Konnect MCP tool or `kicad-cli`:

#### Option A: Konnect MCP Tool
```json
{
  "ServerName": "konnect",
  "ToolName": "run_drc",
  "Arguments": {
    "board": "hardware/Mircomouse.kicad_pcb",
    "severity": "warning"
  }
}
```

#### Option B: Standalone KiCad CLI
```bash
& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb drc \
    --output scratch/drc_report.json \
    --format json \
    --severity-all \
    hardware/Mircomouse.kicad_pcb
```

#### Acceptance Criteria (Quality Gate):
- **DRC Errors**: `0`
- **Short Circuits**: `0`
- **Unconnected Items**: `0`
- **Zone Clearance**: $\ge 0.25\text{ mm}$
- **Annular Ring**: $\ge 0.15\text{ mm}$

---

## 4. Visual 3D Inspection
Generate a raytraced 3D render to visually verify mechanical clearances and silkscreen legibility:
```bash
& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb render \
    --output scratch/final_verification_render.png \
    --preset "3D by Raytracing" \
    --width 1920 \
    --height 1080 \
    --zoom 1.0 \
    hardware/Mircomouse.kicad_pcb
```

Checklist for render inspection:
- [ ] JST-PH connectors `J7` and `J8` are 6-pin 2.0 mm white vertical headers with visible shroud notches.
- [ ] DRV8833 module sits clear of both N20 motor body footprints.
- [ ] Passive components `R3`, `C6`, `C15` fit within the footprint courtyard beneath `J2`.
- [ ] Pin labels (`M1+`, `3.3V`, `ENC A`, `ENC B`, `GND`, `M2-`) are clearly readable and not covered by copper pads.
