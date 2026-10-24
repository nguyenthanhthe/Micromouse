"""Widget sa bàn chữ U 180x120 cm — đọc hình học TRỰC TIẾP từ sim/arena.py và
layouts/official_2026-10-12.json. Vẽ: 5 tấm sàn 60x60, vùng "CẤM ĐI TẮT", băng
dính đen mép lan, vạch xuất phát/đích, vạch chia phần tím, 17 khối tĩnh + khối
ngẫu nhiên, xe (thân + bánh + hướng) theo toạ độ cm thật, bảng điểm theo
sim.rules.Scorer. Pull-model: refresh() đọc snapshot của ArenaSim.
"""
from __future__ import annotations

import math

from PyQt6.QtCore import QPointF, QRectF, Qt
from PyQt6.QtGui import QBrush, QColor, QFont, QPainter, QPen, QPolygonF
from PyQt6.QtWidgets import QHBoxLayout, QLabel, QPushButton, QVBoxLayout, QWidget

from core.arena_sim import ArenaSim
from sim import arena as A
from sim import params as P
from sim.robot import Pose, body_corners, wheel_points

FLOOR = QColor(246, 244, 238)
FORBIDDEN_BG = QColor(120, 30, 30, 90)
TAPE = QColor(10, 10, 12)
PART_LINE = QColor("#b44bff")
START_LINE = QColor("#00c853")
GOAL_LINE = QColor("#ffc400")
CUBE_STATIC = QColor("#ff6d1f")
CUBE_RANDOM = QColor("#ff2bd6")
CAR_BODY = QColor("#00e5ff")
CAR_EDGE = QColor("#00606e")
BG = QColor(10, 14, 23)
SCORE_TXT = QColor("#eaffff")

# khung nhìn: mép trên mép dưới cho khoảng chạy/vào vị trí dưới y=0
_X0, _X1 = -10.0, 190.0
_Y0, _Y1 = -45.0, 125.0


