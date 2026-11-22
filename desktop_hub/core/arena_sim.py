"""Xe ảo chạy trong sa bàn chữ U thật của repo: `sim.arena` + `sim.rules`.

Khác với mock 16x16 cũ, mọi hình học lấy TRỰC TIẾP từ sim/ (layout JSON chính
thức 2026-10-12, vật lý từ sim.params, trọng tài từ sim.rules.Scorer):
  * khối 10x10 cm chặn đường (SAT depth, chạm khẽ <= 0.3 cm vẫn giữ khối trên vạch);
  * vùng "CẤM ĐI TẮT" chặn cứng;
  * bánh cán ra ngoài băng dính đen -> Scorer trừ điểm (không có tường ảo);
  * ToF đọc bằng sim.sensors.tof_readings đúng gá cảm biến trên PCB.
"""
from __future__ import annotations

import math
import sys
import threading
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from sim import arena as A                      # noqa: E402
from sim import params as P, rules, sensors     # noqa: E402
from sim.robot import Pose, body_corners, wheel_points  # noqa: E402

V_MAX_CMS = 40.0                # mirror BINLINK_DRIVE_MAX_CMS (firmware)
W_MAX_RADS = 3.0                # full differential steering
CM_PER_COUNT = 2 * math.pi * P.WHEEL_RADIUS / 840.0   # mirror robot_config.h
BLOCKERS_EXTRA = (P.FORBIDDEN,)  # vùng cấm chặn cứng như một khối lớn


class ArenaSim:
    """Một lượt chạy Run-2 trên sa bàn chính thức; luồng-an toàn đủ dùng."""

    def __init__(self, layout: A.Layout | None = None) -> None:
        self.layout = layout or A.Layout.official()
        self.blockers = tuple(ob.rect for ob in self.layout.obstacles()) + BLOCKERS_EXTRA
        self._lock = threading.Lock()
        self.trail: list[tuple[float, float]] = []
        self.reset()

    def set_layout(self, layout: A.Layout) -> None:
        """Cập nhật sa bàn đang dùng từ bản đồ động (chạy trên Hub)."""
        with self._lock:
            self.layout = layout
            self.blockers = tuple(ob.rect for ob in layout.obstacles()) + BLOCKERS_EXTRA
            self.scorer = rules.Scorer(layout)

    # ---- vòng đời -----------------------------------------------------------
    def reset(self) -> None:
        x, y, th = A.START
        self.pose = Pose(x, y, math.radians(th))
        self.scorer = rules.Scorer(self.layout)
        self.t = 0.0
        self.vl = self.vr = 0.0            # tốc độ bánh hiện tại, cm/s (quán tính)
        self.sl_t = self.sr_t = 0.0        # lệnh % mục tiêu từ khung DRIVE
        self.trail = [(x, y)]

    # ---- lệnh điều khiển (từ khung DRIVE 8 byte) ------------------------------
    def command(self, speed_l: int, speed_r: int, flags: int = 0) -> None:
        with self._lock:
            self.sl_t = float(max(-100, min(100, int(speed_l))))
            self.sr_t = float(max(-100, min(100, int(speed_r))))
            self.turbo = bool(flags & 0x01)

    # ---- vật lý một bước ------------------------------------------------------
    def step(self, dt: float) -> None:
        with self._lock:
            sl_t, sr_t = self.sl_t, self.sr_t
        vmax = V_MAX_CMS * (1.5 if getattr(self, "turbo", False) else 1.0)
        wl_t, wr_t = sl_t / 100.0 * vmax, sr_t / 100.0 * vmax
        k = min(1.0, dt / P.MOTOR_TAU)     # đáp ứng bậc một của N20 (sim.params)
        self.vl += (wl_t - self.vl) * k
        self.vr += (wr_t - self.vr) * k

        v = (self.vl + self.vr) * 0.5
        w = (self.vr - self.vl) / P.WHEEL_BASE
        pose = self.pose
        th_new = pose.th + w * dt
        nx = pose.x + v * math.cos(pose.th) * dt
        ny = pose.y + v * math.sin(pose.th) * dt

        # chặn xuyên khối: thử nguyên bản -> chỉ x -> chỉ y -> đứng yên
        if not self._blocked(nx, ny, th_new):
            pose.x, pose.y, pose.th = nx, ny, th_new
        elif not self._blocked(pose.x, ny, th_new):
            pose.y, pose.th = ny, th_new
        elif not self._blocked(nx, pose.y, th_new):
            pose.x, pose.th = nx, th_new
        else:
            pose.th = th_new
            self.vl = self.vr = 0.0        # đâm đứng: bánh bị chặn lại

        self.t += dt
        if len(self.trail) < 20000:
            self.trail.append((pose.x, pose.y))
        self.scorer.update(self.pose, self.t)

    def _blocked(self, x: float, y: float, th: float) -> bool:
        corners = body_corners(Pose(x, y, th))
        return any(_depth(corners, r) > 0.0 for r in self.blockers)

    # ---- đọc trạng thái -------------------------------------------------------
    def snapshot(self) -> dict:
        r = self.scorer.result()
        pose = self.pose
        return {
            "pose": {"x": round(pose.x, 2), "y": round(pose.y, 2),
                     "heading_deg": round(math.degrees(pose.th), 1)},
            "speed_cms": round((self.vl + self.vr) * 0.5, 1),
            "time_s": round(self.t, 2),
            "score": r,
            "layout": self.layout.name,
            "n_static": len(self.layout.static_obstacles),
            "random_placed": [ob.rect for ob in self.layout.random_obstacles],
        }

    def telemetry_fields(self, dt: float) -> dict:
        """Số liệu cho khung telemetry 15 byte (ToF thật từ sim.sensors)."""
        tof = sensors.tof_readings(self.pose, self.layout.obstacles())
        vals = [tof["L40"], tof["L10"], tof["R10"], tof["R40"]]
        el = max(-508, min(508, int(round(self.vl * dt / CM_PER_COUNT))))
        er = max(-508, min(508, int(round(self.vr * dt / CM_PER_COUNT))))
        v = (self.vl + self.vr) * 0.5
        frac = min(1.0, abs(v) / V_MAX_CMS)
        pitch = 1.2 * math.sin(2 * math.pi * 0.6 * self.t) * (0.3 + 0.7 * frac)
        roll = 2.2 * math.sin(2 * math.pi * 0.85 * self.t + 1.3) * frac
        st = 0x02 | (0x04 if getattr(self, "turbo", False) else 0)
        st |= (5 if frac > 0.02 else 0) << 4
        # Heading tương đối so với vạch xuất phát (khớp odom.th của firmware: 0 lúc xuất phát, + rẽ trái, - rẽ phải)
        yaw_rel = math.degrees(self.pose.th) - 90.0
        while yaw_rel > 180.0:
            yaw_rel -= 360.0
        while yaw_rel <= -180.0:
            yaw_rel += 360.0
        return {"pitch": pitch, "roll": roll, "yaw": yaw_rel,
                "enc_l": el, "enc_r": er,
                "tof": [max(3, min(255, int(round(d)))) for d in vals],
                "line_tape": sensors.line_sensors(self.pose),
                "vbat": 7.4, "status": st}


def _depth(corners, rect) -> float:
    """SAT depth của thân xe vào một khối (dùng helper của sim.rules)."""
    return rules._overlap_depth(corners, rect)


def wheel_points_world(sim: ArenaSim):
    return wheel_points(sim.pose)
