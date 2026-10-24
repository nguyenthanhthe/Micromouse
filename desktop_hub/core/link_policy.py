"""Chính sách luồng xuống BLE — thuần, không phụ thuộc Bleak/Qt (để unit-test được).

Ba yếu tố chống nghẽn buffer của module HM-10/AT-09:
  * DropTailSlot  — hàng đợi 1 ô: lệnh mới ghi đè lệnh cũ chưa kịp gửi, không bao giờ đầy.
  * RateLimiter   — tối đa 1 khung / 33.3 ms (30 Hz), khung nhàn rỗi heartbeat.
  * Backoff       — lộ trình thử lại 0.15 s -> 1.0 s (tăng theo cấp số nhân 1.4).
"""
from __future__ import annotations

import time
from dataclasses import dataclass


@dataclass(slots=True)
class Command:
    cmd: int
    speed_l: int = 0
    speed_r: int = 0
    flags: int = 0


class DropTailSlot:
    """Hàng đợi đơn ghi đè: submit() luôn thành công ngay, ô cũ bị thay."""

    __slots__ = ("_item", "_ms")

    def __init__(self) -> None:
        self._item: Command | None = None
        self._ms = 0.0

    def submit(self, cmd: Command, now: float | None = None) -> None:
        self._item = cmd
        self._ms = time.monotonic() if now is None else now

    def take(self, max_age_s: float = 0.25, now: float | None = None) -> Command | None:
        """Lấy lệnh mới nhất; quá max_age_s thì bỏ (lệnh cũ vô nghĩa với điều khiển trực tiếp)."""
        if self._item is None:
            return None
        t = time.monotonic() if now is None else now
        item, self._item = self._item, None
        return item if t - self._ms <= max_age_s else None

    @property
    def pending(self) -> bool:
        return self._item is not None


class RateLimiter:
    """Chốt tần suất ghi GATT: chu kỳ min_period_s, không tích luỹ (không burst)."""

    __slots__ = ("min_period_s", "_next_ok")

    def __init__(self, hz: float = 30.0) -> None:
        self.min_period_s = 1.0 / hz
        self._next_ok = 0.0

    def allow(self, now: float | None = None) -> bool:
        t = time.monotonic() if now is None else now
        if t >= self._next_ok:
            self._next_ok = t + self.min_period_s
            return True
        return False


class Backoff:
    """0.15 -> 0.21 -> 0.30 ... -> 1.0 s (giữ nguyên ở mức trần). reset() khi kết nối được."""

    __slots__ = ("base", "factor", "maximum", "_delay")

    def __init__(self, base: float = 0.15, factor: float = 1.4, maximum: float = 1.0) -> None:
        self.base, self.factor, self.maximum = base, factor, maximum
        self._delay = base

    def next_delay(self) -> float:
        d = self._delay
        self._delay = min(self._delay * self.factor, self.maximum)
        return d

    def reset(self) -> None:
        self._delay = self.base
