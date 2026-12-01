"""Micromouse Web Dashboard — một backend duy nhất phục vụ localhost:8080.

  python server.py            # BLE thật: laptop nối thẳng HM-10 (MAC trong config.py)
  python server.py --bridge   # qua Android BLE bridge (chỉ cần với module clone cũ)
  python server.py --mock     # xe ảo trong sa bàn sim/ (không cần phần cứng)

Thành phần:
  - BleEngine (core.ble_engine): kết nối BLE 0xFFE1 + Arbitrator 30 Hz.
  - Thread tay cầm Xbox 360 @60 Hz (core.xbox_engine) nạp vào Arbitrator:
    nút B = phanh khẩn cấp (chốt), nhả B/kéo cần = nhả, cần LY/RX = arcade drive.
  - GET  /          -> web/index.html (dashboard)
  - GET  /api/map   -> khối, 4 ô ngẫu nhiên, vạch chia phần, đường golden, đường đã lái
  - WS   /ws        -> broadcast status_dict @20 Hz (telemetry + arbitrator + chip log)
  - POST /api/cmd   -> {"cmd": "$RUN"} gửi ASCII xuống STM32; "estop"/"release" cục bộ
  - POST /api/estop -> phanh khẩn cấp ( Arbitrator.estop + khung BRAKE )
"""
from __future__ import annotations

import os
import re
os.environ["SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS"] = "1"
os.environ["SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS"] = "1"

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
from fastapi.staticfiles import StaticFiles
import uvicorn

import config
from core import framing
from core.arbitrator import Arbitrator
from core.ble_engine import BleEngine
from core import params_meta
from core.link_policy import Command

log = logging.getLogger("micromouse.server")
HERE = Path(__file__).resolve().parent
REPO_ROOT = HERE.parent
LOGS_DIR = HERE / "logs"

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
app = FastAPI(title="Team 16 · UET — Micromouse Hub", docs_url=None, redoc_url=None)
ASSETS_DIR = HERE / "web" / "assets"
if ASSETS_DIR.is_dir():
    app.mount("/assets", StaticFiles(directory=str(ASSETS_DIR)), name="assets")


@app.get("/", response_class=HTMLResponse)
async def index() -> HTMLResponse:
    return HTMLResponse(
        (HERE / "web" / "index.html").read_text(encoding="utf-8"),
        headers={"Cache-Control": "no-store"},
    )


@app.post("/api/estop")
async def api_estop() -> JSONResponse:
    assert engine is not None
    engine.arb.estop()
    engine.submit(Command(framing.CMD_BRAKE))
    return JSONResponse({"ok": True, "estop": True})


@app.get("/api/status")
async def api_status() -> JSONResponse:
    """Như một khung /ws, cho CLI và coding agent."""
    assert engine is not None
    return JSONResponse(_finite(engine.status_dict()))


def _load_paths(root: Path, logs: Path) -> tuple[list[list[float]], dict | None]:
    src = (root / "firmware" / "navigation" / "golden_path_data.c").read_text(encoding="utf-8")
    ox, oy = map(int, re.search(r"g_path_origin_arena = \{ (-?\d+), (-?\d+) \}", src).groups())
    body = src.split("static const path_pt_t pts[] = {", 1)[1].split("};", 1)[0]
    to_arena = lambda x, y: [(ox + int(x)) / 10.0, (oy + int(y)) / 10.0]
    golden = [to_arena(x, y) for x, y in re.findall(r"\{(-?\d+),(-?\d+)\}", body)]
    taught = None
    files = sorted(logs.glob("taught_*.json"), key=lambda f: f.name)   # tên có ngày giờ
    if files:
        try:
            pts = json.loads(files[-1].read_text(encoding="utf-8"))["points_mm"]
            taught = {"name": files[-1].stem, "points": [to_arena(x, y) for x, y in pts]}
        except (ValueError, KeyError, TypeError) as e:
            log.warning("bỏ qua %s: %r", files[-1].name, e)
    return golden, taught


def _compute_clearance(cubes: list[list[float]], ref_pts: list[list[float]], half_w: float = 5.0) -> dict:
    """Tính khoảng hở nhỏ nhất từ quỹ đạo tham chiếu tới các khối 10×10 cm."""
    if not cubes or not ref_pts:
        return {"min_clearance_cm": None, "risky_cubes": []}
    best = float("inf")
    risky: list[dict] = []
    for cx, cy in cubes:
        x0, x1 = cx - 5.0, cx + 5.0
        y0, y1 = cy - 5.0, cy + 5.0
        cmin = float("inf")
        for px, py in ref_pts:
            dx = max(x0 - px, 0.0, px - x1)
            dy = max(y0 - py, 0.0, py - y1)
            clr = math.hypot(dx, dy) - half_w
            if clr < cmin:
                cmin = clr
        if cmin < best:
            best = cmin
        if cmin < 2.5:
            risky.append({
                "x": cx, "y": cy,
                "clearance_cm": round(cmin, 2),
                "level": "collision" if cmin <= 0 else "tight",
            })
    risky.sort(key=lambda r: r["clearance_cm"])
    return {"min_clearance_cm": round(best, 2), "risky_cubes": risky}


