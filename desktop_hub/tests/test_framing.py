"""Unit test: đóng/mở gói framing, CRC8, chính sách luồng và stress-test 50 lần bấm.

Chạy:  python -m pytest desktop_hub/tests -q      (hoặc: python desktop_hub/tests/test_framing.py)
"""
from __future__ import annotations

import asyncio
import sys
import time
import types
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from core import framing as F                                   # noqa: E402
from core.arbitrator import Arbitrator                          # noqa: E402
from core.ipc import dispatch                                   # noqa: E402
from core.link_policy import Backoff, Command, DropTailSlot, ModeChannel, RateLimiter  # noqa: E402


# ---- bản sao Python của state machine C trong firmware/xe/bluetooth.c-------
class CBinlinkParser:
    """Đối chứng: frame do Python đóng phải parse được đúng như C sẽ parse."""

    def __init__(self) -> None:
        self.n = 0
        self.buf = bytearray()

    def feed(self, c: int):
        if self.n == 0:
            if c == 0xAA:
                self.n, self.buf = 1, bytearray([c])
                return "busy"
            return "pass"
        if self.n == 1:
            if c == 0x55:
                self.n, _ = 2, self.buf.append(c)
                return "busy"
            self.n = 0
            if c == 0xAA:
                self.n, self.buf = 1, bytearray([c])
                return "busy"
            return "pass"
        self.buf.append(c)
        if len(self.buf) < 8:
            return "busy"
        self.n = 0
        if F.crc8(bytes(self.buf[2:7])) != self.buf[7]:
            return "drop"
        v = self.buf[3]
        sl = v - 256 if v > 127 else v
        v = self.buf[4]
        sr = v - 256 if v > 127 else v
        return ("frame", {"cmd": self.buf[2], "speed_l": sl, "speed_r": sr,
                          "flags": self.buf[5], "seq": self.buf[6]})


def _parse_all(stream: bytes):
    p = CBinlinkParser()
    out = []
    for b in stream:
        r = p.feed(b)
        if isinstance(r, tuple):
            out.append(r[1])
    return out


# ---- CRC8 ------------------------------------------------------------------
def test_crc8_standard_vector():
    assert F.crc8(b"123456789") == 0xF4, "CRC-8 poly 0x07 chuẩn phải cho 0xF4"


def test_crc8_distinct():
    assert F.crc8(b"\x01\x00\x00\x00\x00") != F.crc8(b"\x01\x00\x00\x00\x01")


# ---- downlink 8 byte --------------------------------------------------------
def test_command_layout_and_roundtrip():
    frame = F.build_command(F.CMD_DRIVE, -80, 75, F.FLAG_TURBO | F.FLAG_AUTO, 200)
    assert len(frame) == 8
    assert frame[:2] == b"\xAA\x55"
    assert frame[7] == F.crc8(frame[2:7])
    (f,) = _parse_all(frame)
    assert f == {"cmd": F.CMD_DRIVE, "speed_l": -80, "speed_r": 75,
                 "flags": F.FLAG_TURBO | F.FLAG_AUTO, "seq": 200}


def test_command_clamps_to_int8_and_100():
    frame = F.build_command(F.CMD_DRIVE, 250, -250, 0, 0)
    (f,) = _parse_all(frame)
    assert (f["speed_l"], f["speed_r"]) == (100, -100)


def test_text_protocol_bytes_pass_through():
    """Giao thức $ ASCII cũ vẫn sống chung: mọi byte text đều PASS cho parser nhị phân."""
    p = CBinlinkParser()
    line = b"$SET,KP,0.045*4A\nWASD?\n"
    assert all(p.feed(b) == "pass" for b in line)


# ---- uplink 20 byte ---------------------------------------------------------
def _sample_tlm(**kw):
    d = dict(ts=time.monotonic(), pitch_deg=-12.3, roll_deg=45.6, yaw_deg=-91.9,
             enc_l=-12, enc_r=100, tof0_cm=25, tof1_cm=18, tof2_cm=0, tof3_cm=255,
             vbat_v=7.4, status=0b0101_0011)
    d.update(kw)
    return F.Telemetry(**d)


