"""Bộ trọng tài an toàn: quyết định khung lệnh nào được xuống xe mỗi tick 30 Hz.

Thứ tự ưu tiên (cao -> thấp):
  1. E-Stop của người (nút B trên tay cầm, giữ chốt đến khi nhấn A) — cắt mọi lệnh Agent.
  2. Tay cầm đang chạm (cần analog / cò ga) — người lái trực tiếp.
  3. Lệnh drive của Agent (từ CLI/IPC) — chỉ sống trong duration, hết hạn tự phanh.
  4. Nhàn rỗi — heartbeat DRIVE 0,0 để nuôi failsafe 500 ms phía STM32.

Nút tay cầm (một nơi xử lý duy nhất, trình duyệt chỉ chuyển trạng thái):
  cần trái / cần phải  lái; xe đang ARMED/RECOVERY/FINISHED tự vào MANUAL
  B / A                E-STOP (chốt) / nhả
  Y                    ARMED <-> MANUAL (từ mọi trạng thái khác: về ARMED)
  START                chạy tự động (ARMED) / chạy tiếp (RECOVERY)
  X                    hiệu chuẩn gyro (ARMED)
  LB / RB / RT         trần tốc độ -5 % / +5 % / turbo
  BACK                 lái mẫu: bắt đầu ghi (ARMED) / lưu đường (MANUAL)

Nguồn tay cầm: pygame (đọc thẳng, chạy cả khi trình duyệt không được chọn)
thắng Web Gamepad API; trạng thái cũ hơn XBOX_STALE_S coi như đã rút tay cầm.

Thuần logic, không I/O: GUI và IPC chỉ nạp trạng thái vào, engine gọi tick().
"""
from __future__ import annotations

import logging
import time
from dataclasses import dataclass

from core.framing import CMD_BRAKE, CMD_DRIVE, FLAG_AUTO, FLAG_REV, FLAG_TURBO
from core.link_policy import Command
from core.xbox_engine import XboxState, expo

log = logging.getLogger("micromouse.arb")

