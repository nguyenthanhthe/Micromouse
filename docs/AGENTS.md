# AGENTS.md — Workspace Operating Instructions for ZCode Agents

**Project:** Autonomous Micromouse Robot (KiCad 10 / STM32F401 Black Pill)  
**Workspace:** `D:\Project\Mircomouse`

---

## 1. Konnect MCP Operating Protocol

The MCP server `konnect` (`C:\Users\Admin\AppData\Local\konnect\cache\konnect.exe`) provides programmatic integration with KiCad 10. To prevent `Tool not found` errors and session failures, all AI agents MUST follow this operational pattern:

### ⚠️ Critical Rule: Konnect Uses a Dynamic Meta-Tool Router
By default, Konnect only registers **21 core meta-tools** in `tools/list` (to conserve LLM context window). The remaining **200+ specialized tools** reside inside modular **Toolsets**.
* **NEVER guess or hallucinate tool names** (e.g. `get_component_pads` does NOT exist; calling it will immediately fail).
* **ALWAYS load the required toolset first** using `load_toolset(name="...")` or `load_toolset(name=["...", "..."])`.

---

## 2. Standard Konnect Workflow

### Step 1: Open Project Session
Before querying or modifying any design element, establish the project context:
```json
// Call open_project
{
  "path": "hardware/Mircomouse.kicad_pro"
}
```

### Step 2: Load the Required Toolset
Select and load the toolset matching your intended operation:

| Task / Domain | Required Toolset | Key Available Tools |
| :--- | :--- | :--- |
| **Footprints & Pads** | `load_toolset("pcb_components")` | **`get_footprint_info`** (inspects pads, courtyard, layout)<br>`edit_footprint_pad`<br>`set_footprint_metadata`<br>`set_footprint_models` |
| **PCB Traces & Vias** | `load_toolset("pcb_routing")` | `copy_routing_pattern`<br>`set_layer_constraints`<br>`add_design_rule` |
| **Board Geometry** | `load_toolset("pcb_board")` | Board outline, mounting holes, keepouts |
| **Schematic Symbols** | `load_toolset("sch_components")` | `add_schematic_component`<br>`edit_schematic_component`<br>`move_schematic_component`<br>`delete_schematic_component` |
| **Schematic Wiring** | `load_toolset("sch_wiring")` | `add_wire`<br>`batch_add_wire`<br>`add_schematic_net_label`<br>`add_junction`<br>`add_no_connect` |
| **Schematic Analysis** | `load_toolset("sch_analysis")` | `get_schematic_pin_locations`<br>`batch_get_schematic_pin_locations`<br>`get_schematic_component` |
| **DRC & Clearances** | `load_toolset("verification")` | `run_drc`<br>`check_clearance`<br>`get_design_rules` |
| **ERC & Sync** | `load_toolset("sch_export")` | `run_erc`<br>`update_pcb_from_schematic`<br>`export_schematic_svg` |
| **Manufacturing** | `load_toolset("pcb_export")` | `export_gerber`<br>`export_bom`<br>`export_pos` |
| **Design Audits** | `load_toolset("design_review")` | `audit_decoupling`<br>`audit_power_rails`<br>`audit_dfm` |

### Step 3: Tool Name Mapping (Avoid Hallucinations)

| What You Want to Do | ❌ WRONG (Does Not Exist) | ✅ CORRECT Tool Name | Prerequisite Toolset |
| :--- | :--- | :--- | :--- |
| Inspect component pads | `get_component_pads` | **`get_footprint_info`** | `pcb_components` |
| Inspect schematic pins | `get_pins`, `get_pads` | **`get_schematic_pin_locations`** | `sch_analysis` |
| Edit footprint pad | `modify_pad` | **`edit_footprint_pad`** | `pcb_components` |
| Run DRC check | `check_drc` | **`run_drc`** | `verification` |
| Run ERC check | `check_erc` | **`run_erc`** | `sch_export` |
| Add a wire | `connect_wire` | **`add_wire`** or **`batch_add_wire`** | `sch_wiring` |

---

## 3. KiCad 10 IPC Synchronization
* **PCB Editor (pcbnew):** Real-time IPC communication with KiCad 10 requires the KiCad PCB Editor GUI to remain open.
* **Schematic Editor:** Uses Konnect's internal S-expression parser engine and does not strictly require GUI.
* **Saving:** Always call `save_project` after executing modifications through Konnect.

---

## 4. Hardware File Protection
Never directly perform naive regex/string replace on `.kicad_sch` or `.kicad_pcb` files without validating UUID references and S-expression tree syntax. Route changes through Konnect MCP or structured S-expression scripts.
