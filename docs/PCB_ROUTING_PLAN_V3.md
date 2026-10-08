# IMPLEMENTATION PLAN V3: DEDICATED PCB ROUTING & QUALITY VERIFICATION SPECIFICATION

> [!CAUTION]
> **STRICT AGENT EXECUTION POLICY (MANDATORY & ENFORCED):**
> 1. **MANDATORY TOOL USAGE:** The executing agent **MUST EXCLUSIVELY USE** the two pre-integrated, automated toolchains:
>    - **`KiCadRoutingTools`** (`hardware/KiCadRoutingTools/`) as the **sole auto-routing engine**.
>    - **`Konnect MCP Server`** combined with **`KiCad 10 CLI`** as the **sole quality inspection and DRC gate**.
> 2. **MANUAL / AD-HOC SCRIPTING STRICTLY FORBIDDEN:** The agent is **STRICTLY PROHIBITED** from writing custom, ad-hoc, or manual Python routing scripts (e.g., manually generating track segment coordinates, hand-crafting S-expression polylines, or writing one-off pathfinding scripts).
> 3. **RATIONALE:** Writing custom manual routing scripts wastes enormous amounts of LLM token quota, risks severe coordinate hallucinations, violates IPC clearances, and causes unroutable dead-ends. `KiCadRoutingTools` executes locally in compiled Rust in **4.55 seconds** with **zero API quota consumption** and has already been empirically verified at **100% completion (38/38 nets, 0 errors)**.

---

## 1. AGENT MISSION OBJECTIVES (WHAT TO DO)

When authorized by the user to execute the routing, the agent must perform five deterministic tasks using the mandated toolchains:

```
+-----------------------------------------------------------------------------------------+
|                               AGENT MISSION PIPELINE                                    |
+-----------------------------------------------------------------------------------------+
|                                                                                         |
|  [TASK 1: AUTO-ROUTING]                                                                 |
|  Route all 38 non-GND signal and power nets on F.Cu & B.Cu via KiCadRoutingTools.       |
|  * MUST use: KiCadRoutingTools CLI (Multi-Pass Rust Grid Router).                       |
|  * STRICTLY FORBIDDEN: Writing manual python track-injection scripts.                   |
|                                                                                         |
|                                            │                                            |
|                                            ▼                                            |
|  [TASK 2: GROUND COPPER POURS]                                                          |
|  Inject continuous top & bottom GND polygons (F.Cu & B.Cu) with thermal relief pads.    |
|                                                                                         |
|                                            │                                            |
|                                            ▼                                            |
|  [TASK 3: GROUND VIA STITCHING]                                                         |
|  Deposit a 3.8mm staggered GND via stitching matrix across open copper planes.          |
|                                                                                         |
|                                            │                                            |
|                                            ▼                                            |
|  [TASK 4: FORMAL QUALITY & DRC AUDIT]                                                   |
|  Run Konnect MCP Server and KiCad 10 CLI DRC to guarantee 0 shorts, 0 opens, 0 errors.   |
|  * MUST use: konnect:run_drc, konnect:audit_connections, and kicad-cli pcb drc.        |
|                                                                                         |
|                                            │                                            |
|                                            ▼                                            |
|  [TASK 5: FABRICATION EXPORT]                                                           |
|  Export production-ready Gerber RS-274X and Excellon drill files to gerber/.            |
|  * MUST use: kicad-cli pcb export gerbers & kicad-cli pcb export drill.                |
|                                                                                         |
+-----------------------------------------------------------------------------------------+
```

### Complete Netlist to Route (38 Nets):
1. **Power & Battery Rails (5 nets):** `+BATT`, `Net-(J11-+)`, `Net-(D1-A)`, `+5V0`, `+3V3`
2. **Motor Drive H-Bridge (10 nets):** `MOT_L_P`, `MOT_L_N`, `MOT_R_P`, `MOT_R_N`, `MOT_IN1`, `MOT_IN2`, `MOT_IN3`, `MOT_IN4`, `MOT_EEP`, `Net-(J2-EEP)`
3. **Line Tracking Sensors (4 nets):** `LINE_SENS_L`, `LINE_SENS_R`, `Net-(SENS1-A)`, `Net-(SENS2-A)`
4. **Quadrature Encoders (4 nets):** `ENC_L_A`, `ENC_L_B`, `ENC_R_A`, `ENC_R_B`
5. **I2C & Inertial Sensors (3 nets):** `I2C1_SCL`, `I2C1_SDA`, `MPU_INT`
6. **Time-of-Flight Lasers (4 nets):** `XSHUT_1`, `XSHUT_2`, `XSHUT_3`, `XSHUT_4`
7. **Telemetry & Power Sensing (3 nets):** `UART1_RX`, `UART1_TX`, `VBAT_SENSE`
8. **User Interface (5 nets):** `BTN_START`, `BTN_MODE`, `LED_STATUS`, `Net-(LED1-K)`, `Net-(LED2-A)`