def map_payload(root: Path, logs: Path) -> dict:
    """Bản đồ chuẩn 12/10 (sim/layouts/official_2026-10-12.json) + đường trong firmware/logs."""
    from core.arena_sim import A                # nhẹ, nhưng chỉ nạp khi có người mở bản đồ

    lay = A.Layout.official()
    cubes = [[ob.x, ob.y] for ob in lay.static_obstacles]
    golden, taught = _load_paths(root, logs)
    ref_pts = taught["points"] if (taught and taught.get("points")) else golden
    return {
        "layout_name": lay.name,
        "cubes": cubes,
        "random": [list(c) for c in lay.random_candidates],
        "random_measured": lay.candidates_measured,
        "part_lines": A.part_lines(),
        "golden": golden,
        "taught": taught,
        "clearance": _compute_clearance(cubes, ref_pts),
    }


@app.get("/api/map")
async def api_map() -> JSONResponse:
    return JSONResponse(_finite(map_payload(REPO_ROOT, LOGS_DIR)))


@app.get("/api/params")
async def api_params(refresh: int = 1) -> JSONResponse:
    """Tham số trên xe kèm mô tả, đọc lại từ xe khi refresh=1 (bỏ qua chờ khi mock)."""
    assert engine is not None
    if refresh and engine.state == "connected" and not engine.mock:
        await asyncio.get_running_loop().run_in_executor(None, engine.pull_params)
    return JSONResponse({"values": engine.params, "groups": params_meta.GROUPS,
                         "profiles": params_meta.all_profiles(LOGS_DIR / params_meta.PROFILE_FILE)})


@app.post("/api/profiles")
async def api_profiles(req: dict) -> JSONResponse:
    """{"name": ..., "values": {...}} lưu hồ sơ, values = null thì xoá."""
    name = str(req.get("name", "")).strip()
    if not name:
        return JSONResponse({"ok": False, "error": "thiếu tên hồ sơ"}, status_code=400)
    params_meta.save_profile(HERE / "logs" / params_meta.PROFILE_FILE, name, req.get("values"))
    return JSONResponse({"ok": True, "profiles": params_meta.all_profiles(HERE / "logs" / params_meta.PROFILE_FILE)})


@app.post("/api/tuning")
async def api_tuning(req: dict) -> JSONResponse:
    """Tinh chỉnh trần tốc độ và độ nhạy lái cho chế độ MANUAL."""
    assert engine is not None
    sp = req.get("speed_limit")
    ex = req.get("steer_expo")
    engine.arb.set_tuning(speed_limit=sp, steer_expo=ex)
    return JSONResponse({
        "ok": True,
        "speed_limit": engine.arb.speed_limit,
        "steer_expo": engine.arb.steer_expo,
    })


