"""Audit the board silkscreen against the section 5.4 master marking table.

Every row of the table is expressed here as a requirement and checked against
the text actually present on the board, so a missing or dropped legend cannot
pass unnoticed.  Run after sync_pcb.py:

    python.exe audit_silk.py
"""
import os
import sys

import pcbnew

PCB = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                   "Mircomouse.kicad_pcb")

# Each entry: (row label, silk layer, [substrings that must all be present])
# A requirement passes when every listed substring is found in the layer's text.
REQUIREMENTS = [
    ("J11 LiPo battery", "F", ["+", "-", "7.4V LiPo BATT"]),
    ("SW1 power switch", "F", ["ON", "OFF", "POWER"]),
    ("J12 buck converter", "F", ["1:IN+", "2:IN-", "3:OUT+", "4:OUT-", "Buck 5V 3A"]),
    ("C3 tantalum buck in", "F", ["C3 100uF 16V", "+"]),
    ("C5 tantalum VM bulk", "F", ["C5 100uF 16V", "+"]),
    ("U1 MCU socket", "F", [
        "1:VBAT", "3:13", "5:14", "7:15", "9:RST", "11:A0", "13:A1", "15:A2",
        "17:A3", "19:A4", "21:A5", "23:A6", "25:A7", "27:B0", "29:B1", "31:B2",
        "33:B10", "35:3V3", "37:GND", "39:5V",
        "2:B12", "4:B13", "6:B14", "8:B15", "10:A8", "12:TX", "14:RX", "16:A11",
        "18:A12", "20:A15", "22:B3", "24:B4", "26:B5", "28:B6", "30:B7",
        "32:SCL", "34:SDA", "36:5V", "38:GND", "40:3V3",
        "STM32F401RCT6", "Black Pill", "USB-C Port"]),
    ("J2 DRV8833", "F", [
        "1:EEP", "3:O1", "5:O2", "7:O3", "9:O4", "11:FLT",
        "2:IN4", "4:IN3", "6:GND", "8:VCC", "10:IN2", "12:IN1", "DRV8833"]),
    ("J7 left motor", "F", [
        "1:M+", "2:3V3", "3:ENC_A", "4:ENC_B", "5:GND", "6:M-", "MOTOR_LEFT"]),
    ("J8 right motor", "F", [
        "1:M+", "2:3V3", "3:ENC_A", "4:ENC_B", "5:GND", "6:M-", "MOTOR_RIGHT"]),
    ("J4 ToF front-left 45", "F", [
        "1:VCC", "2:GND", "3:SCL", "4:SDA", "5:XSH", "6:NC", "ToF_FRONT_LEFT (45)"]),
    ("J3 ToF front-centre-left", "F", [
        "1:VCC", "2:GND", "3:SCL", "4:SDA", "5:XSH", "6:NC", "ToF_FRONT_CENTER_L"]),
    ("J5 ToF front-centre-right", "F", [
        "1:VCC", "2:GND", "3:SCL", "4:SDA", "5:XSH", "6:NC", "ToF_FRONT_CENTER_R"]),
    ("J6 ToF front-right 45", "F", [
        "1:VCC", "2:GND", "3:SCL", "4:SDA", "5:XSH", "6:NC", "ToF_FRONT_RIGHT (45)"]),
    ("J9 jumpers", "F", ["1:3V3", "2:PC14", "3:PC15", "4:GND", "J9_JUMPERS"]),
    ("J10 debug header", "F", [
        "1:3V3", "2:GND", "3:TX", "4:RX", "5:SCL", "6:SDA", "DEBUG"]),
    # NOTE: section 5.4 lists SW3 as "START (PA15)" and SW4 as "MODE (PB5)", but
    # the schematic, the netlist and docs/GPIO_MAP.md all assign SW3 to BTN_MODE
    # (PB5) and SW4 to BTN_START (PA15).  The markings below follow the netlist,
    # because net-silk parity is what stops a button being wired to the wrong
    # MCU pin.  See docs/PCB_ROUTING_PLAN.md section 5.4 for the discrepancy.
    ("SW3 mode button", "F", ["MODE", "PB5"]),
    ("SW4 start button", "F", ["START", "PA15"]),
    ("SW2 DIP switch", "B", ["1:SAFE/FAST", "2:AVOID", "3:TEST", "DIP_SWITCH"]),
    ("LED1 power indicator", "F", ["LED1", "3V3"]),
    ("LED2 status indicator 1", "F", ["LED2", "STAT1 (PB0)"]),
    ("LED3 status indicator 2", "F", ["LED3", "STAT2 (PB1)"]),
    ("LED4 status indicator 3", "F", ["LED4", "STAT3 (PB10)"]),
    ("Board branding front", "F", [
        "UET Micromouse Carrier v2.0", "Designed for STM32F401RCT6",
        "UET Micromouse Team - 2026"]),
]