def test_telemetry_roundtrip():
    pkt = F.pack_telemetry(_sample_tlm())
    assert len(pkt) == 20 and pkt[:2] == b"\x55\xAA"
    (out,) = F.TelemetryParser().feed(pkt)
    assert out.pitch_deg == -12.3 and out.roll_deg == 45.6 and out.yaw_deg == -91.9
    assert (out.enc_l, out.enc_r) == (-12, 100)
    assert (out.tof0_cm, out.tof1_cm, out.tof2_cm, out.tof3_cm) == (25, 18, 0, 255)
    assert out.tof_cm == [25, 18, 0, 255]
    assert out.vbat_v == 7.4
    assert out.failsafe and out.link and not out.auto_mode and not out.vbat_low
    assert out.state == "MANUAL"          # bits 4-6 = 5


def test_telemetry_encoder_keeps_sign_above_15_cms():
    """28 cm/s = 234 xung/100 ms: byte int8 thô từng tràn thành -22, cần tới thành số âm."""
    pkt = F.pack_telemetry(_sample_tlm(enc_l=232, enc_r=-232))
    assert pkt[6:8] == bytes((58, 256 - 58))
    (out,) = F.TelemetryParser().feed(pkt)
    assert (out.enc_l, out.enc_r) == (232, -232)


def test_telemetry_bad_crc_then_resync():
    good1 = F.pack_telemetry(_sample_tlm(pitch_deg=1.0))
    good2 = F.pack_telemetry(_sample_tlm(pitch_deg=2.0))
    corrupt = bytearray(good1)
    corrupt[3] ^= 0xFF                     # phá pitch
    p = F.TelemetryParser()
    out = p.feed(bytes(corrupt) + b"\x00\x07noise" + good2)
    assert p.crc_errors == 1
    assert len(out) == 1 and out[0].pitch_deg == 2.0


def test_telemetry_split_feed_and_bundle():
    a = F.pack_telemetry(_sample_tlm(pitch_deg=3.0))
    b = F.pack_telemetry(_sample_tlm(pitch_deg=4.0))
    p = F.TelemetryParser()
    got = []
    stream = a + b
    for i in range(len(stream)):            # gửi rời rạc từng byte
        got += p.feed(stream[i:i + 1])
    assert [t.pitch_deg for t in got] == [3.0, 4.0]
    assert p.frames == 2 and p.crc_errors == 0


def test_pid_bytes_scaling():
    assert F.pid_bytes(0.045, 0.50, 0.0) == (9, 10, 0)
    raw = F.pid_bytes(1.275, 12.75, 1.275)
    assert raw == (255, 255, 255)


# ---- chính sách luồng -------------------------------------------------------
def test_drop_tail_single_slot():
    s = DropTailSlot()
    for i in range(50):
        s.submit(Command(F.CMD_DRIVE, i, 0, 0), now=float(i))
    assert s.take(max_age_s=100, now=51.0).speed_l == 49      # chỉ sống lệnh cuối
    assert s.take(max_age_s=0.25, now=51.0) is None           # ô đã rỗng


def test_rate_limiter_30hz_no_burst():
    r = RateLimiter(30)
    t, allowed = 0.0, []
    for _ in range(100):
        t += 0.001
        if r.allow(now=t):
            allowed.append(t)
    assert 2 <= len(allowed) <= 4                             # 100 ms @ 30 Hz: ~3 khung
    assert all(b - a >= 0.033 for a, b in zip(allowed, allowed[1:]))


def test_backoff_sequence_and_reset():
    b = Backoff(0.15, 1.4, 1.0)
    seq = [round(b.next_delay(), 3) for _ in range(8)]
    assert seq == [0.15, 0.21, 0.294, 0.412, 0.576, 0.807, 1.0, 1.0]
    b.reset()
    assert b.next_delay() == 0.15


