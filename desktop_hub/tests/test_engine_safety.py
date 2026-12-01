"""Engine thật với xe ảo: E-STOP và lệnh trạng thái không được mất, không được chạy muộn."""
import time
from types import SimpleNamespace
from functools import reduce
from operator import xor

import pytest

from core import framing as F
from core.ble_engine import BleEngine
from core.link_policy import ModeChannel
from core.xbox_engine import XboxState


@pytest.fixture
def engine():
    e = BleEngine(mock=True)
    e.start()
    deadline = time.monotonic() + 3.0
    while e.connected_since is None and time.monotonic() < deadline:
        time.sleep(0.01)
    yield e
    e.stop()


def _pad(**buttons):
    return XboxState(connected=True, name="test", buttons=buttons, ts=time.monotonic())


def _wait(cond, timeout=1.5):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if cond():
            return True
        time.sleep(0.01)
    return False


def _tap_b(arb):
    arb.set_xbox(_pad(B=True))
    time.sleep(0.15)
    arb.set_xbox(_pad(B=False))


def test_b_tap_during_ascii_send_is_not_lost(engine):
    """Heartbeat ngưng ~0.76 s cho lệnh ASCII: cạnh nhấn B không được rơi vào khoảng đó."""
    engine.connected_since = None           # hết ân hạn sau connect
    engine._ascii_busy = True
    _tap_b(engine.arb)
    assert _wait(lambda: engine.arb.estop_latched)
    assert _wait(lambda: engine.last_cmd[0] == F.CMD_BRAKE), "phanh không chờ lệnh ASCII xong"
    engine._ascii_busy = False


def test_b_tap_during_connect_grace_is_not_lost(engine):
    engine.connected_since = time.monotonic()
    _tap_b(engine.arb)
    assert _wait(lambda: engine.arb.estop_latched)


@pytest.mark.parametrize("state,line", [("ARMED", "$REC,START"), ("MANUAL", "$REC,STOP"),
                                        ("RUN", None), ("START_DELAY", None), ("RECOVERY", None)])
def test_back_button_only_acts_when_the_car_is_not_running(state, line):
    e = BleEngine(mock=True)                            # không start: telemetry không bị ghi đè
    sent = []
    e.send_ascii = sent.append
    e.telemetry = SimpleNamespace(state=state)
    e._teach_button()
    assert sent == ([line] if line else [])


def test_back_button_is_ignored_under_estop():
    e = BleEngine(mock=True)
    sent = []
    e.send_ascii = sent.append
    e.telemetry = SimpleNamespace(state="ARMED")
    e.arb.estop()
    e._teach_button()
    assert sent == [] and "E-STOP" in e.ascii_lines[-1]


def test_run_requested_under_estop_does_not_start_after_release(engine):
    """$RUN gõ khi đang chốt E-STOP từng nằm chờ, rồi tự khởi động xe lúc nhả."""
    engine.connected_since = None
    engine.arb.estop()
    engine.send_mode(F.MODE_RUN)
    assert _wait(lambda: any("RUN bị hủy" in line for line in engine.ascii_lines))
    assert engine.modes.pending == 0
    engine.arb.release()
    time.sleep(0.3)
    assert engine.mock_robot.ack == 0, "xe không được nhận lệnh RUN sau khi nhả"


def test_mode_channel_cancel_all_reports_every_request():
    done = []
    ch = ModeChannel(F.CMD_MODE, seed_token=1, on_done=lambda n, v: done.append((n, v)))
    ch.request(F.MODE_RUN, name="RUN")
    ch.request(F.MODE_ARM, name="ARM")
    ch.due(0.0)                             # RUN đang gửi, ARM còn trong hàng đợi
    ch.cancel_all("hủy", 0.1)
    assert done == [("RUN", "hủy"), ("ARM", "hủy")]
    assert ch.pending == 0 and ch.due(0.2) is None


def test_reply_is_seen_after_the_chip_log_is_full():
    """Deque 100 dòng đầy thì len() đứng yên: lệnh $ từng luôn báo không có trả lời."""
    e = BleEngine(mock=True)
    for i in range(150):
        e._chip_line(f"# line {i}")
    before = e.ascii_total
    e._chip_line("$ACK,STAT*77")
    assert e.wait_ascii_reply(before, timeout_s=0.2) == ["$ACK,STAT*77"]
    assert e.wait_ascii_reply(e.ascii_total, timeout_s=0.05) == []


def _sentence(body):
    return f"${body}*{reduce(xor, body.encode(), 0):02X}\n".encode()


