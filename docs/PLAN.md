# PLAN.md — Micromouse Carrier v2: FULL ROUTING & MANUFACTURING EXECUTION PLAN

**Status:** APPROVED-FOR-EXECUTION (planning only — no board edits made by this document)
**Date:** 2026-10-01
**Target board:** [`hardware/Mircomouse.kicad_pcb`](hardware/Mircomouse.kicad_pcb) — 2-layer SMD carrier, 90.0 × 81.5 mm (Edge.Cuts bbox X 101.14–191.13, Y 58.44–139.94)
**Scope:** Route 100 % of remaining nets, 0 DRC errors, 0 unconnected items, continuous B.Cu GND shield, via stitching, JLCPCB manufacturing package in `gerber/`.
**Frozen (out of scope):** component placement (64 footprints, commit `7b0a291`), silkscreen (Phase 5 of prior plan, verified), schematics (`hardware/01…05_*.kicad_sch`).
**Supersedes:** routing phases of [`docs/PCB_ROUTING_PLAN.md`](docs/PCB_ROUTING_PLAN.md) (that document describes an older board iteration and is FROZEN; its netclass/silk tables remain useful reference only).

---

## 1. CURRENT-STATE AUDIT (extracted from the board file, 2026-10-01)

| Item | Value | Consequence for this plan |
| :--- | :--- | :--- |
| Footprints | 64 (C1–C18, D1, J2–J12, LED1–6, R1–R21, SW1–4, U1, U2, LOGO) | Placement frozen; route around it |
| Real nets | 47 | All must be routed or poured |
| Intentional NC pads | 11 (`J3–J6:5 GPIO1`, `SW1:3`, `U1:1 VBAT`, `U1:9 NRST`, `U1:16 PA11`, `U1:18 PA12`, `U2:5 XDA`, `U2:6 XCL`) | Excluded from ratsnest budget; DRC must not flag them |
| Ratsnest budget | ≈156 pad-to-pad connections (Σ pads−1); GND (42 links) resolved by zone pour → **≈114 track connections + GND stitching vias** | Work estimate for Phases 1–4 |
| Existing tracks | 1 orphan segment: `+BATT`, 1.0 mm, (110.40, 115.97)→(110.40, 115.72), uuid `ed39fba4…` | Phase 1: inspect (likely R1 pad-1 feed), extend into the new +BATT topology or delete |
| Existing vias | 0 | All vias created by this plan |
| Existing zones | 1 orphan F.Cu zone, uuid `ddb58856…`, polygon rect (97.5,55)–(195,145) **outside** Edge.Cuts, fill = isolated islands only, no usable net connection | Phase 5: delete and recreate properly (outline-clipped, net GND) |
| Net classes (`Mircomouse.kicad_pro`) | Default 0.25/0.20; Power_HighCurrent 1.0/0.30 (via 0.8/0.4); Power_Regulated 0.6/0.25; Signal_I2C 0.3/0.25; patterns assigned for +BATT, MOT_L_*, MOT_R_*, +3V3, +5V0, I2C1_* | §2 retunes widths/clearances to the spec below and adds missing patterns |
| Board setup | via tenting front+back = yes | Stitching vias will be tented — acceptable for JLCPCB |
| Missing tooling | `hardware/tools/*.py` and `hardware/Mircomouse.net` no longer exist on disk | Execution uses Konnect MCP + pcbnew batch scripts (KiCad 10 python) + `kicad-cli`; recreate helper scripts under `hardware/tools/` as needed |
| Mounting holes (M2, Ø2.4) | (121.885, 71.937), (139.685, 71.937), (121.885, 126.437), (139.685, 126.437) | Keepout Ø ≥ 5.4 mm (hole + 1.5 mm clearance) around each |
| Bottom wheel notch | rectangular cut-out ≈ x 112–162 at the bottom edge | The “bottom perimeter” channel for +BATT Option B is the band **between the lower mounting holes (y = 126.44) and the notch ceiling**, i.e. y ≈ 129–132 |

### 1.1 Net inventory → net-class assignment (all 47 nets)

