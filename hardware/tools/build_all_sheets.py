import os
import uuid
import re

# Deterministic UUIDs. uuid4() would rewrite every element on every run, so the
# committed sheets would churn wholesale on each regeneration and diffs would be
# useless. Deriving each id from a fixed namespace plus a counter that follows
# the (deterministic) generation order keeps regeneration reproducible.
_UUID_NS = uuid.UUID("6f1b0c9e-2a44-4f6d-9a3e-1c7d5b8f0a21")
_uuid_counter = 0


def new_uuid():
    global _uuid_counter
    _uuid_counter += 1
    return str(uuid.uuid5(_UUID_NS, f"mircomouse-sch-{_uuid_counter}"))


# Valid global_label shapes. power_in / power_out are pin ELECTRICAL types, not
# label shapes. Writing one on a label makes KiCad's parser abort at that label
# and silently discard every element after it in the sheet -- which shows up as
# pin_not_connected / unconnected_wire_endpoint errors scattered far from the
# real cause. Power nets use "passive"; direction is carried by pin types.
VALID_LABEL_SHAPES = {"input", "output", "bidirectional", "tri_state", "passive"}
LABEL_SHAPE_FIX = {"power_in": "passive", "power_out": "passive"}


def lbl_shape(shape):
    if shape in VALID_LABEL_SHAPES:
        return shape
    if shape in LABEL_SHAPE_FIX:
        return LABEL_SHAPE_FIX[shape]
    raise ValueError(f"Unsupported label shape {shape!r}")


_NUM_RE = re.compile(r"-?\d+\.\d+")
# A symbol instance may carry optional (pin "N" (uuid "...")) entries. They are
# not required -- KiCad resolves instance pins from lib_symbols by pin NUMBER --
# and a hand-written list is one more thing that can disagree with the library.
_INST_PIN_RE = re.compile(r'^\s*\(pin "\d+" \(uuid "[^"]+"\)\)\s*$\n', re.MULTILINE)


def normalize(text):
    """Normalise an emitted sheet: drop optional instance pin lists, and round
    every real-number literal to 4 decimals so arithmetic noise such as
    129.54000000000002 is written as 129.54 (KiCad quantises to nanometres, so
    the two are the same point, but the long form is unreadable and invites
    off-grid endpoints)."""
    text = _INST_PIN_RE.sub("", text)
    return _NUM_RE.sub(lambda m: f"{round(float(m.group(0)), 4):g}", text)


def write_sheet(filename, text):
    path = os.path.join(hw_dir, filename)
    # newline="" keeps Python from translating "\n" to "\r\n" on Windows; the
    # repo standardises on LF (.gitattributes: eol=lf).
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(normalize(text))
    print(f"Generated {filename}")


hw_dir = r"D:\Project\Mircomouse\hardware"
sym_file = os.path.join(hw_dir, "Mircomouse.kicad_sym")

with open(sym_file, 'r', encoding='utf-8') as f:
    sym_lib_raw = f.read()

def get_sym_def(name):
    start_tag = f'(symbol "{name}"'
    start_idx = sym_lib_raw.find(start_tag)
    if start_idx == -1:
        raise ValueError(f"Symbol {name} not found in library")
    
    idx = start_idx
    depth = 0
    while idx < len(sym_lib_raw):
        if sym_lib_raw[idx] == '(':
            depth += 1
        elif sym_lib_raw[idx] == ')':
            depth -= 1
            if depth == 0:
                end_idx = idx + 1
                break
        idx += 1
    
    block = sym_lib_raw[start_idx:end_idx]
    block = block.replace(f'(symbol "{name}"', f'(symbol "Mircomouse:{name}"', 1)
    return block

ROOT_UUID = "b24e8d52-353f-4da8-b2fb-4b704bc507e2"
SHEET_UUIDS = {
    "01_Power": "a1111111-1111-4111-8111-111111111111",
    "02_MCU_Socket": "a2222222-2222-4222-8222-222222222222",
    "03_Motor_Drive": "a3333333-3333-4333-8333-333333333333",
    "04_Sensors_ToF": "a4444444-4444-4444-8444-444444444444",
    "05_User_Interface": "a5555555-5555-4555-8555-555555555555",
}