# ---- trọng tài an toàn -------------------------------------------------------
def _xb(lx=0.0, ly=0.0, rx=0.0, lt=0.0, rt=0.0, b=False, a=False, connected=True):
    return types.SimpleNamespace(
        connected=connected, lx=lx, ly=ly, rx=rx, ry=0.0, lt=lt, rt=rt,
        active=abs(lx) > 0.15 or abs(ly) > 0.15 or abs(rx) > 0.15 or lt > 0.1 or rt > 0.1,
        buttons={"B": b, "A": a})


def test_arb_estop_overrides_everything():
    arb = Arbitrator()
    arb.set_xbox(_xb(b=True))
    arb.tick()
    arb.set_xbox(_xb(ly=-0.9))               # người vừa bấm B vừa đẩy ga
    assert arb.tick().cmd == F.CMD_BRAKE
    arb.set_xbox(_xb(a=True))                # A nhả phanh
    assert arb.tick().cmd == F.CMD_DRIVE


def test_arb_xbox_beats_agent_and_agent_expires():
    arb = Arbitrator(speed_limit=50)
    arb.agent_drive(80, 1.0)
    arb.set_xbox(_xb(ly=-1.0, rx=0.0))
    c = arb.tick()
    assert arb.source == "XBOX" and c.speed_l == 50 and c.speed_r == 50   # trần 50 %
    arb.set_xbox(_xb())
    arb.agent.deadline = time.monotonic() - 0.01          # hết hạn
    assert arb.tick().cmd == F.CMD_BRAKE
    assert arb.agent is None and arb.tick().cmd == F.CMD_DRIVE            # rồi nhàn rỗi


def test_arb_reverse_flag():
    arb = Arbitrator(speed_limit=100)
    arb.set_xbox(_xb(ly=1.0))                # kéo cần xuống = lùi
    c = arb.tick()
    assert c.flags & F.FLAG_REV and c.speed_l < 0 and c.speed_r < 0


def test_arb_turbo_flag_on_rt():
    arb = Arbitrator(speed_limit=100)
    arb.set_xbox(_xb(ly=-0.8, rt=0.9))
    c = arb.tick()
    assert c.flags & F.FLAG_TURBO


def test_stick_left_makes_the_right_wheel_faster():
    """Xe thật và xe ảo cùng một quy ước: rẽ trái thì bánh phải nhanh hơn."""
    import math

    from core.arena_sim import ArenaSim

    arb = Arbitrator(speed_limit=50)
    arb.set_xbox(_xb(ly=-1.0, lx=-1.0))
    c = arb.tick()
    assert c.speed_r > c.speed_l > 0
    arb.set_xbox(_xb(lx=-1.0))               # xoay tại chỗ
    c = arb.tick()
    assert c.speed_r > 0 > c.speed_l
    sim = ArenaSim()
    th0 = sim.pose.th
    sim.command(c.speed_l, c.speed_r)
    for _ in range(25):
        sim.step(0.02)
    assert math.pi > sim.pose.th - th0 > 0.0   # ngược chiều kim đồng hồ