| Net | Pads | Members (key pads) | Class |
| :--- | :-- | :--- | :--- |
| +BATT | 8 | J12:1, J2:8, D1:1, C3:1, C5:1, C6:1, C15:1, R1:1 | Power_HighCurrent |
| Net-(J11-+) | 4 | J11:1, SW1:1 (×3 pads) | Power_HighCurrent |
| Net-(D1-A) | 2 | SW1:2, D1:2 | Power_HighCurrent |
| MOT_L_P / MOT_L_N | 2+2 | J2:3→J7:1, J2:5→J7:6 | Power_HighCurrent |
| MOT_R_P / MOT_R_N | 2+2 | J2:7→J8:1, J2:9→J8:6 | Power_HighCurrent |
| +5V0 | 5 | J12:3, C16:1, U1:39, U1:36, J10:2 | Power_Regulated |
| +3V3 | 38 | U1:35, U1:40 + 3 cluster loads (see §4.2) | Power_Regulated |
| I2C1_SCL / I2C1_SDA | 7+7 | U1:32/34, R5/R6:2, U2:3/4, J3–J6:3/4 | Signal_Critical (I2C) |
| MOT_IN1…4 | 2 each | U1:11/13/15/17 → J2:12/10/4/2 | Signal_Critical |
| MOT_EEP | 2 | U1:21, R3:1 | Signal_Critical |
| Net-(J2-EEP) | 2 | R3:2, J2:1 | Signal_Critical |
| MOT_FAULT | 3 | U1:31, R4:1, J2:11 | Signal_Critical |
| VBAT_SENSE | 4 | R1:2, R2:1, C14:1 (divider node), U1:19 | Signal_Critical (analog) |
| MPU_INT | 2 | U1:3, U2:8 | Signal_Critical |
| XSHUT_1…4 | 3 each | U1:2/4/6/8, R13–R16:2, J3–J6:6 | Signal_LowSpeed |
| ENC_L_A/B, ENC_R_A/B | 2 each | U1:23/25/28/30, J7:3/4, J8:3/4 | Signal_LowSpeed |
| LED_STATUS_1…3 | 2 each | U1:27/29/33, LED2/3/4:1 | Signal_LowSpeed |
| Net-(LED1-K), Net-(LED2-A)…Net-(LED6-A) | 2 each | LED↔series-resistor chains (R7, R17–R21) | Signal_LowSpeed |
| BTN_MODE, BTN_START | 4 each | SW3/SW4:1, R8/R9:2, C12/C13:1, U1:26/20 | Signal_LowSpeed |
| DIP_SW1…3 | 3 each | SW2:1/2/3, R10–R12:2, U1:10/22/24 | Signal_LowSpeed |
| UART1_TX/RX | 2 each | U1:12/14 → J10:5/4 (HC-05 RXD/TXD crossed) | Signal_LowSpeed |
| JUMP_PC14/15 | 2 each | U1:5/7, J9:2/3 | Signal_LowSpeed |
| GND | 44 | all IC/connector/cap ground pads + J10:3 | Zone pour (both layers) |

Decoupling-cap stubs (C1, C2, C4, C6, C8, C9, C11–C13, C15–C17) are routed **at their rail's class width** with the inline order *rail → cap pad → IC pin* (no cap-on-stub taps).

J10 is configured as a dedicated 1×06 direct-plug header for the HC-05 Bluetooth module (pinout: 1=EN/NC, 2=+5V0, 3=GND, 4=UART1_RX [to HC-05 TXD], 5=UART1_TX [to HC-05 RXD], 6=STATE/NC).

---

## 2. DESIGN RULES & NET-CLASS CONFIGURATION (Phase 0 — do first)

Retune `net_settings.classes` in `hardware/Mircomouse.kicad_pro` (and mirror into the board) to:

