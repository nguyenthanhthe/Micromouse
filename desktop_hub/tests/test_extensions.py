"""Test mở rộng: ArenaSim (sa bàn chữ U từ sim/), MockRobot, FlightCSVRecorder,
KeyboardDriver, IPC record/arena và tích hợp BleEngine ở chế độ mock.

Chạy: python -m pytest desktop_hub/tests -q
"""
from __future__ import annotations

import asyncio
import math
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from core import framing as F                                  # noqa: E402
from core.arena_sim import ArenaSim, V_MAX_CMS                 # noqa: E402
from core.arbitrator import Arbitrator                         # noqa: E402
from core.ipc import dispatch                                  # noqa: E402
from core.telemetry_logger import COLUMNS, FlightCSVRecorder   # noqa: E402
from sim import arena as A, params as P                        # noqa: E402
from sim.robot import Pose                                     # noqa: E402
from ui.widgets.virtual_controls import KeyboardDriver         # noqa: E402

DT = 0.025            # bước vật lý (như ArenaView loop chia substep)


def _run(sim: ArenaSim, seconds: float, dt: float = DT) -> None:
    for _ in range(int(seconds / dt)):
        sim.step(dt)


# ---- ArenaSim: hình học từ sim/ -----------------------------------------------
def test_arena_sim_starts_behind_start_line():
    sim = ArenaSim()
    snap = sim.snapshot()
    x, y, th = A.START
    assert math.isclose(snap["pose"]["x"], x) and math.isclose(snap["pose"]["y"], y)
    assert snap["score"]["score"] == 0.0
    assert sim.layout.name == "official-2026-10-12"
    assert len(sim.layout.static_obstacles) == P.N_STATIC          # 17 khối tĩnh
    assert len(sim.blockers) == P.N_STATIC + 1                     # + vùng cấm


def test_arena_sim_drive_straight_up_increases_progress():
    sim = ArenaSim()
    sim.command(100, 100)                                          # full ga tiến (heading 90°)
    _run(sim, 2.0)
    snap = sim.snapshot()
    assert snap["pose"]["y"] > A.START[1] + 20.0                   # đi lên >= 20 cm
    assert abs(snap["pose"]["x"] - 30.0) < 0.5                     # không lệch ngang đáng kể
    assert snap["score"]["parts_cleared"] >= 1                     # qua vạch chia phần


def test_arena_sim_cube_on_start_line_blocks_the_car():
    """Khối tĩnh (30,35) nằm đúng đường thẳng xuất phát: xe phải dừng trước nó."""
    sim = ArenaSim()
    sim.command(100, 100)
    _run(sim, 10.0)
    assert sim.pose.y < 30.0, "xe không được xuyên qua khối ở (30,35)"
    assert sim.pose.y > 20.0, "xe phải đã rời vạch xuất phát khi dừng"


def test_arena_sim_forbidden_block_stops_the_car():
    sim = ArenaSim()
    sim.pose = Pose(30.0, 30.0, 0.0)                               # giữa nhánh trái, hướng Đông
    sim.command(100, 100)
    _run(sim, 6.0)
    assert sim.pose.x < P.FORBIDDEN[0], "vùng CẤM ĐI TẮT phải chặn xe"
    assert sim.pose.y == 30.0


def test_arena_sim_wheel_off_tape_penalised_by_scorer():
    sim = ArenaSim()
    sim.pose = Pose(30.0, 2.0, math.radians(180.0))                # hướng Tây, sát mép
    sim.command(100, 100)
    _run(sim, 3.0)
    r = sim.scorer.result()
    assert r["wheel_faults"] >= 1, "bánh cán ra ngoài băng dính phải bị trừ điểm"
    assert r["penalty"] >= P.PEN_WHEEL_OUT
    assert any("vạch" in ev or "bánh" in ev for ev in r["events"])


def test_arena_sim_progress_parts_and_score_after_long_run():
    sim = ArenaSim()
    sim.command(100, 100)
    _run(sim, 4.0)
    snap = sim.snapshot()
    prog = A.progress(sim.pose.x, sim.pose.y)
    assert snap["score"]["parts_cleared"] == max(0, min(P.N_PARTS, int(prog)))