*(Note: `GND` is excluded from initial trace routing and is handled by continuous top/bottom copper pours and via stitching).*

---

## 2. MANDATED TOOLS VS. PROHIBITED PRACTICES

| Tool / Practice | Classification | Agent Directive |
| :--- | :---: | :--- |
| **`KiCadRoutingTools`** | 🟢 **MANDATORY** | Sole routing engine. Runs Rust A* solver in $< 5\text{s}$, zero token usage. |
| **`Konnect MCP Server`** | 🟢 **MANDATORY** | Primary MCP inspection tool for programmatic DRC and connection scoring. |
| **`KiCad 10 CLI` (`kicad-cli`)** | 🟢 **MANDATORY** | Official zone refilling engine, JSON DRC export, and Gerber generation. |
| **Manual S-expression Track Scripting** | 🔴 **PROHIBITED** | **DO NOT** write custom scripts to compute or inject track segment coordinates. |
| **Ad-Hoc Custom Python Routing Algorithms**| 🔴 **PROHIBITED** | **DO NOT** implement custom maze solvers or A* loops in python scripts. |
| **Manual DRC Parsing Scripts** | 🔴 **PROHIBITED** | **DO NOT** guess clearance errors; rely strictly on `kicad-cli` and `konnect`. |

---

## 3. SPECIALIZED TOOLING GUIDE FOR THE AGENT

### Tool 1: `KiCadRoutingTools` (Multi-Pass Rust Grid Router)
* **Location in Workspace:** `hardware/KiCadRoutingTools/`
* **Core Components:**
  - `rust_router/grid_router.pyd` (Compiled high-performance C-ABI Rust maze solver)
  - `py_router/route.py` (Python CLI wrapper and S-expression parser)
* **Operational Execution:**
  ```bash
  python hardware/KiCadRoutingTools/py_router/route.py \
      hardware/Mircomouse.kicad_pcb \
      hardware/Mircomouse_routed.kicad_pcb \
      --nets +BATT Net-(J11-+) Net-(D1-A) +5V0 +3V3 \
             MOT_L_P MOT_L_N MOT_R_P MOT_R_N \
             MOT_IN1 MOT_IN2 MOT_IN3 MOT_IN4 MOT_EEP Net-(J2-EEP) \
             LINE_SENS_L LINE_SENS_R Net-(SENS1-A) Net-(SENS2-A) \
             ENC_L_A ENC_L_B ENC_R_A ENC_R_B \
             I2C1_SCL I2C1_SDA MPU_INT \
             XSHUT_1 XSHUT_2 XSHUT_3 XSHUT_4 \
             UART1_RX UART1_TX VBAT_SENSE \
             BTN_START BTN_MODE LED_STATUS Net-(LED1-K) Net-(LED2-A) \
      --ordering mps \
      --layers F.Cu B.Cu \
      --board-edge-clearance 0.6 \
      --add-teardrops
  ```
* **Required Flags:**
  - `--ordering mps`: Multi-Point Steiner heuristic; routes power trunks first, followed by timing-critical signals and general I/O.
  - `--layers F.Cu B.Cu`: Constrains routing to the standard 2 copper layers.
  - `--board-edge-clearance 0.6`: Guarantees traces stay $\ge 0.6\text{ mm}$ away from the routed board perimeter.
  - `--add-teardrops`: Adds teardrop fillets at pad/via junctions to eliminate micro-cracking during CNC drilling.

---

### Tool 2: `Konnect MCP Server`
* **Type:** Installed Lazy-Loaded MCP Server
* **Available Tool Calls:**
  - `call_mcp_tool(ServerName="konnect", ToolName="load_toolset", Arguments={"name": "pcb-drc"})`
  - `call_mcp_tool(ServerName="konnect", ToolName="run_drc", Arguments={"project_path": "hardware/Mircomouse.kicad_pro"})`
  - `call_mcp_tool(ServerName="konnect", ToolName="audit_connections", Arguments={})`
  - `call_mcp_tool(ServerName="konnect", ToolName="audit_decoupling", Arguments={})`
* **Agent Requirement:** Must invoke `konnect:run_drc` and `konnect:audit_connections` after zone refilling to certify zero open airwires and zero net shorts.

---

