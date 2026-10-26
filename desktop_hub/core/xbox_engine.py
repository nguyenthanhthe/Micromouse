"""Đọc tay cầm Xbox 360 qua pygame-ce, ưu tiên SDL GameController API (map tên chuẩn).

Vùng chết 15 % tròn trên cần; LT/RT chuẩn hoá về 0..1. poll() gọi từ timer của GUI
(60 Hz) — không có luồng riêng nên không tranh chấp với Qt.
"""
from __future__ import annotations

import time
from dataclasses import dataclass, field

import pygame

try:  # pygame-ce >= 2.5: mapping theo tên, không phụ thuộc thứ tự trục thô
    from pygame import controller as _ctl

    HAS_CONTROLLER_API = True
except ImportError:  # pygame thường: fallback joystick thô
    _ctl = None
    HAS_CONTROLLER_API = False

BTN_NAMES = ("A", "B", "X", "Y", "LB", "RB", "BACK", "START", "GUIDE", "LS", "RS")


@dataclass(slots=True)
class XboxState:
    connected: bool = False
    name: str = ""
    lx: float = 0.0
    ly: float = 0.0
    rx: float = 0.0
    ry: float = 0.0
    lt: float = 0.0
    rt: float = 0.0
    buttons: dict = field(default_factory=dict)
    hat: tuple = (0, 0)
    ts: float = 0.0

    def stick_active(self, dz: float = 0.04) -> bool:
        return max(abs(self.lx), abs(self.ly), abs(self.rx), abs(self.ry)) > dz

    @property
    def active(self) -> bool:
        """Có bất kỳ input điều khiển nào (ngoài E-Stop) đang được chạm."""
        return (self.stick_active(0.04) or self.lt > 0.1 or self.rt > 0.1
                or any(self.buttons.get(k, False) for k in ("LS", "RS", "LB", "RB")))


def radial_deadzone(x: float, y: float, dz: float = 0.15) -> tuple[float, float]:
    """Vùng chết tròn + khôi phục biên độ (không nhảy bật khi rời mép vùng chết)."""
    r = (x * x + y * y) ** 0.5
    if r <= dz:
        return 0.0, 0.0
    k = (r - dz) / (r * (1.0 - dz))
    return x * k, y * k


def expo(v: float, e: float) -> float:
    """Đường cong mũ e: e>1 nhạy gần tâm (đ lái mịn), e=1 tuyến tính."""
    return v * abs(v) ** (e - 1.0) if v else 0.0


# Thứ tự nút của joystick thô trên XInput/SDL2: A B X Y BACK GUIDE START LS RS LB RB DPAD
_JOY_BTN = ("A", "B", "X", "Y", "BACK", "GUIDE", "START", "LS", "RS", "LB", "RB",
            "DPAD_UP", "DPAD_RIGHT", "DPAD_DOWN", "DPAD_LEFT")


class XboxEngine:
    def __init__(self, deadzone: float = 0.15) -> None:
        self.dz = deadzone
        self.state = XboxState()
        self._ctl_obj = None      # pygame.controller.Controller
        self._joy = None          # pygame.joystick.Joystick (fallback)
        pygame.init()             # cần video subsystem cho event.pump; không mở cửa sổ
        if HAS_CONTROLLER_API:
            _ctl.init()
        pygame.joystick.init()

    # ---- gắn / tháo tay cầm --------------------------------------------
    def _attach(self) -> bool:
        if self._ctl_obj is not None or self._joy is not None:
            return True
        if HAS_CONTROLLER_API and _ctl.is_controller(0):
            self._ctl_obj = _ctl.Controller(0)
            self.state.connected = True
            self.state.name = self._ctl_obj.name if hasattr(self._ctl_obj, "name") else "Xbox 360"
            return True
        if pygame.joystick.get_count() > 0:
            self._joy = pygame.joystick.Joystick(0)
            self._joy.init()
            self.state.connected = True
            self.state.name = self._joy.get_name()
            return True
        return False

    def _detach(self) -> None:
        self._ctl_obj = None
        self._joy = None
        self.state = XboxState(ts=time.monotonic())

    def _axis(self, idx: int) -> float:
        return self._joy.get_axis(idx) if self._joy else 0.0

    # ---- đọc một lần, gọi ~60 Hz ----------------------------------------
    def poll(self) -> XboxState:
        try:
            pygame.event.pump()
        except pygame.error:                  # headless/SDL chưa sẵn sàng: bỏ qua
            pass
        if not self._attach():
            if self.state.connected:
                self._detach()
            return self.state
        s = self.state
        s.ts = time.monotonic()
        if self._ctl_obj is not None:
            a = _ctl
            s.lx, s.ly = radial_deadzone(self._ctl_obj.get_axis(a.CONTROLLER_AXIS_LEFTX),
                                         self._ctl_obj.get_axis(a.CONTROLLER_AXIS_LEFTY), self.dz)
            s.rx, s.ry = radial_deadzone(self._ctl_obj.get_axis(a.CONTROLLER_AXIS_RIGHTX),
                                         self._ctl_obj.get_axis(a.CONTROLLER_AXIS_RIGHTY), self.dz)
            s.lt = self._ctl_obj.get_axis(a.CONTROLLER_AXIS_TRIGGERLEFT)
            s.rt = self._ctl_obj.get_axis(a.CONTROLLER_AXIS_TRIGGERRIGHT)
            b = _ctl
            for name, const in (("A", b.CONTROLLER_BUTTON_A), ("B", b.CONTROLLER_BUTTON_B),
                                ("X", b.CONTROLLER_BUTTON_X), ("Y", b.CONTROLLER_BUTTON_Y),
                                ("LB", b.CONTROLLER_BUTTON_LEFTSHOULDER),
                                ("RB", b.CONTROLLER_BUTTON_RIGHTSHOULDER),
                                ("BACK", b.CONTROLLER_BUTTON_BACK), ("START", b.CONTROLLER_BUTTON_START),
                                ("GUIDE", b.CONTROLLER_BUTTON_GUIDE),
                                ("LS", b.CONTROLLER_BUTTON_LEFTSTICK),
                                ("RS", b.CONTROLLER_BUTTON_RIGHTSTICK)):
                s.buttons[name] = self._ctl_obj.get_button(const)
            s.hat = (self._ctl_obj.get_button(b.CONTROLLER_BUTTON_DPAD_RIGHT)
                     - self._ctl_obj.get_button(b.CONTROLLER_BUTTON_DPAD_LEFT),
                     self._ctl_obj.get_button(b.CONTROLLER_BUTTON_DPAD_UP)
                     - self._ctl_obj.get_button(b.CONTROLLER_BUTTON_DPAD_DOWN))
        else:
            # SDL2 XInput joystick: trục 0..5 = LX LY RX RY LT RT (SDL >= 2.0.22)
            s.lx, s.ly = radial_deadzone(self._axis(0), self._axis(1), self.dz)
            s.rx, s.ry = radial_deadzone(self._axis(2), self._axis(3), self.dz)
            s.lt = max(0.0, (self._axis(4) + 1.0) / 2.0)
            s.rt = max(0.0, (self._axis(5) + 1.0) / 2.0)
            n = self._joy.get_numbuttons()
            s.buttons = {name: (i < n and self._joy.get_button(i))
                         for i, name in enumerate(_JOY_BTN)}
            if self._joy.get_numhats() > 0:
                s.hat = self._joy.get_hat(0)
        for name in BTN_NAMES:
            s.buttons.setdefault(name, False)
        return s
