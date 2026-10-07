# MICROMOUSE PCB COMPLETION & ROUTING MASTER PLAN
## [TRẠNG THÁI: ĐÃ HOÀN TẤT ROUTING & AUDIT TRƯỚC GIA CÔNG — 07/10/2026]

> [!NOTE]
> **CẬP NHẬT TIẾN ĐỘ THIẾT KẾ PCB:**  
> - Ngày 05/10/2026, toàn bộ layout mạch in 2 lớp đã được hoàn thành routing 100%, đảo đúng cột chân MCU chẵn, chạy DRC đạt **0 Errors, 0 Unconnected Items**, 29 cảnh báo in lụa. Đã xuất bộ Gerber nộp fab tại `gerber/`.
> - Ngày 07/10/2026, kiểm toán kỹ thuật trước khi đặt gia công phát hiện các điểm chốt:
>   1. **Thiếu cảm biến dò vạch:** Sân thi dùng băng dính đen, ra ngoài vạch = huỷ kết quả. Khắc phục ngay trên bo hiện tại (không cần sửa bo): Gắn module **ADS1115 I2C** (lấy 4 chân I2C từ header J6) + thanh 4 mắt TCRT5000 analog ở mũi xe.
>   2. **Chân PB2 (BOOT1):** Chân PB2 là BOOT1 trên F401, **BẮT BUỘC KHÔNG HÀN R4 (DNP)** để tránh kéo cao chân BOOT1 làm vô hiệu chế độ nạp USB DFU.
>   3. **Nâng cấp công tắc nguồn:** SW1 đã chuyển sang công tắc trượt **SD1200 / SS12D00 hàn xuyên lỗ (THT) 3 chân** chắc chắn.
>   4. **Lưu ý nét vẽ:** Đường `+BATT` thực tế 0.8 mm (~2 A), đường ra motor 0.25 mm (tránh kẹt bánh kéo dài). Diode D1 sụt ~0.45 V → đặt cảnh báo pin ở 6.6 V.
> Xem chi tiết: [`README.md`](../README.md) và [`docs/BOM.md`](BOM.md).

> **Project:** `D:\Project\Mircomouse`  
> **Target Board:** 2-Layer Carrier Board ($90.0 \times 81.5\text{ mm}$) for STM32F401RCT6 Kit + DRV8833 + 4x VL53L0X ToF  
> **Course Profile:** University Course Competition Arena ($180 \times 120\text{ cm}$, $3 \times 2$ grid of $60 \times 60\text{ cm}$ cells with D-pillars & central U-barrier)  
> **Engineering Toolchain:** KiCad 10.0 + Konnect MCP Server + `pcbnew` Python API + `kicad-cli`  
> **Methodology Template:** `Task → Material → Constraints → Output → Review`

---

## 0. STRATEGIC CONTEXT, COURSE PROFILE & TOOLCHAIN INTEGRATION

### 0.1. Course Map Analysis vs. Traditional Micromouse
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
* **Robot-to-Arena Ratio:** Robot dimensions are $90 \times 81.5\text{ mm}$ ($\approx 15\%$ of cell width). Unlike international 16x16 maze mice (which occupy 50–60% of cell width), our robot operates in wide hallways allowing high speeds, wide cornering radii, and generous clearance.
* **Navigation Trajectory & Obstacle Geometry:**
  1. **Launch:** Start at bottom arrow, enter Col 1 / Col 2.
  2. **Obstacle Avoidance:** Bypass two D-shaped obstacles on the left (Col 1) and avoid the bottom opening of the inverted U-wall in Col 2.
  3. **High-Speed Corridor:** Traverse the top $60\text{ cm}$ corridor above the U-wall.
  4. **Goal Descent:** Turn right into Col 3 and descend to target **X** at bottom-right.
