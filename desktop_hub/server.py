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

from fastapi import FastAPI, File, Form, UploadFile, WebSocket, WebSocketDisconnect
from fastapi.responses import HTMLResponse, JSONResponse, Response
from fastapi.staticfiles import StaticFiles
import uvicorn

import config
from core import framing
from core import map_manager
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
app = FastAPI(title="Team 16 UET — Micromouse Hub", docs_url=None, redoc_url=None)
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


def map_payload(root: Path, logs: Path, map_id: str | None = None) -> dict:
    """Dữ liệu bản đồ đang kích hoạt (chuẩn 12/10 hoặc bản đồ động từ ảnh chụp)."""
    from core.arena_sim import A                # nhẹ, nhưng chỉ nạp khi có người mở bản đồ

    maps_dir = logs / "maps"
    active_id, maps_list = map_manager.list_maps(maps_dir)
    target_id = map_id or active_id
    rec = map_manager.get_map(maps_dir, target_id)
    golden, taught = _load_paths(root, logs)
    ref_pts = taught["points"] if (taught and taught.get("points")) else golden
    clearance = map_manager.compute_clearance(rec["cubes"], rec["random_placed"], ref_pts)
    return {
        "active_map_id": active_id,
        "map_id": rec["id"],
        "map_name": rec["name"],
        "source": rec["source"],
        "cubes": rec["cubes"],
        "random": rec["random"],
        "random_placed": rec["random_placed"],
        "random_measured": rec["random_measured"],
        "has_photo": rec["has_photo"],
        "photo_url": rec["photo_url"],
        "raw_photo_url": rec["raw_photo_url"],
        "corners": rec["corners"],
        "rotation": rec["rotation"],
        "enhance": rec["enhance"],
        "photo_opacity": rec["photo_opacity"],
        "notes": rec["notes"],
        "arena": {"width_cm": 180.0, "height_cm": 120.0, "forbidden": [60.0, 0.0, 120.0, 60.0]},
        "part_lines": A.part_lines(),
        "golden": golden,
        "taught": taught,
        "maps": maps_list,
        "clearance": clearance,
    }


def _sync_sim_layout(logs: Path) -> None:
    if engine is not None and engine.sim is not None:
        active_id = map_manager.get_active_id(logs / "maps")
        engine.sim.set_layout(map_manager.build_sim_layout(logs / "maps", active_id))


def _map_err(exc: Exception, status: int) -> JSONResponse:
    return JSONResponse({"ok": False, "error": str(exc)}, status_code=status)


@app.get("/api/map")
async def api_map(map_id: str | None = None) -> JSONResponse:
    try:
        return JSONResponse(_finite(map_payload(REPO_ROOT, LOGS_DIR, map_id=map_id)))
    except FileNotFoundError as exc:
        return _map_err(exc, 404)
    except ValueError as exc:
        return _map_err(exc, 400)


@app.get("/api/maps")
async def api_maps() -> JSONResponse:
    active_id, maps = map_manager.list_maps(LOGS_DIR / "maps")
    return JSONResponse({"ok": True, "active_map_id": active_id, "maps": maps})


@app.post("/api/maps/upload")
async def api_maps_upload(
    file: UploadFile = File(...),
    name: str = Form(""),
    clone_official: bool = Form(False),
) -> JSONResponse:
    try:
        raw = await file.read()
        rec = map_manager.upload_photo_map(
            LOGS_DIR / "maps", raw, name=name or Path(file.filename or "san_thi").stem,
            clone_official=clone_official, activate=True,
        )
        _sync_sim_layout(LOGS_DIR)
        return JSONResponse({"ok": True, "map": rec})
    except ValueError as exc:
        return _map_err(exc, 400)


@app.post("/api/maps/create")
async def api_maps_create(req: dict) -> JSONResponse:
    try:
        rec = map_manager.create_map(
            LOGS_DIR / "maps",
            name=str(req.get("name", "")),
            clone_official=bool(req.get("clone_official", False)),
            cubes=req.get("cubes"),
            random_candidates=req.get("random"),
            random_placed=req.get("random_placed"),
            activate=bool(req.get("activate", True)),
        )
        _sync_sim_layout(LOGS_DIR)
        return JSONResponse({"ok": True, "map": rec})
    except ValueError as exc:
        return _map_err(exc, 400)


@app.post("/api/maps/{map_id}/calibrate")
async def api_maps_calibrate(map_id: str, req: dict) -> JSONResponse:
    try:
        rec = map_manager.calibrate_photo_map(
            LOGS_DIR / "maps",
            map_id,
            corners=req.get("corners"),
            rotation=int(req.get("rotation", 0)),
            enhance=bool(req.get("enhance", True)),
            auto_corners=bool(req.get("auto_corners", False)),
            auto_detect=bool(req.get("auto_detect", False)),
            sensitivity=float(req.get("sensitivity", 0.5)),
            snap_cm=float(req.get("snap_cm", 5.0)),
        )
        _sync_sim_layout(LOGS_DIR)
        return JSONResponse({"ok": True, "map": rec})
    except FileNotFoundError as exc:
        return _map_err(exc, 404)
    except ValueError as exc:
        return _map_err(exc, 400)