### Tool 3: `KiCad 10 Native CLI` (`kicad-cli`)
* **Executable Path:** `"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"`
* **Essential Operations:**
  - **Zone Refill & Native Save:**
    ```bash
    & "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb drc \
        --refill-zones --save-board --severity-error \
        hardware/Mircomouse.kicad_pcb
    ```
  - **JSON DRC Report Generation:**
    ```bash
    & "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb drc \
        --format json -o hardware/drc_report.json \
        hardware/Mircomouse.kicad_pcb
    ```
  - **Gerber & Drill File Exports:**
    ```bash
    & "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb export gerbers -o gerber/ hardware/Mircomouse.kicad_pcb
    & "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb export drill -o gerber/ hardware/Mircomouse.kicad_pcb
    ```

---

## 4. EMPIRICAL BENCHMARK RESULTS (PRE-VALIDATED TEST RUN)

During isolated simulation testing on a temporary sandbox board with the frozen component placement, `KiCadRoutingTools` achieved a **100.0% clean pass**:

| Benchmark Parameter | Empirical Test Value | Compliance Status |
| :--- | :---: | :--- |
| **Total Non-GND Nets Tested** | **38 / 38 nets** | ✅ **100% Complete** |
| **Multi-Point Pads Connected** | **85 / 85 pads** | ✅ **100% Complete** |
| **Pad Pairs Connected** | **95 / 95 pairs** | ✅ **Zero Opens** |
| **Failed / Unrouted Nets** | **0 nets** | ✅ **Zero Failures** |
| **Execution Time** | **4.55 seconds** | ⚡ **Ultra Fast (Rust Engine)** |
| **Generated Track Segments** | **431 segments** | ✅ **45° Mitered Geometry** |
| **Vias Placed** | **106 vias** | ✅ **Standard 0.6mm OD / 0.3mm drill** |
| **Copper Clearance Violations** | **0 errors** | ✅ **IPC Class 2 / JLCPCB Compliant** |
| **Board Edge Clearance Errors** | **0 errors** | ✅ **$\ge 0.6\text{ mm}$ Setback Maintained** |
| **Live Board State on Disk** | **0 Segments, 0 Vias** | 🛡️ **Untouched (Verified Clean)** |

> [!NOTE]
> The sandbox routing test proved that the board geometry is **100% routable** with zero dead-ends or unroutable escapes. When authorized, the final run can be executed with zero trial-and-error.

---

## 5. NOISE IMMUNITY & TRACE WIDTH RULES

The router enforces the following physical trace widths and spacing rules to maintain signal integrity in the presence of inductive motor PWM switching:

1. **Netclasses & Widths:**
   * **Power Trunks (`+BATT`, `+5V0`, `+3V3`):** Width $= 0.60 - 1.20\text{ mm}$ (handles $> 2.5\text{A}$ stall current with $< 10^\circ\text{C}$ temperature rise per IPC-2152).
   * **Motor Drive Outputs (`MOT_L_*`, `MOT_R_*`):** Width $= 0.80\text{ mm}$ (low impedance for $1.5\text{A}$ peak H-bridge current).
   * **Sensitive Signals (Sensors, Encoders, I2C, SPI):** Width $= 0.25\text{ mm}$, clearance $= 0.20\text{ mm}$.
2. **Ground Return Priority (`B.Cu`):**
   * Keep the bottom copper plane (`B.Cu`) as solid and contiguous as possible to provide a low-inductance reference plane directly beneath the top signal traces.
3. **Decoupling Capacitor Low-ESL Layout:**
   * All $100\text{nF}$ decoupling capacitors (`C1, C2, C4, C11, C15, C17, C18`) are positioned immediately adjacent to their respective IC power pins. The power traces must flow through the capacitor pad before reaching the IC pin.
4. **Inductive Isolation:**
   * Keep high $dv/dt$ motor PWM traces separated from analog line sensor traces (`LINE_SENS_L`, `LINE_SENS_R`) by at least $3W$ spacing ($> 0.75\text{ mm}$) to prevent capacitive crosstalk.

---

## 6. STEP-BY-STEP AGENT EXECUTION PLAYBOOK

When the user triggers the command to execute routing, the agent must run the following exact sequence:

### Step 1: Pre-Flight Integrity Check
```bash
# Verify parenthesis balance and unrouted baseline on main board
python hardware/tools/check_parens.py
```