| Class | Width | Clearance | Via Ø/drill | Nets (patterns) |
| :--- | :--- | :--- | :--- | :--- |
| Power_HighCurrent | 1.00 mm trunk / 0.80 mm motor branches (spec band 0.80–1.00, F.Cu) | 0.30 | 0.8 / 0.4 | `+BATT`, `MOT_L_*`, `MOT_R_*`, `Net-(J11-+)`, `Net-(D1-A)` |
| Power_Regulated | 0.50 mm (+3V3 may neck to 0.40 mm inside dense clusters) | 0.25 | 0.6 / 0.3 | `+5V0`, `+3V3` |
| Signal_Critical | 0.25 mm | 0.25 | 0.6 / 0.3 | `I2C1_*`, `MOT_IN*`, `MOT_EEP`, `Net-(J2-EEP)`, `MOT_FAULT`, `VBAT_SENSE`, `MPU_INT` |
| Signal_LowSpeed | 0.25 mm (0.20 mm permitted only inside LED/DIP clusters) | 0.25 | 0.6 / 0.3 | everything else (default class retuned: clearance 0.20 → 0.25) |
| GND | zone | 0.30 to copper | 0.6 / 0.3 stitching | `GND` |

Additional board-level rules:
- Global min clearance 0.25 mm; min track 0.20 mm; min via drill 0.30 mm (all inside JLCPCB 2-layer capability).
- 45° miters only, no 90° corners; no acute angles.
- Copper ≥ 0.5 mm inside Edge.Cuts; ≥ 1.5 mm clearance around the four M2 holes.
- Raise the project `min_clearance` from 0.0 mm **before** any DRC gate — until then DRC cannot report shorts (known gap from the prior plan).

---

## 3. LAYER & CORRIDOR STRATEGY

- **F.Cu:** all signal and power routing (single signal layer).
- **B.Cu:** strictly one unbroken GND plane (target ≥ 95 % copper after clearances). No signal jumps on B.Cu; if a crossover is truly unavoidable (last resort, max 2–3 links), it must be a short perpendicular strap re-entered by two stitching vias and recorded as a deviation.
- **No routing under the U1 Black-Pill socket interior** (x 146.4–161.7 between pad columns) except the sanctioned south-end escape lanes below.

### 3.1 Corridor / lane allocation (nominal coordinates; snap to real pad centers at execution, verify by DRC)

| Lane | Band | Carries |
| :--- | :--- | :--- |
| L1 Central corridor | x 127–143, y 84–124 | MOT_IN1–4 vertical runs to J2; +BATT tap to J2:8; C6/C15 stubs |
| L2 U1 south escape stack | y 123.2–132.5, x 146–162 (under socket south end) | from bottom up: XSHUT fan (y≈123.5–125.0, 4×0.6 mm pitch), MOT_IN escape (y≈125.6–127.4), VBAT_SENSE (y≈128.2), +BATT perimeter trunk (y≈129.5–132) |
| L3 Bottom perimeter channel | y 129–132, x 108–158 (between lower M2 holes and wheel-notch ceiling) | +BATT Option-B trunk |
| L4 Right lane | x 166–178 | XSHUT north run (x≈166), +3V3 east trunk & ToF VIN daisy (x≈177–178, perimeter side of headers), I2C trunk (x≈172–173), keep ≥0.25 between lanes |
| L5 Top band | y 60–72 | +3V3 west trunk entry, UART/J9 stubs, U1:36↔39 +5V0 wrap |
| L6 Left lane | x 104–113 | battery/switch/diode cluster, LED & DIP clusters, VBAT_SENSE west run (y≈112) and north run (x≈108) |
| Keepouts | M2 holes ±2.7 mm; wheel notches; ToF J3–J6 25° optical cones at the board edge; socket interiors | no copper except GND pour clearance |

---

## 4. PHASES 1–4: ROUTING

### Phase 1 — +BATT re-route, Option B (bottom perimeter)
1. Ensure the board is clean of old tracks (user cleared previous trace; 0 orphan stubs).
2. Build the battery chain:
   - `Net-(J11-+)` (0.80–1.0 mm): `J11:1 (105.00, 113.50)` (1x02 male pin header, pin 1 `+`) detours west to $X = 102.50$ to clear `C3`, runs south along board edge, then into `SW1:1 (103.82, 135.96)`.
   - `J11:2 (105.00, 116.04)`: Pin 2 (`-` / GND) through-hole connects directly to GND copper/plane.
   - `Net-(D1-A)` (1.0 mm): `SW1:2 (106.36, 135.96)` runs northeast at $Y \approx 134.50$ (above switch, clear of bottom notch) to `D1:2 (117.27, 126.67)` (Anode).