def test_arena_sim_reset_returns_to_start():
    sim = ArenaSim()
    sim.command(100, 100)
    _run(sim, 1.0)
    sim.reset()
    snap = sim.snapshot()
    assert math.isclose(snap["pose"]["x"], A.START[0])
    assert snap["score"]["score"] == 0.0 and snap["time_s"] == 0.0
    assert len(sim.trail) == 1


def test_arena_sim_turbo_flag_scales_speed():
    """Cột x=15 không có khối ở đoạn đầu: so quãng đường turbo vs thường."""
    y_travel = {}
    for turbo in (0, 0x01):
        sim = ArenaSim()
        sim.pose = Pose(15.0, 5.0, math.radians(90.0))
        sim.command(100, 100, turbo)
        _run(sim, 1.0)
        y_travel[turbo] = sim.pose.y
    assert y_travel[0x01] > y_travel[0] + 10.0                     # 60 cm/s vs 40 cm/s
    assert y_travel[0x01] > 45.0 and y_travel[0] < 45.0


def test_arena_sim_telemetry_fields_shape():
    sim = ArenaSim()
    sim.command(80, 80)
    _run(sim, 1.0)
    f = sim.telemetry_fields(DT)
    assert 0 < f["enc_l"] <= 508
    assert len(f["tof"]) == 4 and all(3 <= t <= 255 for t in f["tof"])
    assert -180.0 <= f["yaw"] <= 180.0
    assert f["vbat"] == 7.4 and f["status"] & F.ST_LINK


# ---- MockRobot -----------------------------------------------------------------
class _Sink:
    def __init__(self) -> None:
        self.frames: list[F.Telemetry] = []

    def __call__(self, t: F.Telemetry) -> None:
        self.frames.append(t)


def _drive_frame(sl, sr, flags=0, seq=1):
    return F.build_command(F.CMD_DRIVE, sl, sr, flags, seq)


def test_mock_robot_feed_and_step_drive_the_arena_car():
    sim = ArenaSim()
    sink = _Sink()
    bot = _make_bot(sim, sink)
    assert bot.feed(_drive_frame(100, 100))
    last = None
    for i in range(80):                                            # 4 s @20 Hz
        last = bot._step(t_now=1.0 + i * 0.05)
    assert len(sink.frames) == 80 or last is not None
    assert last.enc_l > 0 and last.enc_r > 0
    assert sim.snapshot()["pose"]["y"] > A.START[1] + 20.0
    assert last.vbat_v == 7.4 and last.state == "MANUAL"


def _make_bot(sim, sink):
    from core.mock_robot import MockRobot

    return MockRobot(sink, sim=sim)


def test_mock_robot_bad_frames_ignored():
    sim = ArenaSim()
    bot = _make_bot(sim, _Sink())
    assert not bot.feed(b"garbage")
    bad = bytearray(F.build_command(F.CMD_DRIVE, 50, 50, 0, 1))
    bad[7] ^= 0xFF
    assert not bot.feed(bytes(bad))
    assert bot.sim.sl_t == 0.0 and bot.sim.sr_t == 0.0


def test_mock_robot_brake_stops_the_car():
    sim = ArenaSim()
    bot = _make_bot(sim, _Sink())
    bot.feed(_drive_frame(100, 100))
    for i in range(80):
        bot._step(t_now=1.0 + i * 0.05)
    y_before = sim.pose.y
    assert bot.feed(F.build_command(F.CMD_BRAKE, 0, 0, 0, 2))
    last = None
    for i in range(60):
        last = bot._step(t_now=10.0 + i * 0.05)
    assert last.enc_l == 0 and last.enc_r == 0
    assert sim.pose.y - y_before < 1.0, "BRAKE xong xe gần như đứng yên (trôi <1 cm)"


def test_mock_robot_turn_differential():
    sim = ArenaSim()
    bot = _make_bot(sim, _Sink())
    bot.feed(_drive_frame(50, -50))
    last = None
    for i in range(40):
        last = bot._step(t_now=2.0 + i * 0.05)
    assert last.enc_l > 0 and last.enc_r < 0


