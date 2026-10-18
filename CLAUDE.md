# Micromouse KiCad PCB Routing Guide for Claude Code

This repository contains the autonomous maze-solving robot (**Micromouse**) hardware project and the **KiCadRoutingTools (KRT)** automated topological A* autorouting suite.

## Project Structure
- **PCB File:** `hardware/Mircomouse.kicad_pcb`
- **Project Settings:** `hardware/Mircomouse.kicad_pro`
- **Schematic Root:** `hardware/Mircomouse.kicad_sch`
- **Motor & Encoder Schematic:** `hardware/03_Motor_Drive.kicad_sch`
- **Power Schematic:** `hardware/01_Power.kicad_sch`
- **MCU Schematic:** `hardware/02_MCU_Socket.kicad_sch`
- **Sensors Schematic:** `hardware/04_Sensors_ToF.kicad_sch`
- **KiCadRoutingTools Suite:** `hardware/KiCadRoutingTools/`
- **Rust Router Extension:** `hardware/KiCadRoutingTools/rust_router/grid_router.pyd` (pre-built and verified)

## Execution Environment
- **Platform:** Windows x86_64
- **Python Invocation:** Always run Python with `-X utf8`: `python -X utf8 <script>`
- **Python Module Resolution:** When running tools from repository root, include `hardware/KiCadRoutingTools` and `hardware/KiCadRoutingTools/rust_router` in `PYTHONPATH` if importing directly, or call scripts directly via `python -X utf8 hardware/KiCadRoutingTools/<module>/<script>.py`.

## Available Slash Commands (Skills in `.claude/skills/`)
You can invoke the following official KRT skills:
- `/plan-pcb-routing hardware/Mircomouse.kicad_pcb` — Generates a comprehensive step-by-step routing plan.
- `/pcb-free-agent full hardware/Mircomouse.kicad_pcb` — Executes end-to-end placement/routing with automated checkpoints.
- `/analyze-power-nets hardware/Mircomouse.kicad_pcb` — Identifies current requirements and trace widths.
- `/review-routed-board hardware/Mircomouse.kicad_pcb` — Post-route DRC, connectivity, and quality verification.
- `/diagnose-routing-failures hardware/Mircomouse.kicad_pcb` — Root-causes routing bottlenecks and gives retry commands.

## Standard Routing Pipeline
When completing the PCB routing for `hardware/Mircomouse.kicad_pcb`:

### 1. Pre-route baseline check
```powershell
python -X utf8 hardware/KiCadRoutingTools/py_tools/board_score.py hardware/Mircomouse.kicad_pcb
```

### 2. Pour GND Solid Plane on Layer B.Cu
Always pour the ground plane first so vias and pads weld cleanly to it:
```powershell
python -X utf8 hardware/KiCadRoutingTools/py_router/route_planes.py hardware/Mircomouse.kicad_pcb hardware/Mircomouse.kicad_pcb --nets GND --plane-layers B.Cu
```

### 3. Route All Remaining Nets (Power & Signal)
Route all remaining nets with designated trace widths according to IPC-2152:
```powershell
python -X utf8 hardware/KiCadRoutingTools/py_router/route.py hardware/Mircomouse.kicad_pcb hardware/Mircomouse.kicad_pcb --nets "*" --power-nets "+BATT" "+5V0" "+3V3" "MOT_R_P" "MOT_R_N" "MOT_L_P" "MOT_L_N" --power-nets-widths 0.8 0.8 0.6 1.0 1.0 1.0 1.0 --ordering mps --write-fill
```

### 4. Post-Route Verification
```powershell
python -X utf8 hardware/KiCadRoutingTools/py_router/check_connected.py hardware/Mircomouse.kicad_pcb
python -X utf8 hardware/KiCadRoutingTools/py_router/check_drc.py hardware/Mircomouse.kicad_pcb
```
Target: **0 unconnected nets, 0 DRC violations**.
