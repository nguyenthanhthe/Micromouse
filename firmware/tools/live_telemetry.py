"""Live Telemetry Ground Station for Mircomouse.

Connects to the robot over Bluetooth HM-10 (or a USB-UART on J10), decodes the
checksummed sentence stream (docs/TELEMETRY_PROTOCOL.md), logs it and lets you
send commands while it runs.

Sentences from firmware/xe/may_trang_thai.c:
  $T,...   state stream (pose, wheel targets/speeds, path s & cross-track, ToF, line, guard)
  $L,...   1 Hz loop budget, I2C load, link health
  $O,...   ToF hit in the odometry frame (manual mapping)
  $P / $ACK / $NAK   command replies
  # ...    free-text events

Type at the prompt while it streams (sent with checksum):
  set kp 0.05 | get | get kp | tlm 100 | cal line | cal gyro | run | stop | arm | man | stat | ping | def
  w / a / s / d / space ... single characters are sent raw as manual-drive keys

Usage:
  python -X utf8 firmware/tools/live_telemetry.py [--port COM5] [--baud 9600] [--tlm 50] [--quiet]
Output: sim/out/telemetry_<stamp>_T.csv (one row per $T) and _events.log (everything else).
"""

from __future__ import annotations

import argparse
import csv
import sys
import threading
import time
from datetime import datetime
from pathlib import Path

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    print("Error: pyserial is required. Run: pip install pyserial")
    sys.exit(1)

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mm_link  # noqa: E402

LOG_DIR = Path(__file__).resolve().parents[2] / "sim" / "out"
PRINT_PERIOD_S = 0.25          # console refresh for $T; the CSV gets every frame


def list_ports():
    ports = serial.tools.list_ports.comports()
    print("Available Serial / Bluetooth COM ports:")
    for p in ports:
        print(f"  {p.device:<8}: {p.description}")
    return [p.device for p in ports]


def fmt_tof(d: int) -> str:
    return " --- " if d == mm_link.TOF_NONE else f"{d:4d} "


