"""Micromouse Web Dashboard — một backend duy nhất phục vụ localhost:8080.

  python server.py            # BLE thật (MAC trong config.py)
  python server.py --mock     # xe ảo trong sa bàn sim/ (không cần phần cứng)

Thành phần:
  - BleEngine (core.ble_engine): kết nối BLE 0xFFE1 + Arbitrator 30 Hz.
  - Thread tay cầm Xbox 360 @60 Hz (core.xbox_engine) nạp vào Arbitrator:
    nút B = phanh khẩn cấp (chốt), nhả B/kéo cần = nhả, cần LY/RX = arcade drive.
  - GET  /          -> web/index.html (dashboard Obsidian Slate)
  - WS   /ws        -> broadcast status_dict @20 Hz (telemetry + arbitrator + chip log)
  - POST /api/cmd   -> {"cmd": "$RUN"} gửi ASCII xuống STM32; "estop"/"release" cục bộ
  - POST /api/estop -> phanh khẩn cấp ( Arbitrator.estop + khung BRAKE )
"""
from __future__ import annotations

import argparse
import asyncio
import json
import logging
import math
import sys
import threading
import time
from pathlib import Path

from fastapi import FastAPI, WebSocket, WebSocketDisconnect
from fastapi.responses import HTMLResponse, JSONResponse
import uvicorn

import config
from core import framing
from core.arbitrator import Arbitrator
from core.ble_engine import BleEngine
from core.link_policy import Command

log = logging.getLogger("micromouse.server")
HERE = Path(__file__).resolve().parent

engine: BleEngine | None = None


# ---- tay cầm Xbox 360 @60 Hz (thread riêng) --------------------------------
def start_xbox_thread(arb: Arbitrator, hz: float = config.XBOX_POLL_HZ) -> threading.Event:
    stop = threading.Event()

    def _run() -> None:
        from core.xbox_engine import XboxEngine

        try:
            xe = XboxEngine(deadzone=config.XBOX_DEADZONE)
        except Exception as e:                     # pygame/SDL lỗi: chạy thiếu tay cầm
            log.warning("tay cầm không sẵn sàng: %r", e)
            return
        period = 1.0 / hz
        next_t = time.monotonic()
        while not stop.is_set():
            next_t += period
            arb.set_xbox(xe.poll())
            delay = next_t - time.monotonic()
            if delay > 0:
                time.sleep(delay)
            else:
                next_t = time.monotonic()          # không dồn tick

    threading.Thread(target=_run, name="xbox-60hz", daemon=True).start()
    return stop


# ---- FastAPI ----------------------------------------------------------------
app = FastAPI(title="Micromouse Hub", docs_url=None, redoc_url=None)


@app.get("/", response_class=HTMLResponse)
async def index() -> HTMLResponse:
    return HTMLResponse((HERE / "web" / "index.html").read_text(encoding="utf-8"))


@app.post("/api/estop")
async def api_estop() -> JSONResponse:
    assert engine is not None
    engine.arb.estop()
    engine.submit(Command(framing.CMD_BRAKE))
    return JSONResponse({"ok": True, "estop": True})


@app.post("/api/cmd")
async def api_cmd(req: dict) -> JSONResponse:
    """Nhận lệnh từ ô CLI của dashboard hoặc coding agent.

    - "$..."            : passthrough ASCII xuống STM32 (ACK của chip trả qua notify)
    - "estop"/"release" : phanh khẩn cấp / nhả E-Stop cục bộ
    - "record start|stop": hộp đen CSV
    """
    assert engine is not None
    cmd = str(req.get("cmd", "")).strip()
    if not cmd:
        return JSONResponse({"ok": False, "error": "thiếu 'cmd'"}, status_code=400)

    low = cmd.lower()
    if low == "estop":
        engine.arb.estop()
        engine.submit(Command(framing.CMD_BRAKE))
        return JSONResponse({"ok": True, "sent": "ESTOP", "reply": ["# E-STOP latched"]})
    if low == "release":
        engine.arb.release()
        return JSONResponse({"ok": True, "sent": "RELEASE", "reply": ["# E-STOP released"]})
    if low.startswith("record"):
        action = low.split()[-1]
        data = engine.record_start() if action == "start" else engine.record_stop()
        return JSONResponse({"ok": True, "sent": cmd, "reply": [json.dumps(data)]})

    if not cmd.startswith("$"):
        return JSONResponse({"ok": False,
                             "error": "lệnh phải bắt đầu bằng $ (vd $RUN) hoặc estop|release|record"},
                            status_code=400)

    before = len(engine.ascii_lines)
    engine.send_ascii(cmd)
    await asyncio.sleep(0.5)                       # chờ ACK qua notify
    reply = [l for l in list(engine.ascii_lines)[before:] if not l.startswith("$ (mock)")]
    return JSONResponse({"ok": True, "sent": cmd, "reply": reply,
                         "connected": engine.state == "connected"})


@app.websocket("/ws")
async def ws(sock: WebSocket) -> None:
    await sock.accept()
    assert engine is not None
    task = asyncio.create_task(_broadcast(sock))
    try:
        while True:                                # giữ kết nối; client gói tin vào bị bỏ qua
            await sock.receive_text()
    except WebSocketDisconnect:
        pass
    finally:
        task.cancel()


async def _broadcast(sock: WebSocket) -> None:
    period = 1.0 / 20.0                            # 20 Hz
    next_t = asyncio.get_running_loop().time()
    while True:
        next_t += period
        delay = next_t - asyncio.get_running_loop().time()
        if delay > 0:
            await asyncio.sleep(delay)
        else:
            next_t = asyncio.get_running_loop().time()
        data = engine.status_dict()
        data["telemetry_hz"] = _rx_hz()
        try:
            await sock.send_json(_finite(data))
        except Exception:
            return


def _finite(o):
    """JSON chuẩn không nhận Infinity/NaN (arena sim clearance) -> None."""
    if isinstance(o, dict):
        return {k: _finite(v) for k, v in o.items()}
    if isinstance(o, list):
        return [_finite(v) for v in o]
    if isinstance(o, float) and not math.isfinite(o):
        return None
    return o


_rx_prev = {"frames": 0, "t": time.monotonic(), "hz": 0.0}


def _rx_hz() -> float:
    assert engine is not None
    now = time.monotonic()
    dt = now - _rx_prev["t"]
    if dt >= 0.5:
        _rx_prev["hz"] = (engine.rx_count - _rx_prev["frames"]) / dt
        _rx_prev["frames"], _rx_prev["t"] = engine.rx_count, now
    return round(_rx_prev["hz"], 1)


def main() -> None:
    global engine
    ap = argparse.ArgumentParser(description="Micromouse Web Dashboard (localhost:8080)")
    ap.add_argument("--mock", "--sim", dest="mock", action="store_true",
                    help="xe ảo trong sa bàn sim/ (không cần BLE/xe thật)")
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    logging.basicConfig(level=logging.DEBUG if args.verbose else logging.INFO,
                        format="%(asctime)s %(levelname)-5s %(name)s: %(message)s")

    arb = Arbitrator(speed_limit=config.DEFAULT_SPEED_LIMIT,
                     steer_expo=config.DEFAULT_STEER_EXPO,
                     agent_max_duration=config.AGENT_MAX_DURATION_S)
    engine = BleEngine(arbitrator=arb, mock=args.mock)
    engine.start()
    start_xbox_thread(arb)

    uvicorn.run(app, host="127.0.0.1", port=args.port, log_level="warning")


if __name__ == "__main__":
    main()