def test_printable_frame_tail_does_not_eat_the_next_line():
    """Byte CRC cuối khung telemetry in được thì dính vào đầu dòng ngay sau nó."""
    e = BleEngine(mock=True)
    e._scan_ascii(b"x" + _sentence("RP,0,2,10,20"))
    e._scan_ascii(b"$# boot: reset=SOFT, up 1 s\n")
    e._scan_ascii(b"# BENCH MODE: $SET accepted\n")
    assert e.taught.points == {0: (10, 20)}
    assert list(e.ascii_lines) == ["# boot: reset=SOFT, up 1 s", "# BENCH MODE: $SET accepted"]


def test_manager_survives_winrt_cancelled_connect():
    """08/11: Bleak/WinRT raised CancelledError mid-connect and the BLE thread died for good."""
    import asyncio

    e = BleEngine()
    calls = []

    async def connect_once():
        calls.append(1)
        if len(calls) == 1:
            raise asyncio.CancelledError     # Windows aborted GATT discovery, not our task
        e._stop.set()
        raise ConnectionError("stop")

    async def no_sleep(_s):
        pass

    e._connect_once, e._sleep = connect_once, no_sleep
    asyncio.run(e._manager())
    assert len(calls) == 2


def test_long_set_goes_by_index():
    """08/11: the HM-10 garbles a second packet, so a $SET over 20 bytes must fit in one."""
    e = BleEngine(mock=True)
    line = "$P,DIAG_HALT,15.0,19"
    cs = reduce(xor, line[1:].encode())
    assert e._feed_param(f"{line}*{cs:02X}")
    assert e.params["DIAG_HALT"] == 15.0 and e.param_index["DIAG_HALT"] == 19
    out = e._fit_ascii("$SET,diag_halt,15.5")
    assert out.startswith(b"$SET,#19,15.5*") and len(out) <= 20
    assert e._fit_ascii("$SET,FENCE,22").startswith(b"$SET,FENCE,22*")   # short lines keep the name


def test_keyboard_wasd_ble_communication_and_safety():
    """WASD từ Hub WebSocket (source='keyboard') gửi CMD_DRIVE qua BLE và dừng ngay khi thả phím hoặc E-STOP."""
    from core.arbitrator import Arbitrator

    arb = Arbitrator(speed_limit=50, steer_expo=1.8)
    now = time.monotonic()

    # W (tiến thẳng): ry = -1.0
    arb.set_xbox(XboxState(connected=True, name="Web Keyboard WASD", ry=-1.0, ts=now), source="keyboard")
    cmd = arb.tick(now)
    assert cmd.cmd == F.CMD_DRIVE and cmd.speed_l == 50 and cmd.speed_r == 50
    assert arb.source == "WASD" and arb.input == "keyboard"

    # W + D (tiến + rẽ phải): bánh trái nhanh hơn bánh phải
    arb.set_xbox(XboxState(connected=True, name="Web Keyboard WASD", rx=1.0, ry=-1.0, ts=now), source="keyboard")
    cmd = arb.tick(now)
    assert cmd.cmd == F.CMD_DRIVE and cmd.speed_l > cmd.speed_r > 0

    # A (xoay trái tại chỗ): bánh trái lùi, bánh phải tiến
    arb.set_xbox(XboxState(connected=True, name="Web Keyboard WASD", rx=-1.0, ry=0.0, ts=now), source="keyboard")
    cmd = arb.tick(now)
    assert cmd.cmd == F.CMD_DRIVE and cmd.speed_l < 0 and cmd.speed_r > 0

    # W + Shift (Turbo x1.6 -> 50 * 1.6 = 80)
    arb.set_xbox(XboxState(connected=True, name="Web Keyboard WASD", ry=-1.0, rt=1.0, ts=now), source="keyboard")
    cmd = arb.tick(now)
    assert cmd.cmd == F.CMD_DRIVE and cmd.speed_l == 80 and cmd.speed_r == 80 and (cmd.flags & F.FLAG_TURBO)

    # Thả phím -> dừng ngay (0, 0)
    arb.set_xbox(XboxState(connected=True, name="Web Keyboard WASD", rx=0.0, ry=0.0, rt=0.0, ts=now), source="keyboard")
    cmd = arb.tick(now)
    assert cmd.cmd == F.CMD_DRIVE and cmd.speed_l == 0 and cmd.speed_r == 0 and arb.source == "IDLE"

    # E-STOP luôn thắng tuyệt đối WASD
    arb.estop()
    arb.set_xbox(XboxState(connected=True, name="Web Keyboard WASD", ry=-1.0, ts=now), source="keyboard")
    cmd = arb.tick(now)
    assert cmd.cmd == F.CMD_BRAKE and arb.source == "E-STOP"

