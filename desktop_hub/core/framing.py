"""Giao thức đóng gói nhị phân giữa Hub và STM32 (đối xứng với firmware/xe/bluetooth.c).

Downlink 8 byte  @30 Hz:  [AA 55 | CMD SL SR FLAGS SEQ | CRC8]   CRC8 trên 5 byte CMD..SEQ
Uplink   20 byte @10 Hz:  [55 AA | PH PH RL RL EL ER T0 T1 T2 T3 VB ST YW YW TS AK LO | CRC8]
                          CRC8 trên 17 byte dữ liệu. CRC-8 poly 0x07, init 0x00.
                          TS = bộ đếm khung uplink (hở số = mất gói uplink),
                          AK = token MODE vừa xử lý (bit7 = bị từ chối),
                          LO = số khung downlink xe đếm là mất (đếm vòng 0..255),
                          EL/ER = xung trong 100 ms, đơn vị ENC_SCALE xung.

Lệnh MODE (CMD 6): SL = MODE_*, SR = token 1..127, FLAGS = tham số. Hub lặp lại
cùng token đến khi thấy AK trả về; xe chạy mỗi token đúng một lần.

Thanh ghi SPEED_L/SPEED_R/FLAGS được tái dùng làm 3 byte dữ liệu cho SET_PID:
    raw_kp = round(kp / 0.005), raw_ki = round(ki / 0.05), raw_kd = round(kd / 0.005)
"""
from __future__ import annotations

import struct
import time
from dataclasses import dataclass, field

# ---- Downlink ----
DN_SYNC = b"\xAA\x55"
DN_LEN = 8
CMD_DRIVE, CMD_BRAKE, CMD_SET_SPEED, CMD_CALIB_IMU, CMD_SET_PID, CMD_MODE = 1, 2, 3, 4, 5, 6
MODE_RUN, MODE_ARM, MODE_MANUAL, MODE_RESUME, MODE_CAL_GYRO = 1, 2, 3, 4, 5
MODE_NAMES = {MODE_RUN: "RUN", MODE_ARM: "ARM", MODE_MANUAL: "MANUAL",
              MODE_RESUME: "RESUME", MODE_CAL_GYRO: "CAL_GYRO"}
ACK_REFUSED = 0x80
FLAG_TURBO, FLAG_AUTO, FLAG_REV = 0x01, 0x02, 0x04

# ---- Uplink ----
UP_SYNC = b"\x55\xAA"
UP_LEN = 20
LINE_SYNC = b"\x55\xAB"
LINE_LEN = 10
LINE_LEFT_TAPE = 0x01
LINE_RIGHT_TAPE = 0x02
LINE_GUARD_ARMED = 0x04
LINE_GUARD_ACTIVE = 0x08
LINE_RIGHT_OFF = 0x10
SEQ_RESYNC = 64          # nhảy số >= 64 là xe/hub khởi động lại, không tính là mất gói
ENC_SCALE = 4            # BINLINK_ENC_SCALE: int8 ±127 ứng với 60 cm/s
ST_FAILSAFE, ST_LINK, ST_AUTO, ST_VBAT_LOW, ST_BTN_SW3 = 0x01, 0x02, 0x04, 0x08, 0x80
FSM_STATES = ("ARMED", "START_DELAY", "RUN", "RECOVERY", "FINISHED", "MANUAL", "CALIBRATE")

# ---- Thang đo SET_PID (khớm params KP/KI/KD bên firmware) ----
KP_SCALE, KI_SCALE, KD_SCALE = 0.005, 0.05, 0.005

_UP_BODY = struct.Struct(">hhbbBBBBBBhBBB")  # pitch, roll, enc_l, enc_r, tof0..3, vbat, status, yaw, tseq, ack, dn_lost = 17 byte
_LINE_BODY = struct.Struct(">HHHB")          # left_raw, right_raw, threshold, flags = 7 byte


def crc8(data: bytes, crc: int = 0) -> int:
    """CRC-8 poly 0x07 (CRC-8/ATM-CCITT): '123456789' -> 0xF4."""
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def _s8(v: int) -> int:
    return max(-128, min(127, int(v)))