* **Hardware & Sensor Directives:**
  - 4x VL53L0X ToF laser sensors operating at $3.3\text{V}$ (range up to $1.2\text{ m} - 2.0\text{ m}$).
  - **J4 (Front-Left Outer, $0.0^\circ$) & J6 (Front-Right Outer, $180.0^\circ$):** Straight vertical headers along outer edges for lateral corridor wall alignment ($90^\circ$ sideways).
  - **J3 (Front-Center-Left, $+30.0^\circ$) & J5 (Front-Center-Right, $+150.0^\circ$ / $-30.0^\circ$):** True chevron (`>`) layout angled forward at $\pm 30.0^\circ$ for forward wall, obstacle, and corner detection.
  - *Optical Outward Orientation:* Every sensor breakout board mounts with its black optical window facing outward into the environment. Header pin sequence from left to right (viewing the sensor chip) is: `1:VIN 2:GND 3:SCL 4:SDA 5:GPIO1(NC) 6:XSHUT`.
  - *Silkscreen & Optical FoV Requirement:* All 4 ToF headers must sit right at the PCB perimeter with zero copper/silk obstruction in their $25^\circ$ field-of-view cone.

---

### 0.2. Toolchain Architecture: Konnect MCP & KiCad-Happy Workflow

When executing PCB layout and routing with autonomous agents (DeepSeek Flash under ZCode Harness), follow the **KiCad-Happy & Konnect MCP Protocol**:

```
+-----------------------------------------------------------------------------------+
|                           KONNECT MCP SERVER (RUST)                               |
|                                                                                   |
|  [sch_components] [sch_wiring]  --> Eeschema AST & Symbol Table                   |
|  [pcb_board]      [pcb_components] --> Footprint coordinates & Edge.Cuts          |
|  [pcb_routing]    --> Tracks, Vias, Differential Pairs, Zones                     |
|  [verification]   --> Live DRC, Clearance, Connectivity Parity                    |
|  [manufacturing]  --> Gerbers, Excellon Drill, IPC-D-356, CPL                     |
+-----------------------------------------+-----------------------------------------+
                                          | Live IPC Socket / Batch CLI Fallback
                                          v
+-----------------------------------------------------------------------------------+
|                        KiCad 10 Native Engine & pcbnew                            |
|                 "C:\Program Files\KiCad\10.0\bin\python.exe"                      |
|                 "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"                   |
+-----------------------------------------------------------------------------------+
```

#### The Surgical Routing Rule (No Destructive Global Autorouters):
* Never run an unconstrained global autorouter that rips up hand-tuned power loops, destroys RF ground planes, and fragments thermal zones.
* Execute **surgical coordinate-based routing**:
  1. Identify target net endpoints (source pad coordinate $\to$ target pad coordinate).
  2. Route direct $45^\circ$-mitered tracks on the designated layer.
  3. Flush and re-fill ground zones (`ZONE_FILLER.UnfillAll()` $\to$ `ZONE_FILLER.FillAll()`).
  4. Run automated DRC regression gates via CLI.

#### The Autonomous Convergence Loop:
```
Pre-Flight Audit (DRC CLI)
       │
       ▼
Targeted Surgical Edit (Placement / Routing / Silk)
       │
       ▼
Atomic Zone Flush & Refill
       │
       ▼
Verification Gate (DRC Violations == 0, Unconnected == 0)
       │
       ├─► PASS ──► Git Commit Milestone
       └─► FAIL ──► Rollback (git restore) & Re-calibrate
```

---

## 1. PHASE 1: COMPONENT PLACEMENT REFINEMENT

### 1.1. Task
Optimize the 2D layout and physical placement of all 56 footprints on [`hardware/Mircomouse.kicad_pcb`](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_pcb). Group components into functional electrical domains, minimize high-current switching loops, and guarantee zero physical or courtyard overlaps.