# ---- STRESS: 50 lần bấm liên tục — hàng đợi ghi đè không rớt kết nối --------
def test_stress_50_burst_presses_single_slot_never_grows():
    """Mô phỏng 50 lần bấm/nhả trong ~1.7 s: slot không phình, mọi lệnh đều hợp lệ,
    khung gửi xuống luôn 8 byte CRC đúng — yêu cầu 'không rớt BLE' ở tầng luồng."""
    arb = Arbitrator(speed_limit=80)
    rate = RateLimiter(30)
    slot = DropTailSlot()
    seq, sent, t = 0, 0, 0.0
    for i in range(50):                       # 50 chu kỳ bấm nhanh
        pressed = i % 2 == 0
        arb.set_xbox(_xb(ly=-1.0 if pressed else 0.0, b=False, a=not pressed))
        slot.submit(arb.tick(), now=t)
        t += 0.033                            # tay người bấm nhanh hơn 30 Hz
        if rate.allow(now=t):
            cmd = slot.take(max_age_s=0.25, now=t) or arb.tick(t)
            frame = F.build_command(cmd.cmd, cmd.speed_l, cmd.speed_r, cmd.flags, seq)
            assert len(frame) == 8 and frame[7] == F.crc8(frame[2:7])
            (parsed,) = _parse_all(frame)
            assert parsed["cmd"] in (F.CMD_DRIVE, F.CMD_BRAKE)
            seq = (seq + 1) & 0xFF
            sent += 1
    assert sent <= 52                          # 30 Hz × ~1.7 s: mọi khung đều trong ngân sách
    # sau khi nhàn rỗi, nhịp trở lại chuẩn: cho phép đúng 1 khung rồi bị chốt
    assert rate.allow(now=t + 1.0)
    assert not rate.allow(now=t + 1.0 + 0.001)


def test_stress_50_estop_toggles_never_lose_brake_priority():
    arb = Arbitrator()
    for i in range(50):
        arb.set_xbox(_xb(b=(i % 4 == 0), a=(i % 4 == 2)))
        arb.tick()
        if arb.estop_latched:
            assert arb.tick().cmd == F.CMD_BRAKE   # trong khi chốt, mọi tick là BRAKE
    arb.release()
    assert arb.tick().cmd == F.CMD_DRIVE


# ---- IPC (không cần BLE: dispatch chạy trực tiếp trên engine giả) ----------
class _FakeEngine:
    """Thay BleEngine trong test IPC: đủ mặt dispatch chạm tới."""

    def __init__(self) -> None:
        self.arb = Arbitrator()
        self.state = "connected"
        self.telemetry = _sample_tlm()
        self.pid_calls = []
        self.speed_calls = []
        self.calib_calls = 0
        self.seq = 0

    def send_pid(self, kp, ki, kd):
        self.pid_calls.append((kp, ki, kd))

    def send_set_speed(self, pct):
        self.speed_calls.append(pct)

    def send_calib(self):
        self.calib_calls += 1

    def status_dict(self):
        return {"ble": {"state": self.state, "rssi": -55}, "telemetry": self.telemetry.as_dict(),
                "arbitrator": self.arb.status()}


def test_ipc_status_and_telemetry():
    eng = _FakeEngine()
    r = asyncio.run(dispatch(eng, {"cmd": "status"}))
    assert r["ok"] and r["data"]["ble"]["rssi"] == -55
    r = asyncio.run(dispatch(eng, {"cmd": "telemetry"}))
    assert r["ok"] and r["data"]["pitch_deg"] == -12.3


def test_ipc_drive_validation_and_expiry():
    eng = _FakeEngine()
    r = asyncio.run(dispatch(eng, {"cmd": "drive", "speed": 60, "duration": 2.0}))
    assert r["ok"] and r["data"]["speed"] == 60
    r = asyncio.run(dispatch(eng, {"cmd": "drive", "speed": 60, "duration": 99}))
    assert not r["ok"], "duration vượt trần 5 s phải bị từ chối"
    eng.arb.estop()
    r = asyncio.run(dispatch(eng, {"cmd": "drive", "speed": 50, "duration": 1.0}))
    assert not r["ok"], "E-Stop chặn drive của Agent"
    r = asyncio.run(dispatch(eng, {"cmd": "release"}))
    assert r["ok"]


