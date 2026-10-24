"""Widget vẽ tay cầm Xbox 360 với hiệu ứng Neon theo thời gian thực (QPainter thuần)."""
from __future__ import annotations

from PyQt6.QtCore import QPointF, QRectF, Qt
from PyQt6.QtGui import QBrush, QColor, QPainter, QPen, QRadialGradient
from PyQt6.QtWidgets import QWidget

from core.xbox_engine import XboxState

BG = QColor(10, 14, 23)
BODY = QColor(18, 24, 38)
EDGE = QColor(38, 52, 78)
NEUTRAL = QColor(46, 62, 92)
TXT = QColor(120, 145, 180)

A_C, B_C, X_C, Y_C = "#00ff66", "#ff2b4d", "#3a8dff", "#ffb400"
CYAN, MAGENTA = "#00e5ff", "#ff2bd6"


class XboxHud(QWidget):
    """Chỉ cần set_state(xbox_state) rồi QWidget tự vẽ lại ở nhịp timer của main window."""

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self.state = XboxState()
        self.setMinimumSize(460, 340)
        self.setMouseTracking(False)

    def set_state(self, st: XboxState) -> None:
        self.state = st if st is not None else XboxState()
        self.update()

    # ---- primitive ---------------------------------------------------------
    @staticmethod
    def _glow(p: QPainter, x: float, y: float, r: float, color: QColor, on: bool) -> None:
        """Vòng tròn phát sáng: mờ khi tắt, rực khi bật."""
        base = QColor(color) if on else QColor(NEUTRAL)
        grad = QRadialGradient(QPointF(x, y), r)
        c0 = QColor(base)
        c0.setAlpha(230 if on else 90)
        c1 = QColor(base)
        c1.setAlpha(0)
        grad.setColorAt(0.0, c0)
        grad.setColorAt(0.55, c1)
        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(QBrush(grad))
        if on:                                   # quầng sáng lan ra ngoài
            halo = QColor(base)
            halo.setAlpha(70)
            p.setBrush(halo)
            p.drawEllipse(QPointF(x, y), r * 1.7, r * 1.7)
            p.setBrush(QBrush(grad))
        p.drawEllipse(QPointF(x, y), r, r)
        p.setPen(QPen(EDGE, 1))
        p.setBrush(Qt.BrushStyle.NoBrush)
        p.drawEllipse(QPointF(x, y), r, r)

    def _stick(self, p: QPainter, cx: float, cy: float, ax: float, ay: float, label: str) -> None:
        r = 34.0
        p.setPen(QPen(EDGE, 1))
        p.setBrush(QColor(14, 19, 30))
        p.drawEllipse(QPointF(cx, cy), r, r)
        p.setPen(QPen(QColor(30, 40, 60), 1, Qt.PenStyle.DotLine))
        p.drawEllipse(QPointF(cx, cy), r * 0.55, r * 0.55)
        kx, ky = cx + ax * (r - 12), cy + ay * (r - 12)
        moving = abs(ax) > 0.02 or abs(ay) > 0.02
        self._glow(p, kx, ky, 11.0, QColor(CYAN if not moving else MAGENTA), True)
        p.setPen(QPen(TXT, 9))
        p.drawText(QRectF(cx - r, cy + r + 4, 2 * r, 16), Qt.AlignmentFlag.AlignCenter, label)

    def _button(self, p: QPainter, x: float, y: float, label: str, color: str, on: bool) -> None:
        self._glow(p, x, y, 12.0, QColor(color), on)
        p.setPen(QPen(QColor("#eaffff") if on else TXT, 8))
        p.drawText(QRectF(x - 12, y - 9, 24, 18), Qt.AlignmentFlag.AlignCenter, label)

    # ---- toàn bộ thân tay cầm ----------------------------------------------
    def paintEvent(self, _e) -> None:
        st = self.state
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        w, h = float(self.width()), float(self.height())
        sx, sy = w / 460.0, h / 340.0
        p.scale(sx, sy)
        btn = st.buttons

        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(BG)
        p.drawRect(QRectF(0, 0, 460, 340))

        # thân tay cầm
        p.setPen(QPen(EDGE, 2))
        p.setBrush(BODY)
        p.drawRoundedRect(QRectF(40, 56, 380, 250), 58, 58)

        # cò LT / RT (thanh dọc phía trên)
        for x0, val, name in ((70, st.lt, "LT"), (344, st.rt, "RT")):
            bh = 46 * min(1.0, max(0.0, val))
            p.setPen(QPen(EDGE, 1))
            p.setBrush(QColor(14, 19, 30))
            p.drawRoundedRect(QRectF(x0, 20, 46, 46), 8, 8)
            p.setPen(Qt.PenStyle.NoPen)
            p.setBrush(QColor(MAGENTA) if bh > 2 else QColor(40, 52, 72))
            p.drawRoundedRect(QRectF(x0 + 3, 63 - bh, 40, bh), 5, 5)
            p.setPen(QPen(TXT, 9))
            p.drawText(QRectF(x0, 70, 46, 14), Qt.AlignmentFlag.AlignCenter, name)

        # vai LB / RB
        for x0, on, name in ((70, btn.get("LB", False), "LB"), (324, btn.get("RB", False), "RB")):
            p.setPen(QPen(EDGE, 1))
            p.setBrush(QColor(CYAN) if on else QColor(24, 32, 48))
            p.drawRoundedRect(QRectF(x0, 100, 66, 16), 8, 8)
            p.setPen(QPen(QColor("#eaffff") if on else TXT, 8))
            p.drawText(QRectF(x0, 100, 66, 16), Qt.AlignmentFlag.AlignCenter, name)

        # D-pad trái
        dx, dy = 128, 160
        hat = st.hat if st.connected else (0, 0)
        for (ox, oy, on) in ((0, -22, hat[1] > 0), (0, 22, hat[1] < 0),
                             (-22, 0, hat[0] < 0), (22, 0, hat[0] > 0)):
            p.setPen(Qt.PenStyle.NoPen)
            p.setBrush(QColor(CYAN) if on else QColor(28, 38, 56))
            p.drawRoundedRect(QRectF(dx + ox - 9, dy + oy - 9, 18, 18), 4, 4)
        p.setPen(QPen(EDGE, 1))
        p.setBrush(Qt.BrushStyle.NoBrush)
        p.drawEllipse(QPointF(dx, dy), 26, 26)

        # cụm ABXY phải
        bx, by, R = 332, 160, 24
        self._button(p, bx, by - R, "Y", Y_C, btn.get("Y", False))
        self._button(p, bx - R, by, "X", X_C, btn.get("X", False))
        self._button(p, bx + R, by, "B", B_C, btn.get("B", False))
        self._button(p, bx, by + R, "A", A_C, btn.get("A", False))

        # Guide + Back + Start
        self._glow(p, 230, 118, 16.0, QColor(CYAN), btn.get("GUIDE", False))
        p.setPen(QPen("#eaffff" if btn.get("GUIDE", False) else TXT, 9))
        p.drawText(QRectF(222, 110, 16, 16), Qt.AlignmentFlag.AlignCenter, "✦")
        for x0, name, on in ((178, "⧉", btn.get("BACK", False)), (266, "▶", btn.get("START", False))):
            p.setPen(QPen(EDGE, 1))
            p.setBrush(QColor(CYAN) if on else QColor(24, 32, 48))
            p.drawRoundedRect(QRectF(x0, 112, 20, 14), 4, 4)
            p.setPen(QPen(QColor("#eaffff") if on else TXT, 8))
            p.drawText(QRectF(x0, 111, 20, 14), Qt.AlignmentFlag.AlignCenter, name)

        # hai cần analog
        self._stick(p, 128, 250, st.lx if st.connected else 0.0,
                    st.ly if st.connected else 0.0, "L")
        self._stick(p, 332, 250, st.rx if st.connected else 0.0,
                    st.ry if st.connected else 0.0, "R")

        # trạng thái kết nối
        p.setPen(QPen(QColor(A_C) if st.connected else QColor(B_C), 10))
        p.drawText(QRectF(40, 318, 380, 18), Qt.AlignmentFlag.AlignCenter,
                   st.name if st.connected else "— chưa gắn tay cầm Xbox 360 —")
        p.end()