def command_prompt(link: mm_link.Link, stop: threading.Event) -> None:
    """Read commands from stdin and send them while the main thread logs."""
    while not stop.is_set():
        try:
            text = input()
        except (EOFError, KeyboardInterrupt):
            return
        if not text.strip() and text != " ":
            continue
        if len(text) == 1:
            link.send_raw(text.encode("ascii", "replace"))      # drive key, '?', ...
            continue
        body = mm_link.normalize_command(text)
        if body:
            link.send_raw(mm_link.frame(body))
            print(f"  >> ${body}")


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Mircomouse Live Telemetry Ground Station")
    ap.add_argument("--port", default="", help="COM port (e.g. COM4, COM5). Auto-detected if empty.")
    ap.add_argument("--baud", type=int, default=9600, help="Baud rate (default 9600)")
    ap.add_argument("--tlm", type=int, default=-1, help="set the $T rate on connect (0..100 Hz)")
    ap.add_argument("--out", default="", help="output file stem (default sim/out/telemetry_<stamp>)")
    ap.add_argument("--quiet", action="store_true", help="do not print $T frames, only events")
    args = ap.parse_args(argv)

    avail = list_ports()
    if not avail:
        print("No COM ports found! Ensure Bluetooth HM-10 is paired or USB adapter is plugged in.")
        return 1

    port = args.port
    if not port:
        # Default to highest COM port or first Bluetooth port
        bt_ports = [p for p in avail if "COM" in p and int(p.replace("COM", "")) >= 4]
        port = bt_ports[0] if bt_ports else avail[0]
        print(f"\nAuto-selected port: {port}")

    stamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    stem = Path(args.out) if args.out else LOG_DIR / f"telemetry_{stamp}"
    _REPO = Path(__file__).resolve().parents[2]
    if not stem.resolve().is_relative_to(_REPO):
        raise SystemExit(f'log path escapes the repository: {stem}')
    stem.parent.mkdir(parents=True, exist_ok=True)
    t_path, ev_path = stem.with_name(stem.name + "_T.csv"), stem.with_name(stem.name + "_events.log")

    print(f"Connecting to {port} @ {args.baud} bps...")
    try:
        ser = serial.Serial(port, args.baud, timeout=0.05)
    except Exception as e:
        print(f"Connection failed to {port}: {e}")
        return 1

    print(f"Connected! $T -> {t_path}\n           events -> {ev_path}")
    print("Type commands (e.g. 'set kp 0.05', 'get', 'tlm 100', 'stop'); Ctrl+C to quit.\n" + "=" * 72)

    link = mm_link.Link(ser)
    stop = threading.Event()
    threading.Thread(target=command_prompt, args=(link, stop), daemon=True).start()
    if args.tlm >= 0:
        link.send(f"TLM,{args.tlm}")

    t_file = t_path.open("w", newline="", encoding="utf-8")
    ev_file = ev_path.open("w", encoding="utf-8")
    t_csv = csv.writer(t_file)
    t_csv.writerow(["host_s", *mm_link.T_FIELDS])
    start = time.time()
    n_t, last_print = 0, 0.0

    try:
        while True:
            line = link.readline(0.5)
            if not line:
                continue
            host_s = time.time() - start
            s = mm_link.parse(line)

            if s is None:                       # '#' text or noise
                print(f"[ROBOT] {line}")
                ev_file.write(f"{host_s:9.3f} {line}\n")
                ev_file.flush()
                continue
            if not s.checksum_ok:
                ev_file.write(f"{host_s:9.3f} BADCS {line}\n")
                continue

            v = s.values
            if s.tag == "T" and v:
                n_t += 1
                t_csv.writerow([f"{host_s:.3f}", *(v[k] for k in mm_link.T_FIELDS)])
                if not args.quiet and host_s - last_print >= PRINT_PERIOD_S:
                    last_print = host_s
                    print(f"  [{v['state_name']:<8}] t={v['t_ms']:>8}ms pos=({v['x_mm'] / 10:6.1f},{v['y_mm'] / 10:6.1f})cm "
                          f"th={v['th_deg']:6.1f}° v=({v['vl_mms'] / 10:5.1f},{v['vr_mms'] / 10:5.1f})/"
                          f"({v['tl_mms'] / 10:5.1f},{v['tr_mms'] / 10:5.1f})cm/s xte={v['xte_mm'] / 10:+5.1f}cm "
                          f"ToF[{''.join(fmt_tof(d) for d in v['tof'])}] line={v['line_l']},{v['line_r']} "
                          f"{'' if v['guard'] == 0 else 'GUARD=' + v['guard_name']}")
                continue

            ev_file.write(f"{host_s:9.3f} {line}\n")
            ev_file.flush()
            if s.tag == "L" and v:
                budget = "OK" if v["max_us"] < mm_link.LOOP_BUDGET_US and v["overruns"] == 0 else "OVER BUDGET"
                print(f"  [LOOP] tick max {v['max_us']}us avg {v['avg_us']}us ({budget}) | I2C {v['bus_pm'] / 10:.1f}% "
                      f"ToF {v['tof_hz']}/s err {v['i2c_err']} | vbat {v['vbat_mv'] / 1000:.2f}V | "
                      f"tlm {v['tlm_hz']}Hz drop {v['tx_drop']}B | link bad CS {link.bad_checksums}")
            elif s.tag == "O" and v:
                print(f"  [OBSTACLE] sensor {v['sensor']} at X={v['x_mm'] / 10:.1f}cm, Y={v['y_mm'] / 10:.1f}cm")
            elif s.tag in ("ACK", "NAK", "P"):
                print(f"  << {line}")
            else:
                print(f"  [{s.tag}] {line}")

    except KeyboardInterrupt:
        print("\nTelemetry session stopped by user.")
    finally:
        stop.set()
        ser.close()
        t_file.close()
        ev_file.close()
        print(f"Saved {n_t} $T frames to {t_path} ({link.bad_checksums} bad checksums)")

    return 0


if __name__ == "__main__":
    sys.exit(main())
