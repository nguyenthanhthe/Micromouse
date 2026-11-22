"""Chính sách luồng xuống BLE — thuần, không phụ thuộc Bleak/Qt (để unit-test được).

Ba yếu tố chống nghẽn buffer của module HM-10/AT-09:
  * DropTailSlot  — hàng đợi 1 ô: lệnh mới ghi đè lệnh cũ chưa kịp gửi, không bao giờ đầy.
  * RateLimiter   — tối đa 1 khung / 33.3 ms (30 Hz), khung nhàn rỗi heartbeat.
  * Backoff       — lộ trình thử lại 0.15 s -> 1.0 s (tăng theo cấp số nhân 1.4).
Và một kênh tin cậy cho lệnh đổi trạng thái:
  * ModeChannel   — RUN/ARM/MANUAL/RESUME/CAL_GYRO xếp hàng FIFO, gửi lại cùng
                    token mỗi RETRY_S đến khi telemetry trả ACK (hoặc hết TIMEOUT_S).
"""
from __future__ import annotations

import random
import time
from collections import deque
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


@dataclass(slots=True)
class ModeRequest:
    req: int
    arg: int
    token: int
    name: str
    t0: float = 0.0
    last_tx: float | None = None
    tries: int = 0


class ModeChannel:
    """Lệnh MODE không bao giờ mất: FIFO + gửi lại cùng token đến khi xe ACK.

    Xe (bluetooth.c) chạy mỗi token đúng một lần, nên gửi lại bao nhiêu lần cũng
    không thể khởi động hai lượt chạy. Kết quả (ok / refused / timeout) đi vào
    `results` để Hub in ra chip log.
    """

    RETRY_S = 0.15         # > 1 chu kỳ telemetry 10 Hz: chờ ACK rồi mới gửi lại
    TIMEOUT_S = 3.0

    def __init__(self, cmd_mode: int, seed_token: int | None = None, on_done=None) -> None:
        self.cmd_mode = cmd_mode
        self.on_done = on_done                # on_done(tên, "ok"|"refused"|"timeout")
        # Token khởi đầu ngẫu nhiên: Hub khởi động lại không trùng token xe còn nhớ.
        self._token = seed_token if seed_token is not None else random.randint(1, 127)
        self._last_ack_token = 0
        self._q: deque[ModeRequest] = deque()
        self.cur: ModeRequest | None = None
        self.results: deque[tuple[str, str, int, float]] = deque(maxlen=50)
        self.ok = self.refused = self.timeouts = self.retries = 0

    def _next_token(self) -> int:
        while True:
            self._token = self._token % 127 + 1
            if self._token != self._last_ack_token:   # trùng ACK cũ thì xe sẽ coi là bản lặp
                return self._token

    def request(self, req: int, arg: int = 0xFF, name: str = "") -> None:
        self._q.append(ModeRequest(req, arg & 0xFF, 0, name or str(req)))

    def due(self, now: float) -> Command | None:
        """Khung MODE cần gửi ở tick này (None: chưa đến lúc gửi lại / không có gì)."""
        if self.cur is None:
            if not self._q:
                return None
            self.cur = self._q.popleft()
            self.cur.t0 = now
            self.cur.token = self._next_token()   # cấp lúc gửi: tránh trùng ACK mới nhất
        cur = self.cur
        if now - cur.t0 > self.TIMEOUT_S:
            self.timeouts += 1
            self._finish(cur, "timeout", now)
            return self.due(now)
        if cur.last_tx is not None and now - cur.last_tx < self.RETRY_S:
            return None
        if cur.tries:
            self.retries += 1
        cur.last_tx = now
        cur.tries += 1
        return Command(self.cmd_mode, cur.req, cur.token, cur.arg)

    def on_ack(self, ack: int, now: float) -> tuple[str, str] | None:
        """Gọi với byte AK của mỗi khung telemetry; trả (tên, kết quả) khi một lệnh xong."""
        token = ack & 0x7F
        self._last_ack_token = token
        cur = self.cur
        if cur is None or token != cur.token:
            return None
        verdict = "refused" if ack & 0x80 else "ok"
        if verdict == "ok":
            self.ok += 1
        else:
            self.refused += 1
        self._finish(cur, verdict, now)
        return cur.name, verdict

    def cancel_all(self, verdict: str, now: float) -> None:
        """Bỏ mọi lệnh đang chờ: lệnh không được chạy muộn sau khi lý do chặn nó hết."""
        for req in ([self.cur] if self.cur is not None else []) + list(self._q):
            self._finish(req, verdict, now)
        self._q.clear()

    def _finish(self, cur: ModeRequest, verdict: str, now: float) -> None:
        self.results.append((cur.name, verdict, cur.tries, now - cur.t0))
        self.cur = None
        if self.on_done is not None:
            self.on_done(cur.name, verdict)

    @property
    def pending(self) -> int:
        return len(self._q) + (self.cur is not None)

    def status(self) -> dict:
        return {"pending": self.pending, "ok": self.ok, "refused": self.refused,
                "timeouts": self.timeouts, "retries": self.retries,
                "current": None if self.cur is None else self.cur.name}