@app.post("/api/maps/{map_id}/detect")
async def api_maps_detect(map_id: str, req: dict | None = None) -> JSONResponse:
    body = req or {}
    try:
        res = map_manager.detect_obstacles(
            LOGS_DIR / "maps",
            map_id,
            sensitivity=float(body.get("sensitivity", 0.5)),
            snap_cm=float(body.get("snap_cm", 5.0)),
            apply=bool(body.get("apply", True)),
        )
        _sync_sim_layout(LOGS_DIR)
        return JSONResponse({"ok": True, "result": res})
    except FileNotFoundError as exc:
        return _map_err(exc, 404)
    except ValueError as exc:
        return _map_err(exc, 400)


@app.put("/api/maps/{map_id}")
async def api_maps_update(map_id: str, req: dict) -> JSONResponse:
    try:
        rec = map_manager.update_map(LOGS_DIR / "maps", map_id, req)
        _sync_sim_layout(LOGS_DIR)
        return JSONResponse({"ok": True, "map": rec})
    except FileNotFoundError as exc:
        return _map_err(exc, 404)
    except ValueError as exc:
        return _map_err(exc, 400)


@app.post("/api/maps/{map_id}/activate")
async def api_maps_activate(map_id: str) -> JSONResponse:
    try:
        active_id = map_manager.set_active_id(LOGS_DIR / "maps", map_id)
        _sync_sim_layout(LOGS_DIR)
        return JSONResponse({"ok": True, "active_map_id": active_id})
    except FileNotFoundError as exc:
        return _map_err(exc, 404)
    except ValueError as exc:
        return _map_err(exc, 400)


@app.delete("/api/maps/{map_id}")
async def api_maps_delete(map_id: str) -> JSONResponse:
    try:
        active_id = map_manager.delete_map(LOGS_DIR / "maps", map_id)
        _sync_sim_layout(LOGS_DIR)
        return JSONResponse({"ok": True, "active_map_id": active_id})
    except ValueError as exc:
        return _map_err(exc, 400)


@app.get("/api/maps/{map_id}/image")
async def api_maps_image(map_id: str) -> Response:
    try:
        data = map_manager.read_image_bytes(LOGS_DIR / "maps", map_id, "rectified")
        return Response(content=data, media_type="image/jpeg", headers={"Cache-Control": "no-store"})
    except FileNotFoundError as exc:
        return _map_err(exc, 404)
    except ValueError as exc:
        return _map_err(exc, 400)


@app.get("/api/maps/{map_id}/raw")
async def api_maps_raw(map_id: str) -> Response:
    try:
        data = map_manager.read_image_bytes(LOGS_DIR / "maps", map_id, "raw")
        return Response(content=data, media_type="image/jpeg", headers={"Cache-Control": "no-store"})
    except FileNotFoundError as exc:
        return _map_err(exc, 404)
    except ValueError as exc:
        return _map_err(exc, 400)


@app.get("/api/maps/{map_id}/export")
async def api_maps_export(map_id: str) -> JSONResponse:
    try:
        data = map_manager.export_layout_json(LOGS_DIR / "maps", map_id)
        return JSONResponse(
            content=data,
            headers={"Content-Disposition": f'attachment; filename="{map_id}.json"'},
        )
    except FileNotFoundError as exc:
        return _map_err(exc, 404)
    except ValueError as exc:
        return _map_err(exc, 400)


@app.get("/api/maps/{map_id}/clearance")
async def api_maps_clearance(map_id: str) -> JSONResponse:
    try:
        rec = map_manager.get_map(LOGS_DIR / "maps", map_id)
        golden, taught = _load_paths(REPO_ROOT, LOGS_DIR)
        return JSONResponse({
            "ok": True,
            "golden": map_manager.compute_clearance(rec["cubes"], rec["random_placed"], golden),
            "taught": map_manager.compute_clearance(rec["cubes"], rec["random_placed"], taught["points"])
            if taught else None,
        })
    except FileNotFoundError as exc:
        return _map_err(exc, 404)
    except ValueError as exc:
        return _map_err(exc, 400)


@app.get("/api/params")
async def api_params(refresh: int = 1) -> JSONResponse:
    """Tham số trên xe kèm mô tả, đọc lại từ xe khi refresh=1 (bỏ qua chờ khi mock)."""
    assert engine is not None
    if refresh and engine.state == "connected" and not engine.mock:
        await asyncio.get_running_loop().run_in_executor(None, engine.pull_params)
    return JSONResponse({"values": engine.params, "groups": params_meta.GROUPS,
                         "profiles": params_meta.load_profiles(LOGS_DIR / params_meta.PROFILE_FILE)})


@app.post("/api/profiles")
async def api_profiles(req: dict) -> JSONResponse:
    """{"name": ..., "values": {...}} lưu hồ sơ, values = null thì xoá."""
    name = str(req.get("name", "")).strip()
    if not name:
        return JSONResponse({"ok": False, "error": "thiếu tên hồ sơ"}, status_code=400)
    profiles = params_meta.save_profile(HERE / "logs" / params_meta.PROFILE_FILE, name, req.get("values"))
    return JSONResponse({"ok": True, "profiles": profiles})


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
            except Exception:
                pass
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
    _sync_sim_layout(log_dir)
    engine.start()
    start_xbox_thread(arb)

    uvicorn.run(app, host="127.0.0.1", port=args.port, log_level="warning")


if __name__ == "__main__":
    main()
