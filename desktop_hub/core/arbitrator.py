"""Bộ trọng tài an toàn: quyết định khung lệnh nào được xuống xe mỗi tick 30 Hz.

Thứ tự ưu tiên (cao -> thấp):
  1. E-Stop của người (nút B trên tay cầm, giữ chốt đến khi nhấn A) — cắt mọi lệnh Agent.
  2. Tay cầm đang chạm (cần analog / cò ga) — người lái trực tiếp.
  3. Lệnh drive của Agent (từ CLI/IPC) — chỉ sống trong duration, hết hạn tự phanh.
  4. Nhàn rỗi — heartbeat DRIVE 0,0 để nuôi failsafe 500 ms phía STM32.

Thuần logic, không I/O: GUI và IPC chỉ nạp trạng thái vào, engine gọi tick().
"""
from __future__ import annotations

import time
from dataclasses import dataclass

from core.framing import CMD_BRAKE, CMD_DRIVE, FLAG_AUTO, FLAG_REV, FLAG_TURBO
from core.link_policy import Command
from core.xbox_engine import XboxState, expo


@dataclass(slots=True)
class AgentCmd:
    speed: int            # % -100..100, chạy thẳng hai bánh
    deadline: float       # time.monotonic() hết hạn
    issued: float


def _clamp100(v: float) -> int:
    return max(-100, min(100, round(v)))