def build_command(cmd: int, speed_l: int = 0, speed_r: int = 0, flags: int = 0, seq: int = 0) -> bytes:
    """Đóng khung lệnh 8 byte. Chỉ DRIVE mới là tốc độ ±100 %; lệnh khác mang byte
    thô (token MODE 1..127, hệ số PID 0..255), kẹp ở đây sẽ làm hỏng giá trị."""
    sl, sr = int(speed_l), int(speed_r)
    if cmd == CMD_DRIVE:
        sl = max(-100, min(100, sl))
        sr = max(-100, min(100, sr))
    body = bytes((cmd, sl & 0xFF, sr & 0xFF, flags & 0xFF, seq & 0xFF))
    return DN_SYNC + body + bytes((crc8(body),))


def pid_bytes(kp: float, ki: float, kd: float) -> tuple[int, int, int]:
    """Quy đổi Kp/Ki/Kd thực sang 3 raw byte của khung SET_PID."""
    return (max(0, min(255, round(kp / KP_SCALE))),
            max(0, min(255, round(ki / KI_SCALE))),
            max(0, min(255, round(kd / KD_SCALE))))


@dataclass(slots=True)
class Telemetry:
    ts: float                       # time.monotonic() lúc nhận
    pitch_deg: float                #Pitch (°)
    roll_deg: float                 #Roll
    yaw_deg: float                  #Heading thật (MPU-6050 qua odometry), ±180°
    enc_l: int                      # xung encoder trong một khung (100 ms trên xe)
    enc_r: int
    tof0_cm: int                    # TOF0 = Diag-L  +40°, TOF1 = Front-L +10°,
    tof1_cm: int                    # TOF2 = Front-R -10°, TOF3 = Diag-R -40° (cm, 255 = mất mục tiêu)
    tof2_cm: int
    tof3_cm: int
    vbat_v: float
    status: int
    tseq: int = 0                   # bộ đếm khung uplink của xe
    ack: int = 0                    # token MODE vừa xử lý, bit7 = từ chối
    dn_lost: int = 0                # khung downlink xe đếm là mất (đếm vòng)

    @property
    def tof_cm(self) -> list[int]:
        return [self.tof0_cm, self.tof1_cm, self.tof2_cm, self.tof3_cm]

    @property
    def failsafe(self) -> bool:
        return bool(self.status & ST_FAILSAFE)

    @property
    def link(self) -> bool:
        return bool(self.status & ST_LINK)

    @property
    def auto_mode(self) -> bool:
        return bool(self.status & ST_AUTO)

    @property
    def vbat_low(self) -> bool:
        return bool(self.status & ST_VBAT_LOW)

    @property
    def btn_sw3(self) -> bool:
        return bool(self.status & ST_BTN_SW3)

    @property
    def state(self) -> str:
        i = (self.status >> 4) & 0x07
        return FSM_STATES[i] if i < len(FSM_STATES) else f"?{i}"

    def as_dict(self) -> dict:
        return {
            "ts": round(self.ts, 3), "age_ms": round((time.monotonic() - self.ts) * 1000),
            "pitch_deg": round(self.pitch_deg, 1), "roll_deg": round(self.roll_deg, 1),
            "yaw_deg": round(self.yaw_deg, 1),
            "enc_l": self.enc_l, "enc_r": self.enc_r,
            "tof_cm": self.tof_cm,
            "vbat_v": round(self.vbat_v, 1), "state": self.state,
            "failsafe": self.failsafe, "link": self.link,
            "auto_mode": self.auto_mode, "vbat_low": self.vbat_low,
            "btn_sw3": self.btn_sw3,
            "tseq": self.tseq, "ack": self.ack, "dn_lost": self.dn_lost,
        }


@dataclass(slots=True)
class LineTelemetry:
    ts: float
    left_raw: int
    right_raw: int
    threshold: int
    flags: int = 0

    @property
    def left_tape(self) -> bool:
        return bool(self.flags & LINE_LEFT_TAPE)

    @property
    def right_tape(self) -> bool:
        return bool(self.flags & LINE_RIGHT_TAPE)

    @property
    def guard_armed(self) -> bool:
        return bool(self.flags & LINE_GUARD_ARMED)

    @property
    def guard_active(self) -> bool:
        return bool(self.flags & LINE_GUARD_ACTIVE)

    @property
    def right_disabled(self) -> bool:
        return bool(self.flags & LINE_RIGHT_OFF)

    def as_dict(self) -> dict:
        return {
            "ts": round(self.ts, 3),
            "age_ms": round((time.monotonic() - self.ts) * 1000),
            "left_raw": self.left_raw,
            "right_raw": self.right_raw,
            "threshold": self.threshold,
            "flags": self.flags,
            "left_tape": self.left_tape,
            "right_tape": self.right_tape,
            "guard_armed": self.guard_armed,
            "guard_active": self.guard_active,
            "right_disabled": self.right_disabled,
        }