XBOX_STALE_S = 0.5          # không có cập nhật mới hơn: coi như mất tay cầm (thả cần)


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
        self.run_requested = False
        self.calib_gyro_requested = False
        self.teach_requested = False
        self.input = "none"                   # pygame | web | gui | none: nguồn tay cầm đang dùng
        self._pygame_seen = 0.0               # lần cuối pygame thấy tay cầm
        self.xbox: XboxState | None = None
        self.agent: AgentCmd | None = None
        self.agent_revs = 0                   # số lệnh Agent đã nhận (để IPC trả về)
        self._prev_btn: dict = {}
        self._last_active_xbox: float = 0.0

    # ---- đầu vào (gọi từ luồng GUI / luồng IPC / WebSocket) -------------
    def set_xbox(self, st: XboxState | None, source: str = "pygame") -> None:
        """Nạp trạng thái tay cầm. Cùng một tay cầm đọc qua pygame và qua trình
        duyệt trước đây được xử lý HAI lần (nút Y đổi chế độ hai lần = như không
        bấm, cần lái nhảy giữa hai giá trị). Giờ chỉ một nguồn được dùng."""
        if st is None:
            self.xbox = None
            return
        now = time.monotonic()
        if source == "pygame" and st.connected:
            self._pygame_seen = now
        elif source == "web" and now - self._pygame_seen < XBOX_STALE_S:
            return                            # pygame đang đọc chính tay cầm này
        elif source == "keyboard":
            # Tay cầm thật (pygame/web) đang giữ cần thì ưu tiên tay cầm; không thì cho bàn phím WASD lái.
            if self.input in ("pygame", "web") and self.xbox is not None \
                    and self.xbox.connected and self._fresh(self.xbox, now) and self.xbox.active:
                return
        # Nếu gamepad gửi tới không connected, chỉ nhận nếu hiện tại chưa có gamepad connected nào
        if not st.connected and self.xbox is not None and self.xbox.connected \
                and self._fresh(self.xbox, now) and source != self.input:
            return
        if not st.connected and source == self.input:
            log.warning("tay cầm %s đã ngắt", source)
            self.input = "none"
        if st.connected and source != self.input:
            log.info("tay cầm: dùng nguồn %s (%s)", source, getattr(st, "name", ""))
            if self.input != "none":
                self._prev_btn = dict(st.buttons)  # đổi nguồn: nút đang giữ không thành cạnh giả
            self.input = source
        self.xbox = st

    @staticmethod
    def _fresh(xb, now: float) -> bool:
        ts = getattr(xb, "ts", 0.0)
        return not ts or now - ts < XBOX_STALE_S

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
        if not self.estop_latched:
            log.info("E-STOP chốt (nhấn A để nhả)")
        self.estop_latched = True
        self.agent = None

    def release(self) -> None:
        if self.estop_latched:
            log.info("E-STOP nhả")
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
        if xb is not None and xb.connected and not self._fresh(xb, time.monotonic()):
            xb = None                         # tay cầm im lặng: thả cần, không lái theo giá trị cũ
            if self.input != "none":
                log.warning("tay cầm %s im lặng > %.1f s: coi như đã rút", self.input, XBOX_STALE_S)
                self.input = "none"

        if xb is not None and xb.connected:
            for name, edge in self._edges(xb.buttons).items():
                if not edge:
                    continue
                if name == "B":              # E-Stop: ưu tiên tuyệt đối
                    self.estop()
                elif name == "A":             # A nhả phanh khẩn cấp
                    self.release()
                elif name == "BACK":          # lái mẫu: bắt đầu ghi / lưu đường
                    self.teach_requested = True
                elif name == "Y":             # ARMED <-> MANUAL, trạng thái khác -> ARMED
                    self.toggle_mode_requested = True
                elif name == "START":         # chạy tự động / chạy tiếp sau RECOVERY
                    self.run_requested = True
                elif name == "X":             # X nút Calibrate Gyro MPU-6050 trên vạch xuất phát
                    self.calib_gyro_requested = True
                elif name == "LB":            # Giảm tốc độ trần 10%
                    self.speed_limit = max(15, self.speed_limit - 10)
                elif name == "RB":            # Tăng tốc độ trần 10%
                    self.speed_limit = min(100, self.speed_limit + 10)

        if self.estop_latched:
            self.source = "E-STOP"
            return Command(CMD_BRAKE)

        if xb is not None and xb.connected and xb.active:
            # 1. Điều khiển manual: Ưu tiên cần PHẢI (Right Stick: ry, rx).
            #    Cần trái có ngưỡng chết 0.25 để triệt tiêu hoàn toàn rung nhiễu/drift (0.116).
            if abs(xb.ry) > 0.04:
                thr = -xb.ry
            elif abs(xb.ly) > 0.25:
                thr = -xb.ly
            else:
                thr = 0.0

            if abs(xb.rx) > 0.04:
                raw_x = xb.rx
            elif abs(xb.lx) > 0.25:
                raw_x = xb.lx
            else:
                raw_x = 0.0
            steer = expo(raw_x, self.steer_expo)

            # 2. Hỗ trợ song song 4 nút bấm điều hướng D-pad (hat: hat_x, hat_y)
            if hasattr(xb, "hat") and xb.hat and xb.hat != (0, 0):
                hat_x, hat_y = xb.hat
                if hat_y != 0 and abs(thr) < 0.1:
                    thr = float(hat_y)   # +1.0 tiến, -1.0 lùi
                if hat_x != 0 and abs(steer) < 0.1:
                    steer = float(hat_x) # +1.0 rẽ phải, -1.0 rẽ trái

            # Turbo tăng tốc mượt mà khi bóp cò RT (> 0.25) hoặc giữ Shift trên bàn phím WASD
            limit = (self.speed_limit / 100.0) * (1.6 if xb.rt > 0.25 else 1.0)
            limit = min(1.0, limit)
            self.source = "WASD" if self.input == "keyboard" else "XBOX"

            k_steer = 0.40  # 40% hệ số quẹo êm: chống văng, chống xoay vòng tròn đột ngột
            if abs(thr) > 0.05:
                # Khi xe đang chạy: bo cua mềm mại, bánh trong giảm nhẹ, bánh ngoài giữ đà tiến
                vl = thr * (1.0 + steer * k_steer)
                vr = thr * (1.0 - steer * k_steer)
            else:
                # Khi xe dừng tại chỗ: xoay góc nhẹ nhàng có kiểm soát
                spin_rate = 0.35
                vl = steer * spin_rate
                vr = -steer * spin_rate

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
                "rx": round(xb.rx, 2), "ry": round(xb.ry, 2), "rt": round(xb.rt, 2)},
            "agent": None if ag is None else {
                "speed": ag.speed, "remaining_ms": round(max(0.0, ag.deadline - now) * 1000)},
            "agent_revs": self.agent_revs,
            "xbox_connected": bool(self.xbox and self.xbox.connected) and self.input != "none",
            "input": self.input,
        }