class Arbitrator:
    def __init__(self, speed_limit: int = 35, steer_expo: float = 2.2,
                 agent_max_duration: float = 5.0) -> None:
        self.speed_limit = speed_limit        # % trần tốc độ cho tay cầm (mặc định 35% cho Run 1 mượt, chính xác)
        self.steer_expo = steer_expo          # mũ 2.2 nhạy êm ở tâm
        self.agent_max_duration = agent_max_duration
        self.auto_mode = False
        self.estop_latched = False
        self.source = "IDLE"
        self.toggle_mode_requested = False
        self.calib_gyro_requested = False
        self.xbox: XboxState | None = None
        self.agent: AgentCmd | None = None
        self.agent_revs = 0                   # số lệnh Agent đã nhận (để IPC trả về)
        self._prev_btn: dict = {}
        self._last_active_xbox: float = 0.0

    # ---- đầu vào (gọi từ luồng GUI / luồng IPC / WebSocket) -------------
    def set_xbox(self, st: XboxState | None) -> None:
        if st is None:
            self.xbox = None
            return
        # Nếu gamepad gửi tới không connected, chỉ nhận nếu hiện tại chưa có gamepad connected nào
        if not st.connected and self.xbox is not None and self.xbox.connected:
            return
        self.xbox = st

    def set_tuning(self, speed_limit: int | None = None, steer_expo: float | None = None) -> None:
        if speed_limit is not None:
            self.speed_limit = max(0, min(100, int(speed_limit)))
        if steer_expo is not None:
            self.steer_expo = max(1.0, min(4.0, float(steer_expo)))

    def agent_drive(self, speed: int, duration: float) -> AgentCmd:
        now = time.monotonic()
        duration = max(0.05, min(self.agent_max_duration, float(duration)))
        self.agent = AgentCmd(_clamp100(speed), now + duration, now)
        self.agent_revs += 1
        return self.agent

    def agent_cancel(self) -> None:
        self.agent = None

    def estop(self) -> None:
        """E-Stop từ bất kỳ nguồn nào (nút B, CLI, UI) — chốt."""
        self.estop_latched = True
        self.agent = None

    def release(self) -> None:
        self.estop_latched = False

    # ---- một tick của bộ trọng tài --------------------------------------
    def _edges(self, buttons: dict) -> dict:
        prev = self._prev_btn
        edges = {k: (buttons.get(k, False) and not prev.get(k, False)) for k in buttons}
        self._prev_btn = dict(buttons)
        return edges

    def tick(self, now: float | None = None) -> Command:
        now = time.monotonic() if now is None else now
        xb = self.xbox

        if xb is not None and xb.connected:
            for name, edge in self._edges(xb.buttons).items():
                if not edge:
                    continue
                if name == "B":              # E-Stop: ưu tiên tuyệt đối
                    self.estop()
                elif name == "A":             # A nhả phanh khẩn cấp
                    self.release()
                elif name == "BACK":          # bật/tắt cờ AUTO
                    self.auto_mode = not self.auto_mode
                elif name in ("START", "Y"):  # START / Y nút chuyển đổi ARMED <-> MANUAL
                    self.toggle_mode_requested = True
                elif name == "X":             # X nút Calibrate Gyro MPU-6050 trên vạch xuất phát
                    self.calib_gyro_requested = True
                elif name == "LB":            # Giảm tốc độ trần 5%
                    self.speed_limit = max(15, self.speed_limit - 5)
                elif name == "RB":            # Tăng tốc độ trần 5%
                    self.speed_limit = min(80, self.speed_limit + 5)

        if self.estop_latched:
            self.source = "E-STOP"
            return Command(CMD_BRAKE)

        if xb is not None and xb.connected and xb.active:
            thr = -xb.ly                                  # đẩy cần lên = tiến
            # Lái theo góc quẹo: gạt cần sang trái -> quẹo trái, gạt sang phải -> quẹo phải
            raw_x = xb.lx if abs(xb.lx) > abs(xb.rx) else xb.rx
            steer = expo(raw_x, self.steer_expo)

            # Turbo tăng tốc mượt mà khi bóp cò RT (> 0.25)
            limit = (self.speed_limit / 100.0) * (1.6 if xb.rt > 0.25 else 1.0)
            limit = min(0.80, limit)
            self.source = "XBOX"

            k_steer = 0.40  # 40% hệ số quẹo êm: chống văng, chống xoay vòng tròn đột ngột
            if abs(thr) > 0.05:
                # Khi xe đang chạy: bo cua mềm mại, bánh trong giảm nhẹ, bánh ngoài giữ đà tiến
                vl = thr * (1.0 - steer * k_steer)
                vr = thr * (1.0 + steer * k_steer)
            else:
                # Khi xe dừng tại chỗ: xoay góc nhẹ nhàng có kiểm soát
                spin_rate = 0.35
                vl = -steer * spin_rate
                vr = steer * spin_rate

            flags = ((FLAG_TURBO if xb.rt > 0.25 else 0)
                     | (FLAG_AUTO if self.auto_mode else 0)
                     | (FLAG_REV if thr < -0.05 else 0))
            return Command(CMD_DRIVE, _clamp100(vl * 100 * limit),
                           _clamp100(vr * 100 * limit), flags)

        ag = self.agent
        if ag is not None:
            if now < ag.deadline:
                self.source = "AGENT"
                return Command(CMD_DRIVE, ag.speed, ag.speed, FLAG_AUTO)
            self.agent = None                              # hết hạn: phanh một lần rồi nhàn rỗi
            self.source = "AGENT-TIMEOUT"
            return Command(CMD_BRAKE)

        self.source = "IDLE"
        return Command(CMD_DRIVE, 0, 0, FLAG_AUTO if self.auto_mode else 0)

    def status(self) -> dict:
        ag = self.agent
        now = time.monotonic()
        xb = self.xbox
        return {
            "source": self.source, "estop": self.estop_latched, "auto_mode": self.auto_mode,
            "speed_limit": self.speed_limit, "steer_expo": self.steer_expo,
            "stick": None if xb is None else {
                "lx": round(xb.lx, 2), "ly": round(xb.ly, 2),
                "rx": round(xb.rx, 2), "rt": round(xb.rt, 2)},
            "agent": None if ag is None else {
                "speed": ag.speed, "remaining_ms": round(max(0.0, ag.deadline - now) * 1000)},
            "agent_revs": self.agent_revs,
            "xbox_connected": bool(self.xbox and self.xbox.connected),
        }
