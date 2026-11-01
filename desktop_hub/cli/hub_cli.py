"""Hub CLI — giao diện dòng lệnh cho AI Coding Agent và kỹ sư (CLI-Anything).

Chạy từ thư mục desktop_hub:

  python -m cli.hub_cli status --json          # telemetry đầy đủ dạng JSON cho agent parse
  python -m cli.hub_cli run                    # $RUN  (bắt đầu lượt chạy)
  python -m cli.hub_cli stop                   # $STOP (phanh khẩn cấp, mọi trạng thái)
  python -m cli.hub_cli arm                    # $ARM  (về ARMED)
  python -m cli.hub_cli man                    # $MAN  (vào MANUAL - lái bàn phím/xbox)
  python -m cli.hub_cli cal gyro               # $CAL,GYRO (đứng yên 2 s)
  python -m cli.hub_cli drive --speed 30 --turn 0 --duration 1.0   # lái thử arcade

Mỗi chuyến chạy (drive/run) được ghi hộp đen vào logs/flight_<timestamp>.csv.
Kết nối BLE dùng chính BleEngine của hub; KHÔNG chạy đồng thời với GUI/server
trên cùng máy (một kết nối GATT duy nhất cho module 0xFFE1).
"""
from __future__ import annotations

import argparse
import json
import sys
import time

from core import framing
from core.ble_engine import BleEngine
from core.link_policy import Command

CONNECT_TIMEOUT_S = 15.0
TELEMETRY_TIMEOUT_S = 5.0
ACK_WAIT_S = 0.6


def _ok(data: dict) -> int:
    print(json.dumps({"ok": True, **data}, ensure_ascii=False, indent=2))
    return 0


def _fail(msg: str) -> int:
    print(json.dumps({"ok": False, "error": msg}, ensure_ascii=False, indent=2))
    return 1


def _wait_connected(engine: BleEngine) -> bool:
    t0 = time.monotonic()
    while time.monotonic() - t0 < CONNECT_TIMEOUT_S:
        if engine.state == "connected":
            return True
        time.sleep(0.1)
    return False


def _wait_telemetry(engine: BleEngine) -> bool:
    t0 = time.monotonic()
    while time.monotonic() - t0 < TELEMETRY_TIMEOUT_S:
        t = engine.telemetry
        if t is not None and time.monotonic() - t.ts < 1.0:
            return True
        time.sleep(0.05)
    return False


def _send_ascii(engine: BleEngine, line: str, as_json: bool) -> int:
    before = len(engine.ascii_lines)
    engine.send_ascii(line)
    time.sleep(ACK_WAIT_S)                       # chip trả ACK,RUN qua notify
    tail = list(engine.ascii_lines)[before:]
    reply = [l for l in tail if not l.startswith("$ (mock)")]
    if as_json:
        return _ok({"sent": line, "chip_reply": reply})
    print(f"> {line}")
    for l in reply:
        print(f"< {l}")
    print("OK" if any("ACK" in l for l in reply) else "đã gửi (chưa thấy ACK)")
    return 0


def _drive(engine: BleEngine, speed: float, turn: float, duration: float, as_json: bool) -> int:
    """Lái arcade trong `duration` giây: SL = speed + turn, SR = speed - turn (%)."""
    sl = max(-100, min(100, round(speed + turn)))
    sr = max(-100, min(100, round(speed - turn)))
    if engine.state != "connected":
        return _fail(f"BLE chưa kết nối (state={engine.state})")
    engine.record_start()
    end = time.monotonic() + max(0.05, min(5.0, duration))
    try:
        while time.monotonic() < end:
            engine.submit(Command(framing.CMD_DRIVE, sl, sr, framing.FLAG_AUTO))
            time.sleep(0.03)                     # slot 0.25 s: 30 Hz là dư
        engine.submit(Command(framing.CMD_BRAKE))
    except KeyboardInterrupt:
        engine.submit(Command(framing.CMD_BRAKE))
    time.sleep(0.2)
    rec = engine.record_stop()
    if as_json:
        return _ok({"drive": {"speed_l_pct": sl, "speed_r_pct": sr,
                              "duration_s": round(duration, 2)}, "log": rec})
    print(f"drive SL={sl:+d}% SR={sr:+d}% trong {duration:.2f}s -> đã phanh; log: {rec['file']}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(prog="hub_cli", description="Micromouse Hub CLI (CLI-Anything)")
    ap.add_argument("--mac", help="override địa chỉ BLE (mặc định lấy từ config.py)")
    ap.add_argument("--mock", action="store_true", help="xe ảo trong sa bàn sim/ (không cần BLE)")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_status = sub.add_parser("status", help="in telemetry hiện tại")
    p_status.add_argument("--json", action="store_true", help="xuất JSON đầy đủ cho AI agent")

    for name, help_ in (("run", "gửi $RUN"), ("stop", "gửi $STOP"),
                        ("arm", "gửi $ARM"), ("man", "gửi $MAN")):
        p = sub.add_parser(name, help=help_)
        p.add_argument("--json", action="store_true")

    p_cal = sub.add_parser("cal", help="hiệu chuẩn: cal gyro")
    p_cal.add_argument("what", choices=("gyro",))
    p_cal.add_argument("--json", action="store_true")

    p_drive = sub.add_parser("drive", help="lái thử --speed --turn --duration")
    p_drive.add_argument("--speed", type=float, default=0.0, help="%% tốc độ thẳng (-100..100)")
    p_drive.add_argument("--turn", type=float, default=0.0, help="%% vi sai (-100..100)")
    p_drive.add_argument("--duration", type=float, default=1.0, help="giây (<=5)")
    p_drive.add_argument("--json", action="store_true")

    args = ap.parse_args()
    as_json = getattr(args, "json", False)

    import config
    if args.mac:
        config.BLE_MAC = args.mac

    engine = BleEngine(mock=args.mock)
    engine.start()
    try:
        if not _wait_connected(engine):
            return _fail(f"không kết nối được BLE {config.BLE_MAC} trong {CONNECT_TIMEOUT_S:.0f}s")
        if not _wait_telemetry(engine):
            if args.cmd == "status" and not as_json:
                print("cảnh báo: chưa có telemetry (chip chưa gửi khung nào)\n")

        if args.cmd == "status":
            if as_json:
                return _ok(engine.status_dict())
            t = engine.telemetry
            if t is None:
                return _fail("chưa có telemetry")
            d = t.as_dict()
            print(f"state={d['state']:<9} vbat={d['vbat_v']:4.1f}V  "
                  f"pitch={d['pitch_deg']:+5.1f}° roll={d['roll_deg']:+5.1f}°")
            print(f"enc  L={d['enc_l']:+4d} R={d['enc_r']:+4d}   "
                  f"ToF(40L,10L,10R,40R)={d['tof_cm']} cm")
            s = engine.status_dict()["ble"]
            print(f"ble  {s['state']} rssi={s['rssi']} rx={s['rx_frames']} "
                  f"crc_err={s['rx_crc_errors']} age={s['telemetry_age_ms']}ms")
            return 0

        if args.cmd == "drive":
            return _drive(engine, args.speed, args.turn, args.duration, as_json)

        line = {"run": "$RUN", "stop": "$STOP", "arm": "$ARM", "man": "$MAN",
                "cal": "$CAL,GYRO"}[args.cmd]
        return _send_ascii(engine, line, as_json)
    finally:
        engine.stop()


if __name__ == "__main__":
    sys.exit(main())