# ----------------------------------------------------------------------
# 1. GENERATE 01_Power.kicad_sch
# ----------------------------------------------------------------------
def gen_sheet_01():
    sheet_name = "01_Power"
    sheet_uuid = SHEET_UUIDS[sheet_name]
    used_syms = ["LiPo_Conn_2P", "SW_SPDT_Slide", "D_Schottky", "Buck_Module_17.5x12mm", "CP_Tantalum", "C_0805", "C_0603", "R_0805", "PWR_FLAG"]
    lib_defs = "\n".join(["    " + get_sym_def(s) for s in used_syms])
    
    sch = f"""(kicad_sch
	(version 20260306)
	(generator "konnect")
	(generator_version "10.0")
	(uuid "{sheet_uuid}")
	(paper "A4")
	(title_block
		(title "01 - Power Architecture & Battery Monitor")
		(date "2026-09-30")
		(rev "v2.0")
		(company "UET Micromouse Team")
		(comment 1 "LiPo 2S 7.4V -> SS34 Schottky -> Buck 5V 3A -> Black Pill AMS1117")
		(comment 2 "Battery Sense Divider to PA4 (ADC1_IN4)")
	)
	(lib_symbols
{lib_defs}
	)

	(symbol
		(lib_id "Mircomouse:LiPo_Conn_2P")
		(at 50.8 63.5 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "J11" (at 50.8 55.88 0) (effects (font (size 1.27 1.27))))
		(property "Value" "LiPo_Conn_2P" (at 50.8 71.12 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:Connector_J11_LiPo_2pad_Mircomouse" (at 50.8 63.5 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "J11") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:SW_SPDT_Slide")
		(at 88.9 63.5 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "SW1" (at 88.9 54.61 0) (effects (font (size 1.27 1.27))))
		(property "Value" "SW_SPDT_Slide" (at 88.9 72.39 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:SW_SPDT_Slide_Mircomouse" (at 88.9 63.5 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(pin "3" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "SW1") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:D_Schottky")
		(at 101.6 62.23 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "D1" (at 101.6 57.15 0) (effects (font (size 1.27 1.27))))
		(property "Value" "SS34" (at 101.6 67.31 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:D_SMA_Mircomouse" (at 101.6 62.23 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "D1") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:CP_Tantalum")
		(at 114.3 76.2 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "C3" (at 119.38 74.93 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "100uF 16V" (at 119.38 77.47 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:CP_Tantalum_7343-31_Mircomouse" (at 114.3 76.2 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "C3") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:Buck_Module_17.5x12mm")
		(at 152.4 63.5 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "J12" (at 152.4 52.07 0) (effects (font (size 1.27 1.27))))
		(property "Value" "Buck 5V 3A Type-C" (at 152.4 74.93 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:Buck_Module_17.5x12mm_Mircomouse" (at 152.4 63.5 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(pin "3" (uuid "{new_uuid()}"))
		(pin "4" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "J12") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:C_0805")
		(at 190.5 76.2 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "C16" (at 195.58 74.93 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "10uF" (at 195.58 77.47 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:C_0805_2012Metric_Mircomouse" (at 190.5 76.2 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "C16") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:R_0805")
		(at 152.4 127.0 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "R1" (at 157.48 125.73 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "100k" (at 157.48 128.27 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at 152.4 127.0 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "R1") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:R_0805")
		(at 152.4 152.4 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "R2" (at 157.48 151.13 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "33k" (at 157.48 153.67 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at 152.4 152.4 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "R2") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:C_0603")
		(at 172.72 152.4 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "C14" (at 177.8 151.13 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "100nF" (at 177.8 153.67 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:C_0603_1608Metric_Mircomouse" (at 172.72 152.4 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "C14") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:PWR_FLAG")
		(at 114.3 50.8 0)
		(unit 1)
		(exclude_from_sim no) (in_bom no) (on_board no) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "#FLG01" (at 114.3 48.26 0) (effects (font (size 1.27 1.27)) hide))
		(property "Value" "PWR_FLAG" (at 114.3 45.72 0) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "#FLG01") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:PWR_FLAG")
		(at 35.56 71.12 0)
		(unit 1)
		(exclude_from_sim no) (in_bom no) (on_board no) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "#FLG03" (at 35.56 68.58 0) (effects (font (size 1.27 1.27)) hide))
		(property "Value" "PWR_FLAG" (at 35.56 66.04 0) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "#FLG03") (unit 1))))
	)

	(symbol
		(lib_id "Mircomouse:PWR_FLAG")
		(at 53.34 59.69 0)
		(unit 1)
		(exclude_from_sim no) (in_bom no) (on_board no) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "#FLG05" (at 53.34 57.15 0) (effects (font (size 1.27 1.27)) hide))
		(property "Value" "PWR_FLAG" (at 53.34 54.61 0) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "#FLG05") (unit 1))))
	)

	(no_connect (at 72.39 64.77) (uuid "{new_uuid()}"))

	(wire (pts (xy 35.56 60.96) (xy 53.34 60.96)) (stroke (width 0) (type default)))
	(wire (pts (xy 53.34 60.96) (xy 53.34 59.69)) (stroke (width 0) (type default)))
	(wire (pts (xy 53.34 59.69) (xy 72.39 59.69)) (stroke (width 0) (type default)))
	(junction (at 53.34 59.69) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))

	(wire (pts (xy 72.39 62.23) (xy 97.79 62.23)) (stroke (width 0) (type default)))
	(wire (pts (xy 105.41 62.23) (xy 114.3 62.23)) (stroke (width 0) (type default)))
	(wire (pts (xy 114.3 62.23) (xy 114.3 50.8)) (stroke (width 0) (type default)))
	(junction (at 114.3 62.23) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))

	(wire (pts (xy 114.3 62.23) (xy 114.3 72.39)) (stroke (width 0) (type default)))

	(wire (pts (xy 114.3 62.23) (xy 127.0 62.23)) (stroke (width 0) (type default)))
	(wire (pts (xy 127.0 62.23) (xy 127.0 58.42)) (stroke (width 0) (type default)))
	(wire (pts (xy 127.0 58.42) (xy 138.43 58.42)) (stroke (width 0) (type default)))
	(junction (at 127.0 62.23) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))

	(wire (pts (xy 127.0 62.23) (xy 127.0 114.3)) (stroke (width 0) (type default)))
	(wire (pts (xy 127.0 114.3) (xy 152.4 114.3)) (stroke (width 0) (type default)))
	(wire (pts (xy 152.4 114.3) (xy 152.4 121.92)) (stroke (width 0) (type default)))

	(wire (pts (xy 152.4 132.08) (xy 152.4 139.7)) (stroke (width 0) (type default)))
	(wire (pts (xy 152.4 139.7) (xy 152.4 147.32)) (stroke (width 0) (type default)))
	(wire (pts (xy 152.4 139.7) (xy 172.72 139.7)) (stroke (width 0) (type default)))
	(wire (pts (xy 172.72 139.7) (xy 172.72 148.59)) (stroke (width 0) (type default)))
	(wire (pts (xy 172.72 139.7) (xy 190.5 139.7)) (stroke (width 0) (type default)))
	(junction (at 152.4 139.7) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(junction (at 172.72 139.7) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))

	(wire (pts (xy 152.4 157.48) (xy 152.4 165.1)) (stroke (width 0) (type default)))
	(wire (pts (xy 172.72 156.21) (xy 172.72 165.1)) (stroke (width 0) (type default)))
	(wire (pts (xy 152.4 165.1) (xy 172.72 165.1)) (stroke (width 0) (type default)))
	(junction (at 152.4 165.1) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))

	(wire (pts (xy 166.37 58.42) (xy 190.5 58.42)) (stroke (width 0) (type default)))
	(wire (pts (xy 190.5 58.42) (xy 190.5 72.39)) (stroke (width 0) (type default)))
	(wire (pts (xy 190.5 58.42) (xy 215.9 58.42)) (stroke (width 0) (type default)))
	(junction (at 190.5 58.42) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))

	(wire (pts (xy 35.56 63.50) (xy 35.56 71.12)) (stroke (width 0) (type default)))
	(junction (at 35.56 71.12) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(wire (pts (xy 35.56 71.12) (xy 25.4 71.12)) (stroke (width 0) (type default)))

	(wire (pts (xy 114.3 80.01) (xy 114.3 82.55)) (stroke (width 0) (type default)))
	(wire (pts (xy 138.43 60.96) (xy 135.89 60.96)) (stroke (width 0) (type default)))
	(wire (pts (xy 166.37 60.96) (xy 168.91 60.96)) (stroke (width 0) (type default)))
	(wire (pts (xy 190.5 80.01) (xy 190.5 82.55)) (stroke (width 0) (type default)))

	(global_label "+BATT" (shape output) (at 114.3 50.8 90) (effects (font (size 1.27 1.27))))
	(global_label "+5V0" (shape output) (at 215.9 58.42 0) (effects (font (size 1.27 1.27))))
	(global_label "VBAT_SENSE" (shape output) (at 190.5 139.7 0) (effects (font (size 1.27 1.27))))
	(global_label "GND" (shape passive) (at 25.4 71.12 180) (effects (font (size 1.27 1.27))))
	(global_label "GND" (shape passive) (at 114.3 82.55 270) (effects (font (size 1.27 1.27))))
	(global_label "GND" (shape passive) (at 135.89 60.96 180) (effects (font (size 1.27 1.27))))
	(global_label "GND" (shape passive) (at 168.91 60.96 0) (effects (font (size 1.27 1.27))))
	(global_label "GND" (shape passive) (at 190.5 82.55 270) (effects (font (size 1.27 1.27))))
	(global_label "GND" (shape passive) (at 152.4 165.1 270) (effects (font (size 1.27 1.27))))
)
"""
    write_sheet("01_Power.kicad_sch", sch)

