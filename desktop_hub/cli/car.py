"""Điều khiển và đọc xe qua Hub ĐANG CHẠY (không mở BLE lần hai), cho kỹ sư và coding agent.

  python desktop_hub/cli/car.py status
  python desktop_hub/cli/car.py send '$REC,INFO'
  python desktop_hub/cli/car.py teach start       # gyro rồi $REC,START, sau đó lái bằng tay cầm
  python desktop_hub/cli/car.py teach stop        # dựng và lưu đường
  python desktop_hub/cli/car.py run --cruise 10   # chạy lại, đọc cảm biến suốt lượt, in JSON tổng kết
  python desktop_hub/cli/car.py watch --seconds 30
  python desktop_hub/cli/car.py stop              # E-STOP (chốt; `send release` để nhả)

Mỗi lần run/watch ghi desktop_hub/logs/run_<giờ>.csv. Lỗi hoặc Ctrl-C giữa lượt chạy sẽ chốt E-STOP.
"""
from __future__ import annotations

import argparse
import csv
import json
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

from websockets.sync.client import connect

HUB = "http://127.0.0.1:8080"
LOG_DIR = Path(__file__).resolve().parents[1] / "logs"
CM_PER_COUNT = 6.2831853 * 1.71 / 840          # firmware/xe/cau_hinh.h
GYRO_SETTLE_S = 5.0                            # kế hoạch: giữ yên khoảng 5 s sau $CAL,GYRO
MIN_VBAT_V = 6.6                               # VBAT_LOW_V
END_STATES = ("FINISHED", "RECOVERY")
TOF_NAMES = ("diag_l", "front_l", "front_r", "diag_r")
CSV_FIELDS = ("t_s", "tseq", "state", "vbat_v", "yaw_deg", "pitch_deg", "roll_deg",
              "enc_l", "enc_r", "tof0", "tof1", "tof2", "tof3", "failsafe", "dn_lost")


