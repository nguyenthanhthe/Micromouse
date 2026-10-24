#!/usr/bin/env python3
"""micromouse-cli — harness dòng lệnh chuẩn HKUDS/CLI-Anything cho AI Agent.

Không tự mở BLE (tránh xung đột WinRT trên Windows): mọi lệnh đi qua Local
Socket Server của hub đang chạy (python main.py hoặc main.py --headless).

  micromouse_cli.py status --json          trạng thái kết nối / pin / RSSI
  micromouse_cli.py telemetry --snapshot   góc nghiêng MPU + ToF
  micromouse_cli.py drive --speed 60 --duration 1.5
  micromouse_cli.py tune --kp 0.045 --ki 0.5 --kd 0
  micromouse_cli.py estop | release | calib
  micromouse_cli.py flash --firmware path/to/fw.elf     (openocd / st-flash)

Exit code: 0 = OK · 2 = hub không chạy · 3 = hub trả lỗi · 4 = flash thất bại.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HUB_HOST, HUB_PORT = "127.0.0.1", 7742
TIMEOUT_S = 6.0

# openocd -c/-f là trình thông dịch Tcl: chặn toàn bộ ký tự meta của Tcl trong
# đường dẫn firmware trước khi ghi vào script tạm (đường dẫn được bọc trong {}
# nên openocd không substitute thêm gì cả).
_TCL_META = re.compile(r'[{}"\[\]$\\;`]')


def call_hub(op: str, **params) -> dict:
    """Một request JSON-line, một response JSON-line."""
    req = dict(params, cmd=op)
    try:
        with socket.create_connection((HUB_HOST, HUB_PORT), timeout=TIMEOUT_S) as s:
            s.sendall((json.dumps(req) + "\n").encode())
            s.settimeout(TIMEOUT_S)
            buf = b""
            while not buf.endswith(b"\n"):
                chunk = s.recv(4096)
                if not chunk:
                    break
                buf += chunk
        return json.loads(buf.decode("utf-8", "replace").strip() or "{}")
    except (ConnectionRefusedError, socket.timeout, OSError) as e:
        return {"ok": False, "error": f"hub không phản hồi tại {HUB_HOST}:{HUB_PORT} ({e}) — "
                                      "chạy `python main.py` hoặc `python main.py --headless`",
                "_hub_down": True}


def _emit(resp: dict, force_json: bool) -> int:
    if force_json or not sys.stdout.isatty():
        print(json.dumps(resp, ensure_ascii=False, indent=2))
        if resp.get("ok"):
            return 0
        return 2 if resp.get("_hub_down") else 3
    if resp.get("ok"):
        print(json.dumps(resp.get("data", resp), ensure_ascii=False, indent=2))
        return 0
    print(f"LỖI: {resp.get('error')}", file=sys.stderr)
    return 2 if resp.get("_hub_down") else 3


# ---- flash (không cần hub: nạp qua ST-Link USB) ---------------------------
def _openocd_cmd(resolved: Path) -> list[str]:
    """Viết script openocd tạm rồi trả về argv tĩnh — argv không chứa dữ liệu người dùng."""
    script = Path(tempfile.gettempdir()) / f"micromouse_ocd_{os.getpid()}.cfg"
    script.write_text(f"program {{{resolved}}} verify reset exit\n", encoding="ascii")
    return ["openocd", "-f", "interface/stlink.cfg", "-f", "target/stm32f4x.cfg",
            "-f", str(script)]


def do_flash(fw: Path, timeout: float = 120.0) -> int:
    suffix = fw.suffix.lower()
    if not fw.is_file():
        print(f"LỖI: không tìm thấy {fw}", file=sys.stderr)
        return 4
    resolved = fw.resolve()
    if _TCL_META.search(str(resolved)):
        print(f"LỖI: đường dẫn chứa ký tự không an toàn cho Tcl của openocd: {resolved}",
              file=sys.stderr)
        return 4
    if shutil.which("openocd"):
        cmd = _openocd_cmd(resolved)
    elif shutil.which("st-flash") and suffix == ".bin":
        cmd = ["st-flash", "--reset", "write", str(resolved), "0x08000000"]
    else:
        print("LỖI: cần openocd (elf/hex/bin) hoặc st-flash (bin) trong PATH", file=sys.stderr)
        return 4
    print(f"[flash] {' '.join(cmd)}")
    try:
        r = subprocess.run(cmd, timeout=timeout, shell=False)
    except subprocess.TimeoutExpired:
        print("LỖI: flash timeout", file=sys.stderr)
        return 4
    print("[flash] OK" if r.returncode == 0 else f"LỖI: exit {r.returncode}", file=sys.stderr)
    return 0 if r.returncode == 0 else 4


# ---- lệnh -----------------------------------------------------------------
def main() -> int:
    ap = argparse.ArgumentParser(prog="micromouse-cli",
                                 description="CLI harness cho Micromouse Control Hub")
    sub = ap.add_subparsers(dest="op", required=True)

    p = sub.add_parser("status", help="trạng thái hub/BLE/pin/RSSI")
    p.add_argument("--json", action="store_true", dest="as_json", help="xuất JSON raw")

    p = sub.add_parser("telemetry", help="snapshot telemetry mới nhất")
    p.add_argument("--snapshot", action="store_true")
    p.add_argument("--wait", type=float, default=0.0,
                   help="chờ tối đa N giây cho gói đầu tiên")

    p = sub.add_parser("drive", help="chạy thử nghiệm có thời hạn (tối đa 5 s)")
    p.add_argument("--speed", type=int, required=True, help="%% -100..100")
    p.add_argument("--duration", type=float, default=1.0)

    p = sub.add_parser("tune", help="nạp PID xuống STM32")
    p.add_argument("--kp", type=float, required=True)
    p.add_argument("--ki", type=float, required=True)
    p.add_argument("--kd", type=float, required=True)

    p = sub.add_parser("set-speed", help="trần tốc độ remote (10..100 %%))")
    p.add_argument("--percent", type=int, required=True)

    sub.add_parser("estop", help="phanh khẩn cấp (chốt)")
    sub.add_parser("release", help="nhả E-Stop")
    sub.add_parser("calib", help="hiệu chuẩn IMU (xe phải đang ARMED)")

    p = sub.add_parser("record", help="bộ ghi hộp đen CSV (20 Hz)")
    g = p.add_mutually_exclusive_group()
    g.add_argument("--start", action="store_true", help="bắt đầu ghi logs/flight_*.csv")
    g.add_argument("--stop", action="store_true", help="dừng ghi")

    p = sub.add_parser("arena", help="sa bàn chữ U (mock/sim): điểm + toạ độ xe")
    p.add_argument("--get", action="store_true", help="đọc điểm trọng tài + vị trí xe")
    p.add_argument("--reset", action="store_true", help="đưa xe về vạch xuất phát, xoá điểm")

    p = sub.add_parser("flash", help="nạp firmware qua ST-Link (openocd/st-flash)")
    p.add_argument("--firmware", type=Path, required=True)

    args = ap.parse_args()
    op = args.op.replace("-", "_")

    if op == "flash":
        return do_flash(args.firmware)

    if op == "status":
        return _emit(call_hub("status"), args.as_json)

    if op == "telemetry":
        deadline = time.monotonic() + max(0.0, args.wait)
        while True:
            resp = call_hub("telemetry")
            if resp.get("ok") or time.monotonic() >= deadline:
                return _emit(resp, not sys.stdout.isatty() or args.snapshot is False)
            time.sleep(0.2)

    params = {}
    if op == "drive":
        params = {"speed": args.speed, "duration": args.duration}
    elif op == "tune":
        params = {"kp": args.kp, "ki": args.ki, "kd": args.kd}
    elif op == "set_speed":
        params = {"percent": args.percent}
    elif op == "record":
        params = {"action": "stop" if args.stop else "start"}
    elif op == "arena":
        params = {"action": "reset" if args.reset else "get"}
    return _emit(call_hub(op, **params), not sys.stdout.isatty())


if __name__ == "__main__":
    sys.exit(main())
