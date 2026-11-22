"""Cửa sổ chính: HUD tay cầm + đồ thị telemetry + bảng tinh chỉnh, phong cách Dark Cyberpunk."""
from __future__ import annotations

from pathlib import Path

from PyQt6.QtCore import Qt, QTimer
from PyQt6.QtGui import QKeySequence, QShortcut
from PyQt6.QtWidgets import (QFrame, QGridLayout, QHBoxLayout, QLabel, QMainWindow,
                             QProgressBar, QPushButton, QVBoxLayout, QWidget)

import config
from core.ble_engine import BleEngine
from core.xbox_engine import BTN_NAMES, XboxState, XboxEngine
from ui.widgets.arena_view import arena_panel
from ui.widgets.telemetry_plot import TelemetryPlot
from ui.widgets.tuning_panel import TuningPanel
from ui.widgets.virtual_controls import KeyboardDriver, VirtualJoystick, throttle_slider
from ui.widgets.xbox_hud import XboxHud

QSS = """
QMainWindow, QWidget { background: #0a0e17; color: #c8e6ff; font-family: 'Consolas'; font-size: 12px; }
QGroupBox { border: 1px solid #1e3448; border-radius: 6px; margin-top: 10px;
            font-weight: bold; color: #00e5ff; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; }
QSlider { min-height: 18px; }
QSlider::groove:horizontal { height: 4px; background: #16202e; }
QSlider::handle:horizontal { width: 12px; margin: -6px 0; border-radius: 5px; background: #00e5ff; }
QDoubleSpinBox { background: #0d1520; border: 1px solid #1e3448; border-radius: 4px; padding: 2px; }
QPushButton { background: #101a28; border: 1px solid #1e3448; border-radius: 5px; padding: 6px 10px; }
QPushButton:hover { border-color: #00e5ff; color: #eaffff; }
QPushButton#btnEstop { background: #2b0713; border: 2px solid #ff2b4d; color: #ff5d78;
                       font-size: 16px; font-weight: bold; padding: 12px; }
QPushButton#btnEstop:hover { background: #4a0a1e; }
QPushButton#btnRelease { background: #0a2418; border: 2px solid #00ff66; color: #7dffb0;
                         font-weight: bold; padding: 12px; }
QProgressBar { background: #0d1520; border: 1px solid #1e3448; border-radius: 4px; text-align: center; }
QProgressBar::chunk { background: #00e5ff; }
QLabel#hudTitle { color: #00e5ff; font-size: 15px; font-weight: bold; letter-spacing: 2px; }
QLabel#hwGuardBanner { background: #991B1B; color: #FFFFFF; border: 2px solid #EF4444;
                       border-radius: 6px; font-size: 13px; font-weight: bold; padding: 8px 12px; }
QLabel#estopBanner { background: #4a0a1e; color: #ff5d78; border: 2px solid #ff2b4d;
                     font-size: 18px; font-weight: bold; padding: 8px; }
"""

STATE_COLOR = {"connected": "#00ff66", "connecting": "#ffb400",
               "scanning": "#ffb400", "init": "#8090a8"}