def _http(path: str, body: dict | None = None, timeout: float = 15.0) -> dict:
    data = None if body is None else json.dumps(body).encode()
    req = urllib.request.Request(HUB + path, data=data, headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            return json.loads(r.read().decode("utf-8"))
    except urllib.error.HTTPError as e:
        return json.loads(e.read().decode("utf-8"))


def status() -> dict:
    return _http("/api/status")


def send(cmd: str) -> dict:
    return _http("/api/cmd", {"cmd": cmd})


def analyze(frames: list[dict], chip: list[str]) -> dict:
    """Tổng kết một đoạn telemetry (các dict Telemetry.as_dict, mỗi tseq một khung)."""
    if not frames:
        return {"frames": 0, "error": "không có telemetry", "chip": chip}
    states: list[str] = []
    for f in frames:
        if not states or states[-1] != f["state"]:
            states.append(f["state"])
    lost = sum(((b["tseq"] - a["tseq"] - 1) & 0xFF) for a, b in zip(frames, frames[1:]))
    dist = sum((f["enc_l"] + f["enc_r"]) / 2 * CM_PER_COUNT for f in frames)
    speed = max(abs(f["enc_l"] + f["enc_r"]) / 2 * CM_PER_COUNT / 0.1 for f in frames)
    return {
        "frames": len(frames),
        "frames_missed": lost,
        "states": states,
        "end_state": states[-1],
        "distance_cm": round(dist, 1),
        "peak_speed_cms": round(speed, 1),
        "yaw_end_deg": frames[-1]["yaw_deg"],
        "tof_min_cm": {n: min(f["tof_cm"][i] for f in frames) for i, n in enumerate(TOF_NAMES)},
        "vbat_min_v": min(f["vbat_v"] for f in frames),
        "failsafe_frames": sum(f["failsafe"] for f in frames),
        "dn_lost": (frames[-1]["dn_lost"] - frames[0]["dn_lost"]) & 0xFF,
        "chip": chip,
    }


def collect(seconds: float, stop_on_end: bool = False, echo: bool = False) -> dict:
    """Đọc Hub đến hết giờ (hoặc xe tới FINISHED/RECOVERY), ghi CSV, trả tổng kết."""
    LOG_DIR.mkdir(exist_ok=True)
    path = LOG_DIR / time.strftime("run_%Y%m%d_%H%M%S.csv")
    frames: list[dict] = []
    chip: list[str] = []
    t0 = time.monotonic()
    chip_seen = status().get("chip_total", 0)
    last_seq = None
    # /ws đẩy đều 20 Hz. Hỏi /api/status từng lần hụt khoảng 8 % khung 10 Hz, mà EL/ER
    # là xung trong một khung nên hụt khung là hụt quãng đường.
    with path.open("w", newline="", encoding="utf-8") as fh, connect(HUB.replace("http", "ws") + "/ws") as ws:
        w = csv.writer(fh)
        w.writerow(CSV_FIELDS)
        while time.monotonic() - t0 < seconds:
            d = json.loads(ws.recv(timeout=5.0))
            new = d.get("chip_total", 0) - chip_seen
            if new > 0:
                lines = d.get("chip_log", [])[-new:]
                chip += lines
                chip_seen = d["chip_total"]
                if echo:
                    for line in lines:
                        print(line, file=sys.stderr, flush=True)
            t = d.get("telemetry")
            if t and t["tseq"] != last_seq:
                last_seq = t["tseq"]
                frames.append(t)
                w.writerow((round(time.monotonic() - t0, 3), t["tseq"], t["state"], t["vbat_v"], t["yaw_deg"],
                            t["pitch_deg"], t["roll_deg"], t["enc_l"], t["enc_r"], *t["tof_cm"],
                            int(t["failsafe"]), t["dn_lost"]))
                if stop_on_end and t["state"] in END_STATES and "RUN" in {f["state"] for f in frames}:
                    break
    return {**analyze(frames, chip), "duration_s": round(time.monotonic() - t0, 1), "csv": str(path)}


def precheck(want_state: str | None = "ARMED") -> str | None:
    d = status()
    t = d.get("telemetry")
    if d["ble"]["state"] != "connected" or not t or (d["ble"].get("telemetry_age_ms") or 9999) > 1000:
        return f"xe chưa kết nối hoặc không có telemetry (ble={d['ble']['state']})"
    if d["arbitrator"].get("estop"):
        return "E-STOP đang chốt: `send release` sau khi kiểm tra xe"
    if want_state and t["state"] != want_state:
        return f"xe đang {t['state']}, cần {want_state} (`send $ARM`)"
    if t["vbat_v"] < MIN_VBAT_V:
        return f"pin yếu {t['vbat_v']} V"
    return None


def calibrate() -> None:
    send("$CAL,GYRO")
    time.sleep(GYRO_SETTLE_S)


def cmd_run(cruise: float, timeout: float) -> dict:
    why = precheck()
    if why:
        return {"ok": False, "error": why}
    set_reply = send(f"$SET,CRUISE,{cruise:g}")
    calibrate()
    try:
        started = send("$RUN")
        result = collect(timeout, stop_on_end=True, echo=True)
    except BaseException:
        send("estop")
        raise
    if result.get("end_state") not in END_STATES:
        send("estop")
        result["note"] = f"hết {timeout:g} s chưa xong: đã chốt E-STOP"
    return {"ok": result.get("end_state") == "FINISHED", "cruise": cruise,
            "set_reply": set_reply.get("reply"), "run_reply": started.get("reply"), **result}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("status")
    sub.add_parser("stop")
    p = sub.add_parser("send")
    p.add_argument("line")
    p = sub.add_parser("teach")
    p.add_argument("action", choices=("start", "stop"))
    p = sub.add_parser("run")
    p.add_argument("--cruise", type=float, default=10.0)
    p.add_argument("--timeout", type=float, default=120.0)
    p = sub.add_parser("watch")
    p.add_argument("--seconds", type=float, default=30.0)
    a = ap.parse_args()

    try:
        if a.cmd == "status":
            d = status()
            out = {"ble": d["ble"], "telemetry": d["telemetry"], "hints": d["hints"], "chip_log": d["chip_log"]}
        elif a.cmd == "stop":
            out = send("estop")
        elif a.cmd == "send":
            out = send(a.line)
        elif a.cmd == "teach" and a.action == "start":
            why = precheck()
            if why:
                out = {"ok": False, "error": why}
            else:
                calibrate()
                out = send("$REC,START")
        elif a.cmd == "teach":
            before = status().get("chip_total", 0)
            out = send("$REC,STOP")
            time.sleep(3.0)                    # ghi flash làm xe im 1-2 s
            d = status()
            out["reply"] = d["chip_log"][-max(0, min(20, d["chip_total"] - before)):]
        elif a.cmd == "run":
            out = cmd_run(a.cruise, a.timeout)
        else:
            out = collect(a.seconds)
    except urllib.error.URLError as e:
        out = {"ok": False, "error": f"không gọi được Hub ở {HUB}: {e.reason}. Chạy: python desktop_hub/server.py --ble"}
    sys.stdout.reconfigure(encoding="utf-8")
    print(json.dumps(out, ensure_ascii=False, indent=2))
    return 0 if out.get("ok", True) else 1


if __name__ == "__main__":
    sys.exit(main())