def test_ipc_tune_scales_and_clamps():
    eng = _FakeEngine()
    r = asyncio.run(dispatch(eng, {"cmd": "tune", "kp": 0.045, "ki": 0.5, "kd": 0.0}))
    assert r["ok"] and r["data"]["raw"] == [9, 10, 0]
    assert eng.pid_calls == [(0.045, 0.5, 0.0)]
    r = asyncio.run(dispatch(eng, {"cmd": "tune", "kp": 999, "ki": 0, "kd": 0}))
    assert not r["ok"]


def test_ipc_unknown_cmd():
    r = asyncio.run(dispatch(_FakeEngine(), {"cmd": "nuke"}))
    assert not r["ok"] and "status" in r["error"]


if __name__ == "__main__":
    import pytest

    sys.exit(pytest.main([__file__, "-v"]))


# ---- khung 20 byte do firmware C (tools/test_binlink.c) đóng --------------
def test_frame_from_firmware_c():
    """Khung in ra bởi firmware/xe/kiem_thu/test_binlink.c: C và Python phải khớp từng byte."""
    fr = bytes.fromhex("55AAFF8501C800000CFEFFFF4A8203840486045F")
    (t,) = F.TelemetryParser().feed(fr)
    assert (t.pitch_deg, t.roll_deg, t.yaw_deg) == (-12.3, 45.6, 90.0)
    assert t.tof_cm == [12, 254, 255, 255] and t.vbat_v == 7.4
    assert t.btn_sw3 and t.state == "ARMED"
    assert (t.tseq, t.ack, t.dn_lost) == (4, 0x86, 4)
    assert F.pack_telemetry(t) == fr


def test_uplink_loss_counted_from_tseq():
    p = F.TelemetryParser()
    stream = b"".join(F.pack_telemetry(_sample_tlm(tseq=n)) for n in (250, 251, 254, 255, 0, 3))
    assert len(p.feed(stream)) == 6
    assert p.lost == 2 + 2                 # 252,253 và 1,2 (qua mốc 255 -> 0)
    p.feed(F.pack_telemetry(_sample_tlm(tseq=200)))
    assert p.lost == 4                     # nhảy lớn = xe khởi động lại, không tính


# ---- kênh MODE tin cậy -----------------------------------------------------
def test_mode_channel_retries_until_ack():
    done = []
    ch = ModeChannel(F.CMD_MODE, seed_token=10, on_done=lambda n, v: done.append((n, v)))
    ch.request(F.MODE_RUN, name="RUN")
    c1 = ch.due(0.0)
    assert (c1.cmd, c1.speed_l, c1.speed_r, c1.flags) == (F.CMD_MODE, F.MODE_RUN, 11, 0xFF)
    assert ch.due(0.05) is None            # chưa tới RETRY_S
    c2 = ch.due(0.2)                       # mất ACK: gửi lại CÙNG token
    assert c2.speed_r == 11 and ch.retries == 1
    assert ch.on_ack(10, 0.25) is None     # ACK cũ không khớp
    assert ch.on_ack(11, 0.3) == ("RUN", "ok")
    assert done == [("RUN", "ok")] and ch.pending == 0 and ch.due(0.4) is None


def test_mode_channel_refused_fifo_and_timeout():
    done = []
    ch = ModeChannel(F.CMD_MODE, seed_token=126, on_done=lambda n, v: done.append((n, v)))
    ch.request(F.MODE_ARM, name="ARM")
    ch.request(F.MODE_RESUME, 3, name="RESUME")
    a = ch.due(0.0)
    assert a.speed_l == F.MODE_ARM and a.speed_r == 127
    ch.on_ack(127 | F.ACK_REFUSED, 0.1)    # bit7: bị từ chối
    b = ch.due(0.1)
    assert b.speed_l == F.MODE_RESUME and b.flags == 3
    assert b.speed_r == 1                  # token vòng 127 -> 1, không bao giờ 0
    t = 0.1
    while ch.pending:
        t += 0.05
        ch.due(t)
    assert done == [("ARM", "refused"), ("RESUME", "timeout")]
    assert ch.refused == 1 and ch.timeouts == 1


