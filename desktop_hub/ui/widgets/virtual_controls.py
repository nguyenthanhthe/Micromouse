"""Điều khiển thay thế khi chưa có tay cầm: KeyboardDriver (thuần) + Joystick ảo.

Bàn phím: W/S hoặc ↑/↓ = ga tiến/lùi 50 %, A/D hoặc ←/→ = lái,
Space = E-Stop (bắt bởi main_window), R = nhả phanh.
Joystick ảo: kéo chuột trong vòng tròn, thả tay tự về 0.
"""
from __future__ import annotations

import math

from PyQt6.QtCore import QPointF, QRectF, Qt
from PyQt6.QtGui import QBrush, QColor, QPainter, QPen, QRadialGradient
from PyQt6.QtWidgets import QLabel, QSlider, QVBoxLayout, QWidget

# ---- KeyboardDriver: thuần, unit-test được ---------------------------------
# key name -> vai trò; main_window map Qt.Key -> tên qua .name ( ví dụ 'W', 'UP')
KEY_ROLES = {
    "W": "thr+", "UP": "thr+",
    "S": "thr-", "DOWN": "thr-",
    "A": "st-", "LEFT": "st-",
    "D": "st+", "RIGHT": "st+",
}
DRIVE_PCT = 0.5                 # mỗi phím ga/lái 50 % theo đề bài


class KeyboardDriver:
    def __init__(self) -> None:
        self._held: set[str] = set()

    def key_name(self, key) -> str | None:
        """Qt.Key -> 'W'/'UP'/... (None nếu không thuộc bản đồ phím)."""
        name = (key.name or "").removeprefix("Key_").upper()
        return name if name in KEY_ROLES else None

    def press(self, key) -> bool:
        name = self.key_name(key)
        if name:
            self._held.add(name)
        return name is not None

    def release(self, key) -> None:
        name = self.key_name(key)
        if name:
            self._held.discard(name)

    def state(self) -> tuple[float, float, bool]:
        """(ly, rx, active) theo quy ước tay cầm: ly âm = tiến, rx dương = phải."""
        roles = {KEY_ROLES[k] for k in self._held}
        ly = DRIVE_PCT * (("thr-" in roles) - ("thr+" in roles))
        rx = DRIVE_PCT * (("st+" in roles) - ("st-" in roles))
        return ly, rx, bool(roles)


# ---- VirtualJoystick: kéo chuột --------------------------------------------
class VirtualJoystick(QWidget):
    """Trả (steer, throttle) với throttle dương = tiến (đẩy cần lên)."""

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self._x = 0.0                        # -1..1 (phải dương)
        self._y = 0.0                        # -1..1 (lên dương = tiến)
        self.setMinimumSize(150, 150)

    def value(self) -> tuple[float, float]:
        return self._x, self._y

    def _set_from_event(self, e) -> None:
        cx, cy = self.width() / 2, self.height() / 2
        r = min(cx, cy) - 14
        dx, dy = e.position().x() - cx, e.position().y() - cy
        d = math.hypot(dx, dy)
        if d > r:
            dx, dy = dx / d * r, dy / d * r
        self._x = round(dx / r, 3)
        self._y = round(-dy / r, 3)          # trục màn hình đảo dấu: lên = tiến
        self.update()

    def mousePressEvent(self, e) -> None:
        self._set_from_event(e)

    def mouseMoveEvent(self, e) -> None:
        if e.buttons() & Qt.MouseButton.LeftButton:
            self._set_from_event(e)

    def mouseReleaseEvent(self, _e) -> None:
        self._x = self._y = 0.0              # thả tay: cần tự về 0
        self.update()

    def paintEvent(self, _e) -> None:
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        cx, cy = self.width() / 2, self.height() / 2
        r = min(cx, cy) - 14
        p.setPen(QPen(QColor(38, 52, 78), 1))
        p.setBrush(QColor(14, 19, 30))
        p.drawEllipse(QPointF(cx, cy), r, r)
        p.setPen(QPen(QColor(30, 40, 60), 1, Qt.PenStyle.DotLine))
        p.drawEllipse(QPointF(cx, cy), r * 0.5, r * 0.5)
        hx, hy = cx + self._x * r, cy - self._y * r
        grad = QRadialGradient(QPointF(hx, hy), 14)
        grad.setColorAt(0.0, QColor(0, 229, 255, 230))
        grad.setColorAt(1.0, QColor(0, 229, 255, 0))
        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(QBrush(grad))
        p.drawEllipse(QPointF(hx, hy), 14, 14)
        p.setPen(QPen(QColor(120, 145, 180), 8))
        p.drawText(QRectF(0, self.height() - 18, self.width(), 16),
                   Qt.AlignmentFlag.AlignCenter, "JOYSTICK ẢO (kéo chuột)")
        p.end()


def throttle_slider(initial: int = 100) -> tuple[QWidget, QSlider]:
    """Thanh trượt 'Trần ga ảo (%)' — nhân với độ nghiêng cần joystick."""
    wrap = QWidget()
    lay = QVBoxLayout(wrap)
    lay.setContentsMargins(0, 0, 0, 0)
    lbl = QLabel("Trần ga ảo: 100 %")
    sl = QSlider()
    sl.setOrientation(Qt.Orientation.Horizontal)
    sl.setRange(10, 100)
    sl.setValue(initial)
    sl.valueChanged.connect(lambda v: lbl.setText(f"Trần ga ảo: {v} %"))
    lay.addWidget(lbl)
    lay.addWidget(sl)
    return wrap, sl