class TelemetryParser:
    """Bộ đệm dòng: tìm sync 0x55 0xAA (20B) hoặc 0x55 0xAB (10B line), kiểm CRC, tự re-sync khi lỗi.

    BLE notify có thể gộp/nứt khung tuỳ ý — feed() nhận mảnh bất kỳ.
    """

    MAX_BUF = 256

    def __init__(self) -> None:
        self._buf = bytearray()
        self.crc_errors = 0
        self.frames = 0
        self.line_frames = 0
        self.last_line: LineTelemetry | None = None
        self.lost = 0                      # khung uplink mất (hở số TS)
        self._last_tseq: int | None = None

    def feed(self, data: bytes) -> list[Telemetry]:
        self._buf += data
        if len(self._buf) > self.MAX_BUF:
            del self._buf[:-UP_LEN]        # giữ đuôi gần sync nhất
        out: list[Telemetry] = []
        while True:
            i_up = self._buf.find(UP_SYNC)
            i_ln = self._buf.find(LINE_SYNC)
            if i_up < 0 and i_ln < 0:
                if self._buf and self._buf[-1] == 0x55:
                    del self._buf[:-1]     # giữ 1 byte 0x55 có thể là đầu sync
                else:
                    self._buf.clear()
                break
            if i_up >= 0 and (i_ln < 0 or i_up <= i_ln):
                i, is_line = i_up, False
            else:
                i, is_line = i_ln, True
            if i > 0:
                del self._buf[:i]
            if is_line:
                if len(self._buf) < LINE_LEN:
                    break
                frame = bytes(self._buf[:LINE_LEN])
                if crc8(frame[2:9]) == frame[9]:
                    l_raw, r_raw, thr, fl = _LINE_BODY.unpack(frame[2:9])
                    self.last_line = LineTelemetry(time.monotonic(), l_raw, r_raw, thr, fl)
                    self.line_frames += 1
                    del self._buf[:LINE_LEN]
                else:
                    self.crc_errors += 1
                    del self._buf[:2]
                continue
            if len(self._buf) < UP_LEN:
                break
            frame = bytes(self._buf[:UP_LEN])
            if crc8(frame[2:19]) == frame[19]:
                ph, rl, el, er, t0, t1, t2, t3, vb, st, yw, ts, ak, lo = _UP_BODY.unpack(frame[2:19])
                out.append(Telemetry(time.monotonic(), ph / 10.0, rl / 10.0, yw / 10.0,
                                      el * ENC_SCALE, er * ENC_SCALE, t0, t1, t2, t3,
                                      vb / 10.0, st, ts, ak, lo))
                self.frames += 1
                if self._last_tseq is not None:
                    gap = (ts - self._last_tseq - 1) & 0xFF
                    if gap < SEQ_RESYNC:
                        self.lost += gap
                self._last_tseq = ts
                del self._buf[:UP_LEN]
            else:
                self.crc_errors += 1
                del self._buf[:2]          # bỏ cặp sync hỏng, quét tiếp phía sau
        return out


def pack_line_telemetry(lt: LineTelemetry) -> bytes:
    """Đóng khung 10 byte [55 AB | L R THR FLAGS | CRC8] từ LineTelemetry."""
    body = _LINE_BODY.pack(lt.left_raw & 0xFFFF, lt.right_raw & 0xFFFF,
                           lt.threshold & 0xFFFF, lt.flags & 0xFF)
    return LINE_SYNC + body + bytes((crc8(body),))


def pack_telemetry(t: Telemetry, status: int | None = None) -> bytes:
    """Đóng khung 20 byte từ một Telemetry (dùng cho test và loopback)."""
    st = t.status if status is None else status
    body = _UP_BODY.pack(int(round(t.pitch_deg * 10)), int(round(t.roll_deg * 10)),
                         _s8(t.enc_l / ENC_SCALE), _s8(t.enc_r / ENC_SCALE),
                         t.tof0_cm & 0xFF, t.tof1_cm & 0xFF,
                         t.tof2_cm & 0xFF, t.tof3_cm & 0xFF,
                         int(round(t.vbat_v * 10)) & 0xFF, st & 0xFF,
                         int(round(t.yaw_deg * 10)), t.tseq & 0xFF, t.ack & 0xFF,
                         t.dn_lost & 0xFF)
    return UP_SYNC + body + bytes((crc8(body),))