# ---- FlightCSVRecorder ---------------------------------------------------------
def test_recorder_writes_csv_rows_and_stops(tmp_path):
    rec = FlightCSVRecorder(log_dir=tmp_path)
    path = rec.start()
    assert path.exists() and path.name.startswith("flight_")
    assert ",".join(COLUMNS) in path.read_text(encoding="utf-8")
    t = F.Telemetry(time.monotonic(), 1.5, -2.0, 91.9, 10, -10, 20, 30, 40, 50, 7.4, 0x02)
    for _ in range(5):
        rec.write(t, 50, 45, F.FLAG_AUTO, "MANUAL")
    rec.stop()
    lines = path.read_text(encoding="utf-8").strip().splitlines()
    assert len(lines) == 6                                 # header + 5 dòng
    assert lines[1].split(",")[-3:] == ["45", "2", "MANUAL"]   # speed_r, flags, fsm
    assert lines[1].split(",")[-4] == "50"                 # speed_l
    st = rec.status()
    assert st["recording"] is False and st["rows"] == 5


def test_recorder_write_without_start_is_noop(tmp_path):
    rec = FlightCSVRecorder(log_dir=tmp_path)
    t = F.Telemetry(time.monotonic(), 0, 0, 0, 0, 0, 0, 0, 0, 0, 7.4, 0)
    rec.write(t, 0, 0, 0, "ARMED")                         # không được ném lỗi
    assert not list(tmp_path.iterdir())                    # chưa tạo file


def test_recorder_rejects_path_traversal(tmp_path):
    import pytest

    with pytest.raises(ValueError):
        FlightCSVRecorder(log_dir=tmp_path / ".." / "escape")


# ---- KeyboardDriver ---------------------------------------------------------
def test_keyboard_driver_maps_wasd_and_arrows():
    from PyQt6.QtCore import Qt

    k = KeyboardDriver()
    assert k.state() == (0.0, 0.0, False)
    k.press(Qt.Key.Key_W)
    assert k.state() == (-0.5, 0.0, True)                  # tiến 50 %
    k.press(Qt.Key.Key_D)
    assert k.state() == (-0.5, 0.5, True)                  # tiến + rẽ phải
    k.release(Qt.Key.Key_W)
    assert k.state()[0] == 0.0
    k.release(Qt.Key.Key_D)                                # nhả D trước khi đổi tổ hợp
    k.press(Qt.Key.Key_Up)
    k.press(Qt.Key.Key_Left)
    ly, rx, _ = k.state()
    assert ly == -0.5 and rx == -0.5
    k.press(Qt.Key.Key_Q)                                  # phím lạ: bỏ qua
    k.release(Qt.Key.Key_Up)
    k.release(Qt.Key.Key_Left)
    assert k.state() == (0.0, 0.0, False)


def test_xbox_state_virtual_active():
    from core.xbox_engine import BTN_NAMES, XboxState

    idle = XboxState(connected=True, name="Bàn phím / Joystick ảo",
                     ly=0.0, rx=0.0, buttons={n: False for n in BTN_NAMES})
    assert idle.connected and not idle.active

    moving = XboxState(connected=True, name="Bàn phím / Joystick ảo",
                       ly=-0.05, rx=0.0, buttons={n: False for n in BTN_NAMES})
    assert moving.active


# ---- IPC record / arena -------------------------------------------------------
class _FakeHubEngine:
    """Đủ mặt cho dispatch: giống BleEngine mock nhưng không thread."""

    def __init__(self) -> None:
        self.arb = Arbitrator()
        self.state = "connected"
        self.telemetry = None
        self.sim = ArenaSim()
        self.logger = FlightCSVRecorder(log_dir=Path(__file__).parent / "_tmp_logs_test")
        self.pid_calls = []

    def send_pid(self, kp, ki, kd):
        self.pid_calls.append((kp, ki, kd))

    def send_set_speed(self, pct):
        pass

    def send_calib(self):
        pass

    def record_start(self):
        self.logger.start()
        return self.logger.status()

    def record_stop(self):
        self.logger.stop()
        return self.logger.status()

    def status_dict(self):
        return {"ble": {"state": self.state}, "telemetry": None,
                "arbitrator": self.arb.status(), "recorder": self.logger.status()}