@app.post("/api/cmd")
async def api_cmd(req: dict) -> JSONResponse:
    """Nhận lệnh từ ô CLI của dashboard hoặc coding agent.

    - "$..."            : passthrough ASCII xuống STM32 (ACK của chip trả qua notify)
    - "estop"/"release" : phanh khẩn cấp / nhả E-Stop cục bộ
    - "record start|stop": hộp đen CSV
    - "path pull"       : kéo đường lái mẫu ($REC) từ xe về logs/taught_*.json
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
    if low in ("path clear", "path reset"):
        log_dir = HERE / "logs"
        arch_dir = log_dir / "archive"
        arch_dir.mkdir(exist_ok=True)
        count = 0
        for f in log_dir.glob("taught_*.json"):
            try:
                f.rename(arch_dir / f.name)
                count += 1
            except Exception:
                pass
        if hasattr(engine, "taught") and engine.taught is not None:
            engine.taught.reset()
        return JSONResponse({"ok": True, "sent": cmd, "reply": [f"# Đã xóa {count} file đường đi cũ trên Hub"]})
    if low == "path pull":
        loop = asyncio.get_running_loop()
        ok, text = await loop.run_in_executor(None, engine.pull_taught, HERE / "logs")
        return JSONResponse({"ok": ok, "sent": cmd, "reply": [f"# {text}"]})
    if low.startswith("record"):
        action = low.split()[-1]
        data = engine.record_start() if action == "start" else engine.record_stop()
        return JSONResponse({"ok": True, "sent": cmd, "reply": [json.dumps(data)]})

    if not cmd.startswith("$"):
        return JSONResponse({"ok": False,
                             "error": "lệnh phải bắt đầu bằng $ (vd $RUN) hoặc estop|release|record|path pull"},
                            status_code=400)

    before = engine.ascii_total
    engine.send_ascii(cmd)
    loop = asyncio.get_running_loop()
    reply = await loop.run_in_executor(None, engine.wait_ascii_reply, before, 2.0)
    return JSONResponse({"ok": True, "sent": cmd, "reply": reply,
                         "connected": engine.state == "connected"})


@app.websocket("/ws")
async def ws(sock: WebSocket) -> None:
    await sock.accept()
    assert engine is not None
    task = asyncio.create_task(_broadcast(sock))
    try:
        from core.xbox_engine import XboxState
        while True:
            msg = await sock.receive_text()
            if not msg:
                continue
            try:
                data = json.loads(msg)
                if data.get("type") == "gamepad":
                    xb = XboxState(
                        connected=True,
                        name=str(data.get("name", "Web Gamepad")),
                        lx=float(data.get("lx", 0.0)),
                        ly=float(data.get("ly", 0.0)),
                        rx=float(data.get("rx", 0.0)),
                        ry=float(data.get("ry", 0.0)),
                        rt=float(data.get("rt", 0.0)),
                        lt=float(data.get("lt", 0.0)),
                        buttons=dict(data.get("buttons", {})),
                        hat=tuple(data.get("hat", (0, 0))),
                        ts=time.monotonic()
                    )
                    engine.arb.set_xbox(xb, source="web")
                elif data.get("type") == "keyboard":
                    enabled = bool(data.get("enabled", True))
                    rx = max(-1.0, min(1.0, float(data.get("rx", 0.0))))
                    ry = max(-1.0, min(1.0, float(data.get("ry", 0.0))))
                    rt = max(0.0, min(1.0, float(data.get("rt", 0.0))))
                    xb = XboxState(
                        connected=enabled,
                        name="Web Keyboard WASD",
                        rx=rx if enabled else 0.0,
                        ry=ry if enabled else 0.0,
                        rt=rt if enabled else 0.0,
                        buttons=dict(data.get("buttons", {})) if enabled else {},
                        hat=(0, 0),
                        ts=time.monotonic(),
                    )
                    engine.arb.set_xbox(xb, source="keyboard")
            except Exception:
                pass
    except WebSocketDisconnect:
        pass
    finally:
        if engine.arb.input == "keyboard":
            engine.arb.set_xbox(XboxState(connected=False, name="Web Keyboard WASD"), source="keyboard")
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
    ap.add_argument("--bridge", nargs="?", const="127.0.0.1:8889", default=None,
                    help="đi qua Android TCP bridge host:port (mặc định 127.0.0.1:8889 qua ADB "
                         "forward). Bỏ trống = laptop nối thẳng HM-10 bằng Bleak")
    ap.add_argument("--ble", dest="use_ble", action="store_true",
                    help="(mặc định) BLE trực tiếp trên laptop; giữ để tương thích lệnh cũ")
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    # Log ra màn hình và ra file desktop_hub/logs/hub_<ngày>.log (gửi file này khi cần chẩn đoán).
    log_dir = HERE / "logs"
    log_dir.mkdir(exist_ok=True)
    log_file = log_dir / time.strftime("hub_%Y%m%d.log")
    logging.basicConfig(level=logging.DEBUG if args.verbose else logging.INFO,
                        format="%(asctime)s %(levelname)-5s %(name)s: %(message)s",
                        handlers=[logging.StreamHandler(),
                                  logging.FileHandler(log_file, encoding="utf-8")])
    log.info("Hub khởi động: %s, log ghi vào %s",
             "MOCK" if args.mock else (f"bridge {args.bridge}" if args.bridge else f"BLE trực tiếp {config.BLE_MAC}"),
             log_file)

    bridge_target = None if (args.mock or args.use_ble) else args.bridge
    arb = Arbitrator(speed_limit=config.DEFAULT_SPEED_LIMIT,
                     steer_expo=config.DEFAULT_STEER_EXPO,
                     agent_max_duration=config.AGENT_MAX_DURATION_S)
    engine = BleEngine(arbitrator=arb, mock=args.mock, tcp_bridge=bridge_target)
    engine.start()
    start_xbox_thread(arb)

    uvicorn.run(app, host="127.0.0.1", port=args.port, log_level="warning")


if __name__ == "__main__":
    main()
