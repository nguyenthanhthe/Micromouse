"""Robot ảo chế độ --mock/--sim: lái xe trong sa bàn chữ U thật của `sim/`.

Giữ nguyên giao diện với Hub (feed(frame 8 byte) -> telemetry 20 Hz) nhưng động
lực học và trọng tài nằm trong core/arena_sim.py, tức là sim.arena + sim.rules
của repo. Bàn phím/joystick/CLI đều lái được; chạm khối hay cán vạch là trọng
tài trừ điểm ngay trên ArenaView.
"""
from __future__ import annotations

import threading
import time

from core import framing
from core.arena_sim import ArenaSim
from core.framing import Telemetry

TLM_HZ = 20
PHYS_SUBSTEPS = 2                    # vật lý 40 Hz, telemetry 20 Hz


class MockRobot:
    def __init__(self, on_telemetry, sim: ArenaSim | None = None, on_line_telemetry=None) -> None:
        self.sim = sim or ArenaSim()
        self.on_telemetry = on_telemetry
        self.on_line_telemetry = on_line_telemetry
        self._stop = threading.Event()
        self._thread: threading.Thread | None = None
        self.ack = 0                     # token MODE vừa nhận (xe ảo nhận mọi yêu cầu)
        self.tseq = 0

    # ---- downlink -----------------------------------------------------------
    def feed(self, frame: bytes) -> bool:
        if len(frame) != framing.DN_LEN or frame[:2] != framing.DN_SYNC:
            return False
        if framing.crc8(frame[2:7]) != frame[7]:
            return False
        cmd = frame[2]
        sl = frame[3] - 256 if frame[3] > 127 else frame[3]
        sr = frame[4] - 256 if frame[4] > 127 else frame[4]
        if cmd == framing.CMD_DRIVE:
            self.sim.command(sl, sr, frame[5])
        elif cmd == framing.CMD_BRAKE:
            self.sim.command(0, 0, 0)
        elif cmd == framing.CMD_MODE and frame[4] & 0x7F:
            self.ack = frame[4] & 0x7F
        return True

    # ---- vòng đời -----------------------------------------------------------
    def start(self) -> None:
        self._thread = threading.Thread(target=self._loop, name="mock-robot", daemon=True)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        if self._thread is not None:
            self._thread.join(timeout=1.0)

    def _loop(self) -> None:
        period = 1.0 / TLM_HZ
        next_t = time.monotonic()
        while not self._stop.is_set():
            now = time.monotonic()
            if now < next_t:
                time.sleep(next_t - now)
            else:
                next_t = now
            next_t += period
            t = self._step()
            if t is not None:
                self.on_telemetry(t)

    # ---- một tick: vật lý + telemetry (công khai cho unit test) ---------------
    def _step(self, t_now: float | None = None) -> Telemetry | None:
        t_now = time.monotonic() if t_now is None else t_now
        dt = 1.0 / TLM_HZ
        for _ in range(PHYS_SUBSTEPS):
            self.sim.step(dt / PHYS_SUBSTEPS)
        f = self.sim.telemetry_fields(dt)
        self.tseq = (self.tseq + 1) & 0xFF
        if self.on_line_telemetry is not None:
            tape_l = bool(f.get("line_tape", (False, False))[0])
            flags = (framing.LINE_LEFT_TAPE if tape_l else 0) | framing.LINE_RIGHT_OFF
            self.on_line_telemetry(framing.LineTelemetry(
                t_now, 350 if tape_l else 3200, 0, 1800, flags))
        return Telemetry(t_now, f["pitch"], f["roll"], f["yaw"], f["enc_l"], f["enc_r"],
                         f["tof"][0], f["tof"][1], f["tof"][2], f["tof"][3],
                         f["vbat"], f["status"], self.tseq, self.ack, 0)