# ----------------------------------------------------------------------
# 2. GENERATE 02_MCU_Socket.kicad_sch
# ----------------------------------------------------------------------
def gen_sheet_02():
    sheet_name = "02_MCU_Socket"
    sheet_uuid = SHEET_UUIDS[sheet_name]
    used_syms = ["STM32F401RCT6_Kit", "C_0805", "C_0603", "PWR_FLAG"]
    lib_defs = "\n".join(["    " + get_sym_def(s) for s in used_syms])

    # Left pins: (pin_num, y_offset, net_name, shape)
    left_pins = [
        (1, 25.4, None, "nc"),          # VBAT
        (3, 22.86, "MPU_INT", "input"), # PC13 -> MPU6050 Interrupt
        (5, 20.32, "JUMP_PC14", "bidirectional"),
        (7, 17.78, "JUMP_PC15", "bidirectional"),
        (9, 15.24, None, "nc"),         # NRST
        (11, 12.7, "MOT_IN1", "output"),
        (13, 10.16, "MOT_IN2", "output"),
        (15, 7.62, "MOT_IN3", "output"),
        (17, 5.08, "MOT_IN4", "output"),
        (19, 2.54, "VBAT_SENSE", "input"),
        (21, 0.0, "MOT_EEP", "output"),
        (23, -2.54, "ENC_L_A", "input"),
        (25, -5.08, "ENC_L_B", "input"),
        (27, -7.62, "LED_STATUS_1", "output"),
        (29, -10.16, "LED_STATUS_2", "output"),
        (31, -12.7, "MOT_FAULT", "input"),
        (33, -15.24, "LED_STATUS_3", "output"),
        (35, -17.78, "+3V3", "power_in"),
        (37, -20.32, "GND", "power_in"),
        (39, -22.86, "+5V0", "power_in"),
    ]

    # Right pins
    right_pins = [
        (2, 25.4, "XSHUT_1", "output"),
        (4, 22.86, "XSHUT_2", "output"),
        (6, 20.32, "XSHUT_3", "output"),
        (8, 17.78, "XSHUT_4", "output"),
        (10, 15.24, "DIP_SW1", "input"),
        (12, 12.7, "UART1_TX", "output"),
        (14, 10.16, "UART1_RX", "input"),
        (16, 7.62, None, "nc"),         # PA11
        (18, 5.08, None, "nc"),         # PA12
        (20, 2.54, "BTN_START", "input"),
        (22, 0.0, "DIP_SW2", "input"),
        (24, -2.54, "DIP_SW3", "input"),
        (26, -5.08, "BTN_MODE", "input"),
        (28, -7.62, "ENC_R_A", "input"),
        (30, -10.16, "ENC_R_B", "input"),
        (32, -12.7, "I2C1_SCL", "bidirectional"),
        (34, -15.24, "I2C1_SDA", "bidirectional"),
        (36, -17.78, "+5V0", "power_in"),
        (38, -20.32, "GND", "power_in"),
        (40, -22.86, "+3V3", "power_in"),
    ]

    elements = []
    # MCU symbol U1
    mcu_x, mcu_y = 152.4, 152.4
    pin_elements = "\n".join([f'\t\t(pin "{i}" (uuid "{new_uuid()}"))' for i in range(1, 41)])
    u1_elem = f"""
	(symbol
		(lib_id "Mircomouse:STM32F401RCT6_Kit")
		(at {mcu_x} {mcu_y} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "U1" (at {mcu_x} 121.92 0) (effects (font (size 1.27 1.27))))
		(property "Value" "STM32F401RCT6_Kit" (at {mcu_x} 182.88 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:Socket_2x20_P2.54mm_Mircomouse" (at {mcu_x} {mcu_y} 0) (hide yes) (effects (font (size 1.27 1.27))))
{pin_elements}
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "U1") (unit 1))))
	)
"""
    elements.append(u1_elem)

    # Process Left Pins
    for pnum, yoff, net, stype in left_pins:
        py = mcu_y - yoff
        px = mcu_x - 13.97
        if stype == "nc":
            elements.append(f'\t(no_connect (at {px} {py}) (uuid "{new_uuid()}"))')
        else:
            wx = 121.92
            elements.append(f'\t(wire (pts (xy {px} {py}) (xy {wx} {py})) (stroke (width 0) (type default)))')
            elements.append(f'\t(global_label "{net}" (shape {lbl_shape(stype)}) (at {wx} {py} 180) (effects (font (size 1.27 1.27))))')

    # Process Right Pins
    for pnum, yoff, net, stype in right_pins:
        py = mcu_y - yoff
        px = mcu_x + 13.97
        if stype == "nc":
            elements.append(f'\t(no_connect (at {px} {py}) (uuid "{new_uuid()}"))')
        else:
            wx = 182.88
            elements.append(f'\t(wire (pts (xy {px} {py}) (xy {wx} {py})) (stroke (width 0) (type default)))')
            elements.append(f'\t(global_label "{net}" (shape {lbl_shape(stype)}) (at {wx} {py} 0) (effects (font (size 1.27 1.27))))')

    # Decoupling Caps C1 (10uF 0805), C2 (100nF 0603), C4 (100nF 0603)
    dec_caps = [
        ("C1", "10uF", "Mircomouse:C_0805", "Mircomouse:C_0805_2012Metric_Mircomouse", 63.5),
        ("C2", "100nF", "Mircomouse:C_0603", "Mircomouse:C_0603_1608Metric_Mircomouse", 76.2),
        ("C4", "100nF", "Mircomouse:C_0603", "Mircomouse:C_0603_1608Metric_Mircomouse", 88.9),
    ]

    for ref, val, lib_id, fp, cx in dec_caps:
        elements.append(f"""
	(symbol
		(lib_id "{lib_id}")
		(at {cx} 76.2 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{ref}" (at {cx+5.08} 74.93 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "{val}" (at {cx+5.08} 77.47 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "{fp}" (at {cx} 76.2 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{ref}") (unit 1))))
	)
	(wire (pts (xy {cx} 72.39) (xy {cx} 66.04)) (stroke (width 0) (type default)))
	(wire (pts (xy {cx} 80.01) (xy {cx} 86.36)) (stroke (width 0) (type default)))
""")

    # Connect decoupling caps top to +3V3, bottom to GND
    elements.append(f"""
	(wire (pts (xy 63.5 66.04) (xy 88.9 66.04)) (stroke (width 0) (type default)))
	(junction (at 63.5 66.04) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(junction (at 76.2 66.04) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(junction (at 88.9 66.04) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(wire (pts (xy 63.5 66.04) (xy 50.8 66.04)) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape output) (at 50.8 66.04 180) (effects (font (size 1.27 1.27))))

	(symbol
		(lib_id "Mircomouse:PWR_FLAG")
		(at 50.8 66.04 0)
		(unit 1)
		(exclude_from_sim no) (in_bom no) (on_board no) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "#FLG04" (at 50.8 63.5 0) (effects (font (size 1.27 1.27)) hide))
		(property "Value" "PWR_FLAG" (at 50.8 60.96 0) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "#FLG04") (unit 1))))
	)

	(wire (pts (xy 63.5 86.36) (xy 88.9 86.36)) (stroke (width 0) (type default)))
	(junction (at 63.5 86.36) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(junction (at 76.2 86.36) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(junction (at 88.9 86.36) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(wire (pts (xy 63.5 86.36) (xy 50.8 86.36)) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at 50.8 86.36 180) (effects (font (size 1.27 1.27))))
""")

    sch = f"""(kicad_sch
	(version 20260306)
	(generator "konnect")
	(generator_version "10.0")
	(uuid "{sheet_uuid}")
	(paper "A3")
	(title_block
		(title "02 - MCU Core Socket & Pin Mapping")
		(date "2026-09-30")
		(rev "v2.0")
		(company "UET Micromouse Team")
		(comment 1 "STM32F401RCT6 Black Pill 2x20 Socket")
		(comment 2 "Hardware Timer assignments: TIM2=PWM, TIM3/4=Encoders")
	)
	(lib_symbols
{lib_defs}
	)
{"".join(elements)}
)
"""
    write_sheet("02_MCU_Socket.kicad_sch", sch)

