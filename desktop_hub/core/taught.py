"""Nhận đường lái mẫu từ xe: các dòng $RP,i,n,x_mm,y_mm*CS do $REC,DUMP in ra.

BLE có thể mất dòng, nên mỗi dòng mang chỉ số và tổng số điểm; Hub xin lại từ
điểm thiếu đầu tiên đến khi đủ. Kết quả là file JSON cho gen_golden_path.py --taught.
"""
from __future__ import annotations

import json
import re
from functools import reduce
from operator import xor
from pathlib import Path

_RP = re.compile(r"^\$(RP,(\d+),(\d+),(-?\d+),(-?\d+))\*([0-9A-Fa-f]{2})$")
_DONE = re.compile(r"^\$(ACK,REC,DUMP,(\d+))\*([0-9A-Fa-f]{2})$")


def _csum_ok(body: str, cs: str) -> bool:
    return reduce(xor, body.encode("ascii"), 0) == int(cs, 16)


class TaughtCollector:
    def __init__(self) -> None:
        self.points: dict[int, tuple[int, int]] = {}
        self.total: int | None = None

    def reset(self) -> None:
        self.points.clear()
        self.total = None

    def feed(self, line: str) -> bool:
        """True nếu đây là dòng dữ liệu đường (không cần hiện lên log)."""
        m = _DONE.match(line)
        if m and _csum_ok(m[1], m[3]):
            self.total = int(m[2])         # dòng ACK vẫn hiện ở log như mọi ACK khác
            return False
        if not line.startswith("$RP,"):
            return False
        m = _RP.match(line)
        if m and _csum_ok(m[1], m[6]):
            self.total = int(m[3])
            self.points[int(m[2])] = (int(m[4]), int(m[5]))
        return True

    def missing(self) -> list[int]:
        return [] if self.total is None else [i for i in range(self.total) if i not in self.points]

    @property
    def complete(self) -> bool:
        return self.total is not None and not self.missing()

    def save(self, path: Path) -> None:
        pts = [list(self.points[i]) for i in range(self.total or 0)]
        path.write_text(json.dumps({"points_mm": pts}), encoding="utf-8")
