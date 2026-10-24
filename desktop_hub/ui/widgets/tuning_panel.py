"""Bảng tinh chỉnh: trần tốc độ, độ nhạy lái, PID + nút E-Stop / Hiệu chuẩn IMU."""
from __future__ import annotations

from PyQt6.QtCore import pyqtSignal
from PyQt6.QtWidgets import (QDoubleSpinBox, QFormLayout, QGroupBox, QHBoxLayout,
                             QPushButton, QSlider, QVBoxLayout, QWidget)

import config
from core.framing import KD_SCALE, KI_SCALE, KP_SCALE


def _slider_row(lo: float, hi: float, step: float, value: float) -> tuple[QWidget, QDoubleSpinBox]:
    """Một hàng: thanh trượt + hộp số đồng bộ hai chiều."""
    box = QSlider()
    box.setOrientation(0x01)  # Qt.Orientation.Horizontal
    n_steps = int(round((hi - lo) / step))
    box.setRange(0, n_steps)
    box.setValue(int(round((value - lo) / step)))
    decimals = 0 if step >= 1 else len(f"{step:.10f}".rstrip("0").split(".")[1])
    spin = QDoubleSpinBox()
    spin.setRange(lo, hi)
    spin.setSingleStep(step)
    spin.setDecimals(decimals)
    spin.setValue(value)

    def from_slider(i: int) -> None:
        spin.setValue(round(lo + i * step, decimals))

    def to_slider(v: float) -> None:
        box.setValue(int(round((v - lo) / step)))

    box.valueChanged.connect(from_slider)
    spin.valueChanged.connect(to_slider)
    row = QHBoxLayout()
    row.addWidget(box, 3)
    row.addWidget(spin, 1)
    wrap = QWidget()
    wrap.setLayout(row)
    wrap.spin = spin                      # gắn tham chiếu để đọc giá trị
    return wrap, spin


class TuningPanel(QWidget):
    tuning_changed = pyqtSignal(int, float)            # speed_limit %, steer expo
    pid_apply = pyqtSignal(float, float, float)        # kp, ki, kd
    estop = pyqtSignal()
    release = pyqtSignal()
    calib = pyqtSignal()

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self._updating = False
        lay = QVBoxLayout(self)

        drive = QGroupBox("Điều khiển")
        f1 = QFormLayout(drive)
        self.speed_row, self.speed_spin = _slider_row(0, 100, 1, config.DEFAULT_SPEED_LIMIT)
        self.expo_row, self.expo_spin = _slider_row(1.0, 4.0, 0.1, config.DEFAULT_STEER_EXPO)
        f1.addRow("Trần tốc độ (%)", self.speed_row)
        f1.addRow("Mũ lái (expo)", self.expo_row)
        lay.addWidget(drive)

        pid = QGroupBox("PID vòng tốc độ bánh xe")
        f2 = QFormLayout(pid)
        self.kp_row, self.kp_spin = _slider_row(0.0, 1.275, KP_SCALE, 0.045)
        self.ki_row, self.ki_spin = _slider_row(0.0, 12.75, KI_SCALE, 0.50)
        self.kd_row, self.kd_spin = _slider_row(0.0, 1.275, KD_SCALE, 0.0)
        f2.addRow("Kp (V·s/cm)", self.kp_row)
        f2.addRow("Ki (V/cm)", self.ki_row)
        f2.addRow("Kd (V·s²/cm)", self.kd_row)
        self.btn_pid = QPushButton("Nạp PID xuống STM32")
        self.btn_pid.setObjectName("btnApply")
        self.btn_pid.clicked.connect(self._apply_pid)
        f2.addRow(self.btn_pid)
        lay.addWidget(pid)

        safety = QGroupBox("An toàn")
        f3 = QHBoxLayout(safety)
        self.btn_estop = QPushButton("E-STOP")
        self.btn_estop.setObjectName("btnEstop")
        self.btn_estop.setToolTip("Phím tắt: Space — hoặc nút B trên tay cầm")
        self.btn_estop.clicked.connect(self.estop.emit)
        self.btn_release = QPushButton("Nhả phanh (A)")
        self.btn_release.setObjectName("btnRelease")
        self.btn_release.clicked.connect(self.release.emit)
        f3.addWidget(self.btn_estop)
        f3.addWidget(self.btn_release)
        lay.addWidget(safety)

        self.btn_calib = QPushButton("Hiệu chuẩn IMU (xe phải đang ARMED)")
        self.btn_calib.setObjectName("btnCalib")
        self.btn_calib.clicked.connect(self.calib.emit)
        lay.addWidget(self.btn_calib)
        lay.addStretch(1)

        self.speed_spin.valueChanged.connect(self._changed)
        self.expo_spin.valueChanged.connect(self._changed)

    def _changed(self) -> None:
        if self._updating:
            return
        self.tuning_changed.emit(int(self.speed_spin.value()), float(self.expo_spin.value()))

    def _apply_pid(self) -> None:
        self.pid_apply.emit(float(self.kp_spin.value()), float(self.ki_spin.value()),
                            float(self.kd_spin.value()))

    def reflect(self, speed_limit: int, steer_expo: float) -> None:
        """Đồng bộ từ giá trị arbitrator (ví dụ sau khi CLI set_speed)."""
        self._updating = True
        self.speed_spin.setValue(speed_limit)
        self.expo_spin.setValue(steer_expo)
        self._updating = False
