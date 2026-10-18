"""Live Telemetry Bridge & Monitor for Mircomouse.

Connects to the robot over Bluetooth HC-05 (or ST-Link / USB-UART virtual COM port),
receives real-time telemetry packets, logs them to CSV, and provides live diagnostics.

Telemetry formats streamed by firmware/app/app_fsm.c:
  R,ms,s,x,y,th_cdeg,cross_track,v      - Run tracking & Pure Pursuit
  P,ms,x,y,th,tof0..3,lineL,lineR        - Pose, ToF, and floor sensors
  O,sensor,x,y                           - Obstacle hit coordinates in arena frame
  # ...                                  - Diagnostic messages & events

Usage:
  python firmware/tools/live_telemetry.py [--port COM4] [--baud 115200] [--plot]
"""

from __future__ import annotations

import argparse
import csv
import sys
import time
from datetime import datetime
from pathlib import Path

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    print("Error: pyserial is required. Run: pip install pyserial")
    sys.exit(1)

LOG_DIR = Path(__file__).resolve().parents[2] / "sim" / "out"


def list_ports():
    ports = serial.tools.list_ports.comports()
    print("Available Serial / Bluetooth COM ports:")
    for p in ports:
        print(f"  {p.device:<8}: {p.description}")
    return [p.device for p in ports]


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Mircomouse Live Telemetry Bridge")
    ap.add_argument("--port", default="", help="COM port (e.g. COM4, COM5). Auto-detected if empty.")
    ap.add_argument("--baud", type=int, default=115200, help="Baud rate (default 115200)")
    ap.add_argument("--out", default="", help="Custom output CSV path")
    args = ap.parse_args(argv)

    avail = list_ports()
    if not avail:
        print("No COM ports found! Ensure Bluetooth HC-05 is paired or USB adapter is plugged in.")
        return 1

    port = args.port
    if not port:
        # Default to highest COM port or first Bluetooth port
        bt_ports = [p for p in avail if "COM" in p and int(p.replace("COM", "")) >= 4]
        port = bt_ports[0] if bt_ports else avail[0]
        print(f"\nAuto-selected port: {port}")

    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    out_path = Path(args.out) if args.out else LOG_DIR / f"telemetry_{timestamp}.csv"
    out_path.parent.mkdir(parents=True, exist_ok=True)

    print(f"Connecting to {port} @ {args.baud} bps...")
    try:
        ser = serial.Serial(port, args.baud, timeout=1.0)
    except Exception as e:
        print(f"Connection failed to {port}: {e}")
        return 1

    print(f"Connected! Logging telemetry to: {out_path}")
    print("Waiting for robot stream... (Press Ctrl+C to stop)\n" + "=" * 60)

    csv_file = open(out_path, "w", newline="", encoding="utf-8")
    writer = csv.writer(csv_file)
    writer.writerow(["tag", "time_ms", "field1", "field2", "field3", "field4", "field5", "field6", "field7", "raw"])

    run_count = 0
    start_time = time.time()

    try:
        while True:
            line = ser.readline().decode("utf-8", errors="replace").strip()
            if not line:
                continue

            # Diagnostic messages
            if line.startswith("#"):
                print(f"[ROBOT] {line}")
                writer.writerow(["#", int((time.time() - start_time) * 1000), line, "", "", "", "", "", "", line])
                csv_file.flush()
                continue

            parts = [p.strip() for p in line.split(",")]
            tag = parts[0]

            if tag == "R" and len(parts) >= 8:
                run_count += 1
                t_ms, s_mm, x_mm, y_mm, th_cdeg, cross_mm, v_mms = parts[1:8]
                x_cm = float(x_mm) / 10.0
                y_cm = float(y_mm) / 10.0
                th_deg = float(th_cdeg) / 100.0
                v_cms = float(v_mms) / 10.0
                cross_cm = float(cross_mm) / 10.0

                if run_count % 5 == 0:  # Print every 5 samples (~4 Hz) to keep terminal legible
                    print(f"  [RUN] t={int(t_ms):>6}ms | pos=({x_cm:5.1f}, {y_cm:5.1f}) cm | "
                          f"th={th_deg:5.1f}° | err={cross_cm:+4.1f}cm | v={v_cms:4.1f}cm/s")

                writer.writerow([tag, t_ms, s_mm, x_mm, y_mm, th_cdeg, cross_mm, v_mms, "", line])
                csv_file.flush()

            elif tag == "P" and len(parts) >= 11:
                t_ms, x_mm, y_mm, th_cdeg = parts[1:5]
                tofs = parts[5:9]
                line_l, line_r = parts[9:11]
                print(f"  [POSE] t={t_ms}ms | ToF={tofs} | Line=(L:{line_l}, R:{line_r})")
                writer.writerow([tag, t_ms, x_mm, y_mm, th_cdeg, tofs[0], tofs[1], tofs[2], tofs[3], line])
                csv_file.flush()

            elif tag == "O" and len(parts) >= 4:
                sensor, x_mm, y_mm = parts[1:4]
                print(f"  [OBSTACLE DETECTED] Sensor {sensor} at arena X={float(x_mm)/10:.1f}cm, Y={float(y_mm)/10:.1f}cm")
                writer.writerow([tag, int((time.time() - start_time) * 1000), sensor, x_mm, y_mm, "", "", "", "", line])
                csv_file.flush()

            else:
                writer.writerow(["RAW", int((time.time() - start_time) * 1000), line, "", "", "", "", "", "", line])
                csv_file.flush()

    except KeyboardInterrupt:
        print("\nTelemetry session stopped by user.")
    finally:
        ser.close()
        csv_file.close()
        print(f"Saved {run_count} run packets to {out_path}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