3. Local cluster on F.Cu:
   - `D1:1 (113.27, 126.67)` (+BATT origin) connects to `C5:1 (118.91, 121.63)` via (115.0, 123.5) with 1.0 mm track.
   - `D1:1` connects to `C3:1 (103.04, 127.55)` with 0.8–1.0 mm track via (111.0, 128.9) and (104.4, 128.9).
   - Branch north up L6 along $X = 111.0$ into `R1:1 (110.40, 115.72)`.
4. DRV8833 VM feed (0.80 mm):
   - From `R1:1 (110.40, 115.72)` north along $X = 108.84$ in L6, turn east between LED3/LED4 ($Y \approx 102.67$), cross to $(119.26, 102.67) \rightarrow (121.72, 105.12) \rightarrow (130.91, 105.12) \rightarrow \text{J2:8 } (137.64, 98.39)$.
   - Connect inline to decoupling caps: `J2:8` $\rightarrow$ `C15:1 (140.87, 94.59)` $\rightarrow$ `C6:1 (140.58, 89.15)`.
5. **Option-B bottom perimeter trunk to Buck J12 (1.0 mm):**
   - From `D1:1 (113.27, 126.67)` south to $Y = 129.50$.
   - Run horizontally east along $Y = 129.50$ (in L3 channel, safely between M2 lower holes at $Y = 126.44$ and wheel notch ceiling at $Y = 131.24$) to $X = 148.0$.
   - 45° angle southeast to `J12:1 (152.99, 135.42)` (IN+ of Buck 5V 3A).
   - **Central corridor L1 ($X \in [127, 145], Y \in [84, 124]$) is left 100% UNBLOCKED for MCU motor signals!**
6. Gate: DRC clearance on all power segments; current check IPC-2152 (1 oz, 1.0 mm ≈ 3 A external ✓).

### Phase 2 — Motor outputs & logic power
1. **Motor pairs (0.80 mm, F.Cu, coupled parallel pairs, gap = width for loop cancellation, length-matched ±1 mm):** MOT_L_P J2:3→J7:1, MOT_L_N J2:5→J7:6; MOT_R_P J2:7→J8:1, MOT_R_N J2:9→J8:6. Direct short runs; 45° miters; keep the P/N pair adjacent and away from encoder pins on J7/J8.
2. **+5V0 (0.50 mm):** J12:3 (OUT+) → C16:1 (inline cap) → U1:39; then U1:39 ↔ U1:36 wrap around the socket **north end** in L5 (y≈72–74 lane, above pin 39/40 pads).
3. **+3V3 (0.50 mm) bus trunks from U1:35/40** (join at socket north end):
   - **Trunk W (Cluster 1 – DIP/LEDs + Cluster 2 west decoupling):** north end → L5 west → down L6 (x≈105–108) feeding R7:2, R20:1, R21:1, LED branch resistors, SW2 common side via R10–R12:1, and the x≈141.6 decoupling column (C1, C2, C8, C12, C13 → U1 3V3 pins rail→cap→pin).
   - **Trunk E (Cluster 3 – I2C/ToF/MPU):** north end → L5 east → down L4 perimeter side (x≈177–178) daisy-chaining J3:1 → J4:1 → J5:1 → J6:1 (VIN is the outermost pin of each angled header), with stubs to R5:1/R6:1 (pull-ups), U2 VIN, J9:1, J10:1, and the x≈169.9/174.4 decoupling column (C9–C11, C16, C17).
4. Gate: no +3V3/+5V0 track enters L1 (central corridor stays motor/signal only).

