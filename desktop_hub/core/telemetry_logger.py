"""Flight CSV Recorder — hộp đen ghi telemetry 20 Hz ra CSV.

start() tạo desktop_hub/logs/flight_YYYYMMDD_HHMMSS.csv (hoặc thư mục chỉ định),
mỗi gói telemetry hợp lệ ghi một dòng; thread nào gọi ghi cũng được (engine
gọi từ luồng BLE, GUI chỉ start/stop).
"""
from __future__ import annotations

import csv
import tempfile
import threading
import time
from pathlib import Path

from core.framing import Telemetry

COLUMNS = ("timestamp, pitch, roll, enc_l, enc_r, tof0, tof1, tof2, tof3, vbat, "
           "speed_l, speed_r, flags, fsm_state").replace(" ", "").split(",")


class FlightCSVRecorder:
    # Chỉ cho phép ghi log vào thư mục logs/ của hub hoặc thư mục temp hệ thống.
    _ALLOWED_ROOTS = (Path(__file__).resolve().parents[1],
                      Path(tempfile.gettempdir()).resolve())

    def __init__(self, log_dir: Path | str | None = None) -> None:
        if log_dir is None:
            d = Path(__file__).resolve().parents[1] / "logs"
        else:
            d = Path(log_dir).resolve()
            if ".." in Path(log_dir).parts or not any(
                    d == root or d.is_relative_to(root) for root in self._ALLOWED_ROOTS):
                raise ValueError(f"log_dir phải nằm trong {self._ALLOWED_ROOTS}")
        self.log_dir = d
        self._lock = threading.Lock()
        self._fh = None
        self._wr = None
        self._path: Path | None = None
        self._rows = 0
        self._t0 = 0.0

    # ---- vòng đời -----------------------------------------------------------
    def start(self) -> Path:
        with self._lock:
            if self._fh is not None:
                return self._path                      # đang ghi rồi
            self.log_dir.mkdir(parents=True, exist_ok=True)
            self._path = self.log_dir / f"flight_{time.strftime('%Y%m%d_%H%M%S')}.csv"
            self._fh = self._path.open("w", newline="", encoding="utf-8")
            self._wr = csv.writer(self._fh)
            self._wr.writerow(COLUMNS)
            self._fh.flush()                           # header hiện diện ngay cả khi app chết
            self._rows = 0
            self._t0 = time.monotonic()
            return self._path

    def stop(self) -> None:
        with self._lock:
            fh, self._fh, self._wr = self._fh, None, None
            if fh is not None:
                fh.flush()
                fh.close()

    def write(self, t: Telemetry, speed_l: int, speed_r: int, flags: int,
              fsm_state: str) -> None:
        """Ghi một dòng từ gói telemetry + lệnh điều khiển gần nhất của hub."""
        with self._lock:
            if self._wr is None:
                return
            self._wr.writerow([
                f"{t.ts:.3f}", f"{t.pitch_deg:.1f}", f"{t.roll_deg:.1f}",
                t.enc_l, t.enc_r, t.tof0_cm, t.tof1_cm, t.tof2_cm, t.tof3_cm,
                f"{t.vbat_v:.1f}", speed_l, speed_r, flags, fsm_state,
            ])
            self._rows += 1
            if self._rows % 100 == 0:                  # đề phòng mất điện / rớt app
                self._fh.flush()

    # ---- trạng thái -----------------------------------------------------------
    def status(self) -> dict:
        with self._lock:
            return {
                "recording": self._fh is not None,
                "file": str(self._path) if self._path else None,
                "rows": self._rows,
                "elapsed_s": round(time.monotonic() - self._t0, 1) if self._fh else 0.0,
            }