# ----------------------------------------------------------------------
# 3. GENERATE 03_Motor_Drive.kicad_sch
# ----------------------------------------------------------------------
def gen_sheet_03():
    sheet_name = "03_Motor_Drive"
    sheet_uuid = SHEET_UUIDS[sheet_name]
    used_syms = ["DRV8833_Module", "N20_Motor_Encoder", "R_0805", "CP_Tantalum", "C_0805", "C_0603"]
    lib_defs = "\n".join(["    " + get_sym_def(s) for s in used_syms])

    elements = []
    # DRV8833 Socket J2 at (114.3, 101.6)
    j2_x, j2_y = 114.3, 101.6
    pin_elems = "\n".join([f'\t\t(pin "{i}" (uuid "{new_uuid()}"))' for i in range(1, 13)])
    elements.append(f"""
	(symbol
		(lib_id "Mircomouse:DRV8833_Module")
		(at {j2_x} {j2_y} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "J2" (at {j2_x} 88.9 0) (effects (font (size 1.27 1.27))))
		(property "Value" "DRV8833_Module" (at {j2_x} 114.3 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:Socket_2x06_P2.54mm_Mircomouse" (at {j2_x} {j2_y} 0) (hide yes) (effects (font (size 1.27 1.27))))
{pin_elems}
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "J2") (unit 1))))
	)
""")

    # DRV8833 Right pins (X = 114.3 + 13.97 = 128.27)
    # Pin 2: IN4 (y = 93.98)
    # Pin 4: IN3 (y = 96.52)
    # Pin 6: GND (y = 99.06)
    # Pin 8: VCC (y = 101.60)
    # Pin 10: IN2 (y = 104.14)
    # Pin 12: IN1 (y = 106.68)
    right_drv = [
        (2, 93.98, "MOT_IN4", "input"),
        (4, 96.52, "MOT_IN3", "input"),
        (6, 99.06, "GND", "power_in"),
        (8, 101.60, "+BATT", "power_in"),
        (10, 104.14, "MOT_IN2", "input"),
        (12, 106.68, "MOT_IN1", "input"),
    ]
    for pnum, py, net, stype in right_drv:
        elements.append(f"""
	(wire (pts (xy 128.27 {py}) (xy 139.7 {py})) (stroke (width 0) (type default)))
	(global_label "{net}" (shape {lbl_shape(stype)}) (at 139.7 {py} 0) (effects (font (size 1.27 1.27))))
""")

    # DRV8833 Left pins (X = 114.3 - 13.97 = 100.33)
    # Pin 1: EEP (y = 93.98) -> Series R3 2.2k (vertical at 88.9, 93.98)
    elements.append(f"""
	(symbol
		(lib_id "Mircomouse:R_0805")
		(at 88.9 93.98 90)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "R3" (at 88.9 88.9 0) (effects (font (size 1.27 1.27))))
		(property "Value" "2.2k" (at 88.9 99.06 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at 88.9 93.98 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "R3") (unit 1))))
	)
	(wire (pts (xy 93.98 93.98) (xy 100.33 93.98)) (stroke (width 0) (type default)))
	(wire (pts (xy 83.82 93.98) (xy 73.66 93.98)) (stroke (width 0) (type default)))
	(global_label "MOT_EEP" (shape input) (at 73.66 93.98 180) (effects (font (size 1.27 1.27))))
""")

    # Pin 11: FLT (y = 106.68) -> Pull-up R4 10k to +3V3
    elements.append(f"""
	(symbol
		(lib_id "Mircomouse:R_0805")
		(at 88.9 121.92 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "R4" (at 93.98 120.65 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "10k" (at 93.98 123.19 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at 88.9 121.92 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "R4") (unit 1))))
	)
	(wire (pts (xy 100.33 106.68) (xy 88.9 106.68)) (stroke (width 0) (type default)))
	(wire (pts (xy 88.9 106.68) (xy 88.9 116.84)) (stroke (width 0) (type default)))
	(wire (pts (xy 88.9 106.68) (xy 73.66 106.68)) (stroke (width 0) (type default)))
	(junction (at 88.9 106.68) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(global_label "MOT_FAULT" (shape output) (at 73.66 106.68 180) (effects (font (size 1.27 1.27))))
	(wire (pts (xy 88.9 127.0) (xy 88.9 132.08)) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at 88.9 132.08 270) (effects (font (size 1.27 1.27))))
""")

    # OUT1..OUT4: connect to Motors
    # Pin 3: OUT1 (y = 96.52) -> J7 Pin 1 (M+)
    # Pin 5: OUT2 (y = 99.06) -> J7 Pin 6 (M-)
    # Pin 7: OUT3 (y = 101.60) -> J8 Pin 1 (M+)
    # Pin 9: OUT4 (y = 104.14) -> J8 Pin 6 (M-)
    elements.append(f"""
	(wire (pts (xy 100.33 96.52) (xy 73.66 96.52)) (stroke (width 0) (type default)))
	(global_label "MOT_L_P" (shape output) (at 73.66 96.52 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy 100.33 99.06) (xy 73.66 99.06)) (stroke (width 0) (type default)))
	(global_label "MOT_L_N" (shape output) (at 73.66 99.06 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy 100.33 101.60) (xy 73.66 101.60)) (stroke (width 0) (type default)))
	(global_label "MOT_R_P" (shape output) (at 73.66 101.60 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy 100.33 104.14) (xy 73.66 104.14)) (stroke (width 0) (type default)))
	(global_label "MOT_R_N" (shape output) (at 73.66 104.14 180) (effects (font (size 1.27 1.27))))
""")

    # Decoupling Caps for DRV8833: C5 (100uF CP_Tantalum), C6 (10uF 0805), C15 (100nF 0603)
    vm_caps = [
        ("C5", "100uF 16V", "Mircomouse:CP_Tantalum", "Mircomouse:CP_Tantalum_7343-31_Mircomouse", 165.1),
        ("C6", "10uF", "Mircomouse:C_0805", "Mircomouse:C_0805_2012Metric_Mircomouse", 177.8),
        ("C15", "100nF", "Mircomouse:C_0603", "Mircomouse:C_0603_1608Metric_Mircomouse", 190.5),
    ]
    for ref, val, lib_id, fp, cx in vm_caps:
        elements.append(f"""
	(symbol
		(lib_id "{lib_id}")
		(at {cx} 114.3 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{ref}" (at {cx+5.08} 113.03 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "{val}" (at {cx+5.08} 115.57 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "{fp}" (at {cx} 114.3 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{ref}") (unit 1))))
	)
	(wire (pts (xy {cx} 110.49) (xy {cx} 104.14)) (stroke (width 0) (type default)))
	(wire (pts (xy {cx} 118.11) (xy {cx} 124.46)) (stroke (width 0) (type default)))
""")
    elements.append(f"""
	(wire (pts (xy 165.1 104.14) (xy 190.5 104.14)) (stroke (width 0) (type default)))
	(junction (at 165.1 104.14) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(junction (at 177.8 104.14) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(junction (at 190.5 104.14) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(wire (pts (xy 165.1 104.14) (xy 152.4 104.14)) (stroke (width 0) (type default)))
	(global_label "+BATT" (shape passive) (at 152.4 104.14 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy 165.1 124.46) (xy 190.5 124.46)) (stroke (width 0) (type default)))
	(junction (at 165.1 124.46) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(junction (at 177.8 124.46) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(junction (at 190.5 124.46) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(wire (pts (xy 165.1 124.46) (xy 152.4 124.46)) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at 152.4 124.46 180) (effects (font (size 1.27 1.27))))
""")

    # Left Motor J7 at (241.3, 63.5)
    # Right Motor J8 at (241.3, 139.7)
    motors = [
        ("J7", "N20_Left", "MOT_L_P", "MOT_L_N", "ENC_L_A", "ENC_L_B", "C7", 63.5),
        ("J8", "N20_Right", "MOT_R_P", "MOT_R_N", "ENC_R_A", "ENC_R_B", "C8", 139.7),
    ]

    for ref, val, mp, mn, ea, eb, cap_ref, my in motors:
        px = 241.3 - 16.51
        elements.append(f"""
	(symbol
		(lib_id "Mircomouse:N20_Motor_Encoder")
		(at 241.3 {my} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{ref}" (at 241.3 {my-11.43} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "{val}" (at 241.3 {my+11.43} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:PinHeader_1x06_P2.54mm_Mircomouse" (at 241.3 {my} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(pin "3" (uuid "{new_uuid()}"))
		(pin "4" (uuid "{new_uuid()}"))
		(pin "5" (uuid "{new_uuid()}"))
		(pin "6" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{ref}") (unit 1))))
	)
	(wire (pts (xy {px} {my-7.62}) (xy {px-12.7} {my-7.62})) (stroke (width 0) (type default)))
	(global_label "{mp}" (shape input) (at {px-12.7} {my-7.62} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {px} {my-5.08}) (xy {px-12.7} {my-5.08})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at {px-12.7} {my-5.08} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {px} {my-2.54}) (xy {px-12.7} {my-2.54})) (stroke (width 0) (type default)))
	(global_label "{ea}" (shape output) (at {px-12.7} {my-2.54} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {px} {my}) (xy {px-12.7} {my})) (stroke (width 0) (type default)))
	(global_label "{eb}" (shape output) (at {px-12.7} {my} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {px} {my+2.54}) (xy {px-12.7} {my+2.54})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at {px-12.7} {my+2.54} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {px} {my+5.08}) (xy {px-12.7} {my+5.08})) (stroke (width 0) (type default)))
	(global_label "{mn}" (shape input) (at {px-12.7} {my+5.08} 180) (effects (font (size 1.27 1.27))))

	(symbol
		(lib_id "Mircomouse:C_0603")
		(at 203.2 {my} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{cap_ref}" (at 208.28 {my-1.27} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "100nF" (at 208.28 {my+1.27} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:C_0603_1608Metric_Mircomouse" (at 203.2 {my} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{cap_ref}") (unit 1))))
	)
	(wire (pts (xy 203.2 {my-3.81}) (xy 203.2 {my-10.16})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at 203.2 {my-10.16} 90) (effects (font (size 1.27 1.27))))
	(wire (pts (xy 203.2 {my+3.81}) (xy 203.2 {my+10.16})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at 203.2 {my+10.16} 270) (effects (font (size 1.27 1.27))))
""")

    sch = f"""(kicad_sch
	(version 20260306)
	(generator "konnect")
	(generator_version "10.0")
	(uuid "{sheet_uuid}")
	(paper "A3")
	(title_block
		(title "03 - Motor Drive & Quadrature Encoders")
		(date "2026-09-30")
		(rev "v2.0")
		(company "UET Micromouse Team")
		(comment 1 "DRV8833 Dual H-Bridge & Dual N20 Motors")
		(comment 2 "Hardware Protection: R3 2.2k on EEP, R4 10k on FLT")
	)
	(lib_symbols
{lib_defs}
	)
{"".join(elements)}
)
"""
    write_sheet("03_Motor_Drive.kicad_sch", sch)