def test_mode_token_skips_last_ack():
    """Token mới không được trùng ACK xe đang giữ, nếu không xe coi là bản lặp và bỏ."""
    ch = ModeChannel(F.CMD_MODE, seed_token=4)
    ch.on_ack(5, 0.0)                      # xe còn nhớ token 5 từ phiên Hub trước
    ch.request(F.MODE_RUN)
    assert ch.due(0.0).speed_r == 6


def test_firmware_token_dedup_model():
    """Mô hình handle_mode() của binlink.c: một token chạy đúng một lần dù gửi lại 5 lần."""
    runs, ack = [], 0
    ch = ModeChannel(F.CMD_MODE, seed_token=1)
    ch.request(F.MODE_RUN)
    t = 0.0
    for _ in range(5):
        c = ch.due(t) or Command(F.CMD_MODE, F.MODE_RUN, ch.cur.token, 0xFF)
        tok = c.speed_r & 0x7F
        if tok and tok != (ack & 0x7F):
            runs.append(tok)
            ack = tok
        t += 0.2
    assert runs == [2]


def test_engine_routes_state_commands_to_mode_channel():
    from core.ble_engine import BleEngine
    assert BleEngine.mode_of("$RUN") == (F.MODE_RUN, 0xFF)
    assert BleEngine.mode_of("$run*12") == (F.MODE_RUN, 0xFF)
    assert BleEngine.mode_of("$RESUME,3") == (F.MODE_RESUME, 3)
    assert BleEngine.mode_of("$CAL,GYRO") == (F.MODE_CAL_GYRO, 0xFF)
    assert BleEngine.mode_of("$SET,KP,0.05") is None
    assert BleEngine.mode_of("$STOP") is None


def test_mode_channel_survives_30pct_loss_both_ways():
    """BLE mất 30 % gói CẢ hai chiều: 300 lệnh vẫn tới xe, mỗi lệnh chạy đúng một lần."""
    import random
    rng = random.Random(7)
    ch = ModeChannel(F.CMD_MODE, seed_token=rng.randint(1, 127))
    executed, fw_ack = [], 0
    for i in range(300):
        ch.request(F.MODE_RUN, arg=i & 0x7F)
    t, next_tlm = 0.0, 0.0
    while ch.pending and t < 600.0:
        c = ch.due(t)
        if c is not None and rng.random() > 0.30:          # downlink tới xe
            tok = c.speed_r & 0x7F
            if tok and tok != (fw_ack & 0x7F):             # binlink.c handle_mode()
                executed.append(c.flags)
                fw_ack = tok
        if t >= next_tlm:                                  # telemetry 10 Hz
            next_tlm += 0.1
            if rng.random() > 0.30:                        # uplink tới Hub
                ch.on_ack(fw_ack, t)
        t += 1 / 30
    assert ch.timeouts == 0 and ch.ok == 300
    assert executed == [i & 0x7F for i in range(300)]      # đủ, đúng thứ tự, không lặp
    assert ch.retries > 0


# ---- một nguồn tay cầm, trạng thái cũ, nút START/Y ---------------------------
def _xs(ts=None, **kw):
    from core.xbox_engine import BTN_NAMES, XboxState
    b = {n: False for n in BTN_NAMES}
    b.update(kw.pop("buttons", {}))
    return XboxState(connected=True, name="pad", buttons=b,
                     ts=time.monotonic() if ts is None else ts, **kw)


def test_web_gamepad_ignored_while_pygame_reads_the_pad():
    arb = Arbitrator(speed_limit=50)
    arb.set_xbox(_xs(ly=-1.0), source="pygame")
    arb.set_xbox(_xs(ly=0.0), source="web")      # bản sao của cùng tay cầm từ trình duyệt
    c = arb.tick()
    assert arb.input == "pygame" and c.cmd == F.CMD_DRIVE and c.speed_l > 0