### 1.2. Material
* Target PCB: [`hardware/Mircomouse.kicad_pcb`](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_pcb)
* Schematic Netlist: [`hardware/Mircomouse.net`](file:///D:/Project/Mircomouse/hardware/Mircomouse.net)
* Footprint Library: [`hardware/Mircomouse.pretty/`](file:///D:/Project/Mircomouse/hardware/Mircomouse.pretty)
* Prototype Reference Layout: [`recon/pcb_full.png`](file:///D:/Project/Mircomouse/recon/pcb_full.png)
* Automation Generator: [`hardware/tools/sync_pcb.py`](file:///D:/Project/Mircomouse/hardware/tools/sync_pcb.py)

### 1.3. Constraints
1. **Strict Board Outline:** Keep all copper and packages $\ge 0.5\text{ mm}$ inside the $90.0 \times 81.5\text{ mm}$ `Edge.Cuts` boundary.
2. **Mounting Hole Annular Isolation:** Maintain $\ge 1.5\text{ mm}$ clearance around the 4 motor mounting holes ($\varnothing 5.0\text{ mm}$ holes at $(120.75, 113.50)$, $(138.55, 113.50)$, $(120.75, 168.00)$, $(138.55, 168.00)$) for mechanical bracket screws.
3. **Domain Partitioning:**
   - *Noisy Power Domain:* J12 (Buck module), J11 (Battery), SW1 (Power Switch), C3/C10 (100µF Tantalum bulk) confined to bottom periphery.
   - *Motor Driver Domain:* J2 (DRV8833 socket), J7/J8 (Motor headers), C4/C5/C6 (VM bulk) clustered centrally between wheel notches.
   - *Clean Digital Domain:* U1 (STM32 Black Pill socket), J3–J6 (ToF array), I2C pullup resistors R14/R15 placed in top/forward sections.
4. **ToF Sensor Line-of-Sight:** Headers J4 (Left $45^\circ$), J3 (Center-Left), J5 (Center-Right), J6 (Right $45^\circ$) must face outward at the front edge with zero obstacles in their optical cones.

### 1.4. Output
* Refined coordinate dictionary in `hardware/tools/sync_pcb.py`.
* Cleaned board file `hardware/Mircomouse.kicad_pcb`.
* Visual verification render `hardware/pcb_top_render.png`.

### 1.5. Review Criteria
* Run: `& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb drc --severity-all hardware/Mircomouse.kicad_pcb`
* **Pass threshold:** `shorting_items: 0`, `clearance: 0`, `courtyards_overlap: 0`, `invalid_outline: 0`.

---

## 2. PHASE 2: NETCLASSES & DESIGN RULES DEFINITION

### 2.1. Task
Configure production design rules for JLCPCB 2-layer fabrication and set up netclass definitions categorizing all 53 nets into appropriate copper widths and clearances.

### 2.2. Material
* Project Configuration: [`hardware/Mircomouse.kicad_pro`](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_pro)
* Board File: [`hardware/Mircomouse.kicad_pcb`](file:///D:/Project/Mircomouse/hardware/Mircomouse.kicad_pcb)
* IPC-2152 current carrying standard for 1 oz copper ($35\text{ µm}$).

### 2.3. Constraints
Configure 4 discrete Netclasses in `hardware/Mircomouse.kicad_pro`:
1. `Power_HighCurrent` (`+BATT`, `MOT_L_P`, `MOT_L_N`, `MOT_R_P`, `MOT_R_N`):
   - Width: $1.20\text{ mm}$ (motor branches) to $1.50\text{ mm}$ (main battery loop).
   - Clearance: $0.30\text{ mm}$.
   - Via drill / size: $0.40\text{ mm} / 0.80\text{ mm}$.
2. `Power_Regulated` (`+5V0`, `+3V3`):
   - Width: $0.60\text{ mm} - 0.80\text{ mm}$.
   - Clearance: $0.25\text{ mm}$.
   - Via drill / size: $0.30\text{ mm} / 0.60\text{ mm}$.
3. `Signal_I2C` (`I2C1_SCL`, `I2C1_SDA`):
   - Width: $0.30\text{ mm}$.
   - Clearance: $0.25\text{ mm}$ (isolated from fast motor PWM switching signals).
4. `Default` (General GPIOs, Encoders, DIP switches, Buttons, LEDs):
   - Width: $0.25\text{ mm}$.
   - Clearance: $0.20\text{ mm}$.
   - Via drill / size: $0.30\text{ mm} / 0.60\text{ mm}$.

### 2.4. Output
* JSON netclass structures registered inside `"net_settings"` in `hardware/Mircomouse.kicad_pro`.

### 2.5. Review Criteria
* Validate in KiCad CLI: run board inspection script to ensure all 53 nets inherit their assigned track widths.

---

## 3. PHASE 3: ROUTING STRATEGY & IMPLEMENTATION

### 3.1. Task
Route all 148 unrouted net connections on the 2-layer board using a deterministic topological hierarchy: Power trunks $\to$ Motor loops $\to$ Sensitive analog/I2C $\to$ GPIO control lines.

### 3.2. Material
* KiCad 10 Python API (`pcbnew`)
* Script generator: `hardware/tools/route_pcb.py` or interactive KiCad GUI router.
* Netlist: [`hardware/Mircomouse.net`](file:///D:/Project/Mircomouse/hardware/Mircomouse.net)

### 3.3. Constraints
1. **Layer Hierarchy:**
   - **F.Cu (Top Layer):** Primary signal layer and short localized power branches.
   - **B.Cu (Bottom Layer):** Dedicated continuous Ground Return Plane. Only use B.Cu for short perpendicular jumper traces when top-layer routing is completely blocked.
2. **Decoupling Capacitor Routing Order:**  
   Every decoupling capacitor (`C9`, `C11`, `C12`, `C13` for STM32; `C4`, `C5`, `C6` for DRV8833) must be connected in-line:
   $$\text{Voltage Rail} \longrightarrow \text{Capacitor Pad} \longrightarrow \text{IC Power Pin}$$
   Never connect the IC pin directly to the trunk while tapping the capacitor off a stub.
3. **Inductive Motor Loop Cancellation:**  
   Route `MOT_L_P` / `MOT_L_N` and `MOT_R_P` / `MOT_R_N` as tightly coupled parallel pairs from J2 to J7/J8 to minimize radiated EMI.
4. **Corner Angles:** No $90^\circ$ sharp corners; all track turns must use $45^\circ$ miters.

### 3.4. Output
* Fully routed tracks on `hardware/Mircomouse.kicad_pcb`.
* Ratsnest status: $100\%$ connected (0 unrouted airwires).

### 3.5. Review Criteria
* Command: `& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb drc hardware/Mircomouse.kicad_pcb`
* **Pass threshold:** `unconnected_items: 0`.

---

## 4. PHASE 4: GROUND POURS & THERMAL MANAGEMENT

### 4.1. Task
Inject solid Ground Copper Pours (`GND`) on both `F.Cu` and `B.Cu` layers, configure thermal relief spokes on all solderable pads, and insert ground stitching vias.

### 4.2. Material
* `hardware/Mircomouse.kicad_pcb`
* Net: `GND` (Net Code 1)
* Boundary polygon from `Edge.Cuts`

### 4.3. Constraints
1. **Zone Clearances:**
   - Clearance to other tracks: $0.35\text{ mm}$.
   - Minimum copper edge clearance to `Edge.Cuts`: $0.50\text{ mm}$.
2. **Thermal Relief Parameters:**
   - Spoke width: $0.40\text{ mm}$ with 4 spokes ($90^\circ$) on all through-hole pins (J1..J10) to prevent heat sinking during manual soldering.
   - Solid copper connections on SMD ground thermal pads where heat dissipation is required.
3. **Ground Stitching:**
   - Place stitching vias ($\varnothing 0.60\text{ mm}$, drill $0.30\text{ mm}$) along ground islands and perimeter every $10\text{--}15\text{ mm}$.
   - Dense stitching around DRV8833 driver and buck converter GND pads.
4. **Island Suppression:** Automatically delete isolated copper patches smaller than $5.0\text{ mm}^2$.

### 4.4. Output
* Filled polygon zones on F.Cu and B.Cu saved in `hardware/Mircomouse.kicad_pcb`.

### 4.5. Review Criteria
* Command: `kicad-cli pcb drc hardware/Mircomouse.kicad_pcb`
* **Pass threshold:** `isolated_copper: 0`, `starved_thermal: 0`, `zones_intersect: 0`.

---

## 5. PHASE 5: COMPREHENSIVE FOOTPRINT SILKSCREEN (`F.SilkS` / `B.SilkS`) MARKING SPECIFICATION

### 5.1. Task
Apply an exhaustive, component-by-component silkscreen legend audit across all 56 footprints on `F.SilkS` (and `B.SilkS` for bottom-mounted SW2). Guarantee 100% Net-Silkscreen Parity (pad-by-pad spatial coordinate alignment) to prevent catastrophic reverse-wiring or reversed battery insertion during bench testing.

### 5.2. Material
* Target Board: `hardware/Mircomouse.kicad_pcb`
* Footprint Library: `hardware/Mircomouse.pretty/`
* Netlist & Pinout Map: [`docs/GPIO_MAP.md`](file:///D:/Project/Mircomouse/docs/GPIO_MAP.md)

### 5.3. Constraints & Design Rules
1. **Text Typography:**
   - Font: KiCad Default Sans Serif.
   - Text Size: Height $1.0\text{ mm}$, Width $1.0\text{ mm}$, Thickness $0.15\text{ mm}$ (guarantees JLCPCB silkscreen legibility).
   - High-density passive tags: Height $0.8\text{ mm}$, Width $0.8\text{ mm}$, Thickness $0.12\text{ mm}$.
2. **Clearance to Exposed Copper:**
   - Silkscreen must maintain $\ge 0.15\text{ mm}$ clearance from all solder mask apertures.
   - Zero ink on solderable pads (`silk_over_copper: 0`).
3. **Net-Silkscreen Parity Enforcement:**
   - Every connector pin label printed on silk must correspond **pad-by-pad in physical spatial sequence** to the electrical net connected to that pad.
   - Pin 1 must always have a distinct visual marker (square pad + bold white dot $\varnothing 0.8\text{ mm}$ on silk).

---

### 5.4. Master Component Silkscreen Marking Table

| Ref | Component | Layer | Pin 1 Marker | Exact Silkscreen Markings & Legends | Placement & Orientation Rules |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **J11** | LiPo Battery 2-Pad SMD | `F.SilkS` | Square Pad 1 | **`+`** at Pad 1 (Top), **`-`** at Pad 2 (Bottom)<br>`7.4V LiPo BATT` | Place bold `+` ($1.5\text{ mm}$) directly above Pad 1; text outside solder pad. |
| **SW1** | SPDT Power Switch | `F.SilkS` | Pin 1 | `ON` (towards Pin 1), `OFF` (towards Pin 3)<br>`POWER` | Place `ON` / `OFF` next to sliding throw positions. |
| **J12** | Buck Converter Module 17.5x12 | `F.SilkS` | Pad 1 (IN+) | `IN+` (Pad 1), `IN-` (Pad 2)<br>`OUT+` (Pad 3), `OUT-` (Pad 4)<br>`Buck 5V 3A` | Outer text outside pads; module rectangular outline marked on silk. |
| **C3** | 100µF 16V Tantalum (Buck In) | `F.SilkS` | Pad 1 (Anode) | Bold **`+`** at Pad 1, `100uF 16V` | White polarity band on anode side matching Case D package. |
| **C10** | 100µF 16V Tantalum (Buck Out) | `F.SilkS` | Pad 1 (Anode) | Bold **`+`** at Pad 1, `100uF 16V` | White polarity band on anode side matching Case D package. |
| **U1** | STM32F401 Kit 2x20 Socket | `F.SilkS` | Pad 1 (Top-Left) | **Pin 1 Dot** ($\varnothing 0.8\text{ mm}$) at top-left<br>**Row A (Left):** `1:VBAT 3:13 5:14 7:15 9:RST 11:A0 13:A1 15:A2 17:A3 19:A4 21:A5 23:A6 25:A7 27:B0 29:B1 31:B2 33:B10 35:3V3 37:GND 39:5V`<br>**Row B (Right):** `2:B12 4:B13 6:B14 8:B15 10:A8 12:TX 14:RX 16:A11 18:A12 20:A15 22:B3 24:B4 26:B5 28:B6 30:B7 32:SCL 34:SDA 36:5V 38:GND 40:3V3`<br>**Center:** `STM32F401RCT6 Black Pill`<br>**Bottom:** `USB-C Port ↓` | Row A text aligned along left header; Row B text aligned along right header. Arrow points to board bottom. |
| **J2** | DRV8833 Dual H-Bridge 2x06 | `F.SilkS` | Pad 1 (Top-Left) | **Pin 1 Dot** at top-left<br>**Left Row:** `1:EEP 3:O1 5:O2 7:O3 9:O4 11:FLT`<br>**Right Row:** `2:IN4 4:IN3 6:GND 8:VCC 10:IN2 12:IN1`<br>**Center:** `DRV8833` | Legible text between the two rows of socket pins. |
| **J7** | Left Motor + Encoder (1x06) | `F.SilkS` | Pad 1 (Left) | `1:M+ 2:3V3 3:ENC_A 4:ENC_B 5:GND 6:M-`<br>`MOTOR_LEFT` | Linear text directly adjacent to header pins. Pin 1 square pad. |
| **J8** | Right Motor + Encoder (1x06) | `F.SilkS` | Pad 1 (Left) | `1:M+ 2:3V3 3:ENC_A 4:ENC_B 5:GND 6:M-`<br>`MOTOR_RIGHT` | Linear text directly adjacent to header pins. Pin 1 square pad. |
| **J4** | ToF 2 (Front-Left Outer) | `F.SilkS` | Pad 1 (Top) | `1:VIN 2:GND 3:SCL 4:SDA 5:GP1 6:XSH`<br>`ToF_FRONT_LEFT` | Vertical header at $X=173.0, Y=104.5$, rotation $0^\circ$. |
| **J3** | ToF 1 (Front-Center-Left) | `F.SilkS` | Pad 1 (Outer) | `1:VIN 2:GND 3:SCL 4:SDA 5:GP1 6:XSH`<br>`ToF_FRONT_CENTER_L` | Angled $+30^\circ$ forming the upper chevron wing. Pin 6 at chevron apex. |
| **J5** | ToF 3 (Front-Center-Right) | `F.SilkS` | Pad 1 (Outer) | `1:VIN 2:GND 3:SCL 4:SDA 5:GP1 6:XSH`<br>`ToF_FRONT_CENTER_R` | Angled $+150^\circ$ ($-30^\circ$) forming the lower chevron wing. Pin 6 at chevron apex. |
| **J6** | ToF 4 (Front-Right Outer) | `F.SilkS` | Pad 1 (Bottom) | `1:VIN 2:GND 3:SCL 4:SDA 5:GP1 6:XSH`<br>`ToF_FRONT_RIGHT` | Vertical header at $X=173.0, Y=177.0$, rotation $180^\circ$. |
| **J9** | Jumpers 1x04 (PC14/PC15) | `F.SilkS` | Pad 1 (Left) | `1:3V3 2:PC14 3:PC15 4:GND`<br>`J9_JUMPERS` | Marked above header pins near top edge. |
| **J10** | Debug Header 2x03 | `F.SilkS` | Pad 1 (Top-Left) | `1:3V3 2:GND`<br>`3:TX 4:RX`<br>`5:SCL 6:SDA`<br>`DEBUG` | Aligned with pin rows at bottom-right corner. |
| **SW2** | 3-Position DIP Switch | `B.SilkS` | Pad 1 | `ON` indicator<br>`1:SAFE/FAST  2:AVOID  3:TEST`<br>`B.SilkS: DIP_SWITCH` | Mounted on Bottom layer. Silkscreen placed on `B.SilkS` mirrored correctly. |
| **SW3** | Push Button 1 | `F.SilkS` | Pad 1 | `MODE` (PB5) | Centered next to button body. See erratum E1. |
| **SW4** | Push Button 2 | `F.SilkS` | Pad 1 | `START` (PA15) | Centered next to button body. See erratum E1. |
| **LED1** | Power Indicator (Green 0805) | `F.SilkS` | Cathode Pad 2 | Cathode dot / bar<br>`3V3` | Placed next to LED body, clear of pads. |
| **LED2** | Status Indicator 1 (White 0805)| `F.SilkS` | Cathode Pad 2 | Cathode dot / bar<br>`STAT1 (PB0)` | Placed next to LED body. |
| **LED3** | Status Indicator 2 (White 0805)| `F.SilkS` | Cathode Pad 2 | Cathode dot / bar<br>`STAT2 (PB1)` | Placed next to LED body. |
| **LED4** | Status Indicator 3 (White 0805)| `F.SilkS` | Cathode Pad 2 | Cathode dot / bar<br>`STAT3 (PB10)` | Placed next to LED body. |
| **R1–R19**| Resistors (0805/0603) | `F.SilkS` | — | Reference & Value (e.g. `R1 10k`, `R14 4.7k`) | Placed adjacent to component body at 0° or 90°. Zero overlap with pads. |
| **C1–C17**| Ceramic Caps (0805/0603) | `F.SilkS` | — | Reference & Value (e.g. `C9 100nF`, `C4 10uF`) | Placed adjacent to component body at 0° or 90°. |
| **Board** | Project Branding & Revision | `F.SilkS` & `B.SilkS` | — | `UET Micromouse Carrier v2.0`<br>`Designed for STM32F401RCT6`<br>`UET Micromouse Team - 2026` | Emblazoned on free copper/silk areas on front and back. |

#### Errata to this table

**E1 — SW3 / SW4 are transposed in the table above.** The schematic,
`hardware/Mircomouse.net` and [`docs/GPIO_MAP.md`](GPIO_MAP.md) all assign
**SW3 = `BTN_MODE` (PB5)** and **SW4 = `BTN_START` (PA15)**. This table had them
the other way round. The board is marked to match the netlist, because
net-silk parity is what prevents a button being wired to the wrong MCU pin.
The rows above have been corrected.

**E2 — the second tantalum is C5, not C10.** This table lists C10 as the
"100 µF 16V Tantalum (Buck Out)". The schematic and `hardware/Mircomouse.net`
place the two 100 µF 16 V tantalums at **C3** (buck input, pad 1 = `+BATT`) and
**C5** (DRV8833 `VM` bulk, pad 1 = `+BATT`); **C10** is a 0603 100 nF ceramic.
The polarity-plus marking described in the C10 row is therefore applied to C5,
and C10 is marked as an ordinary ceramic. Note that
[`docs/BOM.md`](BOM.md) still describes a three-tantalum fit (`C1`, `C2`, `C3`)
and a 10 µF `C1`; that file predates the final schematic values and should be
regenerated from the netlist.

**E3 — J10 has no free board area at the bottom-right corner.** The 45°
J6 ToF header occupies the corner this table assumed, so J10 sits further left
along the bottom edge and its legends are placed outward from each pad column.

---

### 5.5. Output
* Polished silkscreen layers on `F.SilkS` and `B.SilkS` in `hardware/Mircomouse.kicad_pcb`.
* Generated manufacturing Gerbers (`.gbr`) and drill files (`.drl`) in `fab/`.
* Exported assembly documentation (InteractiveHtmlBom and 3D renders).

### 5.6. Review Criteria
* Run: `& "C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb drc --severity-all hardware/Mircomouse.kicad_pcb`
* **Pass threshold:**  
  `silk_over_copper: 0`, `silk_overlap: 0`, `silk_edge_clearance: 0`.

---

## 5A. EXECUTION RECORD — PHASE 1 AND PHASE 5

Status: **complete and verified.** `kicad-cli pcb drc --severity-all` reports
**0 violations**. Board is regenerated deterministically by
[`hardware/tools/sync_pcb.py`](../hardware/tools/sync_pcb.py).

### 5A.1. Tooling

| File | Role |
| :--- | :--- |
| [`sync_pcb.py`](../hardware/tools/sync_pcb.py) | Builds the whole board from `Mircomouse.net`: Edge.Cuts, 53 nets, all 56 footprints at the Phase 1 coordinates, then runs the Phase 5 silk pass. Deterministic and idempotent. |
| [`silkscreen.py`](../hardware/tools/silkscreen.py) | The section 5.4 marking table as code. Pin legends are generated from real pad geometry and checked against live pad nets. |
| [`silkscreen_core.py`](../hardware/tools/silkscreen_core.py) | Exact-geometry silk placer: every candidate is converted to a real polygon and tested against pads, existing silk, board edge and keepouts, then nudged until it fits. |
| [`fix_library_silk.py`](../hardware/tools/fix_library_silk.py) | One-off repair of library silk that crossed its own pads (LED, buck module). |
| [`verify.sh`](../hardware/tools/verify.sh) | The full acceptance gate. Run `bash hardware/tools/verify.sh`. |
| [`audit_silk.py`](../hardware/tools/audit_silk.py) | Checks every row of the section 5.4 table is actually present on the board. |
| [`check_labels.py`](../hardware/tools/check_labels.py) | Catches drifted, duplicated and mis-attributed legends — the failure that makes a bench legend misleading rather than merely absent. |
| [`check_silk_all.py`](../hardware/tools/check_silk_all.py) | Every silk item against every other silk item on the same layer. |
| [`check_clearance.py`](../hardware/tools/check_clearance.py) | Real pad-to-pad clearance. **Needed because this project's `min_clearance` is still 0.0 mm** (phase 2 raises it), so DRC cannot report an overlapping-pad short. |

### 5A.2. Phase 1 changes

Each move below was forced by a DRC error or a mechanical keepout.

| Ref | Problem | Fix |
| :--- | :--- | :--- |
| C3 | Straddled the bottom wheel-notch ceiling (`copper_edge_clearance`) | Moved to (126.0, 162.0) |
| C16 | Inside the U1 courtyard (`courtyards_overlap`) | Moved to (167.2, 174.5) |
| C17 | Was left behind when J10 moved | Follows J10 at (173.27, 171.5) |
| R9 | Sitting on mounting hole H2 (`copper_edge_clearance`) | Moved to (145.5, 108.6) |
| R10 | Inside the U1 courtyard (`courtyards_overlap`) | Moved to (103.0, 105.0) |
| R16 | Inside the relocated J9 courtyard (`courtyards_overlap`) | Moved to (172.0, 150.0) |
| R18 | Only 2.4 mm from J5, so its tag read as J5's | Moved to (180.0, 161.0) |
| R5–R8 | 4 mm from the LED column; neither column had a lane for a tag | Widened to 7 mm pitch at x = 179.0 |
| SW2 | Courtyard intruded on mounting hole H1 | Moved to (108.0, 112.0) |
| SW2 | Was on `F.Cu`; BOM, recon notes and section 5.4 all say it is **bottom-mounted** | Flipped to `B.Cu` |
| SW3, SW4 | Stacked 6 mm apart while the body is 13 mm wide, so neither could carry a legend | Side by side at 13.5 mm pitch |
| SW3, SW4 | Placed inside the top wheel notch, pads outside Edge.Cuts | Moved into the top band |
| C9, C11, C12, C13 | Scattered away from U1 | Grouped beside U1's pad rows so decoupling runs rail → cap → IC pin |
| J10 | The 45° J6 header leaves no free corner at the bottom-right | Moved to (172.0, 174.5) |
| J9 | Inside the relocated SW3 courtyard | Moved to (168.0, 106.0) |

Two **library** footprints also had silk crossing their own pads, which DRC
reports as `silk_over_copper`:

* `LED_0805_2012Metric_Mircomouse` — three body bars drawn straight across both
  pads. Removed; the outline rectangle and filled cathode dot already carry the
  polarity.
* `Buck_Module_17.5x12mm_Mircomouse` — the 17.5 × 12 mm body had its vertical
  edges inside the pad x-span, plus six polarity ticks on top of the pads. The
  body is now redrawn with its vertical edges only in the gap between pad rows.

### 5A.3. Phase 5 result

* 170 text items on `F.SilkS`, 8 on `B.SilkS` (SW2's mirrored legend plus
  branding), 4 outline segments, 14 pin-1 dots.
* Typography: 162 legends at 1.0 / 1.0 / 0.15 mm, 12 high-density passive tags
  at 0.8 / 0.8 / 0.12 mm, 4 bold polarity marks at 1.5 / 1.5 / 0.25 mm — all per
  section 5.3.
* Net-silk parity: **OK**. Every connector legend is generated pad-by-pad from
  the footprint's real pad order and validated against that pad's live net
  (`verify_parity`), and the two 2-column sockets are additionally checked for
  physical top-to-bottom pin order (`verify_pin_order`).
* Renders: [`pcb_top_render.png`](../hardware/pcb_top_render.png),
  [`pcb_bottom_render.png`](../hardware/pcb_bottom_render.png).

### 5A.4. Known deviations from section 5.4

1. **SW3/SW4 transposed** in the table — see erratum E1. Board follows the netlist.
2. **C5, not C10, is the second tantalum** — see erratum E2.
3. **J10 legends are placed outward** from each pad column rather than between
   them: the two columns are only 2.54 mm apart, so no label fits between them
   without touching both pads.
4. **`USB-C Port ↓` has no arrow.** The board's stroke font has no arrow glyph;
   the label reads `USB-C Port` and is positioned at the board's bottom edge,
   which conveys the same orientation.
5. **Section 5.5 gerbers are not generated yet.** They belong to phase 6 / the
   manufacturing pass and were outside this task's scope.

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