# ----------------------------------------------------------------------
# 4. GENERATE 04_Sensors_ToF.kicad_sch
# ----------------------------------------------------------------------
def gen_sheet_04():
    sheet_name = "04_Sensors_ToF"
    sheet_uuid = SHEET_UUIDS[sheet_name]
    used_syms = ["VL53L0X_ToF_Module", "MPU6050_Module", "R_0805", "C_0603"]
    lib_defs = "\n".join(["    " + get_sym_def(s) for s in used_syms])

    elements = []
    # I2C1 Pull-ups: R5 4.7k (SCL), R6 4.7k (SDA)
    i2c_res = [
        ("R5", "4.7k", "I2C1_SCL", 50.8),
        ("R6", "4.7k", "I2C1_SDA", 66.04),
    ]
    for ref, val, net, rx in i2c_res:
        elements.append(f"""
	(symbol
		(lib_id "Mircomouse:R_0805")
		(at {rx} 50.8 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{ref}" (at {rx+5.08} 49.53 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "{val}" (at {rx+5.08} 52.07 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at {rx} 50.8 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{ref}") (unit 1))))
	)
	(wire (pts (xy {rx} 45.72) (xy {rx} 38.1)) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at {rx} 38.1 90) (effects (font (size 1.27 1.27))))
	(wire (pts (xy {rx} 55.88) (xy {rx} 63.5)) (stroke (width 0) (type default)))
	(global_label "{net}" (shape bidirectional) (at {rx} 63.5 270) (effects (font (size 1.27 1.27))))
""")

    # 4x VL53L0X Modules J3..J6
    tofs = [
        ("J3", "VL53L0X_FrontLeft", "XSHUT_1", "R13", "C9", 50.8),
        ("J4", "VL53L0X_FrontCenter", "XSHUT_2", "R14", "C10", 101.6),
        ("J5", "VL53L0X_DiagRight", "XSHUT_3", "R15", "C11", 152.4),
        ("J6", "VL53L0X_Right", "XSHUT_4", "R16", "C17", 203.2),
    ]

    for ref, val, xshut, r_ref, cap_ref, ty in tofs:
        tx = 152.4
        px = tx - 17.78
        elements.append(f"""
	(symbol
		(lib_id "Mircomouse:VL53L0X_ToF_Module")
		(at {tx} {ty} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{ref}" (at {tx} {ty-11.43} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "{val}" (at {tx} {ty+11.43} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:PinHeader_1x06_P2.54mm_Mircomouse" (at {tx} {ty} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(pin "3" (uuid "{new_uuid()}"))
		(pin "4" (uuid "{new_uuid()}"))
		(pin "5" (uuid "{new_uuid()}"))
		(pin "6" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{ref}") (unit 1))))
	)
	(wire (pts (xy {px} {ty-7.62}) (xy {px-12.7} {ty-7.62})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at {px-12.7} {ty-7.62} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {px} {ty-5.08}) (xy {px-12.7} {ty-5.08})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at {px-12.7} {ty-5.08} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {px} {ty-2.54}) (xy {px-12.7} {ty-2.54})) (stroke (width 0) (type default)))
	(global_label "I2C1_SCL" (shape bidirectional) (at {px-12.7} {ty-2.54} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {px} {ty}) (xy {px-12.7} {ty})) (stroke (width 0) (type default)))
	(global_label "I2C1_SDA" (shape bidirectional) (at {px-12.7} {ty} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {px} {ty+2.54}) (xy {px-12.7} {ty+2.54})) (stroke (width 0) (type default)))
	(global_label "{xshut}" (shape input) (at {px-12.7} {ty+2.54} 180) (effects (font (size 1.27 1.27))))

	(no_connect (at {px} {ty+5.08}) (uuid "{new_uuid()}"))

	(symbol
		(lib_id "Mircomouse:R_0805")
		(at 101.6 {ty+2.54} 90)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{r_ref}" (at 101.6 {ty-2.54} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "10k" (at 101.6 {ty+7.62} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at 101.6 {ty+2.54} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{r_ref}") (unit 1))))
	)
	(wire (pts (xy 96.52 {ty+2.54}) (xy 88.9 {ty+2.54})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at 88.9 {ty+2.54} 180) (effects (font (size 1.27 1.27))))
	(wire (pts (xy 106.68 {ty+2.54}) (xy {px-12.7} {ty+2.54})) (stroke (width 0) (type default)))

	(symbol
		(lib_id "Mircomouse:C_0603")
		(at 190.5 {ty} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{cap_ref}" (at 195.58 {ty-1.27} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "100nF" (at 195.58 {ty+1.27} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:C_0603_1608Metric_Mircomouse" (at 190.5 {ty} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{cap_ref}") (unit 1))))
	)
	(wire (pts (xy 190.5 {ty-3.81}) (xy 190.5 {ty-10.16})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at 190.5 {ty-10.16} 90) (effects (font (size 1.27 1.27))))
	(wire (pts (xy 190.5 {ty+3.81}) (xy 190.5 {ty+10.16})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at 190.5 {ty+10.16} 270) (effects (font (size 1.27 1.27))))
""")

    # MPU-6050 6-DoF IMU Module U2
    ux, uy = 254.0, 127.0
    u2_pins = "\n".join([f'\t\t(pin "{i}" (uuid "{new_uuid()}"))' for i in range(1, 9)])
    elements.append(f"""
	(symbol
		(lib_id "Mircomouse:MPU6050_Module")
		(at {ux} {uy} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "U2" (at {ux} {uy-13.97} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "MPU6050_Module" (at {ux} {uy+13.97} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:PinHeader_1x08_P2.54mm_Mircomouse" (at {ux} {uy} 0) (hide yes) (effects (font (size 1.27 1.27))))
{u2_pins}
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "U2") (unit 1))))
	)
""")

    # U2 Left pins (px = ux - 11.43 = 242.57)
    # Pin 1: VCC (py = uy - 8.89)
    # Pin 2: GND (py = uy - 6.35)
    # Pin 3: SCL (py = uy - 3.81)
    # Pin 4: SDA (py = uy - 1.27)
    # Pin 7: AD0 (py = uy + 3.81) -> GND
    px = ux - 11.43
    u2_left = [
        (1, uy - 8.89, "+3V3", "passive"),
        (2, uy - 6.35, "GND", "passive"),
        (3, uy - 3.81, "I2C1_SCL", "bidirectional"),
        (4, uy - 1.27, "I2C1_SDA", "bidirectional"),
        (7, uy + 3.81, "GND", "passive"),
    ]
    for pnum, py, net, stype in u2_left:
        elements.append(f"""
	(wire (pts (xy {px} {py}) (xy {px-12.7} {py})) (stroke (width 0) (type default)))
	(global_label "{net}" (shape {lbl_shape(stype)}) (at {px-12.7} {py} 180) (effects (font (size 1.27 1.27))))
""")

    # U2 Right pins (rx = ux + 11.43 = 265.43)
    # Pin 6: XCL (py = uy - 3.81) -> NC
    # Pin 5: XDA (py = uy - 1.27) -> NC
    # Pin 8: INT (py = uy + 3.81) -> MPU_INT
    rx = ux + 11.43
    elements.append(f"""
	(no_connect (at {rx} {uy-3.81}) (uuid "{new_uuid()}"))
	(no_connect (at {rx} {uy-1.27}) (uuid "{new_uuid()}"))

	(wire (pts (xy {rx} {uy+3.81}) (xy {rx+12.7} {uy+3.81})) (stroke (width 0) (type default)))
	(global_label "MPU_INT" (shape output) (at {rx+12.7} {uy+3.81} 0) (effects (font (size 1.27 1.27))))
""")

    # Decoupling Cap C18 (100nF) for MPU6050 at (254.0, 88.9)
    cx, cy = 254.0, 88.9
    elements.append(f"""
	(symbol
		(lib_id "Mircomouse:C_0603")
		(at {cx} {cy} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "C18" (at {cx+5.08} {cy-1.27} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "100nF" (at {cx+5.08} {cy+1.27} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:C_0603_1608Metric_Mircomouse" (at {cx} {cy} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "C18") (unit 1))))
	)
	(wire (pts (xy {cx} {cy-3.81}) (xy {cx} {cy-8.89})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at {cx} {cy-8.89} 90) (effects (font (size 1.27 1.27))))
	(wire (pts (xy {cx} {cy+3.81}) (xy {cx} {cy+8.89})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at {cx} {cy+8.89} 270) (effects (font (size 1.27 1.27))))
""")

    sch = f"""(kicad_sch
	(version 20260306)
	(generator "konnect")
	(generator_version "10.0")
	(uuid "{sheet_uuid}")
	(paper "A3")
	(title_block
		(title "04 - Laser ToF Sensor Array & MPU6050 IMU")
		(date "2026-09-30")
		(rev "v2.0")
		(company "UET Micromouse Team")
		(comment 1 "4x VL53L0X Headers & MPU-6050 6-DoF IMU on Shared I2C1 Bus")
		(comment 2 "Independent XSHUT control lines with 10k pull-ups")
	)
	(lib_symbols
{lib_defs}
	)
{"".join(elements)}
)
"""
    write_sheet("04_Sensors_ToF.kicad_sch", sch)