def test_ipc_record_start_stop(tmp_path):
    eng = _FakeHubEngine()
    eng.logger = FlightCSVRecorder(log_dir=tmp_path)
    r = asyncio.run(dispatch(eng, {"cmd": "record", "action": "start"}))
    assert r["ok"] and r["data"]["recording"] is True
    r = asyncio.run(dispatch(eng, {"cmd": "record", "action": "stop"}))
    assert r["ok"] and r["data"]["recording"] is False
    r = asyncio.run(dispatch(eng, {"cmd": "record", "action": "wat"}))
    assert not r["ok"]


def test_ipc_arena_get_and_reset():
    eng = _FakeHubEngine()
    r = asyncio.run(dispatch(eng, {"cmd": "arena", "action": "get"}))
    assert r["ok"] and r["data"]["layout"] == "official-2026-10-12"
    assert r["data"]["score"]["score"] == 0.0
    eng.sim.command(100, 100)
    for _ in range(40):
        eng.sim.step(DT)
    r = asyncio.run(dispatch(eng, {"cmd": "arena", "action": "get"}))
    assert r["data"]["score"]["parts_cleared"] >= 1
    r = asyncio.run(dispatch(eng, {"cmd": "arena", "action": "reset"}))
    assert r["ok"] and r["data"]["score"]["score"] == 0.0
    assert math.isclose(r["data"]["pose"]["x"], A.START[0])
    r = asyncio.run(dispatch(eng, {"cmd": "arena", "action": "wat"}))
    assert not r["ok"]


def test_ipc_arena_requires_sim_mode():
    eng = _FakeHubEngine()
    eng.sim = None
    r = asyncio.run(dispatch(eng, {"cmd": "arena"}))
    assert not r["ok"] and "--mock" in r["error"]


# ---- BleEngine chế độ mock (không thread: gọi trực tiếp _send/_ingest) ------
def test_engine_mock_end_to_end():
    from core.ble_engine import BleEngine
    from core.link_policy import Command

    eng = BleEngine(mock=True)
    assert eng.mock_robot is not None and eng.sim is not None
    asyncio.run(eng._send(Command(F.CMD_DRIVE, 100, 100, F.FLAG_AUTO)))
    assert eng.last_cmd == (F.CMD_DRIVE, 100, 100, F.FLAG_AUTO) and eng.tx == 1
    t = eng.mock_robot._step(t_now=5.0)
    eng._ingest_telemetry(t)
    assert eng.telemetry is t
    s = eng.status_dict()
    assert s["ble"]["mock"] is True
    assert s["arena"]["pose"]["y"] > A.START[1]
    eng.mock_robot.stop()


def test_engine_mock_logger_receives_rows(tmp_path):
    from core.ble_engine import BleEngine
    from core.link_policy import Command

    eng = BleEngine(mock=True)
    eng.logger = FlightCSVRecorder(log_dir=tmp_path)
    eng.record_start()
    asyncio.run(eng._send(Command(F.CMD_DRIVE, 80, 80, 0)))
    for i in range(3):
        eng._ingest_telemetry(eng.mock_robot._step(t_now=1.0 + i * 0.05))
    st = eng.record_stop()
    assert st["rows"] == 3
    rows = Path(st["file"]).read_text(encoding="utf-8").strip().splitlines()
    assert rows[1].split(",")[-3] == "80" and rows[1].split(",")[-2] == "0"


def test_arb_tuning_rb_lb_step_10():
    from core.xbox_engine import XboxState

    arb = Arbitrator(speed_limit=70)
    # Test LB -10%
    arb.set_xbox(XboxState(connected=True, buttons={"LB": True}))
    arb.tick()
    assert arb.speed_limit == 60
    # Test LB min clamp to 15%
    for _ in range(10):
        arb.set_xbox(XboxState(connected=True, buttons={"LB": False}))
        arb.tick()
        arb.set_xbox(XboxState(connected=True, buttons={"LB": True}))
        arb.tick()
    assert arb.speed_limit == 15
    # Test RB +10%
    arb.set_xbox(XboxState(connected=True, buttons={"RB": False}))
    arb.tick()
    arb.set_xbox(XboxState(connected=True, buttons={"RB": True}))
    arb.tick()
    assert arb.speed_limit == 25
    # Test set_tuning API
    arb.set_tuning(speed_limit=85, steer_expo=1.5)
    assert arb.speed_limit == 85
    assert arb.steer_expo == 1.5


if __name__ == "__main__":
    import pytest

    sys.exit(pytest.main([__file__, "-v"]))