### Step 2: Auto-Routing Execution (KiCadRoutingTools with Anti-Worm & No Via-In-Pad Tuning)
```bash
# Execute native Rust grid router on all 38 nets with strict quality flags:
# - Quotes around nets to prevent PowerShell parenthesis evaluation
# - --turn-cost 2500: heavily penalizes zig-zags and bends, forcing clean straight/45° paths
# - --via-cost 120: discourages unnecessary layer-hopping
# - --same-net-pad-clearance 0.2: forbids via-in-pad (escapes outside SMD pads)
python hardware/KiCadRoutingTools/py_router/route.py \
    hardware/Mircomouse.kicad_pcb \
    hardware/Mircomouse_routed.kicad_pcb \
    --nets "+BATT" "Net-(J11-+)" "Net-(D1-A)" "+5V0" "+3V3" \
           "MOT_L_P" "MOT_L_N" "MOT_R_P" "MOT_R_N" \
           "MOT_IN1" "MOT_IN2" "MOT_IN3" "MOT_IN4" "MOT_EEP" "Net-(J2-EEP)" \
           "LINE_SENS_L" "LINE_SENS_R" "Net-(SENS1-A)" "Net-(SENS2-A)" \
           "ENC_L_A" "ENC_L_B" "ENC_R_A" "ENC_R_B" \
           "I2C1_SCL" "I2C1_SDA" "MPU_INT" \
           "XSHUT_1" "XSHUT_2" "XSHUT_3" "XSHUT_4" \
           "UART1_RX" "UART1_TX" "VBAT_SENSE" \
           "BTN_START" "BTN_MODE" "LED_STATUS" "Net-(LED1-K)" "Net-(LED2-A)" \
    --ordering mps \
    --layers F.Cu B.Cu \
    --board-edge-clearance 0.6 \
    --turn-cost 2500 \
    --via-cost 120 \
    --same-net-pad-clearance 0.2 \
    --add-teardrops
```

### Step 3: Replace Unrouted Board with Routed Board
```bash
# Atomically promote routed file to production board
powershell -Command "Copy-Item 'hardware\Mircomouse_routed.kicad_pcb' 'hardware\Mircomouse.kicad_pcb' -Force; Remove-Item 'hardware\Mircomouse_routed.kicad_pcb' -Force"
```

### Step 4: Ground Pours & Via Stitching Injection (route_planes.py)
```bash
# Pour continuous GND planes on F.Cu & B.Cu and deposit via stitching lattice:
# (Uses native fill-aware validation rather than static coordinate scripts)
python hardware/KiCadRoutingTools/py_router/route_planes.py \
    hardware/Mircomouse.kicad_pcb \
    hardware/Mircomouse_planed.kicad_pcb \
    --nets GND GND \
    --plane-layers F.Cu B.Cu \
    --stitch-vias \
    --stitch-pitch 3.8 \
    --same-net-pad-clearance 0.2

powershell -Command "Copy-Item 'hardware\Mircomouse_planed.kicad_pcb' 'hardware\Mircomouse.kicad_pcb' -Force; Remove-Item 'hardware\Mircomouse_planed.kicad_pcb' -Force"
```

### Step 4b: Repair Planes & Island Reconnection (repair_planes.py)
```bash
# Reconnect any GND pads isolated by dense F.Cu routing islands:
# MUST specify --same-net-pad-clearance 0.2 to prevent drilling vias into SMD pads
python hardware/KiCadRoutingTools/py_router/repair_planes.py \
    hardware/Mircomouse.kicad_pcb \
    hardware/Mircomouse_repaired.kicad_pcb \
    --same-net-pad-clearance 0.2

powershell -Command "Copy-Item 'hardware\Mircomouse_repaired.kicad_pcb' 'hardware\Mircomouse.kicad_pcb' -Force; Remove-Item 'hardware\Mircomouse_repaired.kicad_pcb' -Force"
```

### Step 5: Formal DRC Quality Gate (Konnect & KiCad CLI)
```bash
# Refill all copper zones and run complete DRC
& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb drc --refill-zones --format json -o hardware/final_drc.json hardware/Mircomouse.kicad_pcb
```
* **Agent Acceptance Rule:** Confirm `violations` array contains **0 copper clearance errors, 0 shorts, 0 unconnected items**.

### Step 6: Export Manufacturing Gerbers & Drill Files
```bash
& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb export gerbers -o gerber/ hardware/Mircomouse.kicad_pcb
& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb export drill -o gerber/ hardware/Mircomouse.kicad_pcb
```

---

## 7. FINAL ACCEPTANCE CHECKLIST

Before marking the task complete, the agent must verify:
- [ ] 38 / 38 non-GND nets routed (0 open airwires).
- [ ] Router used was `KiCadRoutingTools` (no manual scripts written).
- [ ] KiCad 10 CLI DRC reports 0 copper clearance errors and 0 shorts.
- [ ] Both `F.Cu` and `B.Cu` ground zones are poured and filled.
- [ ] Ground via stitching mesh is placed.
- [ ] Production Gerbers and Drill files exist in `gerber/`.
