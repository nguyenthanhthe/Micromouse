"""Mircomouse ground-station link protocol - the PC side of firmware/xe/bluetooth.c.

NMEA-style ASCII over the BLE HM-10 (9600 8N1), one sentence per line:

    $<TAG>[,<field>...]*<CS>\\n     CS = XOR of the bytes between '$' and '*', 2 hex digits

'#' lines are free text. Single bytes (W/A/S/D, '?', ...) are manual-drive keys.
Full description: docs/TELEMETRY_PROTOCOL.md. Shared by live_telemetry.py,
gamepad_controller.py, hardware_bringup.py, link_selftest.py and the stm32
MCP server, so every tool decodes the stream the same way.
"""

from __future__ import annotations

import time
from dataclasses import dataclass, field
from functools import reduce
from operator import xor
from typing import Callable, Optional

# Field names, in wire order. Keep in step with send_telemetry() / loop_stats()
# in firmware/xe/may_trang_thai.c.
T_FIELDS = (
    "t_ms", "state", "x_mm", "y_mm", "th_cdeg", "tl_mms", "tr_mms", "vl_mms", "vr_mms",
    "s_mm", "xte_mm", "tof0", "tof1", "tof2", "tof3", "line_l", "line_r", "guard",
)
L_FIELDS = (
    "t_ms", "max_us", "avg_us", "over_budget", "overruns", "bus_pm", "tof_hz",
    "i2c_err", "vbat_mv", "tx_drop", "tlm_hz",
)
O_FIELDS = ("sensor", "x_mm", "y_mm")

STATES = {0: "ARMED", 1: "START_DELAY", 2: "RUN", 3: "RECOVERY", 4: "FINISHED", 5: "MANUAL", 6: "CALIBRATE"}
GUARD_STATES = {
    0: "CLEAR", 1: "LINE_PENDING", 2: "LINE_BRAKE", 3: "LINE_BACKOFF", 4: "LINE_PIVOT",
    5: "LINE_GAVE_UP", 6: "TOF_HALT", 7: "TOF_BACKOFF", 8: "TOF_GAVE_UP",
}
TOF_NONE = 65535
LOOP_BUDGET_US = 350


def checksum(body: str) -> int:
    return reduce(xor, body.encode("ascii", "replace"), 0)


def frame(body: str) -> bytes:
    """'SET,KP,0.05' -> b'$SET,KP,0.05*42\\n'."""
    body = body.lstrip("$")
    return f"${body}*{checksum(body):02X}\n".encode("ascii")


def normalize_command(text: str) -> str:
    """Accept '$SET,KP,0.05', 'set kp 0.05' or 'SET KP 0.05' -> 'SET,KP,0.05'."""
    text = text.strip().lstrip("$")
    if "*" in text:
        text = text.split("*", 1)[0]
    # Commands, parameter names and CAL targets are all case-insensitive on the
    # robot; upper-case gives one canonical spelling in logs. Numbers are unaffected.
    return ",".join(p.upper() for p in text.replace(",", " ").split() if p)


@dataclass
class Sentence:
    tag: str
    fields: list[str]
    checksum_ok: bool
    raw: str
    values: dict = field(default_factory=dict)   # decoded fields for known tags


def parse(line: str) -> Optional[Sentence]:
    """Parse one '$' line; None for '#' text or anything that is not a sentence."""
    line = line.strip()
    if not line.startswith("$"):
        return None
    body, star, cs = line[1:].partition("*")
    ok = bool(star) and len(cs) == 2 and all(c in "0123456789abcdefABCDEF" for c in cs) \
        and int(cs, 16) == checksum(body)
    parts = body.split(",")
    s = Sentence(tag=parts[0], fields=parts[1:], checksum_ok=ok, raw=line)
    if ok:
        s.values = _decode(s.tag, s.fields)
    return s


def _ints(names, fields) -> dict:
    if len(fields) < len(names):
        return {}
    try:
        return {n: int(v) for n, v in zip(names, fields)}
    except ValueError:
        return {}


def _decode(tag: str, fields: list[str]) -> dict:
    if tag == "T":
        v = _ints(T_FIELDS, fields)
        if v:
            v["state_name"] = STATES.get(v["state"], str(v["state"]))
            v["guard_name"] = GUARD_STATES.get(v["guard"], str(v["guard"]))
            v["th_deg"] = v["th_cdeg"] / 100.0
            v["tof"] = [v[f"tof{i}"] for i in range(4)]
        return v
    if tag == "L":
        return _ints(L_FIELDS, fields)
    if tag == "O":
        return _ints(O_FIELDS, fields)
    if tag == "P" and len(fields) >= 2:
        try:
            return {"name": fields[0], "value": float(fields[1])}
        except ValueError:
            return {}
    if tag in ("ACK", "NAK") and fields:
        return {"cmd": fields[0], "args": fields[1:]}
    return {}


class Link:
    """Synchronous line reader + command helper on top of a pyserial port."""

    def __init__(self, ser, on_line: Optional[Callable[[str], None]] = None):
        self.ser = ser
        self.on_line = on_line
        self.bad_checksums = 0
        self.sentences = 0
        self._partial = b""

    def readline(self, timeout: float = 1.0) -> Optional[str]:
        deadline = time.monotonic() + timeout
        while True:
            nl = self._partial.find(b"\n")
            if nl >= 0:
                raw, self._partial = self._partial[:nl], self._partial[nl + 1:]
                line = raw.decode("utf-8", "replace").strip()
                if line.startswith("$"):
                    self.sentences += 1
                    s = parse(line)
                    if s is not None and not s.checksum_ok:
                        self.bad_checksums += 1
                if self.on_line:
                    self.on_line(line)
                return line
            if time.monotonic() >= deadline:
                return None
            chunk = self.ser.read(self.ser.in_waiting or 1)
            if chunk:
                self._partial += chunk

    def send_raw(self, data: bytes) -> None:
        self.ser.write(data)
        self.ser.flush()

    def send(self, command: str) -> None:
        self.send_raw(frame(normalize_command(command)))

    def command(self, command: str, timeout: float = 1.5) -> tuple[Optional[Sentence], list[str]]:
        """Send a command and wait for its $ACK/$NAK; also returns every line seen meanwhile."""
        body = normalize_command(command)
        name = body.split(",", 1)[0]
        self.send_raw(frame(body))
        seen: list[str] = []
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            line = self.readline(max(0.0, deadline - time.monotonic()))
            if line is None:
                break
            seen.append(line)
            s = parse(line)
            if s and s.checksum_ok and s.tag in ("ACK", "NAK") and s.values.get("cmd") == name:
                return s, seen
        return None, seen

    def wait_for(self, tag: str, timeout: float = 1.0) -> Optional[Sentence]:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            line = self.readline(max(0.0, deadline - time.monotonic()))
            if line is None:
                return None
            s = parse(line)
            if s and s.checksum_ok and s.tag == tag and s.values:
                return s
        return None