# Passives: reference and value must both appear.
PASSIVES = {
    "R1": "100k", "R2": "33k", "R3": "2.2k", "R4": "10k", "R5": "4.7k",
    "R6": "4.7k", "R7": "470R", "R8": "10k", "R9": "10k", "R10": "10k",
    "R11": "10k", "R12": "10k", "R13": "10k", "R14": "10k", "R15": "10k",
    "R16": "10k", "R17": "390R", "R18": "390R", "R19": "390R",
    "C1": "10uF", "C2": "100nF", "C4": "100nF", "C6": "10uF", "C7": "100nF",
    "C8": "100nF", "C9": "100nF", "C10": "100nF", "C11": "100nF",
    "C12": "100nF", "C13": "100nF", "C14": "100nF", "C15": "100nF",
    "C16": "10uF", "C17": "100nF",
}


def texts(board, layer):
    out = []
    for d in board.GetDrawings():
        if d.GetClass() == "PCB_TEXT" and d.GetLayer() == layer:
            out.append(d.GetText())
    return out


def main():
    board = pcbnew.LoadBoard(PCB)
    front = texts(board, pcbnew.F_SilkS)
    back = texts(board, pcbnew.B_SilkS)
    blob_f = "\n".join(front)
    blob_b = "\n".join(back)

    fails = []
    for label, layer, subs in REQUIREMENTS:
        blob = blob_f if layer == "F" else blob_b
        miss = [s for s in subs if s not in blob]
        status = "ok " if not miss else "MISS"
        print("%-4s %-28s (%d items)" % (status, label, len(subs) - len(miss)))
        if miss:
            fails.append("%s: missing %s" % (label, miss))

    # Passives: reference and value must both be present on the label.  Dense
    # areas use a two-line spelling ("R15\n10k") so both forms are accepted.
    for ref, val in sorted(PASSIVES.items()):
        forms = ("%s %s" % (ref, val), "%s\n%s" % (ref, val))
        if any(f in blob_f for f in forms):
            continue
        if ref in blob_f:
            print("WARN %-28s ref present, label '%s' not found"
                  % (ref, forms[0]))
            fails.append("%s: no combined '%s' label" % (ref, forms[0]))
        else:
            print("MISS %-28s no silk label at all" % ref)
            fails.append("%s: no silk label" % ref)

    # The DIP switch sits on the bottom layer per the table.
    if "DIP_SWITCH" in blob_f:
        print("INFO SW2 marked on F.SilkS (table specifies B.SilkS)")
    if "DIP_SWITCH" in blob_b:
        print("INFO SW2 marked on B.SilkS as the table specifies")

    print()
    print("front silk text items: %d" % len(front))
    print("back  silk text items: %d" % len(back))
    if fails:
        print("\n%d REQUIREMENT(S) NOT MET:" % len(fails))
        for f in fails:
            print("  !", f)
        sys.exit(1)
    print("\nAll section 5.4 marking requirements present.")


if __name__ == "__main__":
    main()