### Phase 3 — Critical signals
1. **Motor controls (0.25 mm):** MOT_IN1–4 escape U1 pins 11/13/15/17 east 1 mm, drop into the L2 south-escape band y≈125.6–127.4 (4 lanes, 0.6 mm pitch), run west under the socket south end, then north through L1 to J2:12/10/4/2. MOT_EEP: U1:21 → R3:1 (corridor), R3:2 → J2:1. MOT_FAULT: J2:11 → R4:1 → U1:31 (short west-side run, stays clear of L1 verticals by ≥0.25).
2. **VBAT_SENSE (0.25 mm, analog guard):** divider node (R1:2/R2:1/C14:1 ≈ (111.2, 114.9)) → west run y≈112 → north run x≈108 (L6) → east in L2 band y≈128.2 → U1:19. Keep ≥0.5 mm from MOT_IN escape lanes; entire path over solid B.Cu GND.
3. **I2C1_SCL/SDA (0.25 mm, 0.25 mm pair gap, routed as a spaced parallel pair):** U1:32/34 → north-end escape → L5 east → pull-up tap node at R5:2/R6:2 → stubs to U2:3/4 and J10:5/6 → trunk south in L4 (x≈172–173) daisy J3:3/4 → J4:3/4 → J5:3/4 → J6:3/4. Keep ≥0.5 mm from the +3V3 perimeter lane and from XSHUT lane; no stub longer than 3 mm (stub = reflection/capacitance).
4. **MPU_INT:** U2:8 → U1:3 direct, ≤ 0.25 mm, shortest path.
5. Gate: DRC + visual render of corridor; verify zero crossings between I2C pair and any PWM net.

### Phase 4 — Low-speed peripherals (0.20–0.25 mm)
1. **XSHUT_1–4:** U1:2/4/6/8 → west stub → L2 band y≈123.5–125.0 (4 lanes) → east under socket → north in L4 x≈166 → J3:6, J4:6, J5:6, J6:6 (pin 6 = innermost/apex pin of each header). R13–R16:2 tapped inline at the U1 end.
2. **Encoders:** ENC_L_A/B J7:3/4 → U1:23/25 and ENC_R_A/B J8:3/4 → U1:28/30 as A/B adjacent pairs; route in L6/L1 edges keeping ≥0.5 mm from the MOT_*P/N power pairs (crosstalk); cross motor pairs only perpendicularly if unavoidable.
3. **LEDs:** LED_STATUS_1–3 U1:27/29/33 → LED2/3/4:1; anode chains LED:2 → R17–R19:2 → R:1 → +3V3 cluster tap; LED1 power indicator R7 chain; LED5/6 +3V3→R20/R21→LED→GND. All inside the left cluster, 0.25 mm (0.20 mm inside the dense LED column).
4. **Buttons/DIP:** SW3:1→R8:2/C12:1→U1:26; SW4:1→R9:2/C13:1→U1:20; SW2:1–3→R10–R12:2→U1:10/22/24 (pull-up side R:1 to +3V3 trunk W).
5. **UART/Jumpers:** U1:12/14→J10:3/4; U1:5/7→J9:2/3 (short top-band runs).
6. Gate: full-board ratsnest = 0; then Phase 5.

---

## 5. PHASE 5 — GROUND PLANES, VIA STITCHING, THERMAL

1. **Delete** the orphan F.Cu zone (`ddb58856…`).
2. **B.Cu GND zone:** polygon = Edge.Cuts inset 0.5 mm; clearance 0.30 mm; min thickness 0.30 mm; thermal reliefs 4 spokes × 0.40 mm on all through-hole pads (J2, J3–J12, SW2); **solid (direct) connection on every SMD GND pad**; island removal < 5 mm²; fill target ≥ 95 % copper.
3. **F.Cu GND zone:** same parameters on the residual top-side area (fills around routed tracks); identical clearance so the two pours stitch into one shield.
4. **Point-of-load GND vias (0.6 mm / 0.3 mm):** one via immediately adjacent (≤ 0.6 mm from pad edge) to **every SMD GND pad** — 43 GND pads listed in §1.1 (U1:37/38, U2, J12:2/4, J7:5, J8:5, J3–J6:2, all cap pad-2, SW3/SW4:2, LED cathodes, R2:2 …).
5. **Thermal stitching under DRV8833:** 4–6 vias (0.6/0.3) in a 1.2 mm grid under/around J2:6 (GND) and the module centre; plus 2 vias at C5/C6 GND sides.
6. **Mesh stitching:** GND vias on a ≈5 mm grid across both pours, skipping keepouts, pads, and the ToF optical cones; tented both sides (board setup already tents).
7. Refill zones after every later edit; final gate: `isolated_copper = 0`, `starved_thermal = 0`, B.Cu single contiguous polygon (verify by zone-fill report / render).

