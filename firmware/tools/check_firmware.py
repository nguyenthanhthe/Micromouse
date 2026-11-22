"""Verify synchronization between firmware/app/robot_config.h and sim/params.py.

Usage:
    python firmware/tools/check_firmware.py

Inspired by the consistency-check tooling in justmangoou/micromouse.
Ensures that kinematic, physical, and sensor parameters stay unified across
the embedded C firmware and the Python simulator.
"""

from __future__ import annotations

import math
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))

from sim import params as P  # noqa: E402

ROBOT_CONFIG_H = REPO / "firmware" / "app" / "robot_config.h"


def extract_scalar(text: str, name: str) -> float:
    match = re.search(r"#define\s+" + re.escape(name) + r"\s+([+-]?\d+(?:\.\d*)?f?)", text)
    if not match:
        raise ValueError(f"Macro {name} not found in {ROBOT_CONFIG_H}")
    raw = match.group(1).rstrip("fF")
    return float(raw)


def extract_array(text: str, name: str) -> list[float]:
    match = re.search(r"#define\s+" + re.escape(name) + r"\s+\{([^}]+)\}", text)
    if not match:
        raise ValueError(f"Array macro {name} not found in {ROBOT_CONFIG_H}")
    items = match.group(1).split(",")
    return [float(x.strip().rstrip("fF")) for x in items if x.strip()]


def main() -> int:
    if not ROBOT_CONFIG_H.exists():
        print(f"Error: {ROBOT_CONFIG_H} not found!")
        return 1

    content = ROBOT_CONFIG_H.read_text(encoding="utf-8")
    checks: list[tuple[str, float | list[float], float | list[float], float]] = []

    # 1. Drivetrain geometry
    checks.append(("wheel_radius_cm", extract_scalar(content, "WHEEL_RADIUS_CM"), P.WHEEL_RADIUS, 1e-3))
    checks.append(("wheel_track_cm", extract_scalar(content, "WHEEL_TRACK_CM"), P.WHEEL_BASE, 1e-3))
    checks.append(("encoder_cpr", extract_scalar(content, "ENC_COUNTS_PER_WHEEL_REV"),
                   P.GEAR_RATIO * P.ENCODER_PPR * P.ENCODER_QUADRATURE, 1e-1))
    checks.append(("cruise_speed_cms", extract_scalar(content, "CRUISE_SPEED_CMS"), P.V_CRUISE, 1e-2))

    # 2. Line sensors
    checks.append(("line_mount_x_cm", extract_scalar(content, "LINE_MOUNT_X_CM"), P.LINE_SENSORS[0][1], 1e-2))
    checks.append(("line_mount_y_span_cm", extract_scalar(content, "LINE_MOUNT_Y_SPAN_CM"),
                   abs(P.LINE_SENSORS[0][2] - P.LINE_SENSORS[1][2]), 1e-2))
    checks.append(("line_left_enable", extract_scalar(content, "LINE_LEFT_ENABLE"), float(int(P.LINE_ENABLED[0])), 1e-3))
    checks.append(("line_right_enable", extract_scalar(content, "LINE_RIGHT_ENABLE"), float(int(P.LINE_ENABLED[1])), 1e-3))

    # 3. ToF array
    fw_tof_x = extract_array(content, "TOF_MOUNT_X_CM")
    sim_tof_x = [m[1] for m in P.TOF_MOUNTS]
    checks.append(("tof_mount_x_cm", fw_tof_x, sim_tof_x, 1e-2))

    fw_tof_y = extract_array(content, "TOF_MOUNT_Y_CM")
    sim_tof_y = [m[2] for m in P.TOF_MOUNTS]
    checks.append(("tof_mount_y_cm", fw_tof_y, sim_tof_y, 1e-2))

    fw_tof_rad = extract_array(content, "TOF_MOUNT_ANGLE_RAD")
    sim_tof_rad = [math.radians(m[3]) for m in P.TOF_MOUNTS]
    checks.append(("tof_mount_angle_rad", fw_tof_rad, sim_tof_rad, 1e-3))

    errors = 0
    print("=== Verification: firmware/app/robot_config.h vs sim/params.py ===")
    for label, fw, sim, tol in checks:
        if isinstance(fw, list) and isinstance(sim, list):
            diff = max(abs(a - b) for a, b in zip(fw, sim))
            ok = diff <= tol and len(fw) == len(sim)
            val_str = f"FW={fw} vs SIM={sim}"
        else:
            diff = abs(float(fw) - float(sim))
            ok = diff <= tol
            val_str = f"FW={fw} vs SIM={sim}"

        status = "[PASS]" if ok else "[FAIL]"
        if not ok:
            errors += 1
        print(f"  {status} {label:<22} (diff={diff:.4f}, tol={tol}) -> {val_str}")

    print("=" * 64)
    if errors == 0:
        print("ALL CHECKS PASSED: Firmware and simulation parameters are 100% in sync.")
        return 0
    else:
        print(f"FAILED: {errors} parameter mismatch(es) detected!")
        return 1


if __name__ == "__main__":
    sys.exit(main())
