"""Đồ thị Pitch/Roll + thanh xung encoder (pyqtgraph, nền tối, vẽ lại 60 FPS)."""
from __future__ import annotations

from collections import deque

import pyqtgraph as pg
from PyQt6.QtCore import Qt

from core.framing import Telemetry

NEON_C = "#00e5ff"   # pitch
NEON_M = "#ff2bd6"   # roll
NEON_G = "#00ff66"   # encoder trái
NEON_Y = "#ffb400"   # encoder phải
N_POINTS = 600       # ~30 s ở 20 Hz


class TelemetryPlot(pg.GraphicsLayoutWidget):
    def __init__(self, parent=None) -> None:
        super().__init__(parent, background="#0a0e17")
        self.setAntialiasing(True)
        pg.setConfigOptions(downsample=True, clipToView=True)

        self._pitch = deque(maxlen=N_POINTS)
        self._roll = deque(maxlen=N_POINTS)
        self._ts = deque(maxlen=N_POINTS)
        self._last_ts = 0.0

        p1 = self.addPlot(row=0, col=0, title="MPU-6050 Pitch / Roll (°)")
        p1.showGrid(x=True, y=True, alpha=0.15)
        p1.addLegend(offset=(8, 8), labelTextSize="8pt")
        p1.setLabel("left", "góc", units="°")
        self.cur_pitch = p1.plot(pen=pg.mkPen(NEON_C, width=2), name="Pitch")
        self.cur_roll = p1.plot(pen=pg.mkPen(NEON_M, width=2), name="Roll")

        p2 = self.addPlot(row=1, col=0, title="Encoder (xung / 50 ms)  •  VBAT")
        p2.showGrid(x=True, y=True, alpha=0.15)
        self.bars = pg.BarGraphItem(x=[0, 1], height=[0, 0], width=0.55,
                                    brush=[pg.mkBrush(NEON_G), pg.mkBrush(NEON_Y)])
        p2.addItem(self.bars)
        p2.getAxis("bottom").setTicks([[(0, "ENC L"), (1, "ENC R")]])
        p2.setRange(yRange=[-127, 127], padding=0.05)
        self.txt_vbat = pg.TextItem("", anchor=(1, 0), color="#eaffff")
        self.txt_vbat.setPos(1.6, 120)
        p2.addItem(self.txt_vbat)
        p2.setXRange(-0.6, 2.4)

    def push(self, t: Telemetry) -> None:
        """Gọi mỗi khi có gói telemetry mới (20 Hz từ xe)."""
        if t.ts == self._last_ts:
            return
        self._last_ts = t.ts
        self._ts.append(t.ts)
        self._pitch.append(t.pitch_deg)
        self._roll.append(t.roll_deg)
        self.bars.setOpts(height=[t.enc_l, t.enc_r])
        vb = f"{t.vbat_v:.1f} V"
        color = NEON_G if t.vbat_v > 7.0 else (NEON_Y if t.vbat_v > 6.6 else "#ff2b4d")
        self.txt_vbat.setText(vb, color=color)

    def redraw(self) -> None:
        """Gọi ở nhịp 60 FPS của GUI — chỉ set dữ liệu mới, không tính lại gì khác."""
        if self._ts:
            xs = [i for i in range(len(self._ts))]
            self.cur_pitch.setData(xs, list(self._pitch))
            self.cur_roll.setData(xs, list(self._roll))