---

## 6. PHASE 6 — DRC GATE & MANUFACTURING PACKAGE

1. **DRC gate (after every phase and at the end):**
   `"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe" pcb drc --severity-all --output-json drc_gate.json hardware/Mircomouse.kicad_pcb`
   Pass = 0 violations of any severity, `unconnected_items = 0` (the 11 NC pads are single-pad nets and must not appear).
2. **Electrical sanity:** `kicad-cli pcb export netlist` diff vs schematic-derived expectations (47 nets); IPC-D-356 test points generated.
3. **Gerber/Drill export to `gerber/` (JLCPCB-compatible, Protel extensions):**
   `kicad-cli pcb export gerbers --layer-all --include-borderline … ` producing F.Cu, B.Cu, F.Mask, B.Mask, F.Paste, B.Paste, F.SilkS, B.SilkS, Edge.Cuts (.gbr) + Excellon drill (.drl, NPTH/PTH split) + IPC-D-356 (.ipc) + POS/CPL (.csv) + BOM (.csv) + step/3D preview renders.
4. **Fab notes (write into board properties + README in gerber/):** 2-layer, FR-4, 1 oz Cu both layers, min track/space 0.20/0.25 mm, min drill 0.30 mm, vias tented both sides, board thickness 1.6 mm, finish HASL-LeadFree, edge-cuts routed with 45° chamfers as drawn.
5. **Visual acceptance:** top/bottom renders to `hardware/*_render.png`; manual review of corridor lanes, I2C pair, +BATT trunk vs notch/holes.

---

## 7. EXECUTION PROTOCOL, VERIFICATION & RISK

- **Toolchain:** Konnect MCP (`open_project` → `load_toolset("pcb_routing"|"pcb_board"|"verification"|"pcb_export")`), pcbnew batch scripts via `"C:\Program Files\KiCad\10.0\bin\python.exe"` (surgical coordinate routing — **no global autorouter**), `kicad-cli` for DRC/exports. Re-create needed helpers under `hardware/tools/`.
- **Convergence loop per phase:** backup (`git commit` + copy to `hardware/Mircomouse-backups/`) → surgical edit → zone flush/refill → DRC gate → pass=commit / fail=rollback & recalibrate.
- **Acceptance criteria (final):** 0 DRC violations; 0 unconnected nets; B.Cu continuous GND shield ≥95 %; all stitching present; complete `gerber/` package; renders archived.
- **Risks & mitigations:**
  1. L2 south-escape stack (4 lanes in ≈9 mm) is the tightest area — mitigate by staggering lane entries and, if DRC fails, moving XSHUT fan to the north end (pins 2/4/6/8 are near the south end, so north escape costs length, not feasibility).
  2. L4 right lane hosts 3 parallel buses (+3V3/I2C/XSHUT) — fixed lane x-positions + 0.25 min gap enforced by class clearance; verify by `check_clearance`-style script.
  3. Orphan zone/stub silently re-fill copper — deleted explicitly in Phases 1/5 and re-verified by zone count = 2 (F.Cu+B.Cu GND).
  4. `min_clearance = 0` hides shorts — raised in Phase 0 before any routing DRC is trusted.
  5. Angled ToF headers (rot ±155/165°) — pad centers read from the board at execution time (never hand-computed); fan-out lanes approach along each header axis.

## 8. MILESTONES

| # | Deliverable | Gate |
| :-- | :--- | :--- |
| M0 | Net classes/rules retuned, backups taken | DRC runs with real clearances |
| M1 | +BATT Option-B trunk + DRV VM feed | DRC 0, trunk visual OK |
| M2 | Motor pairs, +5V0, +3V3 trunks | DRC 0 |
| M3 | PWM/EEP/FLT, VBAT_SENSE, I2C, MPU_INT | DRC 0, no I2C∥PWM overlap |
| M4 | All low-speed peripherals; ratsnest = 0 | DRC unconnected = 0 |
| M5 | GND pours + stitching + thermal vias | DRC 0, B.Cu ≥95 % contiguous |
| M6 | Final DRC + gerber/drill/IPC/POS/BOM in `gerber/` | Full acceptance criteria |