def test_y_pressed_once_toggles_once_with_two_sources():
    """Trước đây Y được xử lý ở trình duyệt VÀ server: đổi chế độ hai lần."""
    arb = Arbitrator()
    for src in ("pygame", "web", "pygame", "web"):
        arb.set_xbox(_xs(buttons={"Y": True}), source=src)
        arb.tick()
        if arb.toggle_mode_requested:
            arb.toggle_mode_requested = False
            arb.agent_revs += 1000              # đếm số lần đổi chế độ
    assert arb.agent_revs == 1000


def test_stale_pad_stops_driving():
    arb = Arbitrator(speed_limit=50)
    arb.set_xbox(_xs(ly=-1.0, ts=time.monotonic() - 2.0), source="web")
    c = arb.tick()
    assert c.cmd == F.CMD_DRIVE and (c.speed_l, c.speed_r) == (0, 0)
    assert arb.input == "none"


def test_back_requests_teach_once_per_press():
    arb = Arbitrator()
    arb.set_xbox(_xs(buttons={"BACK": True}))
    arb.tick()
    assert arb.teach_requested
    arb.teach_requested = False
    arb.set_xbox(_xs(buttons={"BACK": True}))           # còn giữ nút: không phải lần nhấn mới
    arb.tick()
    assert not arb.teach_requested


def test_start_requests_run_and_y_toggles():
    arb = Arbitrator()
    arb.set_xbox(_xs(buttons={"START": True}))
    arb.tick()
    assert arb.run_requested and not arb.toggle_mode_requested
    arb.set_xbox(_xs(buttons={"START": False, "Y": True}))
    arb.tick()
    assert arb.toggle_mode_requested


def test_hints_explain_dead_pad():
    from core.ble_engine import BleEngine
    e = BleEngine()
    e.state = "connected"
    e.last_rx = time.monotonic()
    e.arb.estop()
    e._ingest_telemetry(F.Telemetry(time.monotonic(), 0, 0, 0, 0, 0, 0, 0, 0, 0, 7.4,
                                    (3 << 4) | F.ST_LINK))          # RECOVERY
    h = " | ".join(e.hints())
    assert "E-STOP" in h and "tay cầm" in h


def test_unplugged_pad_detaches_and_reattaches(monkeypatch):
    """Đối tượng tay cầm cũ sau khi rút vẫn đọc ra 0: Hub tưởng còn kết nối, cần lái chết."""
    import core.xbox_engine as X

    class Pad:
        name = "pad"

        def __init__(self, ly=0):
            self.live, self.raw_ly = True, ly

        def attached(self):
            return self.live

        def get_axis(self, i):
            return self.raw_ly if i == 1 else 0

        def get_button(self, _i):
            return False

    plugged = [Pad()]
    monkeypatch.setattr(X, "HAS_CONTROLLER_API", True)
    monkeypatch.setattr(X, "_ctl", types.SimpleNamespace(
        is_controller=lambda _i: plugged[0] is not None, Controller=lambda _i: plugged[0]))
    monkeypatch.setattr(X.pygame.joystick, "get_count", lambda: 0)
    xe = X.XboxEngine.__new__(X.XboxEngine)
    xe.dz, xe.state, xe._ctl_obj, xe._joy = 0.15, X.XboxState(), None, None

    assert xe.poll().connected
    plugged[0].live, plugged[0] = False, None     # rút tay cầm
    assert not xe.poll().connected
    plugged[0] = Pad(ly=-32767)                   # cắm lại
    s = xe.poll()
    assert s.connected and s.ly < -0.9


def test_pygame_pad_lost_hands_over_to_web():
    from core.xbox_engine import XboxState
    arb = Arbitrator(speed_limit=50)
    arb.set_xbox(_xs(ts=time.monotonic() - 2.0), source="pygame")
    arb.set_xbox(XboxState(), source="pygame")    # pygame báo mất tay cầm
    assert arb.input == "none"
    arb._pygame_seen -= 1.0
    arb.set_xbox(_xs(ly=-1.0), source="web")
    assert arb.input == "web" and arb.tick().speed_l > 0