# ----------------------------------------------------------------------
# 5. GENERATE 05_User_Interface.kicad_sch
# ----------------------------------------------------------------------
def gen_sheet_05():
    sheet_name = "05_User_Interface"
    sheet_uuid = SHEET_UUIDS[sheet_name]
    used_syms = ["LED_0805", "SW_Push_SMD", "DIP_Switch_x03", "PinHeader_1x04", "PinHeader_2x03", "R_0805", "C_0603"]
    lib_defs = "\n".join(["    " + get_sym_def(s) for s in used_syms])

    elements = []
    # 1. Power LED: LED1 Green at (50.8, 50.8)
    elements.append(f"""
	(symbol
		(lib_id "Mircomouse:LED_0805")
		(at 50.8 50.8 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "LED1" (at 50.8 45.72 0) (effects (font (size 1.27 1.27))))
		(property "Value" "Green" (at 50.8 55.88 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:LED_0805_2012Metric_Mircomouse" (at 50.8 50.8 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "LED1") (unit 1))))
	)
	(wire (pts (xy 46.99 50.8) (xy 38.1 50.8)) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at 38.1 50.8 180) (effects (font (size 1.27 1.27))))
	(wire (pts (xy 54.61 50.8) (xy 63.5 50.8)) (stroke (width 0) (type default)))

	(symbol
		(lib_id "Mircomouse:R_0805")
		(at 68.58 50.8 90)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "R7" (at 68.58 45.72 0) (effects (font (size 1.27 1.27))))
		(property "Value" "470R" (at 68.58 55.88 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at 68.58 50.8 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "R7") (unit 1))))
	)
	(wire (pts (xy 73.66 50.8) (xy 81.28 50.8)) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at 81.28 50.8 0) (effects (font (size 1.27 1.27))))
""")

    # 2. Status LEDs: LED2, LED3, LED4 driven from +3V3 through 220R into MCU sinking pins (safe for PB0/PB1 ADC)
    status_leds = [
        ("LED2", "White", "R17", "220R", "LED_STATUS_1", 76.2),
        ("LED3", "White", "R18", "220R", "LED_STATUS_2", 88.9),
        ("LED4", "White", "R19", "220R", "LED_STATUS_3", 101.6),
    ]

    for led_ref, led_val, r_ref, r_val, net, ly in status_leds:
        elements.append(f"""
	(symbol
		(lib_id "Mircomouse:R_0805")
		(at 50.8 {ly} 90)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{r_ref}" (at 50.8 {ly-5.08} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "{r_val}" (at 50.8 {ly+5.08} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at 50.8 {ly} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{r_ref}") (unit 1))))
	)
	(wire (pts (xy 45.72 {ly}) (xy 38.1 {ly})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at 38.1 {ly} 180) (effects (font (size 1.27 1.27))))
	(wire (pts (xy 55.88 {ly}) (xy 64.77 {ly})) (stroke (width 0) (type default)))

	(symbol
		(lib_id "Mircomouse:LED_0805")
		(at 68.58 {ly} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{led_ref}" (at 68.58 {ly-5.08} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "{led_val}" (at 68.58 {ly+5.08} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:LED_0805_2012Metric_Mircomouse" (at 68.58 {ly} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{led_ref}") (unit 1))))
	)
	(wire (pts (xy 72.39 {ly}) (xy 81.28 {ly})) (stroke (width 0) (type default)))
	(global_label "{net}" (shape input) (at 81.28 {ly} 0) (effects (font (size 1.27 1.27))))
""")

    # 2b. Front Corner Headlights: LED5 (Front-Left), LED6 (Front-Right)
    headlight_leds = [
        ("LED5", "White", "R20", "470R", 127.0),
        ("LED6", "White", "R21", "470R", 139.7),
    ]

    for led_ref, led_val, r_ref, r_val, ly in headlight_leds:
        elements.append(f"""
	(symbol
		(lib_id "Mircomouse:R_0805")
		(at 50.8 {ly} 90)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{r_ref}" (at 50.8 {ly-5.08} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "{r_val}" (at 50.8 {ly+5.08} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at 50.8 {ly} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{r_ref}") (unit 1))))
	)
	(wire (pts (xy 45.72 {ly}) (xy 38.1 {ly})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at 38.1 {ly} 180) (effects (font (size 1.27 1.27))))
	(wire (pts (xy 55.88 {ly}) (xy 64.77 {ly})) (stroke (width 0) (type default)))

	(symbol
		(lib_id "Mircomouse:LED_0805")
		(at 68.58 {ly} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{led_ref}" (at 68.58 {ly-5.08} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "{led_val}" (at 68.58 {ly+5.08} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:LED_0805_2012Metric_Mircomouse" (at 68.58 {ly} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{led_ref}") (unit 1))))
	)
	(wire (pts (xy 72.39 {ly}) (xy 81.28 {ly})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at 81.28 {ly} 0) (effects (font (size 1.27 1.27))))
""")

    # 3. Push Buttons: SW3 (BTN_MODE), SW4 (BTN_START) with R pull-up & C filter
    buttons = [
        ("SW3", "BTN_MODE", "R8", "C12", 63.5),
        ("SW4", "BTN_START", "R9", "C13", 101.6),
    ]
    for b_ref, b_net, r_ref, c_ref, by in buttons:
        bx = 144.78
        elements.append(f"""
	(symbol
		(lib_id "Mircomouse:SW_Push_SMD")
		(at {bx} {by} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{b_ref}" (at {bx} {by-6.35} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "{b_net}" (at {bx} {by+6.35} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:SW_Push_SMD_Mircomouse" (at {bx} {by} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{b_ref}") (unit 1))))
	)
	(wire (pts (xy {bx-13.97} {by-2.54}) (xy {bx-25.4} {by-2.54})) (stroke (width 0) (type default)))
	(global_label "{b_net}" (shape output) (at {bx-25.4} {by-2.54} 180) (effects (font (size 1.27 1.27))))

	(symbol
		(lib_id "Mircomouse:R_0805")
		(at {bx-25.4} {by-15.24} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{r_ref}" (at {bx-20.32} {by-16.51} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "10k" (at {bx-20.32} {by-13.97} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at {bx-25.4} {by-15.24} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{r_ref}") (unit 1))))
	)
	(wire (pts (xy {bx-25.4} {by-20.32}) (xy {bx-25.4} {by-25.4})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at {bx-25.4} {by-25.4} 90) (effects (font (size 1.27 1.27))))
	(wire (pts (xy {bx-25.4} {by-10.16}) (xy {bx-25.4} {by-2.54})) (stroke (width 0) (type default)))
	(junction (at {bx-25.4} {by-2.54}) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))

	(symbol
		(lib_id "Mircomouse:C_0603")
		(at {bx-38.1} {by+6.35} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{c_ref}" (at {bx-33.02} {by+5.08} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Value" "100nF" (at {bx-33.02} {by+7.62} 0) (effects (font (size 1.27 1.27)) (justify left)))
		(property "Footprint" "Mircomouse:C_0603_1608Metric_Mircomouse" (at {bx-38.1} {by+6.35} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{c_ref}") (unit 1))))
	)
	(wire (pts (xy {bx-38.1} {by+2.54}) (xy {bx-38.1} {by-2.54})) (stroke (width 0) (type default)))
	(wire (pts (xy {bx-38.1} {by-2.54}) (xy {bx-25.4} {by-2.54})) (stroke (width 0) (type default)))
	(wire (pts (xy {bx-38.1} {by+10.16}) (xy {bx-38.1} {by+15.24})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at {bx-38.1} {by+15.24} 270) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {bx+13.97} {by-2.54}) (xy {bx+22.86} {by-2.54})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at {bx+22.86} {by-2.54} 0) (effects (font (size 1.27 1.27))))
""")

    # 4. DIP Switch SW2 (3-Position) at (144.78, 165.1)
    dip_y = 165.1
    dip_x = 144.78
    elements.append(f"""
	(symbol
		(lib_id "Mircomouse:DIP_Switch_x03")
		(at {dip_x} {dip_y} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "SW2" (at {dip_x} {dip_y-8.89} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "DIP_Switch_x03" (at {dip_x} {dip_y+8.89} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:SW_DIP_x03_Mircomouse" (at {dip_x} {dip_y} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(pin "3" (uuid "{new_uuid()}"))
		(pin "4" (uuid "{new_uuid()}"))
		(pin "5" (uuid "{new_uuid()}"))
		(pin "6" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "SW2") (unit 1))))
	)
""")
    dips = [
        (1, 3.81, "DIP_SW1", "R10"),
        (2, 1.27, "DIP_SW2", "R11"),
        (3, -1.27, "DIP_SW3", "R12"),
    ]
    for i, (pnum, yoff, net, r_ref) in enumerate(dips):
        py = dip_y - yoff
        px = dip_x - 13.97
        rx = dip_x - 30.48
        # Tap each row off at its own x so the three verticals are not collinear.
        # Stacking them all on the same x made them overlap and merge into one
        # net (ERC multiple_net_names).
        tx = rx + 6.35 + i * 2.54
        ty = py + 7.62
        elements.append(f"""
	(symbol
		(lib_id "Mircomouse:R_0805")
		(at {rx} {py} 90)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "{r_ref}" (at {rx} {py-3.81} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "10k" (at {rx} {py+3.81} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:R_0805_2012Metric_Mircomouse" (at {rx} {py} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "{r_ref}") (unit 1))))
	)
	(wire (pts (xy {rx-5.08} {py}) (xy {rx-12.7} {py})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at {rx-12.7} {py} 180) (effects (font (size 1.27 1.27))))
	(wire (pts (xy {rx+5.08} {py}) (xy {px} {py})) (stroke (width 0) (type default)))
	(wire (pts (xy {tx} {py}) (xy {tx} {ty})) (stroke (width 0) (type default)))
	(junction (at {tx} {py}) (diameter 1) (color 0 0 0 0) (uuid "{new_uuid()}"))
	(global_label "{net}" (shape output) (at {tx} {ty} 270) (effects (font (size 1.27 1.27))))
""")

    # Right pins of DIP switch connect to GND
    for pnum, yoff in [(6, 3.81), (5, 1.27), (4, -1.27)]:
        py = dip_y - yoff
        px = dip_x + 13.97
        elements.append(f"""
	(wire (pts (xy {px} {py}) (xy {px+12.7} {py})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at {px+12.7} {py} 0) (effects (font (size 1.27 1.27))))
""")

    # 5. Header J9: PinHeader_1x04 (4 male configuration jumpers) at (228.6, 63.5)
    j9_x, j9_y = 228.6, 63.5
    elements.append(f"""
	(symbol
		(lib_id "Mircomouse:PinHeader_1x04")
		(at {j9_x} {j9_y} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "J9" (at {j9_x} {j9_y-8.89} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "Jumpers_4P" (at {j9_x} {j9_y+8.89} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:PinHeader_1x04_P2.54mm_Mircomouse" (at {j9_x} {j9_y} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(pin "3" (uuid "{new_uuid()}"))
		(pin "4" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "J9") (unit 1))))
	)
	(wire (pts (xy {j9_x-8.89} {j9_y-3.81}) (xy {j9_x-17.78} {j9_y-3.81})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at {j9_x-17.78} {j9_y-3.81} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {j9_x-8.89} {j9_y-1.27}) (xy {j9_x-17.78} {j9_y-1.27})) (stroke (width 0) (type default)))
	(global_label "JUMP_PC14" (shape bidirectional) (at {j9_x-17.78} {j9_y-1.27} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {j9_x-8.89} {j9_y+1.27}) (xy {j9_x-17.78} {j9_y+1.27})) (stroke (width 0) (type default)))
	(global_label "JUMP_PC15" (shape bidirectional) (at {j9_x-17.78} {j9_y+1.27} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {j9_x-8.89} {j9_y+3.81}) (xy {j9_x-17.78} {j9_y+3.81})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at {j9_x-17.78} {j9_y+3.81} 180) (effects (font (size 1.27 1.27))))
""")

    # 6. Header J10: PinHeader_2x03 (Debug) at (228.6, 127.0)
    j10_x, j10_y = 228.6, 127.0
    elements.append(f"""
	(symbol
		(lib_id "Mircomouse:PinHeader_2x03")
		(at {j10_x} {j10_y} 0)
		(unit 1)
		(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no)
		(uuid "{new_uuid()}")
		(property "Reference" "J10" (at {j10_x} {j10_y-8.89} 0) (effects (font (size 1.27 1.27))))
		(property "Value" "Debug_Port" (at {j10_x} {j10_y+8.89} 0) (effects (font (size 1.27 1.27))))
		(property "Footprint" "Mircomouse:PinHeader_2x03_P2.54mm_Mircomouse" (at {j10_x} {j10_y} 0) (hide yes) (effects (font (size 1.27 1.27))))
		(pin "1" (uuid "{new_uuid()}"))
		(pin "2" (uuid "{new_uuid()}"))
		(pin "3" (uuid "{new_uuid()}"))
		(pin "4" (uuid "{new_uuid()}"))
		(pin "5" (uuid "{new_uuid()}"))
		(pin "6" (uuid "{new_uuid()}"))
		(instances (project "Mircomouse" (path "/{ROOT_UUID}/{sheet_uuid}" (reference "J10") (unit 1))))
	)
	(wire (pts (xy {j10_x-10.16} {j10_y-2.54}) (xy {j10_x-20.32} {j10_y-2.54})) (stroke (width 0) (type default)))
	(global_label "+3V3" (shape passive) (at {j10_x-20.32} {j10_y-2.54} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {j10_x+10.16} {j10_y-2.54}) (xy {j10_x+20.32} {j10_y-2.54})) (stroke (width 0) (type default)))
	(global_label "GND" (shape passive) (at {j10_x+20.32} {j10_y-2.54} 0) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {j10_x-10.16} {j10_y}) (xy {j10_x-20.32} {j10_y})) (stroke (width 0) (type default)))
	(global_label "UART1_TX" (shape input) (at {j10_x-20.32} {j10_y} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {j10_x+10.16} {j10_y}) (xy {j10_x+20.32} {j10_y})) (stroke (width 0) (type default)))
	(global_label "UART1_RX" (shape output) (at {j10_x+20.32} {j10_y} 0) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {j10_x-10.16} {j10_y+2.54}) (xy {j10_x-20.32} {j10_y+2.54})) (stroke (width 0) (type default)))
	(global_label "I2C1_SCL" (shape bidirectional) (at {j10_x-20.32} {j10_y+2.54} 180) (effects (font (size 1.27 1.27))))

	(wire (pts (xy {j10_x+10.16} {j10_y+2.54}) (xy {j10_x+20.32} {j10_y+2.54})) (stroke (width 0) (type default)))
	(global_label "I2C1_SDA" (shape bidirectional) (at {j10_x+20.32} {j10_y+2.54} 0) (effects (font (size 1.27 1.27))))
""")

    sch = f"""(kicad_sch
	(version 20260306)
	(generator "konnect")
	(generator_version "10.0")
	(uuid "{sheet_uuid}")
	(paper "A3")
	(title_block
		(title "05 - User Interface & Expansion Ports")
		(date "2026-09-30")
		(rev "v2.0")
		(company "UET Micromouse Team")
		(comment 1 "6x LEDs (1 Power, 3 Status, 2 Headlights), 2x Buttons with HW Debounce")
		(comment 2 "3-Pos DIP Switch, J9 4-Pin Male Jumpers, J10 Debug Port")
	)
	(lib_symbols
{lib_defs}
	)
{"".join(elements)}
)
"""
    write_sheet("05_User_Interface.kicad_sch", sch)