class MainWindow(QMainWindow):
    def __init__(self, engine: BleEngine) -> None:
        super().__init__()
        self.engine = engine
        self.xbox = XboxEngine(config.XBOX_DEADZONE)
        self.kbd = KeyboardDriver()
        self.setWindowTitle("TEAM 16 · UET — MICROMOUSE COMMAND HUB" +
                            ("  [SIM SA BÀN CHỮ U]" if engine.mock else ""))
        self.setStyleSheet(QSS)

        root = QWidget()
        grid = QGridLayout(root)
        grid.setContentsMargins(8, 8, 8, 8)
        grid.setSpacing(8)

        hw_guard = QLabel("⚠ CẢNH BÁO PHẦN CỨNG: Không làm hỏng phần cứng cho tới hôm thi — Bản độc quyền Team 16 · UET")
        hw_guard.setObjectName("hwGuardBanner")
        hw_guard.setAlignment(Qt.AlignmentFlag.AlignCenter)
        grid.addWidget(hw_guard, 0, 0, 1, 3)

        # ---- cột trái: HUD + trạng thái ----
        left = QVBoxLayout()
        title = QLabel("XBOX 360 · NEON HUD")
        title.setObjectName("hudTitle")
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        left.addWidget(title)
        self.hud = XboxHud()
        left.addWidget(self.hud)

        self.lbl_link = QLabel("BLE: init")
        self.lbl_link.setStyleSheet("font-weight: bold;")
        self.bar_vbat = QProgressBar()
        self.bar_vbat.setRange(60, 84)             # 2S LiPo 6.0 - 8.4 V
        self.bar_vbat.setValue(0)
        self.lbl_tlm = QLabel("telemetry: —")
        self.lbl_fsm = QLabel("FSM: —   failsafe: —   auto: —")
        self.lbl_link_stats = QLabel("tx — · rx — · seq — · RSSI —")
        self.lbl_arb = QLabel("nguồn lệnh: IDLE")
        for w in (self.lbl_tlm, self.lbl_fsm, self.lbl_link_stats, self.lbl_arb):
            w.setStyleSheet("color:#7f9cc0;")
        left.addWidget(self.lbl_link)
        left.addWidget(QLabel("VBAT (2S):"))
        left.addWidget(self.bar_vbat)
        left.addWidget(self.lbl_fsm)
        left.addWidget(self.lbl_tlm)
        left.addWidget(self.lbl_link_stats)
        left.addWidget(self.lbl_arb)

        # ---- bộ ghi hộp đen CSV ----
        self.btn_record = QPushButton("🔴 Record")
        self.btn_record.setObjectName("btnRecord")
        self.btn_record.clicked.connect(self._toggle_record)
        self.lbl_rec = QLabel("recorder: idle")
        self.lbl_rec.setStyleSheet("color:#7f9cc0;")
        left.addWidget(self.btn_record)
        left.addWidget(self.lbl_rec)

        self.estop_banner = QLabel("⚠ E-STOP ĐANG KÉO PHANH — nhấn R hoặc nút Nhả phanh")
        self.estop_banner.setObjectName("estopBanner")
        self.estop_banner.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.estop_banner.hide()
        left.addWidget(self.estop_banner)

        # ---- cột giữa: sa bàn chữ U + đồ thị ----
        center = QVBoxLayout()
        arena_box, self.arena_view = arena_panel(engine.sim)
        center.addWidget(arena_box)
        self.plot = TelemetryPlot()
        center.addWidget(self._frame(self.plot), 2)

        # ---- cột phải: tinh chỉnh + điều khiển ảo ----
        right = QVBoxLayout()
        self.tuning = TuningPanel()
        right.addWidget(self.tuning)
        self.joy = VirtualJoystick()
        right.addWidget(self.joy)
        self.throttle_row, self.throttle_sl = throttle_slider()
        right.addWidget(self.throttle_row)

        grid.addLayout(left, 1, 0)
        grid.addLayout(center, 1, 1)
        grid.addLayout(right, 1, 2)
        grid.setColumnStretch(0, 0)
        grid.setColumnStretch(1, 1)
        grid.setColumnStretch(2, 0)
        self.setCentralWidget(root)

        # ---- nối tín hiệu ----
        self.tuning.tuning_changed.connect(self._on_tuning)
        self.tuning.pid_apply.connect(self.engine.send_pid)
        self.tuning.estop.connect(self.engine.arb.estop)
        self.tuning.release.connect(self.engine.arb.release)
        self.tuning.calib.connect(self.engine.send_calib)
        QShortcut(QKeySequence(Qt.Key.Key_Space), self, activated=self.engine.arb.estop)

        # ---- timer ----
        self._t_input = QTimer(self, interval=1000 // config.XBOX_POLL_HZ)
        self._t_input.timeout.connect(self._poll_input)
        self._t_input.start()
        self._t_ui = QTimer(self, interval=16)          # ~60 FPS
        self._t_ui.timeout.connect(self._refresh)
        self._t_ui.start()
        self._poll_input()

    @staticmethod
    def _frame(w: QWidget) -> QFrame:
        f = QFrame()
        f.setFrameShape(QFrame.Shape.StyledPanel)
        lay = QVBoxLayout(f)
        lay.setContentsMargins(0, 0, 0, 0)
        lay.addWidget(w)
        return f

    # ---- chu kỳ ------------------------------------------------------------
    def keyPressEvent(self, e) -> None:
        if not self.kbd.press(e.key()):
            if e.key() == Qt.Key.Key_R:            # nhả phanh E-Stop
                self.engine.arb.release()
            else:
                super().keyPressEvent(e)

    def keyReleaseEvent(self, e) -> None:
        if not self.kbd.release(e.key()):
            super().keyReleaseEvent(e)

    def _virtual_state(self) -> XboxState:
        """Trạng thái tổng hợp bàn phím + joystick ảo khi chưa có tay cầm."""
        ly_k, rx_k, k_act = self.kbd.state()
        j_steer, j_thr = self.joy.value()          # throttle dương = tiến
        scale = self.throttle_sl.value() / 100.0
        ly = max(-1.0, min(1.0, ly_k - j_thr)) * scale
        rx = max(-1.0, min(1.0, rx_k + j_steer))
        # active là property của XboxState, stick_active tự phát hiện ly/rx
        return XboxState(connected=True, name="Bàn phím / Joystick ảo",
                         ly=ly, rx=rx,
                         buttons={n: False for n in BTN_NAMES})

    def _poll_input(self) -> None:
        st = self.xbox.poll()
        src = "pygame"
        if not st.connected:
            st, src = self._virtual_state(), "gui"
        self.engine.arb.set_xbox(st, source=src)
        self.hud.set_state(st)

    def _toggle_record(self) -> None:
        if self.engine.logger.status()["recording"]:
            self.engine.record_stop()
        else:
            self.engine.record_start()

    def _on_tuning(self, speed_limit: int, steer_expo: float) -> None:
        self.engine.arb.set_tuning(speed_limit=speed_limit, steer_expo=steer_expo)

    def _refresh(self) -> None:
        s = self.engine.status_dict()
        ble, tlm, arb = s["ble"], s["telemetry"], s["arbitrator"]

        color = STATE_COLOR.get(ble["state"], "#8090a8")
        self.lbl_link.setText(f"BLE: {ble['state'].upper()}  {ble['address']}")
        self.lbl_link.setStyleSheet(f"font-weight: bold; color: {color};")

        if tlm is not None:
            self.bar_vbat.setValue(int(tlm["vbat_v"] * 10))
            self.bar_vbat.setStyleSheet(
                f"QProgressBar::chunk {{ background: {'#00ff66' if tlm['vbat_v'] > 7.0 else '#ffb400' if tlm['vbat_v'] > 6.6 else '#ff2b4d'}; }}")
            self.lbl_fsm.setText(
                f"FSM: {tlm['state']}   failsafe: {'CÓ' if tlm['failsafe'] else 'không'}"
                f"   auto: {'BẬT' if tlm['auto_mode'] else 'tắt'}")
            self.lbl_tlm.setText(
                f"pitch {tlm['pitch_deg']:+6.1f}°  roll {tlm['roll_deg']:+6.1f}°  "
                f"tof {tlm['tof_cm']} cm  tuổi {ble['telemetry_age_ms']} ms")
            if self.engine.telemetry is not None:
                self.plot.push(self.engine.telemetry)
        else:
            self.lbl_tlm.setText("telemetry: —")

        self.lbl_link_stats.setText(
            f"tx {ble['tx_frames']} (rớt {ble['tx_dropped']}) · rx {ble['rx_frames']} "
            f"(crc err {ble['rx_crc_errors']}) · mất ↑{ble['up_lost']} ↓{ble['dn_lost']} "
            f"· lệnh ok {ble['mode']['ok']}/lặp {ble['mode']['retries']}/hết giờ {ble['mode']['timeouts']} "
            f"· seq {ble['seq']} · RSSI {ble['rssi'] or '—'} dBm · nối lại {ble['reconnects']} lần")
        self.lbl_arb.setText(f"nguồn lệnh: {arb['source']}  ·  trần {arb['speed_limit']}%")
        self.estop_banner.setVisible(arb["estop"])
        rec = s["recorder"]
        if rec["recording"]:
            self.btn_record.setText("⏹ Stop Recording")
            self.lbl_rec.setText(f"🔴 {Path(rec['file']).name} · "
                                 f"{rec['rows']} gói · {rec['elapsed_s']}s")
        else:
            self.btn_record.setText("🔴 Record")
            self.lbl_rec.setText("recorder: idle"
                                 + (f" (đã ghi {rec['rows']} gói)" if rec["rows"] else ""))
        self.arena_view.refresh()
        self.plot.redraw()

    def closeEvent(self, e) -> None:
        self.engine.stop()
        super().closeEvent(e)