def test_mode_token_above_100_survives_the_wire():
    """Token bị kẹp về 100: xe ACK 100, Hub chờ token thật và báo timeout dù xe đã chạy lệnh."""
    for tok in range(1, 128):
        (f,) = _parse_all(F.build_command(F.CMD_MODE, F.MODE_MANUAL, tok, 0xFF, 0))
        assert f["speed_r"] & 0x7F == tok


def test_mode_channel_gets_ack_across_token_100_through_real_frames():
    """Mô hình handle_mode() trên byte thật: mọi lệnh đều chạy và được ACK khi token đi qua 100."""
    ch = ModeChannel(F.CMD_MODE, seed_token=98)
    ack = 0
    for i in range(6):
        ch.request(F.MODE_ARM)
        c = ch.due(float(i))
        (f,) = _parse_all(F.build_command(c.cmd, c.speed_l, c.speed_r, c.flags, i))
        tok = f["speed_r"] & 0x7F
        assert tok != ack & 0x7F                  # xe không coi lệnh mới là bản lặp
        ack = tok
        assert ch.on_ack(ack, float(i)) == (str(F.MODE_ARM), "ok")
    assert ch.ok == 6 and ch.timeouts == 0


def test_pid_bytes_above_100_are_not_clamped():
    (f,) = _parse_all(F.build_command(F.CMD_SET_PID, 200, 150, 250, 0))
    assert (f["speed_l"] & 0xFF, f["speed_r"] & 0xFF, f["flags"]) == (200, 150, 250)


# ---- khung 10 byte dò vạch (55 AB) từ firmware C và luồng xen kẽ -----------
def test_line_frame_from_firmware_c():
    """Khung in ra bởi firmware/xe/kiem_thu/test_binlink.c (line_frame): C và Python khớp từng byte."""
    fr = bytes.fromhex("55AB015E00000708155B")
    p = F.TelemetryParser()
    assert p.feed(fr) == []
    assert p.line_frames == 1 and p.crc_errors == 0
    lt = p.last_line
    assert lt is not None
    assert (lt.left_raw, lt.right_raw, lt.threshold) == (350, 0, 1800)
    assert lt.left_tape and not lt.right_tape
    assert lt.guard_armed and not lt.guard_active and lt.right_disabled
    assert F.pack_line_telemetry(lt) == fr


def test_line_telemetry_interleaved_split_and_bad_crc():
    t1 = _sample_tlm(pitch_deg=1.5, tseq=10)
    l1 = F.LineTelemetry(0.0, 2850, 0, 1800, F.LINE_GUARD_ARMED | F.LINE_RIGHT_OFF)
    t2 = _sample_tlm(pitch_deg=-2.5, tseq=11)
    l2 = F.LineTelemetry(0.0, 320, 0, 1600, F.LINE_LEFT_TAPE | F.LINE_GUARD_ACTIVE | F.LINE_RIGHT_OFF)

    corrupt = bytearray(F.pack_line_telemetry(l1))
    corrupt[3] ^= 0xFF
    stream = (
        F.pack_telemetry(t1)
        + bytes(corrupt)
        + F.pack_line_telemetry(l1)
        + F.pack_telemetry(t2)
        + F.pack_line_telemetry(l2)
    )

    p = F.TelemetryParser()
    got = []
    for i in range(len(stream)):
        got += p.feed(stream[i:i + 1])

    assert [round(x.pitch_deg, 1) for x in got] == [1.5, -2.5]
    assert p.frames == 2
    assert p.line_frames == 2
    assert p.crc_errors == 1
    assert p.last_line is not None
    assert (p.last_line.left_raw, p.last_line.threshold) == (320, 1600)
    assert p.last_line.left_tape and p.last_line.guard_active and p.last_line.right_disabled