class ArenaView(QWidget):
    def __init__(self, sim: ArenaSim | None = None, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self.sim = sim
        self.layout = A.Layout.official()      # đọc thẳng JSON chính thức
        self.state: dict | None = None
        self.setMinimumSize(640, 560)

    # ---- API ------------------------------------------------------------------
    def refresh(self) -> None:
        """Gọi ở nhịp timer GUI: kéo snapshot mới nhất của xe ảo."""
        if self.sim is not None:
            self.state = self.sim.snapshot()
        self.update()

    def reset_run(self) -> None:
        if self.sim is not None:
            self.sim.reset()
        self.refresh()

    # ---- hệ toạ độ --------------------------------------------------------------
    def _scale(self) -> float:
        return min((self.width() - 24) / (_X1 - _X0), (self.height() - 90) / (_Y1 - _Y0))

    def _sx(self, x: float, s: float, ox: float) -> float:
        return ox + (x - _X0) * s

    def _sy(self, y: float, s: float, oy: float) -> float:
        return oy + (_Y1 - y) * s           # y cm hướng lên -> màn hình hướng xuống

    # ---- vẽ ---------------------------------------------------------------------
    def paintEvent(self, _e) -> None:
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        p.fillRect(self.rect(), BG)
        s = self._scale()
        ox, oy = self._origin(s)
        X, Y = lambda x: self._sx(x, s, ox), lambda y: self._sy(y, s, oy)

        # 5 tấm sàn 60x60
        p.setPen(QPen(QColor(180, 175, 165), 1))
        p.setBrush(QBrush(FLOOR))
        for ty in (0.0, 60.0):
            for tx in (0.0, 60.0, 120.0):
                if (tx, ty) == (60.0, 0.0):
                    continue                       # chỗ vùng cấm, vẽ riêng
                p.drawRect(QRectF(X(tx), Y(ty + 60.0), 60 * s, 60 * s))

        # vùng cấm "CẤM ĐI TẮT"
        fx0, fy0, fx1, fy1 = P.FORBIDDEN
        p.setBrush(QBrush(FORBIDDEN_BG))
        p.setPen(QPen(QColor(255, 60, 60), 2, Qt.PenStyle.DashLine))
        p.drawRect(QRectF(X(fx0), Y(fy1), (fx1 - fx0) * s, (fy1 - fy0) * s))
        p.setPen(QPen(QColor("#ff5d5d"), 10))
        p.drawText(QRectF(X(fx0), Y(fy0) - 30 * s, (fx1 - fx0) * s, 60 * s),
                   Qt.AlignmentFlag.AlignCenter, "CẤM ĐI TẮT")

        # băng dính đen mép lan (vẽ đè, ngoài mép trong)
        p.setPen(QPen(TAPE, max(2.0, P.TAPE_WIDTH * s)))
        for (ax, ay), (bx, by) in A.tape_walls():
            p.drawLine(QPointF(X(ax), Y(ay)), QPointF(X(bx), Y(by)))
        # hai cạnh đáy có băng dính ngoài khoảng cửa xuất phát/đích
        p.drawLine(QPointF(X(0.0), Y(0.0)), QPointF(X(A.START_OPENING[0]), Y(0.0)))
        p.drawLine(QPointF(X(A.START_OPENING[1]), Y(0.0)), QPointF(X(A.GOAL_OPENING[0]), Y(0.0)))
        p.drawLine(QPointF(X(A.GOAL_OPENING[1]), Y(0.0)), QPointF(X(A.ARENA_W), Y(0.0)))

        # vạch xuất phát / đích
        p.setPen(QPen(START_LINE, 3))
        p.drawLine(QPointF(X(A.START_OPENING[0]), Y(0.0)), QPointF(X(A.START_OPENING[1]), Y(0.0)))
        p.setPen(QPen(GOAL_LINE, 3))
        p.drawLine(QPointF(X(A.GOAL_OPENING[0]), Y(0.0)), QPointF(X(A.GOAL_OPENING[1]), Y(0.0)))
        p.setPen(QPen(START_LINE, 9))
        p.drawText(QRectF(X(5), Y(0.0) + 4, 60 * s, 16), Qt.AlignmentFlag.AlignLeft, "START")
        p.setPen(QPen(GOAL_LINE, 9))
        p.drawText(QRectF(X(125), Y(0.0) + 4, 60 * s, 16), Qt.AlignmentFlag.AlignLeft, "GOAL")

        # 24 vạch chia phần (tím): 6/ô thẳng + tia góc
        p.setPen(QPen(PART_LINE, 1, Qt.PenStyle.DashLine))
        for (ax, ay), (bx, by) in A.part_lines():
            p.drawLine(QPointF(X(ax), Y(ay)), QPointF(X(bx), Y(by)))

        # 17 khối tĩnh + khối ngẫu nhiên
        for ob in self.layout.obstacles(include_random=True):
            x0, y0, x1, y1 = ob.rect
            color = CUBE_RANDOM if ob.kind == "random" else CUBE_STATIC
            p.setPen(QPen(QColor(60, 30, 0), 1))
            p.setBrush(QBrush(color))
            p.drawRect(QRectF(X(x0), Y(y1), (x1 - x0) * s, (y1 - y0) * s))
        p.setPen(QPen(QColor("#8a5a2a"), 8))
        p.drawText(QRectF(X(0), Y(_Y1) - 14, self.width(), 12),
                   Qt.AlignmentFlag.AlignLeft,
                   f"{len(self.layout.static_obstacles)} khối tĩnh 10×10 cm (cam) "
                   f"+ {len(self.layout.random_obstacles)} khối ngẫu nhiên (hồng)")

        # xe: trail, thân, bánh, hướng
        if self.state is not None:
            if self.sim is not None and len(self.sim.trail) > 1:
                p.setPen(QPen(QColor(0, 229, 255, 70), 1))
                pts = [QPointF(X(x), Y(y)) for x, y in self.sim.trail[-4000:]]
                p.drawPolyline(QPolygonF(pts))
            pose = Pose(self.state["pose"]["x"], self.state["pose"]["y"],
                        math.radians(self.state["pose"]["heading_deg"]))
            corners = body_corners(pose)
            poly = QPolygonF([QPointF(X(x), Y(y)) for x, y in corners])
            p.setPen(QPen(CAR_EDGE, 1.5))
            p.setBrush(QBrush(CAR_BODY))
            p.drawPolygon(poly)
            p.setBrush(QBrush(QColor("#0a2a30")))
            for wx, wy in wheel_points(pose):
                p.drawEllipse(QPointF(X(wx), Y(wy)), max(1.5, 0.9 * s), max(1.5, 0.9 * s))
            hx = pose.x + math.cos(pose.th) * (P.BODY_FRONT + 3.0)
            hy = pose.y + math.sin(pose.th) * (P.BODY_FRONT + 3.0)
            p.setPen(QPen(QColor("#00ff66"), 2))
            p.drawLine(QPointF(X(pose.x), Y(pose.y)), QPointF(X(hx), Y(hy)))

        self._score_panel(p)
        p.end()

    def _origin(self, s: float) -> tuple[float, float]:
        ox = (self.width() - (_X1 - _X0) * s) / 2
        oy = 20.0
        return ox, oy

    # ---- bảng điểm theo sim.rules -----------------------------------------------
    def _score_panel(self, p: QPainter) -> None:
        r = (self.state or {}).get("score")
        box_w = 240.0
        rect = QRectF(self.width() - box_w - 8, 8, box_w, 210 if r else 60)
        p.setPen(QPen(QColor(38, 52, 78), 1))
        p.setBrush(QColor(10, 18, 28, 230))
        p.drawRoundedRect(rect, 6, 6)
        f = QFont("Consolas", 9)
        p.setFont(f)

        if r is None:
            p.setPen(QPen(QColor("#7f9cc0"), 9))
            p.drawText(rect.adjusted(8, 6, -8, -6), Qt.AlignmentFlag.AlignCenter,
                       "— chưa có sim (--mock/--sim) —")
            return

        y = rect.top() + 14
        def line(txt: str, color: QColor = SCORE_TXT, bold: bool = False) -> None:
            nonlocal y
            p.setPen(QPen(color, 9 if not bold else 10))
            if bold:
                f.setBold(True)
                p.setFont(f)
            p.drawText(QRectF(rect.left() + 10, y, box_w - 20, 15),
                       Qt.AlignmentFlag.AlignLeft, txt)
            f.setBold(False)
            p.setFont(f)
            y += 15

        st = self.state["pose"]
        line(f"XE ({st['x']:.0f}, {st['y']:.0f}) cm  {st['heading_deg']:.0f}°  "
             f"t={self.state['time_s']:.1f}s", QColor("#7f9cc0"))
        line(f"TỔNG ĐIỂM: {r['score']:.1f}", QColor("#00ff66"), bold=True)
        line(f"vật cản: +{r['cubes']:.0f} ({r['cubes_passed']}/{r['n_cubes']} khối)")
        line(f"về đích: +{r['goal']:.0f}   thưởng tốc độ: +{r['speed']:.1f}")
        line(f"chạy sạch: +{r['clean']:.0f}   phần>{r['parts_cleared']}/24", QColor("#b44bff"))
        bad = QColor("#ff5d78")
        line(f"lỗi: cán vạch ×{r['wheel_faults']} (-{P.PEN_WHEEL_OUT * r['wheel_faults']:.0f}) "
             f"· đổ khối ×{r['displaced']} (-{P.PEN_DISPLACE * r['displaced']:.0f})", bad)
        line(f"chỉnh xe ×{r['adjusts']} (-{P.PEN_ADJUST * r['adjusts']:.0f})"
             + ("  ● VỀ ĐÍCH" if r["finished"] else "")
             + ("  ● RA KHỎI MAP" if r.get("finished") is False and r["adjusts"] else ""), bad)
        for ev in r["events"][-2:]:
            line(ev, QColor("#ffb400"))


def arena_panel(sim: ArenaSim | None, parent: QWidget | None = None) -> tuple[QWidget, ArenaView]:
    """GroupBox hoàn chỉnh: tiêu đề + nút Reset Run + khung sa bàn."""
    box = QWidget(parent)
    lay = QVBoxLayout(box)
    lay.setContentsMargins(0, 0, 0, 0)
    head = QHBoxLayout()
    title = QLabel("SA BÀN CHỮ U 180×120 CM (5 tấm 60×60) — luật 12/10/2026")
    title.setStyleSheet("color:#00e5ff; font-weight:bold;")
    btn = QPushButton("Reset Run")
    btn.setObjectName("btnClear")
    head.addWidget(title)
    head.addStretch(1)
    head.addWidget(btn)
    lay.addLayout(head)
    view = ArenaView(sim)
    lay.addWidget(view)
    btn.clicked.connect(view.reset_run)
    return box, view
