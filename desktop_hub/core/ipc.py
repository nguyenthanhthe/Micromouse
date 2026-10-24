"""Local Socket Server nội bộ (127.0.0.1) cho CLI micromouse-cli và các AI Agent.

Giao thức: một dòng JSON request -> một dòng JSON response, đóng kết nối.
Chạy trong cùng event loop với BLE engine nên gọi thẳng vào engine/arbitrator,
không mở BLE lần thứ hai (tránh xung đột WinRT).
"""
from __future__ import annotations

import asyncio
import json
import logging
import time

import config
from core import framing
from core.link_policy import Command

log = logging.getLogger("micromouse.ipc")

OK_HEADER = "micromouse-hub/1.0"


def _ok(data: dict | None = None) -> dict:
    return {"ok": True, "hub": OK_HEADER, "data": data or {}}


def _err(msg: str) -> dict:
    return {"ok": False, "hub": OK_HEADER, "error": msg}


async def dispatch(engine, req: dict) -> dict:
    op = str(req.get("cmd", "")).lower()
    arb = engine.arb

    if op == "status":
        return _ok(engine.status_dict())

    if op == "telemetry":
        t = engine.telemetry
        if t is None:
            return _err("chưa có telemetry (xe chưa kết nối hoặc chưa gửi gói nào)")
        return _ok(t.as_dict())

    if op == "drive":
        if arb.estop_latched:
            return _err("E-Stop đang bật — dùng 'release' để nhả trước khi drive")
        try:
            speed = max(-100, min(100, int(req.get("speed", 0))))
            duration = float(req.get("duration", 1.0))
        except (TypeError, ValueError):
            return _err("speed/duration không hợp lệ")
        if duration <= 0 or duration > config.AGENT_MAX_DURATION_S:
            return _err(f"duration phải nằm trong (0, {config.AGENT_MAX_DURATION_S}] giây")
        if engine.state != "connected":
            return _err(f"BLE chưa kết nối (state={engine.state})")
        ag = arb.agent_drive(speed, duration)
        return _ok({"speed": ag.speed, "expires_in_ms": round((ag.deadline - time.monotonic()) * 1000)})

    if op == "tune":
        try:
            kp, ki, kd = (float(req["kp"]), float(req["ki"]), float(req["kd"]))
        except (KeyError, TypeError, ValueError):
            return _err("thiếu kp/ki/kd hoặc không phải số")
        if min(kp, ki, kd) < 0 or max(kp, ki, kd) > 12.8:
            return _err("giá trị PID ngoài khoảng quantise của khung SET_PID")
        engine.send_pid(kp, ki, kd)
        return _ok({"kp": kp, "ki": ki, "kd": kd,
                    "raw": list(framing.pid_bytes(kp, ki, kd)),
                    "note": "đã xếp hàng, sẽ xuống xe trong ≤ 33 ms"})

    if op == "set_speed":
        try:
            pct = int(req["percent"])
        except (KeyError, TypeError, ValueError):
            return _err("thiếu percent")
        if not 10 <= pct <= 100:
            return _err("percent phải 10..100")
        engine.send_set_speed(pct)
        arb.set_tuning(speed_limit=pct)
        return _ok({"speed_limit_pct": pct})

    if op == "calib":
        engine.send_calib()
        return _ok({"note": "đã gửi CALIB_IMU (xe phải đang ARMED)"})

    if op == "estop":
        arb.estop()
        return _ok({"estop": True, "note": "đã chốt E-Stop; 'release' để nhả"})

    if op == "release":
        arb.release()
        return _ok({"estop": False})

    if op == "record":
        action = str(req.get("action", "start")).lower()
        if action == "start":
            return _ok(engine.record_start())
        if action == "stop":
            return _ok(engine.record_stop())
        return _err("action phải là 'start' hoặc 'stop'")

    if op == "arena":
        sim = getattr(engine, "sim", None)
        if sim is None:
            return _err("hub không chạy ở chế độ --mock/--sim nên không có sa bàn")
        action = str(req.get("action", "get")).lower()
        if action == "get":
            return _ok(sim.snapshot())
        if action == "reset":
            sim.reset()
            return _ok({"reset": True, **sim.snapshot()})
        return _err("action phải là 'get' | 'reset'")

    return _err(f"lệnh không biết: {op!r} "
                "(status|telemetry|drive|tune|set_speed|calib|estop|release|record|arena)")


async def serve(engine) -> None:
    async def handler(reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        peer = writer.get_extra_info("peername")
        try:
            line = await asyncio.wait_for(reader.readline(), timeout=config.IPC_TIMEOUT_S)
            req = json.loads(line.decode("utf-8", "replace").strip() or "{}")
            if not isinstance(req, dict):
                raise ValueError("request phải là object JSON")
            resp = await dispatch(engine, req)
        except asyncio.TimeoutError:
            resp = _err("timeout chờ request")
        except Exception as e:                     # noqa: BLE001 — báo lỗi về cho Agent
            resp = _err(f"{type(e).__name__}: {e}")
        try:
            writer.write((json.dumps(resp, ensure_ascii=False) + "\n").encode("utf-8"))
            await writer.drain()
        except Exception:
            pass
        finally:
            writer.close()
            log.debug("IPC %s -> %s", peer, "ok" if resp.get("ok") else resp.get("error"))

    server = await asyncio.start_server(handler, config.IPC_HOST, config.IPC_PORT)
    log.info("IPC server lắng nghe %s:%s", config.IPC_HOST, config.IPC_PORT)
    try:
        async with server:
            await server.serve_forever()
    except asyncio.CancelledError:
        pass