# ----------------------------------------------------------------------
# 6. GENERATE Mircomouse.kicad_sch (Root Sheet)
# ----------------------------------------------------------------------
def gen_root_sheet():
    sheets_info = [
        ("01_Power", "01_Power.kicad_sch", "Power Architecture & Battery Monitor", 25.4, 38.1, "2"),
        ("02_MCU_Socket", "02_MCU_Socket.kicad_sch", "MCU Core Socket & Pin Mapping", 101.6, 38.1, "3"),
        ("03_Motor_Drive", "03_Motor_Drive.kicad_sch", "Motor Drive & Quadrature Encoders", 177.8, 38.1, "4"),
        ("04_Sensors_ToF", "04_Sensors_ToF.kicad_sch", "Laser ToF Array & MPU6050 IMU", 63.5, 101.6, "5"),
        ("05_User_Interface", "05_User_Interface.kicad_sch", "User Interface & Expansion", 139.7, 101.6, "6"),
    ]

    sheet_blocks = []
    for sname, sfile, sdesc, sx, sy, page_num in sheets_info:
        suuid = SHEET_UUIDS[sname]
        block = f"""
	(sheet (at {sx} {sy}) (size 63.5 38.1)
		(uuid "{suuid}")
		(property "Sheetname" "{sname}" (at {sx} {sy-1.27} 0) (effects (font (size 1.27 1.27)) (justify left bottom)))
		(property "Sheetfile" "{sfile}" (at {sx} {sy+39.37} 0) (effects (font (size 1.27 1.27)) (justify left top)))
		(instances
			(project "Mircomouse"
				(path "/{ROOT_UUID}" (page "{page_num}"))
			)
		)
	)
"""
        sheet_blocks.append(block)

    sch = f"""(kicad_sch
	(version 20260306)
	(generator "konnect")
	(generator_version "10.0")
	(uuid "{ROOT_UUID}")
	(paper "A3")
	(title_block
		(title "UET Micromouse Carrier Board - Main System")
		(date "2026-09-30")
		(rev "v2.0")
		(company "UET Micromouse Team")
		(comment 1 "Hierarchical Schematic: Power, MCU, Motors, Sensors, UI")
		(comment 2 "Target MCU: STM32F401RCT6 Type-C Kit (Black Pill)")
	)
	(lib_symbols
	)
{"".join(sheet_blocks)}
)
"""
    write_sheet("Mircomouse.kicad_sch", sch)

# ----------------------------------------------------------------------
# EXECUTE ALL
# ----------------------------------------------------------------------
gen_sheet_01()
gen_sheet_02()
gen_sheet_03()
gen_sheet_04()
gen_sheet_05()
gen_root_sheet()
print("All 5 hierarchical sub-sheets and root schematic generated successfully!")
